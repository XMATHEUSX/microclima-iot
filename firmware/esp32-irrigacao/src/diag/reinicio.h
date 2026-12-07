#pragma once
// Motivo do último reinício, para diagnosticar pela rede (página, /api/status,
// tópico estado e Grafana) sem precisar do cabo USB.
// Ex.: "queda_tensao" quando a fonte não segura o relé/bomba ligando.

#include <esp_system.h>

namespace mc {

inline const char* motivo_reinicio() {
    switch (esp_reset_reason()) {
        case ESP_RST_POWERON:   return "energia_ligada";   // fonte ou USB conectados
        case ESP_RST_EXT:       return "pino_externo";
        case ESP_RST_SW:        return "pelo_firmware";    // OTA, troca de rede, ESP.restart()
        case ESP_RST_PANIC:     return "travamento";       // exceção/panic no código
        case ESP_RST_INT_WDT:   return "watchdog_interrupcao";
        case ESP_RST_TASK_WDT:  return "watchdog_tarefa";  // tarefa de controle parou de responder
        case ESP_RST_WDT:       return "watchdog";
        case ESP_RST_BROWNOUT:  return "queda_tensao";     // alimentação caiu abaixo do mínimo
        case ESP_RST_DEEPSLEEP: return "deep_sleep";
        case ESP_RST_SDIO:      return "sdio";
        default:                return "desconhecido";
    }
}

}  // namespace mc
