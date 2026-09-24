#pragma once
// Telemetria: monta os payloads JSON, grava na fila offline e publica via MQTT.
// Executa inteiramente na tarefa de rede (loop do Arduino).

#include <stdint.h>
#include "storage/nvs_config.h"
#include "storage/fila_offline.h"

namespace mc {
namespace telemetria {

void iniciar(const ConfigRede& rede, uint32_t boot);
void manter();
void marcar_config_alterada();  // republica o tópico config (retido)
const FilaOffline& fila();
const char* prefixo();          // "microclima/irrigacao"

}  // namespace telemetria
}  // namespace mc
