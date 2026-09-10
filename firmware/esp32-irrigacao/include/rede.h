#pragma once
#include <Arduino.h>

// Wi-Fi + MQTT (TLS) + RTC. Nunca bloqueia o loop de irrigação.
namespace Rede {
    void iniciar();
    void atualizar();                       // reconexões, reenvio da fila, loop MQTT
    bool conectado();
    // Publica; se offline, grava na fila do LittleFS e retorna false.
    bool publicar(const char* subtopico, const String& payload, bool retain = false);
    uint32_t epoch();                       // hora do RTC (ou millis/1000 se sem RTC)
    int rssi();
    size_t mensagensReenviadas();
}
