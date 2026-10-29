# Tópicos MQTT

Contrato de dados entre o ESP32 e a nuvem: tópicos, QoS, retenção, formato JSON de cada mensagem e o catálogo de eventos.

**Nesta página:** [Tópicos](#tópicos) · [Campos comuns](#campos-comuns) · [umidade](#vasonumidade) · [reservatorio](#reservatorionivel) · [autonomia](#autonomia) · [ambiente](#ambiente) · [eventos](#eventos) · [estado](#estado-retido) · [config](#config-retido) · [Observar ao vivo](#como-observar-ao-vivo)

## Tópicos

Prefixo: `microclima/irrigacao`. O ESP32 **só publica** (usuário com permissão `write` na ACL). Nenhum tópico de comando é assinado.

```mermaid
flowchart LR
    P["microclima/irrigacao/"] --> V1["vaso/1/umidade"]
    P --> V2["vaso/2/umidade"]
    P --> V3["vaso/3/umidade"]
    P --> V4["vaso/4/umidade"]
    P --> R["reservatorio/nivel"]
    P --> A["autonomia"]
    P --> AM["ambiente"]
    P --> EV["eventos"]
    P --> ES["estado 📌 retido · LWT"]
    P --> CF["config 📌 retido"]
    V1 & V2 & V3 & V4 & R & A & AM & EV --> F["passam pela fila offline<br/>→ InfluxDB"]
    ES & CF --> D["publicação direta<br/>estado → InfluxDB · config só consulta"]
    style F fill:#e9f7ef
    style D fill:#e8f0fe
```

| Tópico | QoS | Retido | Via fila offline | Quando |
|---|---|---|---|---|
| `vaso/<1..4>/umidade` | 1 | não | sim | a cada `intervalo_telemetria_s` (online) ou `intervalo_offline_s` (offline) |
| `reservatorio/nivel` | 1 | não | sim | idem |
| `autonomia` | 1 | não | sim | idem |
| `ambiente` | 1 | não | sim | idem |
| `eventos` | 1 | não | sim | a cada evento |
| `estado` | 1 | **sim** | não | a cada `intervalo_telemetria_s` com MQTT conectado; LWT na queda |
| `config` | 1 | **sim** | não | na conexão e a cada alteração |

## Campos comuns

Presentes em todos os tópicos que passam pela fila:

| Campo | Tipo | Descrição |
|---|---|---|
| `device_id` | texto | identificador do ESP32 (configurável na página) |
| `msg_id` | texto | `<boot>-<sequência>`, único por dispositivo |
| `timestamp` | texto | ISO 8601 UTC com milissegundos |
| `ts_ms` | inteiro | mesmo instante em ms desde 1970 — usado pelo Telegraf como horário do ponto |

## `vaso/<n>/umidade`

```json
{
  "device_id": "esp32-irrigacao-01",
  "msg_id": "12-3456",
  "timestamp": "2026-09-23T15:30:00.000Z",
  "ts_ms": 1790177400000,
  "vaso_id": 1,
  "umidade": 42.7,
  "leitura_mv": 1893,
  "sensor_ok": true,
  "limite_seco": 35,
  "limite_retorno": 55,
  "habilitado": true,
  "bomba_ligada": false,
  "boia": "normal",
  "estado": "ocioso"
}
```

`umidade` é omitido quando `sensor_ok` é `false`. `estado`: `ocioso`, `pendente`, `regando`, `estabilizando`, `falha`, `desabilitado` (ver [arquitetura.md](arquitetura.md#estados-de-cada-vaso)).

## `reservatorio/nivel`

```json
{"device_id":"esp32-irrigacao-01","msg_id":"12-3457","timestamp":"...","ts_ms":1790177400000,"boia":"normal","nivel_baixo":false}
```

## `autonomia`

```json
{
  "device_id": "esp32-irrigacao-01", "msg_id": "12-3458", "timestamp": "...", "ts_ms": 1790177400000,
  "disponivel": true,
  "dias_restantes": 10.5,
  "agua_util_ml": 3725,
  "consumo_medio_diario_ml": 310.2,
  "consumo_hoje_ml": 75.5,
  "dias_historico": 3,
  "acionamentos_sem_vazao": 0,
  "motivo": "estimativa"
}
```

| Situação | `disponivel` | `dias_restantes` | `motivo` |
|---|---|---|---|
| Estimativa válida | `true` | número | `"estimativa"` |
| Vazão não calibrada, volume não informado, histórico curto ou nenhum consumo | `false` | ausente | `"dados insuficientes: ..."` |
| Boia baixa | `true` | `0` | `"reservatorio em nivel baixo"` |

## `ambiente`

```json
{
  "device_id": "esp32-irrigacao-01",
  "msg_id": "12-3459",
  "timestamp": "2026-09-23T15:30:00.000Z",
  "ts_ms": 1790177400000,
  "temperatura": 24.3,
  "umidade_ar": 58.2,
  "luminosidade": 450.0,
  "sht31_ok": true,
  "bh1750_ok": true
}
```

Se o SHT31 estiver ausente ou falhar (sem ACK ou CRC errado), `temperatura` e `umidade_ar` são **omitidos** e `sht31_ok` é `false`. Se o BH1750 estiver ausente ou falhar, `luminosidade` é omitido e `bh1750_ok` é `false`. É a mesma convenção de `umidade` em `vaso/<n>/umidade`. Os sensores ambientais são lidos pela tarefa de rede a cada 10 s, nunca pela tarefa de controle: o barramento I²C é compartilhado com o RTC e uma falha nele não pode atrasar o desligamento de uma bomba. A rega não depende desses valores.

## `eventos`

```json
{
  "device_id": "esp32-irrigacao-01",
  "msg_id": "12-3460",
  "vaso_id": 1,
  "timestamp": "2026-09-23T15:31:00.000Z",
  "ts_ms": 1790177460000,
  "evento": "bomba_acionada",
  "duracao_ms": 3000,
  "vazao_ml_s": 8.5,
  "consumo_estimado_ml": 25.5,
  "umidade": 33.1
}
```

| `evento` | `vaso_id` | Campos extras | Significado |
|---|---|---|---|
| `bomba_acionada` | sim | `duracao_ms`, `vazao_ml_s`, `consumo_estimado_ml`, `umidade` (no início) | pulso concluído |
| `bomba_interrompida` | sim | idem | pulso cortado (boia, sensor, vaso desabilitado) |
| `ciclo_iniciado` | sim | `umidade` | umidade caiu abaixo do limite seco |
| `ciclo_concluido` | sim | `umidade`, `pulsos` | voltou ao limite de recuperação |
| `falha_sem_resposta` | sim | `umidade`, `pulsos` | pulsos máximos sem recuperar; vaso bloqueado |
| `falha_liberada` | sim | `umidade` | fim da pausa após falha |
| `sensor_falha` / `sensor_recuperado` | sim | `umidade` | leitura fora da faixa elétrica válida |
| `boia_baixa` / `boia_normal` | — | — | mudança confirmada da boia |
| `teste_bomba` | sim | `duracao_ms`, `vazao_ml_s`, `consumo_estimado_ml` | acionamento manual (calibração) |
| `volume_informado` / `reposicao_agua` | — | `volume_ml` | informado pela página |
| `config_alterada` | — | — | parâmetros gravados na NVS |
| `inicializacao` | — | — | boot |
| `mqtt_reconectado` | — | — | nova conexão após queda |

`consumo_estimado_ml` é omitido se a vazão da bomba ainda não foi calibrada.

## `estado` (retido)

```json
{
  "device_id": "esp32-irrigacao-01", "timestamp": "...", "online": true, "firmware": "0.1.0",
  "boot": 12, "uptime_s": 3600, "rssi": -61, "ip": "192.168.0.50",
  "fila_bytes": 0, "fila_descartes": 0, "rtc_presente": true, "ntp_sincronizado": true,
  "boia": "normal", "bomba_ativa": 0, "num_vasos": 4, "heap_livre": 181000
}
```

*Last Will* (publicada pelo broker quando a conexão cai sem aviso): `{"device_id":"esp32-irrigacao-01","online":false}`. Por ser retida, um assinante novo sabe na hora se o dispositivo está online; o alerta "Dispositivo offline" do Grafana usa esse campo.

```mermaid
sequenceDiagram
    participant E as ESP32
    participant B as Broker
    participant G as Grafana
    E->>B: CONNECT com Last Will (estado: online=false, retido)
    E->>B: PUBLISH estado online=true (retido)
    B-->>G: online
    Note over E,B: cabo de energia puxado: sem DISCONNECT
    B->>B: keep alive expira
    B-->>G: publica o Last Will: online=false
    G->>G: alerta "Dispositivo offline" após 15 min sem reportar
```

## `config` (retido)

Espelho da configuração atual (sem senhas), para consulta com `mosquitto_sub`. Não é gravado no InfluxDB e **não** é lido pelo ESP32.

## Como observar ao vivo

```bash
# na VPS, dentro da rede do Docker, com o usuário somente-leitura
docker compose exec mosquitto mosquitto_sub -h localhost -p 1883 \
  -u telegraf -P '<TELEGRAF_MQTT_SENHA>' -t 'microclima/irrigacao/#' -v
```

**Veja também:** [arquitetura.md](arquitetura.md#dados-na-nuvem) · [funcionamento-offline.md](funcionamento-offline.md) · [../server/telegraf/telegraf.conf](../server/telegraf/telegraf.conf)
