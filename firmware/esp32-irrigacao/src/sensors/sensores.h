#pragma once
// Acesso ao hardware dos sensores (umidade capacitiva e boia).

#include <stdint.h>
#include "ambiente_calc.h"

namespace mc {
namespace sensores {

void iniciar();
uint16_t ler_umidade_mv(uint8_t vaso_idx);  // mediana de SENSOR_AMOSTRAS leituras, em mV
bool boia_baixa_bruto();                     // leitura instantânea, sem debounce
LeituraAmbiente ler_ambiente();              // leitura dos sensores I2C SHT31 e BH1750

}  // namespace sensores
}  // namespace mc
