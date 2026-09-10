# Tópicos MQTT

Prefixo: `microclima/irrigacao/`

Todos os payloads são JSON e incluem `ts` (Unix epoch em segundos, do RTC). O Telegraf usa esse campo como timestamp da medição, o que permite reenviar dados armazenados offline no horário correto.

## Tópicos publicados pelo ESP32

| Tópico | QoS | Retain | Frequência |
|--------|-----|--------|------------|
| `microclima/irrigacao/vaso1/umidade` | 1 | não | a cada 60 s |
| `microclima/irrigacao/vaso2/umidade` | 1 | não | a cada 60 s |
| `microclima/irrigacao/vaso3/umidade` | 1 | não | a cada 60 s |
| `microclima/irrigacao/vaso4/umidade` | 1 | não | a cada 60 s |
| `microclima/irrigacao/reservatorio` | 1 | sim | a cada 60 s e em mudança |
| `microclima/irrigacao/autonomia` | 1 | sim | a cada 10 min e após rega |
| `microclima/irrigacao/eventos` | 1 | não | quando ocorre |
| `microclima/irrigacao/estado` | 1 | sim | a cada 60 s e em mudança |

### `vasoN/umidade`

```json
{"ts": 1757548800, "vaso": 1, "umidade": 27.4, "adc": 2310, "estado": "regando"}
```

- `umidade`: percentual calibrado (0 = seco ao ar, 100 = submerso).
- `adc`: leitura bruta, útil para recalibrar.
- `estado`: `medindo` | `regando` | `aguardando` | `bloqueado` | `erro_sensor`.

### `reservatorio`

```json
{"ts": 1757548800, "nivel": "normal", "volume_estimado_ml": 4200}
```

- `nivel`: `normal` | `baixo`.

### `autonomia`

```json
{"ts": 1757548800, "dias_restantes": 6.3, "consumo_diario_ml": 650, "volume_estimado_ml": 4200}
```

### `eventos`

```json
{"ts": 1757548800, "tipo": "rega", "vaso": 1, "duracao_ms": 3000, "volume_ml": 60}
```

Tipos de evento:

| `tipo` | Campos extras | Descrição |
|--------|---------------|-----------|
| `rega` | `vaso`, `duracao_ms`, `volume_ml` | Um pulso de bomba executado |
| `rega_concluida` | `vaso`, `tempo_total_ms`, `volume_ml` | Ciclo encerrado por atingir a recuperação |
| `tempo_max_atingido` | `vaso`, `tempo_total_ms` | Ciclo encerrado pela proteção de tempo |
| `reservatorio_baixo` | — | Boia sinalizou nível baixo |
| `reservatorio_normal` | — | Boia voltou ao normal |
| `reposicao` | `volume_ml` | Usuário registrou reposição de água |
| `erro_sensor` | `vaso`, `adc` | Leitura fora da faixa válida |
| `config_alterada` | `vaso` | Parâmetros alterados pela página web |
| `boot` | `motivo` | ESP32 reiniciou |
| `reenvio` | `mensagens` | Fila offline foi reenviada |

### `estado`

```json
{
  "ts": 1757548800,
  "uptime_s": 86400,
  "wifi_rssi": -61,
  "fila_offline": 0,
  "vasos": [
    {"vaso": 1, "umidade": 27.4, "estado": "regando", "limite_minimo": 30, "limite_recuperacao": 45},
    {"vaso": 2, "umidade": 51.0, "estado": "medindo", "limite_minimo": 35, "limite_recuperacao": 50},
    {"vaso": 3, "umidade": 44.2, "estado": "medindo", "limite_minimo": 30, "limite_recuperacao": 45},
    {"vaso": 4, "umidade": 38.9, "estado": "medindo", "limite_minimo": 25, "limite_recuperacao": 40}
  ]
}
```

## Last Will

Ao conectar, o ESP32 registra um LWT em `microclima/irrigacao/estado` com `{"online": false}` (retain). Assim o Grafana consegue alertar quando o dispositivo some.

## Tópicos que o ESP32 NÃO assina

Por decisão de projeto, o ESP32 não assina tópicos de comando no MVP. O controle remoto das bombas fica fora do escopo. A configuração é feita apenas pela página web local.

## Segurança

- Porta 8883 (MQTT sobre TLS). A porta 1883 não é exposta na VPS.
- Autenticação por usuário e senha no Mosquitto.
- ACL: o usuário do ESP32 só pode publicar em `microclima/irrigacao/#`. O usuário do Telegraf só pode assinar.
