# Arquitetura

Como o sistema se divide entre a casa e a nuvem, como o firmware se organiza em duas tarefas e por que cada decisão foi tomada.

**Nesta página:** [Visão geral](#visão-geral) · [Firmware: duas tarefas](#firmware-duas-tarefas) · [Módulos](#módulos) · [Estados de cada vaso](#estados-de-cada-vaso) · [Dados na nuvem](#dados-na-nuvem) · [Decisões](#decisões-e-alternativas-descartadas)

## Visão geral

```mermaid
flowchart LR
    subgraph casa["🏠 Casa"]
        direction TB
        S1["Sensor 1..4<br/>ADC1, mediana de 15"] --> E
        BO["Boia<br/>GPIO13, filtro 2 s"] --> E
        RTC["RTC DS3231<br/>I²C"] --- E
        AMB["SHT31 · BH1750<br/>I²C"] --- E
        E["<b>ESP32</b><br/>tarefa de controle (200 ms)<br/>tarefa de rede"]
        E --> DRV["Driver"] --> B["Bomba 1..4<br/>uma por vez"]
        E --- WEB["Página web local :80<br/>configuração e estado"]
        E --- FS["NVS: configuração<br/>LittleFS: fila offline"]
    end
    subgraph vps["☁️ VPS Hetzner (Docker)"]
        direction LR
        MQ["Mosquitto<br/>:8883 TLS · ACL"] --> TG["Telegraf<br/>json_v2"] --> IN["InfluxDB<br/>bucket microclima"] --> GF["Grafana<br/>dashboard + 4 alertas"]
        CA["Caddy compartilhado<br/>:443 HTTPS · certificados"] --> GF
        CA -. certificado .-> MQ
        GF --> NT["App do celular<br/>notificação por Web Push"]
    end
    E -- "MQTT QoS 1 · TLS<br/>publica; assina comando/config e comando/regar" --> MQ
    style E fill:#e8f0fe,stroke:#1f6feb,stroke-width:2px
```

Princípio central: **a decisão de regar é do ESP32.** A nuvem observa e, pelo tópico `comando/config`, pode ajustar parâmetros (limites, tempos, habilitação). Pelo tópico `comando/regar` ela pode **pedir** um pulso de rega em um vaso, e só isso: o pedido leva o número do vaso, nunca a duração, e a tarefa de controle aceita ou recusa com o estado daquele instante (boia, sensor, umidade abaixo do limite de retorno, bomba livre, 10 minutos desde a última rega manual do vaso). Isso mantém a irrigação funcionando sem internet. O pior efeito de um comando remoto é mudar um limite dentro das faixas que a página local também aceita, ou dar um pulso de rega em um vaso que ainda não chegou ao limite de retorno, no máximo uma vez a cada 10 minutos.

## Firmware: duas tarefas

```mermaid
flowchart LR
    subgraph n1["Núcleo 1 · prioridade 5 · a cada 200 ms"]
        CT["<b>Tarefa de controle</b><br/>boia · sensores · máquina de estados<br/>bombas · consumo · virada de dia"]
    end
    subgraph n0["Núcleo 1 · prioridade 1 · loop() do Arduino"]
        RD["<b>Tarefa de rede</b><br/>Wi-Fi · NTP→RTC · MQTT · fila offline<br/>página web · NVS · SHT31/BH1750"]
    end
    CT -- "fila de eventos" --> RD
    RD -- "fila de comandos<br/>(teste de bomba, rega manual)" --> CT
    CT <-. "g_estado<br/>protegido por mutex" .-> RD
    WD["Task watchdog<br/>reinicia se o controle travar"] -.-> CT
    TM["esp_timer por pulso<br/>desliga o GPIO por hardware"] -.-> CT
    style CT fill:#e9f7ef,stroke:#2a9d8f,stroke-width:2px
    style RD fill:#e8f0fe,stroke:#1f6feb
```

| Tarefa | Prioridade / núcleo | Responsabilidades | Depende de rede? |
|---|---|---|---|
| **controle** (`irrigation/controle.cpp`) | 5 / núcleo 1, a cada 200 ms | boia (filtro 2 s), sensores (mediana de 15 amostras a cada 2 s), máquina de estados, bombas, teste de bomba, consumo, virada de dia | **Não** |
| **rede** (`loop()` do Arduino) | 1 / núcleo 1 | Wi-Fi, NTP→RTC, MQTT, fila offline, página web, gravação na NVS, sensores ambientais I²C (SHT31/BH1750, a cada 10 s) | Sim |

Elas se comunicam por:

- `g_estado` protegido por mutex (`Trava`): configuração, leituras, autonomia e conectividade;
- fila FreeRTOS de **eventos** (controle → rede);
- fila FreeRTOS de **comandos** (rede → controle): teste de bomba, vindo da página, e rega manual, vinda do MQTT;
- fila FreeRTOS de **resultados** (controle → rede): a decisão de cada pedido de rega manual, para a resposta MQTT.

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
| | `comando_remoto.cpp` | comandos remotos: recebe `comando/config` (valida, grava e responde) e `comando/regar` (confere o formato, repassa ao controle e responde); só com `MC_COMANDO_REMOTO=1` |
| `irrigation/` | `rega_manual.h` | travas da rega manual (`avaliar_rega_manual`), lógica pura testada no PC |
| `net/` | `wifi_mgr.cpp` | estação + ponto de acesso de contingência, mDNS |
| `web/` | `portal.cpp` + `data/index.html` | API REST e página de configuração |

Os arquivos marcados como **lógica pura** não usam Arduino e são testados no PC (`pio test -e native`). É essa separação que permite 55 testes unitários sem hardware.

## Estados de cada vaso

```mermaid
stateDiagram-v2
    direction LR
    [*] --> OCIOSO
    OCIOSO --> PENDENTE: umidade abaixo de limite_seco
    PENDENTE --> REGANDO: vez da bomba (rodízio, uma por vez)
    REGANDO --> ESTABILIZANDO: fim do pulso<br/>min(pulso_ms, tempo_maximo_bomba_ms)
    ESTABILIZANDO --> OCIOSO: umidade ≥ limite_retorno<br/>evento ciclo_concluido
    ESTABILIZANDO --> PENDENTE: ainda seco e pulsos abaixo de max_pulsos_ciclo
    ESTABILIZANDO --> FALHA: pulsos ≥ max_pulsos_ciclo<br/>evento falha_sem_resposta
    FALHA --> OCIOSO: fim de pausa_falha_ms<br/>evento falha_liberada
    OCIOSO --> DESABILITADO: habilitado = false
    DESABILITADO --> OCIOSO: habilitado = true
```

Regras transversais, válidas em qualquer estado:

| Condição | Efeito |
|---|---|
| Boia baixa | bomba cortada na hora (`bomba_interrompida`); PENDENTE e ESTABILIZANDO voltam a OCIOSO |
| Sensor inválido (fora de 150–3150 mV) | nunca inicia rega; rega em andamento é interrompida; `sensor_falha` |
| Outra bomba ligada | o vaso espera em PENDENTE; rodízio garante que todos sejam atendidos |
| Vaso desabilitado | DESABILITADO; sai quando reabilitado |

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

```mermaid
flowchart LR
    E["ESP32<br/>JSON com ts_ms"] -- "microclima/irrigacao/#" --> M["Mosquitto"]
    M -- "5 consumidores MQTT" --> T["Telegraf<br/>json_v2: ts_ms vira o timestamp"]
    T --> I[("InfluxDB<br/>medições umidade, reservatorio,<br/>autonomia, ambiente, eventos, estado")]
    I --> G["Grafana<br/>13 painéis · 4 alertas"]
```

## Decisões e alternativas descartadas

| Decisão | Motivo | Alternativa descartada |
|---|---|---|
| Decisão de rega no ESP32 | funciona offline; nuvem não pode ligar bomba | regra no Node-RED/Grafana |
| Comando remoto restrito a parâmetros (`comando/config`) | ajuste de limites de fora de casa; calibração e rede seguem locais | espelhar toda a API da página no MQTT |
| Rega manual como pedido, e não como acionamento (`comando/regar`) | o pedido só diz o vaso; duração, boia, sensor, umidade e intervalo são decididos no ESP32, por uma função pura com testes | tópico `bomba/ligar` com duração no payload, ou travas no app, que valeriam só para quem usa o app |
| esp-mqtt (ESP-IDF) em vez de PubSubClient | QoS 1 com PUBACK, TLS e reconexão em tarefa própria | PubSubClient só publica QoS 0 |
| Fila *write-ahead* no LittleFS para toda telemetria | um único caminho para online/offline; nada é perdido entre publicar e confirmar | publicar direto e gravar só quando offline |
| Deduplicação pelo timestamp original | InfluxDB sobrescreve ponto com mesma série + timestamp; sem estado extra no servidor | tabela de `msg_id` vistos |
| Uma bomba por vez | fonte menor, queda de tensão previsível, validação simples | bombas simultâneas |
| Caddy emitindo o certificado do Mosquitto | renovação automática, sem certbot separado | certbot standalone (conflita com a porta 80) |
| `WebServer` síncrono do core | sem dependência externa instável | ESPAsyncWebServer (vários forks) |
| Sensores ambientais na tarefa de rede | o I²C é compartilhado com o RTC; uma falha no barramento não pode atrasar o desligamento de uma bomba | ler tudo na tarefa de controle |

**Veja também:** [topicos-mqtt.md](topicos-mqtt.md) · [funcionamento-offline.md](funcionamento-offline.md) · [../hardware/ligacoes.md](../hardware/ligacoes.md)
