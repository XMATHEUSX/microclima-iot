#include "sensores.h"

#include <Arduino.h>
#include <Wire.h>
#include "config.h"
#include "soil_calc.h"
#include "ambiente_calc.h"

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

    // Inicializa barramento I2C compartilhado caso ainda não tenha sido
    Wire.begin(PINO_I2C_SDA, PINO_I2C_SCL);

    // Configura BH1750 em modo de alta resolução contínua (se presente)
    Wire.beginTransmission(I2C_ADDR_BH1750);
    Wire.write(0x10);  // Continuously H-Resolution Mode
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

LeituraAmbiente ler_ambiente() {
    bool sht31_ok = false;
    uint8_t sht31_raw[6] = {0};

    // Leitura SHT31 (0x44): comando single-shot de alta repetibilidade, sem clock stretching (0x2400)
    Wire.beginTransmission(I2C_ADDR_SHT31);
    Wire.write(0x24);
    Wire.write(0x00);
    if (Wire.endTransmission() == 0) {
        // Sensor respondeu ACK: aguarda o tempo de conversão (típico 12.5 ms, máx 15 ms)
        delay(15);
        if (Wire.requestFrom((uint8_t)I2C_ADDR_SHT31, (uint8_t)6) == 6) {
            for (uint8_t i = 0; i < 6; ++i) {
                sht31_raw[i] = Wire.read();
            }
            sht31_ok = true;
        }
    }

    bool bh1750_ok = false;
    uint8_t bh1750_raw[2] = {0};

    // Leitura BH1750 (0x23): no modo contínuo, a medição atual fica pronta nos registradores
    if (Wire.requestFrom((uint8_t)I2C_ADDR_BH1750, (uint8_t)2) == 2) {
        bh1750_raw[0] = Wire.read();
        bh1750_raw[1] = Wire.read();
        bh1750_ok = true;
    } else {
        // Se falhou (sensor reiniciado ou inserido a quente), reenvia o comando para o próximo ciclo
        Wire.beginTransmission(I2C_ADDR_BH1750);
        Wire.write(0x10);
        Wire.endTransmission();
    }

    return processar_leitura_ambiente(sht31_ok, sht31_raw, bh1750_ok, bh1750_raw);
}

}  // namespace sensores
}  // namespace mc
