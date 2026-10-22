#include "sensores.h"

#include <Arduino.h>
#include <Wire.h>
#include "config.h"
#include "soil_calc.h"
#include "ambiente_calc.h"
#include "app_state.h"

namespace mc {
namespace sensores {

void iniciar() {
    analogReadResolution(12);
    for (uint8_t i = 0; i < NUM_VASOS; ++i) {
        pinMode(PINOS_SENSOR[i], INPUT);
        // 11 dB: faixa até ~3,1 V, suficiente para o sensor alimentado em 3,3 V.
        analogSetPinAttenuation(PINOS_SENSOR[i], ADC_11db);
    }
    pinMode(PINO_BOIA, INPUT_PULLUP);

    // Barramento I2C compartilhado com o RTC (relogio::iniciar já chamou
    // Wire.begin; no core do ESP32 a chamada repetida é inofensiva).
    Wire.begin(PINO_I2C_SDA, PINO_I2C_SCL);
    Wire.setTimeOut(20);  // ms; um sensor travado não pode segurar a tarefa de rede

    // BH1750 em modo contínuo de alta resolução (se presente). Sem ACK, ignora.
    Wire.beginTransmission(I2C_ADDR_BH1750);
    Wire.write(0x10);
    Wire.endTransmission();
}

uint16_t ler_umidade_mv(uint8_t vaso_idx) {
    uint16_t amostras[SENSOR_AMOSTRAS];
    for (uint8_t k = 0; k < SENSOR_AMOSTRAS; ++k) {
        // analogReadMilliVolts usa a calibração de fábrica (eFuse) do ADC.
        amostras[k] = (uint16_t)analogReadMilliVolts(PINOS_SENSOR[vaso_idx]);
        delayMicroseconds(200);
    }
    return mediana(amostras, SENSOR_AMOSTRAS);
}

bool boia_baixa_bruto() {
    const bool nivel = digitalRead(PINO_BOIA) == HIGH;
    // Com BOIA_NORMAL_EM_BAIXO: contato fechado (LOW) = normal; aberto/rompido (HIGH) = baixo.
    return BOIA_NORMAL_EM_BAIXO ? nivel : !nivel;
}

// ---------------------------------------------------------------------------
// Ambiente (SHT31 + BH1750), em dois passos para não bloquear a tarefa de rede:
//   passo 1: envia ao SHT31 o comando de medição single-shot (0x2400);
//   passo 2 (>= 20 ms depois): lê os 6 bytes do SHT31 e os 2 do BH1750.
// Sensor ausente ou com CRC errado => campo NAN e *_ok = false; a rega não é afetada.
// ---------------------------------------------------------------------------
namespace {
uint32_t s_amb_ultimo_ciclo = 0;
uint32_t s_amb_pedido_em = 0;
bool s_amb_aguardando = false;
bool s_sht31_ack = false;
constexpr uint32_t SHT31_CONVERSAO_MS = 20;  // típico 12,5 ms, máx. 15 ms em alta repetibilidade
}  // namespace

void manter_ambiente() {
    const uint32_t agora = millis();

    if (!s_amb_aguardando) {
        if (s_amb_ultimo_ciclo != 0 && agora - s_amb_ultimo_ciclo < PERIODO_LEITURA_AMBIENTE_MS) return;
        s_amb_ultimo_ciclo = agora;
        Wire.beginTransmission(I2C_ADDR_SHT31);
        Wire.write(0x24);  // alta repetibilidade, sem clock stretching
        Wire.write(0x00);
        s_sht31_ack = (Wire.endTransmission() == 0);
        s_amb_pedido_em = agora;
        s_amb_aguardando = true;
        return;
    }

    if (agora - s_amb_pedido_em < SHT31_CONVERSAO_MS) return;
    s_amb_aguardando = false;

    bool sht31_lido = false;
    uint8_t sht31_raw[6] = {0};
    if (s_sht31_ack && Wire.requestFrom((uint8_t)I2C_ADDR_SHT31, (uint8_t)6) == 6) {
        for (uint8_t i = 0; i < 6; ++i) sht31_raw[i] = Wire.read();
        sht31_lido = true;
    }

    bool bh1750_lido = false;
    uint8_t bh1750_raw[2] = {0};
    // Sonda o endereço antes de ler: requestFrom em sensor ausente faz o core
    // registrar "i2cRead returned Error 263" a cada ciclo.
    Wire.beginTransmission(I2C_ADDR_BH1750);
    const bool bh1750_ack = (Wire.endTransmission() == 0);
    if (bh1750_ack && Wire.requestFrom((uint8_t)I2C_ADDR_BH1750, (uint8_t)2) == 2) {
        bh1750_raw[0] = Wire.read();
        bh1750_raw[1] = Wire.read();
        bh1750_lido = true;
    } else if (bh1750_ack) {
        // Sensor reiniciado ou ligado depois do boot: reenvia o modo contínuo.
        Wire.beginTransmission(I2C_ADDR_BH1750);
        Wire.write(0x10);
        Wire.endTransmission();
    }

    const LeituraAmbiente amb = processar_leitura_ambiente(sht31_lido, sht31_raw, bh1750_lido, bh1750_raw);
    Trava t;
    g_estado.ambiente = amb;
}

}  // namespace sensores
}  // namespace mc
