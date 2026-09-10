#pragma once
#include "config.h"

// Configuração persistente (NVS) e fila offline (LittleFS)
namespace Armazenamento {
    void iniciar();

    // ---- NVS ----
    ConfigVaso carregarConfigVaso(uint8_t i);
    void salvarConfigVaso(uint8_t i, const ConfigVaso& c);
    float carregarVolumeMl();               // volume estimado no reservatório
    void salvarVolumeMl(float ml);
    float carregarConsumoDiarioMl();
    void salvarConsumoDiarioMl(float ml);

    // ---- Fila offline (LittleFS) ----
    bool enfileirar(const char* topico, const char* payload);
    // Lê até `max` linhas; retorna quantas leu. `cb` recebe (topico, payload).
    // Após processar, chame `descartarProcessadas(n)`.
    using CallbackMensagem = bool (*)(const char* topico, const char* payload);
    size_t reenviar(CallbackMensagem cb, size_t max);
    size_t tamanhoFila();
}
