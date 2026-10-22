#pragma once
// Estado compartilhado entre as duas tarefas do firmware:
//
//  * Tarefa de CONTROLE (prioridade alta, núcleo 1): boia, sensores, bombas,
//    decisão de rega e contabilidade de consumo. Não depende de rede.
//  * Tarefa de REDE (loop() do Arduino, núcleo 1, prioridade normal): Wi-Fi,
//    MQTT, página web, fila offline, NTP/RTC, persistência na NVS.
//
// Toda leitura/escrita em g_estado deve ocorrer com a Trava (mutex) adquirida.
// Eventos fluem do controle para a rede por uma fila FreeRTOS; comandos da
// página (teste de bomba) fluem da rede para o controle por outra fila.

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/queue.h>
#include "config.h"
#include "tipos.h"
#include "sensors/ambiente_calc.h"
#include "irrigation/irrigation_logic.h"
#include "autonomy/autonomy_calc.h"

namespace mc {

struct LeituraVaso {
    uint16_t mv = 0;
    float umidade = NAN;
    bool valida = false;
    EstadoVaso estado = EstadoVaso::Ocioso;
};

struct Estado {
    // Configuração (escrita pela página web, lida pelo controle)
    ConfigVaso vasos[MAX_VASOS];
    ConfigGlobal global;

    // Medições e atuadores (escritos pelo controle)
    LeituraVaso leitura[MAX_VASOS];
    LeituraAmbiente ambiente;
    bool boia_baixa = true;
    int8_t bomba_ativa = -1;
    bool teste_bomba_ativo = false;

    // Autonomia (controle registra consumo; página registra volume/reposição)
    DadosAutonomia autonomia;
    bool autonomia_alterada = false;

    // Conectividade (escrita pela tarefa de rede)
    bool wifi_ok = false;
    bool ap_ativo = false;
    bool mqtt_ok = false;
    int rssi = 0;
    uint32_t fila_bytes = 0;
    uint32_t fila_descartes = 0;
    bool relogio_valido = false;
    bool rtc_presente = false;
    bool ntp_sincronizado = false;
    uint32_t boot = 0;
};

struct Comando {
    enum class Tipo : uint8_t { TesteBomba } tipo = Tipo::TesteBomba;
    uint8_t vaso_idx = 0;
    uint32_t duracao_ms = 0;
};

extern Estado g_estado;
extern SemaphoreHandle_t g_mutex;
extern QueueHandle_t g_fila_eventos;   // Evento: controle -> rede
extern QueueHandle_t g_fila_comandos;  // Comando: rede -> controle

// RAII: adquire o mutex do estado compartilhado.
class Trava {
public:
    Trava() { xSemaphoreTake(g_mutex, portMAX_DELAY); }
    ~Trava() { xSemaphoreGive(g_mutex); }
    Trava(const Trava&) = delete;
    Trava& operator=(const Trava&) = delete;
};

void iniciar_estado();

// Carimba o horário e envia o evento para a tarefa de rede (não bloqueia).
bool emitir_evento(Evento e);

}  // namespace mc
