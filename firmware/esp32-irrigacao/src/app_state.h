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
// página (teste de bomba) e do MQTT (rega manual) fluem da rede para o
// controle por outra fila; o resultado da rega manual volta por uma terceira.

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/queue.h>
#include "config.h"
#include "tipos.h"
#include "sensors/ambiente_calc.h"
#include "irrigation/irrigation_logic.h"
#include "irrigation/rega_manual.h"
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
    enum class Tipo : uint8_t { TesteBomba, RegaManual } tipo = Tipo::TesteBomba;
    uint8_t vaso_idx = 0;
    uint32_t duracao_ms = 0;  // só TesteBomba; a rega manual não aceita duração de fora
    uint16_t seq = 0;         // só RegaManual: casa o pedido com o ResultadoComando
    uint32_t criado_ms = 0;   // só RegaManual: millis() do pedido; pedido velho não liga bomba
};

// Resposta da tarefa de controle a um Comando::RegaManual: é ela, com o estado
// real do instante, quem aceita ou recusa.
struct ResultadoComando {
    uint16_t seq = 0;
    MotivoRecusa motivo = MotivoRecusa::SemResposta;
    uint32_t duracao_ms = 0;  // pulso iniciado (0 se recusado)
    float umidade = NAN;      // leitura usada na decisão
};

extern Estado g_estado;
extern SemaphoreHandle_t g_mutex;
extern QueueHandle_t g_fila_eventos;   // Evento: controle -> rede
extern QueueHandle_t g_fila_comandos;  // Comando: rede -> controle
extern QueueHandle_t g_fila_resultados;  // ResultadoComando: controle -> rede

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
