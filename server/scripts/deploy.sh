#!/usr/bin/env bash
# Envia a pasta server/ para o servidor e (re)sobe os serviços.
# Roda do seu computador, não do servidor:
#
#   ./scripts/deploy.sh                 # usa o alias SSH "microclima-vps"
#   HOST=root@1.2.3.4 ./scripts/deploy.sh
#
# Não envia segredos nem dados gerados no servidor (.env, passwd, certificados).
# Na primeira vez, o servidor ainda não tem .env: o script para e explica.
#
# Depois do rsync:
#   - telegraf e grafana são RECRIADOS: o Telegraf só lê telegraf.conf na
#     partida e o Grafana só lê os alertas provisionados na partida;
#   - o Mosquitto recebe SIGHUP: relê acl, passwd e certificados sem derrubar
#     as conexões;
#   - o app do celular é reconstruído e recriado se o código mudou, mas só
#     existe com COMPOSE_PROFILES=app no .env do servidor.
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
  --exclude='app/node_modules' \
  --exclude='app/dados' \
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
  # --build só tem efeito no serviço "app", e só com COMPOSE_PROFILES=app no .env.
  docker compose up -d --build --remove-orphans
  docker compose up -d --force-recreate telegraf grafana
  docker compose kill -s SIGHUP mosquitto
else
  echo "Sem certificado em mosquitto/certs: subindo sem o Mosquitto."
  echo "Acrescente o bloco de Caddyfile ao Caddy compartilhado, rode"
  echo "scripts/copiar-certificados.sh e depois: docker compose up -d"
  docker compose up -d --remove-orphans influxdb grafana || true
fi
docker compose ps
REMOTO
