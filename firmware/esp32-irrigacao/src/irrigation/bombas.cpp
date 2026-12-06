#include "bombas.h"

#include <Arduino.h>
#include <driver/gpio.h>
#include <esp_timer.h>
#include "config.h"

namespace mc {
namespace bombas {

static esp_timer_handle_t s_timer = nullptr;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static volatile int8_t s_ativa = -1;

static inline void escrever(uint8_t idx, bool ligada) {
    const bool nivel = BOMBA_ATIVA_EM_ALTO ? ligada : !ligada;
    gpio_set_level((gpio_num_t)PINOS_BOMBA[idx], nivel ? 1 : 0);
}

static void desligar_todas_interno() {
    for (uint8_t i = 0; i < NUM_VASOS; ++i) escrever(i, false);
    s_ativa = -1;
}

static void cb_timer(void*) {
    portENTER_CRITICAL(&s_mux);
    desligar_todas_interno();
    portEXIT_CRITICAL(&s_mux);
}

void iniciar() {
    // Primeira coisa do boot: garantir todas as bombas desligadas.
    for (uint8_t i = 0; i < NUM_VASOS; ++i) {
        escrever(i, false);
        pinMode(PINOS_BOMBA[i], OUTPUT);
        escrever(i, false);
    }
    // Só depois de todos os IN em "desligado" o lado lógico do relé recebe energia.
    pinMode(PINO_RELE_VCC, OUTPUT);
    digitalWrite(PINO_RELE_VCC, HIGH);
    esp_timer_create_args_t args = {};
    args.callback = cb_timer;
    args.name = "bomba_off";
    esp_timer_create(&args, &s_timer);
}

bool ligar(uint8_t idx, uint32_t duracao_ms) {
    if (idx >= NUM_VASOS || duracao_ms == 0) return false;
    if (duracao_ms > TEMPO_BOMBA_ABSOLUTO_MAX_MS) duracao_ms = TEMPO_BOMBA_ABSOLUTO_MAX_MS;
    esp_timer_stop(s_timer);  // ignora erro se não estava armado
    portENTER_CRITICAL(&s_mux);
    desligar_todas_interno();  // uma bomba por vez
    escrever(idx, true);
    s_ativa = (int8_t)idx;
    portEXIT_CRITICAL(&s_mux);
    esp_timer_start_once(s_timer, (uint64_t)duracao_ms * 1000ULL);
    return true;
}

void desligar_todas() {
    esp_timer_stop(s_timer);
    portENTER_CRITICAL(&s_mux);
    desligar_todas_interno();
    portEXIT_CRITICAL(&s_mux);
}

int8_t ativa() { return s_ativa; }

}  // namespace bombas
}  // namespace mc
