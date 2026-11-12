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

// --- Comando remoto (opcional) ----------------------------------------------
// O cliente assina NO MÁXIMO um tópico, e só se ele for definido antes de
// iniciar(). Sem essa chamada o ESP32 continua sendo apenas publicador.
void definir_topico_comando(const char* topico);
// Copia para buf o comando recebido (terminado em \0) e libera a caixa de
// entrada. Retorna false se não há comando. Chamar da tarefa de rede.
bool receber_comando(char* buf, size_t n);
// Comandos ignorados na chegada: retidos, maiores que COMANDO_TAM_MAX ou
// recebidos com a caixa de entrada ainda ocupada.
uint32_t comandos_descartados();

}  // namespace mqtt
}  // namespace mc
