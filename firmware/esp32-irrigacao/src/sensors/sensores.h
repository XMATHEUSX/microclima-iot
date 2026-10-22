#pragma once
// Acesso ao hardware dos sensores (umidade capacitiva e boia).

#include <stdint.h>
#include "ambiente_calc.h"

namespace mc {
namespace sensores {

void iniciar();
uint16_t ler_umidade_mv(uint8_t vaso_idx);  // mediana de SENSOR_AMOSTRAS leituras, em mV
bool boia_baixa_bruto();                     // leitura instantânea, sem debounce
// Sensores ambientais I2C (SHT31 e BH1750). Chamar apenas da tarefa de rede
// (loop()), que é a mesma que usa o RTC: o barramento I2C não é thread-safe.
// Não bloqueia: dispara a medição em uma chamada e lê o resultado na seguinte.
void manter_ambiente();

}  // namespace sensores
}  // namespace mc
