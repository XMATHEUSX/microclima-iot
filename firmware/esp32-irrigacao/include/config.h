#pragma once
#include <Arduino.h>

// ---------- Hardware ----------
constexpr uint8_t NUM_VASOS = 4;

// ADC1 (funciona com Wi-Fi ligado). Veja hardware/diagrama-ligacao.md
constexpr uint8_t PINO_SENSOR[NUM_VASOS] = {34, 35, 32, 33};
constexpr uint8_t PINO_BOMBA[NUM_VASOS]  = {16, 17, 18, 19};
constexpr uint8_t PINO_BOIA = 27;

// Módulos relé comuns ligam com LOW. Ajuste conforme o módulo.
constexpr bool BOMBA_ATIVA_BAIXO = true;
// Boia: true se "nível baixo" = contato aberto (GPIO lê HIGH com pull-up).
constexpr bool BOIA_ATIVO_BAIXO = true;

// ---------- Amostragem ----------
constexpr uint8_t  AMOSTRAS_ADC = 10;
constexpr uint32_t INTERVALO_LEITURA_MS   = 5000;    // leitura dos sensores
constexpr uint32_t INTERVALO_PUBLICACAO_MS = 60000;  // umidade / estado / reservatório
constexpr uint32_t INTERVALO_AUTONOMIA_MS = 600000;  // 10 min

// Faixa válida do ADC. Fora disso = sensor desconectado ou em curto.
constexpr uint16_t ADC_MIN_VALIDO = 300;
constexpr uint16_t ADC_MAX_VALIDO = 4000;

// ---------- Padrões de configuração por vaso ----------
struct ConfigVaso {
    uint8_t  limiteMinimo      = 30;     // % inicia a rega
    uint8_t  limiteRecuperacao = 45;     // % encerra a rega
    uint32_t pulsoMs           = 3000;   // duração de cada pulso da bomba
    uint32_t esperaMs          = 60000;  // espera entre pulsos
    uint32_t tempoMaxBombaMs   = 30000;  // proteção: bomba total por ciclo
    float    vazaoMlS          = 20.0f;  // vazão calibrada
    uint16_t adcSeco           = 3000;   // calibração do sensor
    uint16_t adcMolhado        = 1400;
    bool     habilitado        = true;
};

// ---------- Fila offline ----------
constexpr const char* ARQUIVO_FILA = "/fila.jsonl";
constexpr size_t FILA_TAMANHO_MAX_BYTES = 200 * 1024;  // ~200 KB
constexpr uint8_t REENVIO_LOTE = 20;   // mensagens por iteração do loop

// ---------- MQTT ----------
constexpr const char* MQTT_PREFIXO = "microclima/irrigacao/";
constexpr const char* MQTT_CLIENT_ID = "esp32-microclima";

// ---------- Web ----------
constexpr const char* HOSTNAME = "microclima";
