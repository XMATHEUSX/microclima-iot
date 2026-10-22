#!/usr/bin/env bash
# Envia a pasta server/ para o servidor e (re)sobe os serviços.
# Roda do seu computador, não do servidor:
#
#   ./scripts/deploy.sh                 # usa o alias SSH "microclima-vps"
#   HOST=root@1.2.3.4 ./scripts/deploy.sh
#
# Não envia segredos nem dados gerados no servidor (.env, passwd, certificados).
# Na primeira vez, o servidor ainda não tem .env: o script para e explica.
set -euo pipefail
cd "$(dirname "$0")/.."
HOST=${HOST:-microclima-vps}
DESTINO=${DESTINO:-/opt/microclima}

rsync -az --delete \
  --exclude='.env' \
  --exclude='mosquitto/passwd' \
  --exclude='mosquitto/certs/*.pem' \
  --exclude='mosquitto/certs/*.novo' \
  --exclude='.DS_Store' \
  ./ "$HOST:$DESTINO/"

ssh "$HOST" bash -s "$DESTINO" <<'REMOTO'
set -euo pipefail
cd "$1"
chmod +x scripts/*.sh
if [ ! -f .env ]; then
  echo "Falta $1/.env no servidor. Crie a partir de .env.example, rode"
  echo "scripts/criar-usuarios-mqtt.sh e siga docs/instalacao-vps.md."; exit 1
fi
if [ -f mosquitto/certs/fullchain.pem ]; then
  docker compose up -d --remove-orphans
else
  echo "Sem certificado em mosquitto/certs: subindo sem o Mosquitto."
  echo "Acrescente o bloco de Caddyfile ao Caddy compartilhado, rode"
  echo "scripts/copiar-certificados.sh e depois: docker compose up -d"
  docker compose up -d --remove-orphans influxdb telegraf grafana || true
fi
docker compose ps
REMOTO
