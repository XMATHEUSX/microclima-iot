#!/usr/bin/env bash
# Gera mosquitto/passwd com os usuários do .env (senhas com hash, nunca em texto puro).
# Rode de novo sempre que trocar alguma senha e depois: docker compose restart mosquitto
#
# O usuário operador (configuração remota) só é criado se MQTT_OPERADOR_SENHA
# estiver preenchida no .env; o usuário app-clima (backend do app), só se
# APP_MQTT_SENHA estiver preenchida.
set -euo pipefail
cd "$(dirname "$0")/.."
[ -f .env ] || { echo "Crie o .env a partir do .env.example"; exit 1; }
set -a; . ./.env; set +a

: "${MQTT_DISPOSITIVO_USUARIO:?}" "${MQTT_DISPOSITIVO_SENHA:?}" "${TELEGRAF_MQTT_USUARIO:?}" "${TELEGRAF_MQTT_SENHA:?}"
MQTT_OPERADOR_USUARIO="${MQTT_OPERADOR_USUARIO:-operador}"
MQTT_OPERADOR_SENHA="${MQTT_OPERADOR_SENHA:-}"
APP_MQTT_USUARIO="${APP_MQTT_USUARIO:-app-clima}"
APP_MQTT_SENHA="${APP_MQTT_SENHA:-}"

rm -f mosquitto/passwd
(umask 077; touch mosquitto/passwd)
# As senhas vão por variável de ambiente, e não dentro do texto do comando,
# para que aspas ou $ na senha não quebrem nem sejam interpretados pelo shell.
docker run --rm -v "$PWD/mosquitto:/work" \
  -e U1="$MQTT_DISPOSITIVO_USUARIO" -e P1="$MQTT_DISPOSITIVO_SENHA" \
  -e U2="$TELEGRAF_MQTT_USUARIO" -e P2="$TELEGRAF_MQTT_SENHA" \
  -e U3="$MQTT_OPERADOR_USUARIO" -e P3="$MQTT_OPERADOR_SENHA" \
  -e U4="$APP_MQTT_USUARIO" -e P4="$APP_MQTT_SENHA" \
  eclipse-mosquitto:2.0 sh -c '
  mosquitto_passwd -b /work/passwd "$U1" "$P1" &&
  mosquitto_passwd -b /work/passwd "$U2" "$P2" &&
  { [ -z "$P3" ] || mosquitto_passwd -b /work/passwd "$U3" "$P3"; } &&
  { [ -z "$P4" ] || mosquitto_passwd -b /work/passwd "$U4" "$P4"; } &&
  chown 1883:1883 /work/passwd && chmod 0700 /work/passwd'

grep -q "^user $MQTT_DISPOSITIVO_USUARIO\$" mosquitto/acl || echo "AVISO: '$MQTT_DISPOSITIVO_USUARIO' não aparece em mosquitto/acl"
grep -q "^user $TELEGRAF_MQTT_USUARIO\$" mosquitto/acl || echo "AVISO: '$TELEGRAF_MQTT_USUARIO' não aparece em mosquitto/acl"
if [ -n "$MQTT_OPERADOR_SENHA" ]; then
  grep -q "^user $MQTT_OPERADOR_USUARIO\$" mosquitto/acl || echo "AVISO: '$MQTT_OPERADOR_USUARIO' não aparece em mosquitto/acl"
else
  echo "Operador não criado (MQTT_OPERADOR_SENHA vazia): a configuração remota fica sem quem a envie."
fi
if [ -n "$APP_MQTT_SENHA" ]; then
  grep -q "^user $APP_MQTT_USUARIO\$" mosquitto/acl || echo "AVISO: '$APP_MQTT_USUARIO' não aparece em mosquitto/acl"
else
  echo "Usuário do app não criado (APP_MQTT_SENHA vazia): o microclima-app não conecta ao broker."
fi
echo "mosquitto/passwd gerado com $(wc -l < mosquitto/passwd) usuários."
