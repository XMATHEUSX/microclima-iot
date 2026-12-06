#pragma once
// Cliente MQTT sobre o esp-mqtt (ESP-IDF), com TLS e QoS 1.
//
// O esp-mqtt roda em tarefa própria e reconecta sozinho. Usamos o evento
// MQTT_EVENT_PUBLISHED (PUBACK) para só remover uma mensagem da fila offline
// depois que o broker confirmou o recebimento.

#include <stddef.h>
#include <stdint.h>
#include "storage/nvs_config.h"

namespace mc {
namespace mqtt {

// ca_pem: certificado da CA em PEM (obrigatório quando rede.mqtt_tls = true).
bool iniciar(const ConfigRede& rede, const char* ca_pem, const char* topico_lwt, const char* payload_lwt);
bool conectado();
// Retorna o msg_id (> 0 para QoS 1) ou -1 em caso de erro.
int publicar(const char* topico, const char* payload, int qos, bool retain);
// true se o PUBACK do msg_id já chegou.
bool confirmado(int msg_id);
// Número de conexões estabelecidas desde o boot (detecta reconexões).
uint32_t conexoes();

// --- Comandos remotos (opcionais) --------------------------------------------
// O cliente assina NO MÁXIMO MAX_TOPICOS_COMANDO tópicos, e só os definidos
// antes de iniciar(). Sem essas chamadas o ESP32 continua sendo apenas
// publicador. Cada tópico tem a própria caixa de entrada de uma posição.
constexpr uint8_t MAX_TOPICOS_COMANDO = 2;
constexpr uint8_t CANAL_CONFIG = 0;  // comando/config
constexpr uint8_t CANAL_REGAR = 1;   // comando/regar

enum class Recebido : uint8_t {
    Nada,       // caixa vazia
    Comando,    // buf tem o texto do comando
    Retido,     // chegou com a marca de retida: ignorado, buf vazio
    Grande,     // maior que COMANDO_TAM_MAX: ignorado, buf vazio
};

void definir_topico_comando(uint8_t canal, const char* topico);
// Esvazia a caixa de entrada do canal. Em Recebido::Comando copia o texto para
// buf (terminado em \0). Retido/Grande avisam que algo chegou e foi ignorado,
// para quem quiser responder com o motivo. Chamar da tarefa de rede.
Recebido receber_comando(uint8_t canal, char* buf, size_t n);
// Comandos ignorados na chegada: retidos, maiores que COMANDO_TAM_MAX ou
// recebidos com a caixa de entrada ainda ocupada.
uint32_t comandos_descartados();

}  // namespace mqtt
}  // namespace mc
