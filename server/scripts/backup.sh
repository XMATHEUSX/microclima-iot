#!/usr/bin/env bash
# Cópia de segurança do InfluxDB (séries) e do Grafana (usuários, preferências).
# Roda no servidor, fora dos contêineres, todo dia pelo cron:
#   40 6 * * * /bin/bash /opt/microclima/scripts/backup.sh >/dev/null 2>&1 # microclima-backup
#
#   bash scripts/backup.sh [rotulo]      ex.: bash scripts/backup.sh pre-deploy
#
# As cópias ficam em /opt/backups/microclima e as mais antigas são removidas.
# Elas estão no mesmo servidor dos dados: protegem de erro de deploy ou de
# exclusão acidental, não da perda do servidor. Os dashboards do Grafana são
# provisionados a partir de grafana/dashboards, então não precisam de backup.
set -euo pipefail
cd "$(dirname "$0")/.."
set -a; . ./.env; set +a
: "${INFLUX_TOKEN:?defina INFLUX_TOKEN no .env}"

DESTINO=/opt/backups/microclima
MANTER=14
ROTULO=${1:-diario}
CARIMBO=$(date -u +%Y%m%d-%H%M%S)
INFLUX_ARQ="$DESTINO/influx-$CARIMBO-$ROTULO.tar.gz"
GRAFANA_ARQ="$DESTINO/grafana-$CARIMBO-$ROTULO.db"

mkdir -p "$DESTINO"
chmod 700 "$DESTINO"

# InfluxDB: backup nativo (consistente) para uma pasta temporária no contêiner,
# depois empacotado para fora e removido.
TMP=/var/lib/influxdb2/.backup-$CARIMBO
docker exec microclima-influxdb influx backup "$TMP" -t "$INFLUX_TOKEN" >/dev/null
docker cp "microclima-influxdb:$TMP" - | gzip > "$INFLUX_ARQ"
docker exec microclima-influxdb rm -rf "$TMP"
chmod 600 "$INFLUX_ARQ"
gzip -t "$INFLUX_ARQ"
[ "$(stat -c%s "$INFLUX_ARQ")" -ge 1000 ] || { echo "backup suspeito (muito pequeno): $INFLUX_ARQ" >&2; exit 1; }

# Grafana: cópia do SQLite interno (usuários, senhas, preferências). O Grafana
# grava nele raramente, então uma cópia simples do arquivo basta para o MVP.
docker cp "microclima-grafana:/var/lib/grafana/grafana.db" "$GRAFANA_ARQ" >/dev/null
chmod 600 "$GRAFANA_ARQ"

# Mantém só as cópias mais recentes de cada tipo.
for prefixo in influx grafana; do
  ls -1t "$DESTINO"/$prefixo-* 2>/dev/null | tail -n +$((MANTER + 1)) | while read -r antigo; do rm -f "$antigo"; done
done

echo "backup ok: $INFLUX_ARQ ($(du -h "$INFLUX_ARQ" | cut -f1)) e $GRAFANA_ARQ"
