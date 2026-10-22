#pragma once
// Lógica pura de cálculo e conversão dos sensores ambientais I2C (SHT31 e BH1750).
// Sem dependência de Arduino/FreeRTOS para permitir testes no ambiente nativo (PC).

#include <stdint.h>
#include <stddef.h>
#include <cmath>

namespace mc {

struct LeituraAmbiente {
    float temperatura = NAN;      // °C (-40 a 125)
    float umidade_ar = NAN;       // % relativa (0 a 100)
    float luminosidade = NAN;     // lux (0 a 65535)
    bool sht31_ok = false;
    bool bh1750_ok = false;
};

// CRC-8 Sensirion (polinômio 0x31, init 0xFF)
inline uint8_t crc8_sht31(const uint8_t* data, size_t len) {
    uint8_t crc = 0xFF;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (uint8_t bit = 8; bit > 0; --bit) {
            if (crc & 0x80)
                crc = (crc << 1) ^ 0x31;
            else
                crc = (crc << 1);
        }
    }
    return crc;
}

// Converte os 6 bytes brutos do SHT31: [t_msb, t_lsb, t_crc, h_msb, h_lsb, h_crc]
inline bool converter_sht31(const uint8_t raw[6], float& temperatura, float& umidade_ar) {
    if (raw == nullptr) return false;
    if (crc8_sht31(&raw[0], 2) != raw[2]) return false;
    if (crc8_sht31(&raw[3], 2) != raw[5]) return false;

    const uint16_t raw_t = ((uint16_t)raw[0] << 8) | raw[1];
    const uint16_t raw_h = ((uint16_t)raw[3] << 8) | raw[4];

    temperatura = -45.0f + 175.0f * ((float)raw_t / 65535.0f);
    umidade_ar = 100.0f * ((float)raw_h / 65535.0f);

    if (umidade_ar < 0.0f) umidade_ar = 0.0f;
    if (umidade_ar > 100.0f) umidade_ar = 100.0f;

    return true;
}

// Converte os 2 bytes brutos do BH1750: [lux_msb, lux_lsb]
inline bool converter_bh1750(const uint8_t raw[2], float& lux) {
    if (raw == nullptr) return false;
    const uint16_t raw_lum = ((uint16_t)raw[0] << 8) | raw[1];
    lux = (float)raw_lum / 1.2f;
    return true;
}

// Processa leituras brutas retornadas do I2C.
// Se qualquer sensor estiver ausente ou falhar, mantém os campos correspondentes como NAN
// e o indicador _ok como false, sem travar nem propagar erro para a lógica de rega.
inline LeituraAmbiente processar_leitura_ambiente(bool sht31_lido, const uint8_t sht31_raw[6],
                                                  bool bh1750_lido, const uint8_t bh1750_raw[2]) {
    LeituraAmbiente res;
    if (sht31_lido && sht31_raw != nullptr) {
        float t = NAN, h = NAN;
        if (converter_sht31(sht31_raw, t, h)) {
            res.temperatura = t;
            res.umidade_ar = h;
            res.sht31_ok = true;
        }
    }

    if (bh1750_lido && bh1750_raw != nullptr) {
        float l = NAN;
        if (converter_bh1750(bh1750_raw, l)) {
            res.luminosidade = l;
            res.bh1750_ok = true;
        }
    }

    return res;
}

}  // namespace mc
