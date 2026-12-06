#include "app_state.h"
#include "rtc/relogio.h"

namespace mc {

Estado g_estado;
SemaphoreHandle_t g_mutex = nullptr;
QueueHandle_t g_fila_eventos = nullptr;
QueueHandle_t g_fila_comandos = nullptr;
QueueHandle_t g_fila_resultados = nullptr;

void iniciar_estado() {
    g_mutex = xSemaphoreCreateMutex();
    g_fila_eventos = xQueueCreate(48, sizeof(Evento));
    g_fila_comandos = xQueueCreate(4, sizeof(Comando));
    g_fila_resultados = xQueueCreate(4, sizeof(ResultadoComando));
}

bool emitir_evento(Evento e) {
    e.millis_criacao = millis();
    e.ts_ms = relogio::valido() ? relogio::agora_ms() : 0;
    if (xQueueSend(g_fila_eventos, &e, 0) == pdTRUE) return true;
    // Fila cheia (rede travada por muito tempo): descarta o mais antigo para manter o mais recente.
    Evento descartado;
    xQueueReceive(g_fila_eventos, &descartado, 0);
    return xQueueSend(g_fila_eventos, &e, 0) == pdTRUE;
}

}  // namespace mc
