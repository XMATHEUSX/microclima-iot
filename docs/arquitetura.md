# Arquitetura

## Visão geral

```text
┌──────────────────────────────────────────────────────┐
│                        ESP32                         │
│                                                      │
│  4x sensor capacitivo ──► ADC ──┐                    │
│  boia do reservatório ──► GPIO ─┤                    │
│                                 ▼                    │
│                        Controle de irrigação         │
│                       (limites por vaso, pulsos,     │
│                        bloqueio por nível baixo)     │
│                                 │                    │
│                                 ├──► 4x módulo relé ──► bombas
│                                 │                    │
│   NVS (config) ◄────────────────┤                    │
│   LittleFS (fila offline) ◄─────┤                    │
│   RTC DS3231 (hora) ◄───────────┤                    │
│   Página web local ◄────────────┤                    │
│                                 ▼                    │
│                       Cliente MQTT (TLS)             │
└─────────────────────────────────┬────────────────────┘
                                  │ Wi-Fi
                                  ▼
┌──────────────────────────────────────────────────────┐
│                  VPS Hetzner (Docker)                │
│                                                      │
│  Mosquitto ──► Telegraf ──► InfluxDB ──► Grafana     │
│  (broker)     (consumer)   (séries)    (painéis,     │
│                                         alertas)     │
└──────────────────────────────────────────────────────┘
```

## Princípio central: controle local

Toda decisão de rega acontece no ESP32. A VPS recebe dados, mas não envia comandos. Isso garante que:

- Uma queda de internet não interrompe a irrigação.
- Uma falha na VPS não interrompe a irrigação.
- O Grafana é apenas observação, nunca atuação.

## Ciclo de controle (por vaso)

```text
                ┌──────────────┐
                │   MEDINDO    │◄────────────────────┐
                └──────┬───────┘                     │
                       │ umidade < limite_minimo     │
                       │ e boia = normal             │
                       ▼                             │
                ┌──────────────┐                     │
                │   REGANDO    │ bomba ligada por    │
                │   (pulso)    │ pulso_ms            │
                └──────┬───────┘                     │
                       │                             │
                       ▼                             │
                ┌──────────────┐                     │
                │  AGUARDANDO  │ espera_ms para a    │
                │ DISTRIBUIÇÃO │ água se espalhar    │
                └──────┬───────┘                     │
                       │                             │
          umidade ≥ limite_recuperacao ──────────────┤
          ou tempo_total ≥ tempo_max_bomba ──────────┘
                       │ (senão, novo pulso)
```

Parâmetros por vaso (salvos na NVS):

| Parâmetro | Descrição | Padrão |
|-----------|-----------|--------|
| `limite_minimo` | Umidade (%) abaixo da qual inicia a rega | 30 |
| `limite_recuperacao` | Umidade (%) que encerra a rega | 45 |
| `pulso_ms` | Duração de cada pulso da bomba | 3000 |
| `espera_ms` | Espera entre pulsos para a água se distribuir | 60000 |
| `tempo_max_bomba_ms` | Tempo total máximo de bomba por ciclo de rega | 30000 |
| `vazao_ml_s` | Vazão calibrada da bomba | 20.0 |

O `tempo_max_bomba_ms` é uma proteção: se o sensor falhar ou o vaso não absorver, a bomba não fica ligada indefinidamente.

## Bloqueio por nível baixo

A boia é lida antes de cada pulso. Se indicar nível baixo:

- Nenhuma bomba é acionada.
- Um evento `reservatorio_baixo` é publicado.
- O estado do vaso volta para `MEDINDO` e a rega é tentada novamente no próximo ciclo.

## Estimativa de autonomia

```text
volume_restante = volume_inicial + Σ reposições − Σ (tempo_bomba_s × vazao_ml_s)
consumo_diario  = média móvel do consumo dos últimos N dias (mínimo 1 dia de histórico)
dias_restantes  = volume_restante ÷ consumo_diario
```

A boia serve como validação: quando ela sinaliza nível baixo, compara-se o volume estimado com o volume real medido no reservatório para corrigir a calibração.

## Persistência

| Dado | Onde | Motivo |
|------|------|--------|
| Configuração dos vasos | NVS (`Preferences`) | Sobrevive a reinício, poucas escritas |
| Volume e reposições | NVS | Idem |
| Fila de mensagens offline | LittleFS | Muitas escritas, apagável, sequencial |
| Hora atual | RTC DS3231 | Timestamps corretos sem NTP |

## Comportamento em falhas

| Falha | Comportamento |
|-------|---------------|
| Internet cai | Irrigação segue. Mensagens vão para a fila no LittleFS. Reenvio ao reconectar. |
| VPS fora | Idem acima. |
| Wi-Fi some | Idem acima. Tentativas de reconexão periódicas sem bloquear o loop. |
| Boia indica baixo | Bombas bloqueadas. Alerta publicado. |
| Sensor com leitura inválida | Vaso marcado como `erro_sensor`, bomba não aciona. |
| Bomba ultrapassa tempo máximo | Ciclo encerrado, evento `tempo_max_atingido`. |
| Falta de energia | Sistema para (MVP). Config e fila permanecem em flash. |

## Fila offline (LittleFS)

Cada mensagem não entregue é gravada como uma linha JSON em `/fila.jsonl`, com o timestamp do RTC. Ao reconectar, o ESP32 lê e publica linha a linha, apagando o arquivo ao final. Para evitar encher a flash, o arquivo tem tamanho máximo e as mensagens mais antigas são descartadas primeiro.

O Telegraf usa o campo `ts` do payload como timestamp, então os dados reenviados aparecem no Grafana no horário correto e não no horário do reenvio.
