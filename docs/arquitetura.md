# Arquitetura

## Visão geral

```text
┌───────────────────────── Casa ──────────────────────────┐        ┌──────────── VPS Hetzner (Docker) ────────────┐
│                                                         │        │                                               │
│  Sensor 1..4 ─┐                                         │        │  :8883 TLS                                    │
│  Boia ────────┼─► ESP32 ──► driver ──► Bomba 1..4       │ MQTT   │  Mosquitto ──► Telegraf ──► InfluxDB          │
│  RTC DS3231 ──┘    │  ▲                                 │ ─────► │   (ACL)        (json_v2)     (bucket)         │
│                    │  └── página web local (:80)        │  QoS 1 │                                  │            │
│              NVS + LittleFS                             │        │  :443 Caddy (HTTPS) ──► Grafana ◄┘            │
└─────────────────────────────────────────────────────────┘        └───────────────────────────────────────────────┘
```

Princípio central: **a decisão de regar é do ESP32.** A nuvem só observa. Isso mantém a irrigação funcionando sem internet e elimina o risco de um comando remoto indevido ligar uma bomba.

## Firmware: duas tarefas

| Tarefa | Prioridade / núcleo | Responsabilidades | Depende de rede? |
|---|---|---|---|
| **controle** (`irrigation/controle.cpp`) | 5 / núcleo 1, a cada 200 ms | boia (filtro 2 s), sensores (mediana de 15 amostras a cada 2 s), máquina de estados, bombas, teste de bomba, consumo, virada de dia | **Não** |
| **rede** (`loop()` do Arduino) | 1 / núcleo 1 | Wi-Fi, NTP→RTC, MQTT, fila offline, página web, gravação na NVS, sensores ambientais I²C (SHT31/BH1750, a cada 10 s) | Sim |

Elas se comunicam por:

- `g_estado` protegido por mutex (`Trava`): configuração, leituras, autonomia e conectividade;
- fila FreeRTOS de **eventos** (controle → rede);
- fila FreeRTOS de **comandos** (página → controle; hoje só o teste de bomba).

Assim, uma conexão TLS lenta ou um DNS travado na tarefa de rede nunca atrasa o desligamento de uma bomba. Além disso, cada acionamento arma um `esp_timer` que desliga o GPIO por hardware no fim do pulso, e a tarefa de controle é vigiada pelo *task watchdog* (reinicia o ESP32 se travar; no boot a primeira instrução desliga todas as bombas).

## Módulos

| Pasta | Arquivo | Função |
|---|---|---|
| `include/` | `config.h` | pinos, tetos de segurança, tamanhos |
| | `tipos.h` | `ConfigVaso`, `ConfigGlobal`, `Evento` |
| `sensors/` | `soil_calc.h` | **lógica pura**: mediana, conversão mV → %, detecção de falha, debounce |
| | `ambiente_calc.h` | **lógica pura**: CRC-8 Sensirion e conversão dos bytes do SHT31 e do BH1750 |
| | `sensores.cpp` | ADC1 com atenuação 11 dB, boia com pull-up, leitura I²C em dois passos (sem bloquear) |
| `irrigation/` | `irrigation_logic.h` | **lógica pura**: máquina de estados de cada vaso |
| | `bombas.cpp` | GPIO + `esp_timer`, uma bomba por vez |
| | `controle.cpp` | tarefa de controle |
| `autonomy/` | `autonomy_calc.h` | **lógica pura**: consumo, histórico diário, dias restantes |
| `storage/` | `validacao.h` | **lógica pura**: faixas válidas de cada parâmetro |
| | `nvs_config.cpp` | blobs versionados na NVS |
| | `fila_offline.cpp` | fila persistente no LittleFS |
| `rtc/` | `relogio.cpp` | DS3231 → relógio do sistema; NTP → DS3231 |
| `mqtt/` | `cliente_mqtt.cpp` | esp-mqtt, TLS, LWT, confirmação de PUBACK |
| | `telemetria.cpp` | payloads JSON, fila, publicação |
| `net/` | `wifi_mgr.cpp` | estação + ponto de acesso de contingência, mDNS |
| `web/` | `portal.cpp` + `data/index.html` | API REST e página de configuração |

Os arquivos marcados como **lógica pura** não usam Arduino e são testados no PC (`pio test -e native`).

## Estados de cada vaso

```text
            umidade < limite_seco
  OCIOSO ─────────────────────────► PENDENTE ──(vez da bomba)──► REGANDO
    ▲  ▲                               ▲                            │ fim do pulso
    │  │ umidade ≥ limite_retorno      │ ainda seco e               ▼
    │  └───────────────────────────── ESTABILIZANDO ◄───────────────┘
    │                                  │ pulsos ≥ max_pulsos_ciclo
    │         pausa_falha_ms           ▼
    └──────────────────────────────── FALHA

  Boia baixa: bomba cortada, PENDENTE/ESTABILIZANDO voltam a OCIOSO.
  Sensor inválido: nunca inicia rega; rega em andamento é interrompida.
  Vaso desabilitado: DESABILITADO (sai quando reabilitado).
```

## Dados na nuvem

| Medição InfluxDB | Tags | Campos principais | Timestamp |
|---|---|---|---|
| `umidade` | `device_id`, `vaso_id` | `umidade`, `leitura_mv`, `sensor_ok`, `limite_seco`, `limite_retorno`, `bomba_ligada`, `estado`, `msg_id` | `ts_ms` do ESP32 |
| `reservatorio` | `device_id` | `boia`, `nivel_baixo`, `msg_id` | `ts_ms` |
| `autonomia` | `device_id` | `disponivel`, `dias_restantes`, `agua_util_ml`, `consumo_medio_diario_ml`, `motivo` | `ts_ms` |
| `ambiente` | `device_id` | `temperatura`, `umidade_ar`, `luminosidade`, `sht31_ok`, `bh1750_ok`, `msg_id` | `ts_ms` |
| `eventos` | `device_id`, `evento`, `vaso_id`* | `duracao_ms`, `consumo_estimado_ml`, `vazao_ml_s`, `umidade`, `pulsos`, `volume_ml`, `msg_id` | `ts_ms` |
| `estado` | `device_id` | `online`, `rssi`, `fila_bytes`, `uptime_s`, ... | chegada no Telegraf |

\* quando o evento se refere a um vaso.

## Decisões e alternativas descartadas

| Decisão | Motivo | Alternativa descartada |
|---|---|---|
| Decisão de rega no ESP32 | funciona offline; nuvem não pode ligar bomba | regra no Node-RED/Grafana |
| esp-mqtt (ESP-IDF) em vez de PubSubClient | QoS 1 com PUBACK, TLS e reconexão em tarefa própria | PubSubClient só publica QoS 0 |
| Fila *write-ahead* no LittleFS para toda telemetria | um único caminho para online/offline; nada é perdido entre publicar e confirmar | publicar direto e gravar só quando offline |
| Deduplicação pelo timestamp original | InfluxDB sobrescreve ponto com mesma série + timestamp; sem estado extra no servidor | tabela de `msg_id` vistos |
| Uma bomba por vez | fonte menor, queda de tensão previsível, validação simples | bombas simultâneas |
| Caddy emitindo o certificado do Mosquitto | renovação automática, sem certbot separado | certbot standalone (conflita com a porta 80) |
| `WebServer` síncrono do core | sem dependência externa instável | ESPAsyncWebServer (vários forks) |
