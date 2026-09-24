#include "sensores.h"

#include <Arduino.h>
#include "config.h"
#include "soil_calc.h"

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

}  // namespace sensores
}  // namespace mc
