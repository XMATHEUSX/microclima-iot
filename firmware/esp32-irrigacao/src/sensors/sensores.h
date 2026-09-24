#pragma once
// Acesso ao hardware dos sensores (umidade capacitiva e boia).

#include <stdint.h>

namespace mc {
namespace sensores {

void iniciar();
uint16_t ler_umidade_mv(uint8_t vaso_idx);  // mediana de SENSOR_AMOSTRAS leituras, em mV
bool boia_baixa_bruto();                     // leitura instantânea, sem debounce

}  // namespace sensores
}  // namespace mc
