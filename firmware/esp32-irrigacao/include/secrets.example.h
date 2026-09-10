// Copie para secrets.h e preencha. secrets.h está no .gitignore.
#pragma once

#define WIFI_SSID     "sua-rede"
#define WIFI_PASSWORD "sua-senha"

#define MQTT_HOST     "seu-dominio-ou-ip"
#define MQTT_PORT     8883
#define MQTT_USER     "esp32"
#define MQTT_PASSWORD "senha-do-esp32"

// Certificado da CA que assinou o certificado do Mosquitto (ca.crt).
static const char MQTT_CA_CERT[] PROGMEM = R"EOF(
-----BEGIN CERTIFICATE-----
COLE AQUI
-----END CERTIFICATE-----
)EOF";
