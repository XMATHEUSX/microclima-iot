#!/usr/bin/env bash
# Baixa as raízes da Let's Encrypt (ISRG Root X1 e X2) para data/ca.pem.
# O ESP32 usa este arquivo para validar o certificado do broker (MQTT/TLS).
# As duas raízes cobrem certificados RSA e ECDSA emitidos para o Mosquitto.
# Depois rode:  pio run -e esp32-4canais -t uploadfs
set -euo pipefail
cd "$(dirname "$0")/.."
curl -fsSL https://letsencrypt.org/certs/isrgrootx1.pem  > data/ca.pem
echo >> data/ca.pem
curl -fsSL https://letsencrypt.org/certs/isrg-root-x2.pem >> data/ca.pem
grep -c "BEGIN CERTIFICATE" data/ca.pem | xargs -I{} echo "data/ca.pem com {} certificados"
