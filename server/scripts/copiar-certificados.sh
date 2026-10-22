#!/usr/bin/env bash
# Copia o certificado do nome MQTT, emitido pelo Caddy COMPARTILHADO do
# servidor, para o Mosquitto (porta 8883) e recarrega o broker.
#
# O Caddy renova sozinho; o Mosquitto precisa receber a cópia. Rode uma vez após
# acrescentar o bloco de ./Caddyfile ao Caddy compartilhado e agende no cron:
#   17 4 * * * /opt/microclima/scripts/copiar-certificados.sh >> /var/log/microclima-certs.log 2>&1 # microclima-certs
set -euo pipefail
cd "$(dirname "$0")/.."
set -a; . ./.env; set +a
: "${MQTT_DOMINIO:?defina MQTT_DOMINIO no .env}"
CADDY_CERTS_DIR="${CADDY_CERTS_DIR:-/var/lib/docker/volumes/gastos-app_caddy-data/_data/caddy/certificates}"

# O Caddy guarda em <certs>/<emissor>/<dominio>/<dominio>.crt|.key. O emissor
# costuma ser a Let's Encrypt, mas pode cair para a ZeroSSL; por isso procura.
CRT=""
for i in $(seq 1 30); do
  CRT=$(find "$CADDY_CERTS_DIR" -path "*/$MQTT_DOMINIO/$MQTT_DOMINIO.crt" 2>/dev/null | head -1 || true)
  [ -n "$CRT" ] && break
  echo "aguardando o Caddy emitir o certificado de $MQTT_DOMINIO... ($i/30)"; sleep 10
done
[ -n "$CRT" ] || { echo "certificado de $MQTT_DOMINIO não encontrado em $CADDY_CERTS_DIR"; exit 1; }
KEY="${CRT%.crt}.key"
[ -s "$CRT" ] && [ -s "$KEY" ] || { echo "certificado ou chave vazios"; exit 1; }

mkdir -p mosquitto/certs
if cmp -s "$CRT" mosquitto/certs/fullchain.pem 2>/dev/null; then
  echo "certificado inalterado"; exit 0
fi
cp "$CRT" mosquitto/certs/fullchain.pem.novo
cp "$KEY" mosquitto/certs/privkey.pem.novo
mv mosquitto/certs/fullchain.pem.novo mosquitto/certs/fullchain.pem
mv mosquitto/certs/privkey.pem.novo mosquitto/certs/privkey.pem
chmod 0644 mosquitto/certs/fullchain.pem
chmod 0640 mosquitto/certs/privkey.pem
# O Mosquitto roda como uid 1883 dentro do contêiner e precisa ler a chave.
chown 1883:1883 mosquitto/certs/privkey.pem

# Mosquitto 2 relê os certificados com SIGHUP (sem derrubar conexões).
docker compose kill -s SIGHUP mosquitto 2>/dev/null || docker compose up -d mosquitto
echo "certificado atualizado: $(openssl x509 -in mosquitto/certs/fullchain.pem -noout -enddate 2>/dev/null || echo ok)"
