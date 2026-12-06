#!/usr/bin/env bash
# Prepara o .env do servidor para o app do celular. RODA NO SERVIDOR, em
# /opt/microclima, depois de um deploy que já trouxe a pasta app/.
#
# Gera e acrescenta ao .env só o que ainda não existe:
#   APP_MQTT_SENHA, APP_SESSAO_SEGREDO, ALERTA_WEBHOOK_TOKEN  (aleatórios)
#   VAPID_PUBLIC, VAPID_PRIVATE                              (par do Web Push)
#   INFLUX_TOKEN_APP                                         (somente leitura do bucket)
#
# Nenhum segredo é mostrado na tela: o script só diz o que criou.
# Não define APP_LOGIN_USUARIO nem APP_LOGIN_HASH (a senha é sua) e não ativa
# o serviço: os próximos passos aparecem no fim.
set -euo pipefail
cd "$(dirname "$0")/.."
[ -f .env ] || { echo "Falta o .env"; exit 1; }
set -a; . ./.env; set +a

# Cópia do .env antes de mexer, fora da pasta do projeto (o rsync do deploy
# apagaria um arquivo extra aqui dentro).
mkdir -p /opt/backups/microclima
(umask 077; cp -p .env "/opt/backups/microclima/env-antes-do-app-$(date +%Y%m%d-%H%M%S)")

tem() { grep -q "^$1=..*" .env; }
acrescentar() {  # nome valor
  if grep -q "^$1=" .env; then
    # Linha existe mas está vazia: troca no lugar, sem passar o valor pelo sed.
    awk -v n="$1" -v v="$2" 'BEGIN{FS=OFS="="} $1==n{print n "=" v; next} {print}' .env > .env.tmp && cat .env.tmp > .env && rm -f .env.tmp
  else
    printf '%s=%s\n' "$1" "$2" >> .env
  fi
  echo "  criado: $1"
}

echo "Variáveis do app:"
tem APP_DOMINIO          || acrescentar APP_DOMINIO clima.ficalscan.online
tem APP_MQTT_USUARIO     || acrescentar APP_MQTT_USUARIO app-clima
tem APP_MQTT_SENHA       || acrescentar APP_MQTT_SENHA "$(openssl rand -hex 24)"
tem APP_SESSAO_SEGREDO   || acrescentar APP_SESSAO_SEGREDO "$(openssl rand -hex 32)"
tem ALERTA_WEBHOOK_TOKEN || acrescentar ALERTA_WEBHOOK_TOKEN "$(openssl rand -hex 24)"
tem APP_PLANTAS          || acrescentar APP_PLANTAS '"1=Manjericão,2=Tomilho"'

if ! tem VAPID_PUBLIC || ! tem VAPID_PRIVATE; then
  # Gera o par dentro da imagem do app (o servidor não tem Node instalado).
  docker compose --profile app build -q app
  par=$(docker compose --profile app run --rm --no-deps -T app node scripts/gerar-vapid.js)
  acrescentar VAPID_PUBLIC  "$(printf '%s\n' "$par" | sed -n 's/^VAPID_PUBLIC=//p')"
  acrescentar VAPID_PRIVATE "$(printf '%s\n' "$par" | sed -n 's/^VAPID_PRIVATE=//p')"
fi

if ! tem INFLUX_TOKEN_APP; then
  bucket_id=$(docker exec microclima-influxdb influx bucket list -t "$INFLUX_TOKEN" -o "$INFLUX_ORG" -n "$INFLUX_BUCKET" --hide-headers | awk '{print $1}')
  [ -n "$bucket_id" ] || { echo "bucket $INFLUX_BUCKET não encontrado"; exit 1; }
  token=$(docker exec microclima-influxdb influx auth create -t "$INFLUX_TOKEN" -o "$INFLUX_ORG" \
    --read-bucket "$bucket_id" --description "app-clima (somente leitura)" --json | sed -n 's/.*"token": *"\([^"]*\)".*/\1/p')
  [ -n "$token" ] || { echo "não foi possível criar o token de leitura"; exit 1; }
  acrescentar INFLUX_TOKEN_APP "$token"
fi

chmod 600 .env
echo
echo "Falta, nesta ordem:"
tem APP_LOGIN_USUARIO || echo "  1. Acrescentar ao .env:  APP_LOGIN_USUARIO=<seu usuário>"
tem APP_LOGIN_HASH    || echo "  2. Gerar o hash da senha e colar a linha no .env:"
tem APP_LOGIN_HASH    || echo "       docker compose --profile app run --rm --no-deps app node scripts/gerar-hash.js"
echo "  3. ./scripts/criar-usuarios-mqtt.sh && docker compose kill -s SIGHUP mosquitto"
echo "  4. Acrescentar COMPOSE_PROFILES=app ao .env e rodar: docker compose up -d --build"
echo "  5. Colar o bloco clima.* de ./Caddyfile no Caddy compartilhado e recarregar"
