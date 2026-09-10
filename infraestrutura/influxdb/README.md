# InfluxDB

Configurado automaticamente no primeiro `docker compose up` a partir das variáveis do `.env`.

- Bucket: `irrigacao`
- Measurement: `irrigacao`
- Tags: `canal` (vaso1..vaso4, reservatorio, autonomia, eventos, estado), `grandeza`, `vaso`, `tipo`, `estado`, `nivel`
- Fields: `umidade`, `adc`, `volume_estimado_ml`, `dias_restantes`, `consumo_diario_ml`, `duracao_ms`, `volume_ml`, `uptime_s`, `wifi_rssi`, `fila_offline`

## Consulta de exemplo (Flux)

Umidade dos quatro vasos:

```flux
from(bucket: "irrigacao")
  |> range(start: v.timeRangeStart, stop: v.timeRangeStop)
  |> filter(fn: (r) => r._measurement == "irrigacao" and r._field == "umidade")
  |> filter(fn: (r) => r.grandeza == "umidade")
```

Acionamentos de bomba por vaso nas últimas 24 h:

```flux
from(bucket: "irrigacao")
  |> range(start: -24h)
  |> filter(fn: (r) => r._measurement == "irrigacao" and r.tipo == "rega" and r._field == "volume_ml")
  |> group(columns: ["vaso"])
  |> sum()
```

## Retenção

O bucket padrão não expira. Para um projeto de longo prazo, ajuste a retenção na UI do InfluxDB (porta 8086, acessível apenas por túnel SSH) ou crie uma task de downsampling.
