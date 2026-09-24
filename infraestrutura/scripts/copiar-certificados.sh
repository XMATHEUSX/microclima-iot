#!/usr/bin/env bash
# Copia o certificado emitido pelo Caddy para o Mosquitto (porta 8883) e recarrega o broker.
# Rode após o primeiro "docker compose up -d caddy" e agende no cron (o Caddy renova sozinho):
#   17 4 * * * /opt/microclima-iot/infraestrutura/scripts/copiar-certificados.sh >> /var/log/microclima-certs.log 2>&1
set -euo pipefail
cd "$(dirname "$0")/.."
set -a; . ./.env; set +a
: "${MQTT_DOMINIO:?defina MQTT_DOMINIO no .env}"

BASE="/data/caddy/certificates/acme-v02.api.letsencrypt.org-directory/$MQTT_DOMINIO"
for i in $(seq 1 30); do
  if docker compose exec -T caddy test -f "$BASE/$MQTT_DOMINIO.crt"; then break; fi
  echo "aguardando o Caddy emitir o certificado de $MQTT_DOMINIO... ($i/30)"; sleep 10
done

mkdir -p mosquitto/certs
docker compose exec -T caddy cat "$BASE/$MQTT_DOMINIO.crt" > mosquitto/certs/fullchain.pem.novo
docker compose exec -T caddy cat "$BASE/$MQTT_DOMINIO.key" > mosquitto/certs/privkey.pem.novo
[ -s mosquitto/certs/fullchain.pem.novo ] && [ -s mosquitto/certs/privkey.pem.novo ] || { echo "certificado vazio"; exit 1; }

if cmp -s mosquitto/certs/fullchain.pem.novo mosquitto/certs/fullchain.pem 2>/dev/null; then
  rm -f mosquitto/certs/*.novo; echo "certificado inalterado"; exit 0
fi
mv mosquitto/certs/fullchain.pem.novo mosquitto/certs/fullchain.pem
mv mosquitto/certs/privkey.pem.novo mosquitto/certs/privkey.pem
chmod 0644 mosquitto/certs/fullchain.pem
chmod 0640 mosquitto/certs/privkey.pem
# O Mosquitto roda como uid 1883 dentro do contêiner e precisa ler a chave.
if ! chown 1883:1883 mosquitto/certs/privkey.pem 2>/dev/null && ! sudo -n chown 1883:1883 mosquitto/certs/privkey.pem 2>/dev/null; then
  echo "AVISO: não foi possível dar a chave ao uid 1883. Rode este script como root (sudo) ou o Mosquitto não lerá o certificado."
fi

# Mosquitto 2 relê os certificados com SIGHUP (sem derrubar conexões).
docker compose kill -s SIGHUP mosquitto 2>/dev/null || docker compose up -d mosquitto
echo "certificado atualizado: $(openssl x509 -in mosquitto/certs/fullchain.pem -noout -enddate 2>/dev/null || echo ok)"
