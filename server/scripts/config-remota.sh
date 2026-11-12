#!/usr/bin/env bash
# Configuração remota do Microclima por MQTT, de qualquer lugar com internet.
#
# Altera SOMENTE limites de umidade, tempos e a habilitação de cada vaso.
# Calibração, vazão, reserva, volume de água, rede e teste de bomba continuam
# exclusivos da página local (http://microclima.local). Nada aqui liga bomba.
#
#   ./scripts/config-remota.sh ver                          # configuração atual (retida)
#   ./scripts/config-remota.sh estado                       # o dispositivo está online?
#   ./scripts/config-remota.sh vaso 2 limite_seco=30 limite_retorno=50
#   ./scripts/config-remota.sh vaso 4 habilitado=false
#   ./scripts/config-remota.sh global pulso_ms=2500 max_pulsos_ciclo=4
#
# Credenciais: MQTT_OPERADOR_USUARIO, MQTT_OPERADOR_SENHA e MQTT_DOMINIO, lidas
# do ambiente ou de server/.env. Usa mosquitto_pub/mosquitto_sub instalados
# (brew install mosquitto / apt install mosquitto-clients) ou, na falta, o Docker.
#
# O comando só vale se o ESP32 estiver conectado no momento do envio: o broker
# não guarda comandos para depois.
set -euo pipefail
cd "$(dirname "$0")/.."
if [ -f .env ]; then set -a; . ./.env; set +a; fi

HOST="${MQTT_DOMINIO:?defina MQTT_DOMINIO (ex.: mqtt.ficalscan.online)}"
PORTA="${MQTT_PORTA:-8883}"
USUARIO="${MQTT_OPERADOR_USUARIO:-operador}"
SENHA="${MQTT_OPERADOR_SENHA:?defina MQTT_OPERADOR_SENHA (a mesma do .env do servidor)}"
PREFIXO="microclima/irrigacao"
ESPERA_S="${ESPERA_S:-20}"

# MQTT_SEM_TLS=1 existe só para testar contra um broker local (porta 1883).
TLS=(--tls-use-os-certs)
[ "${MQTT_SEM_TLS:-0}" = "1" ] && TLS=()

if command -v mosquitto_pub >/dev/null && command -v mosquitto_sub >/dev/null; then
  mq() { local c="$1"; shift; "mosquitto_$c" "$@"; }
  ATRASO_S="${ATRASO_S:-2}"
elif command -v docker >/dev/null; then
  USA_DOCKER=1
  mq() { local c="$1"; shift; docker run --rm -i ${MQ_NOME:+--name "$MQ_NOME"} ${MQTT_DOCKER_REDE:+--network "$MQTT_DOCKER_REDE"} eclipse-mosquitto:2.0 "mosquitto_$c" "$@"; }
  ATRASO_S="${ATRASO_S:-5}"   # o contêiner demora mais para conectar
else
  echo "Instale os clientes do Mosquitto (mosquitto_pub e mosquitto_sub) ou o Docker." >&2; exit 2
fi
CONEXAO=(-h "$HOST" -p "$PORTA" -u "$USUARIO" -P "$SENHA" ${TLS[@]+"${TLS[@]}"})

uso() { sed -n '2,19p' "$0" | sed 's/^# \{0,1\}//'; exit "${1:-2}"; }
bonito() { if command -v python3 >/dev/null; then python3 -m json.tool 2>/dev/null || cat; else cat; fi; }

ler_retido() {  # $1 = tópico relativo
  local saida
  if ! saida=$(mq sub "${CONEXAO[@]}" -t "$PREFIXO/$1" -C 1 -W 10 2>&1); then
    echo "Sem mensagem retida em $PREFIXO/$1 em 10 s (ou conexão recusada):" >&2
    echo "$saida" >&2; exit 1
  fi
  echo "$saida" | bonito
}

CAMPOS_VASO=" limite_seco limite_retorno tempo_maximo_bomba_ms habilitado "
CAMPOS_GLOBAL=" pulso_ms estabilizacao_ms max_pulsos_ciclo pausa_falha_ms intervalo_telemetria_s intervalo_offline_s "

# Converte "chave=valor ..." em campos JSON, conferindo nome e formato.
campos_json() {  # $1 = lista permitida, resto = pares
  local permitidos="$1"; shift
  local saida="" par chave valor
  [ "$#" -ge 1 ] || { echo "informe ao menos um campo=valor" >&2; return 1; }
  for par in "$@"; do
    chave="${par%%=*}"; valor="${par#*=}"
    if [ "$chave" = "$par" ] || [ -z "$valor" ]; then echo "use campo=valor (recebido: $par)" >&2; return 1; fi
    case "$permitidos" in
      *" $chave "*) ;;
      *) echo "campo '$chave' não pode ser alterado remotamente. Permitidos:$permitidos" >&2; return 1 ;;
    esac
    if ! printf '%s' "$valor" | grep -Eq '^(true|false|-?[0-9]+(\.[0-9]+)?)$'; then
      echo "valor inválido para $chave: '$valor' (use número, true ou false)" >&2; return 1
    fi
    saida="$saida,\"$chave\":$valor"
  done
  printf '%s' "${saida#,}"
}

enviar() {  # $1 = corpo JSON sem cmd_id (ex.: "vasos":[{...}])
  local id="cfg-$(date +%s)-$RANDOM"
  local payload="{\"cmd_id\":\"$id\",$1}"
  # Globais (não "local"): a limpeza roda no EXIT, depois que a função já retornou.
  TMP_DIR=$(mktemp -d); SUB_PID=""
  SUB_NOME="microclima-config-$$"   # nome do contêiner assinante, quando o cliente roda em Docker
  trap 'if [ -n "$SUB_PID" ]; then kill "$SUB_PID" 2>/dev/null || true; fi
        if [ "${USA_DOCKER:-0}" = "1" ]; then docker rm -f "$SUB_NOME" >/dev/null 2>&1 || true; fi
        rm -rf "$TMP_DIR"' EXIT
  local tmp="$TMP_DIR"

  # Assina a resposta ANTES de publicar e dá tempo para a assinatura se firmar.
  # Se usuário, senha ou ACL estiverem errados, o assinante encerra nesse intervalo.
  MQ_NOME="$SUB_NOME" mq sub "${CONEXAO[@]}" -t "$PREFIXO/comando/resposta" -q 1 -W $((ESPERA_S + ATRASO_S + 5)) >"$tmp/out" 2>"$tmp/err" &
  SUB_PID=$!
  sleep "$ATRASO_S"
  if ! kill -0 "$SUB_PID" 2>/dev/null; then
    echo "Não foi possível assinar a resposta (usuário, senha, ACL ou rede):" >&2
    cat "$tmp/err" >&2; exit 1
  fi

  echo "enviando: $payload"
  mq pub "${CONEXAO[@]}" -t "$PREFIXO/comando/config" -q 1 -m "$payload"

  i=0
  until grep -q "\"cmd_id\":\"$id\"" "$tmp/out" 2>/dev/null; do
    i=$((i + 1))
    if [ "$i" -gt $((ESPERA_S * 4)) ]; then
      cat >&2 <<MSG
Sem resposta em ${ESPERA_S} s. Causas prováveis:
  - o ESP32 está offline (confira com: $0 estado);
  - o firmware foi gravado com MC_COMANDO_REMOTO=0;
  - a ACL do broker não tem a linha "read" do tópico comando/config para o dispositivo.
O comando NÃO fica guardado: quando o dispositivo voltar, envie de novo.
MSG
      exit 1
    fi
    sleep 0.25
  done
  local resposta; resposta=$(grep "\"cmd_id\":\"$id\"" "$tmp/out" | tail -1)
  echo "resposta:"; echo "$resposta" | bonito
  case "$resposta" in
    *'"ok":true'*) echo "Aplicado e gravado. Confira com: $0 ver" ;;
    *) echo "Recusado: nada foi alterado." >&2; exit 1 ;;
  esac
}

case "${1:-}" in
  ver) ler_retido config ;;
  estado) ler_retido estado ;;
  vaso)
    n="${2:-}"; case "$n" in [1-4]) ;; *) echo "informe o vaso de 1 a 4" >&2; uso ;; esac
    shift 2
    campos=$(campos_json "$CAMPOS_VASO" "$@") || exit 2
    enviar "\"vasos\":[{\"vaso_id\":$n,$campos}]" ;;
  global)
    shift
    campos=$(campos_json "$CAMPOS_GLOBAL" "$@") || exit 2
    enviar "\"global\":{$campos}" ;;
  -h|--help|ajuda) uso 0 ;;
  *) uso ;;
esac
