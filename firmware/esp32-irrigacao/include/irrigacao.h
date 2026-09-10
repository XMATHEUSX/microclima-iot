#pragma once
#include "config.h"

enum class EstadoVaso : uint8_t { MEDINDO, REGANDO, AGUARDANDO, BLOQUEADO, ERRO_SENSOR, DESABILITADO };
const char* estadoParaTexto(EstadoVaso e);

struct Vaso {
    ConfigVaso cfg;
    EstadoVaso estado = EstadoVaso::MEDINDO;
    uint16_t adc = 0;
    float umidade = 0.0f;
    uint32_t tempoBombaCicloMs = 0;   // acumulado no ciclo atual
    uint32_t inicioEstadoMs = 0;
    float volumeCicloMl = 0.0f;
};

// Callback de eventos: (tipo, vaso (0 = nenhum), json extra)
using CallbackEvento = void (*)(const char* tipo, uint8_t vaso, const char* extraJson);

namespace Irrigacao {
    void iniciar(CallbackEvento cb);
    void atualizar();                     // chamar no loop
    void lerSensores();
    bool reservatorioBaixo();
    Vaso& vaso(uint8_t i);
    void aplicarConfig(uint8_t i, const ConfigVaso& c);
    // Aciona a bomba por N ms ignorando limites (para calibração). Respeita a boia.
    bool calibrarBomba(uint8_t i, uint32_t ms);
    // Volume total bombeado desde o boot (mL) — usado pela autonomia.
    float volumeTotalBombeadoMl();
}
