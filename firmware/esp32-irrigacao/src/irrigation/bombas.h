#pragma once
// Acionamento das bombas por MOSFET/driver (nunca direto no GPIO).
//
// Cada acionamento arma um temporizador de hardware (esp_timer) que desliga o
// GPIO exatamente ao fim da duração pedida, independente da tarefa de controle.
// Assim, mesmo que o firmware trave, a bomba não fica ligada além do teto.

#include <stdint.h>

namespace mc {
namespace bombas {

void iniciar();                                  // todos os pinos em nível desligado
bool ligar(uint8_t vaso_idx, uint32_t duracao_ms);  // desliga as demais antes
void desligar_todas();
int8_t ativa();                                  // índice ligado ou -1

}  // namespace bombas
}  // namespace mc
