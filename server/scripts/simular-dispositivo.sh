#!/usr/bin/env bash
# Publica mensagens de exemplo, no mesmo formato do firmware, para testar
# Mosquitto -> Telegraf -> InfluxDB -> Grafana sem o ESP32.
# Também demonstra a deduplicação: a última mensagem é reenviada igual.
#
#   ./scripts/simular-dispositivo.sh            # usa a rede interna do Docker (porta 1883)
set -euo pipefail
cd "$(dirname "$0")/.."
set -a; . ./.env; set +a

U="$MQTT_DISPOSITIVO_USUARIO"; P="$MQTT_DISPOSITIVO_SENHA"; D="$MQTT_DISPOSITIVO_USUARIO"
pub() { docker compose exec -T mosquitto mosquitto_pub -h localhost -p 1883 -u "$U" -P "$P" -q 1 -t "$1" -m "$2"; }

agora_ms=$(( $(date +%s) * 1000 ))
R=$(date +%s)   # prefixo único por execução, como o "boot" do firmware
iso() { date -u -d "@$(( $1 / 1000 ))" +%Y-%m-%dT%H:%M:%S.000Z; }

for i in $(seq 0 11); do
  ts=$(( agora_ms - (11 - i) * 300000 ))
  for v in 1 2 3 4; do
    u=$(awk -v i="$i" -v v="$v" 'BEGIN{printf "%.1f", 30 + v*6 + i*0.8}')
    pub "microclima/irrigacao/vaso/$v/umidade" \
      "{\"device_id\":\"$D\",\"msg_id\":\"sim$R-$i-$v\",\"vaso_id\":$v,\"timestamp\":\"$(iso $ts)\",\"ts_ms\":$ts,\"umidade\":$u,\"leitura_mv\":1900,\"sensor_ok\":true,\"limite_seco\":35,\"limite_retorno\":55,\"habilitado\":true,\"bomba_ligada\":false,\"boia\":\"normal\",\"estado\":\"ocioso\"}"
  done
  pub "microclima/irrigacao/reservatorio/nivel" \
    "{\"device_id\":\"$D\",\"msg_id\":\"sim$R-n-$i\",\"timestamp\":\"$(iso $ts)\",\"ts_ms\":$ts,\"boia\":\"normal\",\"nivel_baixo\":false}"
  pub "microclima/irrigacao/autonomia" \
    "{\"device_id\":\"$D\",\"msg_id\":\"sim$R-a-$i\",\"timestamp\":\"$(iso $ts)\",\"ts_ms\":$ts,\"disponivel\":true,\"dias_restantes\":$(( 12 - i / 4 )).5,\"agua_util_ml\":$(( 4000 - i * 25 )),\"consumo_medio_diario_ml\":310.0,\"consumo_hoje_ml\":$(( i * 25 )),\"dias_historico\":3,\"acionamentos_sem_vazao\":0,\"motivo\":\"estimativa\"}"
  temp=$(awk -v i="$i" 'BEGIN{printf "%.1f", 22.5 + i*0.3}')
  umid_ar=$(awk -v i="$i" 'BEGIN{printf "%.1f", 62.0 - i*0.5}')
  lum=$(awk -v i="$i" 'BEGIN{printf "%.0f", 350 + i*45}')
  pub "microclima/irrigacao/ambiente" \
    "{\"device_id\":\"$D\",\"msg_id\":\"sim$R-amb-$i\",\"timestamp\":\"$(iso $ts)\",\"ts_ms\":$ts,\"temperatura\":$temp,\"umidade_ar\":$umid_ar,\"luminosidade\":$lum,\"sht31_ok\":true,\"bh1750_ok\":true}"
done

ts=$(( agora_ms - 600000 ))
EV="{\"device_id\":\"$D\",\"msg_id\":\"sim$R-ev-1\",\"vaso_id\":1,\"timestamp\":\"$(iso $ts)\",\"ts_ms\":$ts,\"evento\":\"bomba_acionada\",\"duracao_ms\":3000,\"vazao_ml_s\":8.5,\"consumo_estimado_ml\":25.5,\"umidade\":33.1}"
pub "microclima/irrigacao/eventos" "$EV"
pub "microclima/irrigacao/eventos" "$EV"   # reenvio idêntico (simula a fila offline): não deve duplicar
pub "microclima/irrigacao/eventos" \
  "{\"device_id\":\"$D\",\"msg_id\":\"sim$R-ev-2\",\"timestamp\":\"$(iso $agora_ms)\",\"ts_ms\":$agora_ms,\"evento\":\"boia_baixa\"}"
pub "microclima/irrigacao/estado" \
  "{\"device_id\":\"$D\",\"online\":true,\"firmware\":\"sim\",\"boot\":1,\"uptime_s\":3600,\"rssi\":-61,\"fila_bytes\":0,\"fila_descartes\":0,\"rtc_presente\":true,\"ntp_sincronizado\":true,\"bomba_ativa\":0,\"heap_livre\":180000}"
echo "mensagens publicadas. Aguarde ~10 s (flush do Telegraf) e confira no Grafana."
