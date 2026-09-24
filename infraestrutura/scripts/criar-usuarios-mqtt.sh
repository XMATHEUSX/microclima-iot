#!/usr/bin/env bash
# Gera mosquitto/passwd com os usuários do .env (senhas com hash, nunca em texto puro).
# Rode de novo sempre que trocar alguma senha e depois: docker compose restart mosquitto
set -euo pipefail
cd "$(dirname "$0")/.."
[ -f .env ] || { echo "Crie o .env a partir do .env.example"; exit 1; }
set -a; . ./.env; set +a

: "${MQTT_DISPOSITIVO_USUARIO:?}" "${MQTT_DISPOSITIVO_SENHA:?}" "${TELEGRAF_MQTT_USUARIO:?}" "${TELEGRAF_MQTT_SENHA:?}"

rm -f mosquitto/passwd
(umask 077; touch mosquitto/passwd)
docker run --rm -v "$PWD/mosquitto:/work" eclipse-mosquitto:2.0 sh -c "
  mosquitto_passwd -b /work/passwd '$MQTT_DISPOSITIVO_USUARIO' '$MQTT_DISPOSITIVO_SENHA' &&
  mosquitto_passwd -b /work/passwd '$TELEGRAF_MQTT_USUARIO' '$TELEGRAF_MQTT_SENHA' &&
  chown 1883:1883 /work/passwd && chmod 0700 /work/passwd"

grep -q "^user $MQTT_DISPOSITIVO_USUARIO\$" mosquitto/acl || echo "AVISO: '$MQTT_DISPOSITIVO_USUARIO' não aparece em mosquitto/acl"
grep -q "^user $TELEGRAF_MQTT_USUARIO\$" mosquitto/acl || echo "AVISO: '$TELEGRAF_MQTT_USUARIO' não aparece em mosquitto/acl"
echo "mosquitto/passwd gerado com $(wc -l < mosquitto/passwd) usuários."
