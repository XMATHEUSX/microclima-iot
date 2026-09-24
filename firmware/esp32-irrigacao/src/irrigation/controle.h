#pragma once
// Tarefa de controle: lê boia e sensores, decide a rega e aciona as bombas.
// Roda em uma tarefa FreeRTOS própria, de prioridade maior que a de rede,
// para que conexões lentas (TLS, DNS) nunca atrasem o desligamento de bomba.

namespace mc {
namespace controle {

void iniciar_tarefa();

}  // namespace controle
}  // namespace mc
