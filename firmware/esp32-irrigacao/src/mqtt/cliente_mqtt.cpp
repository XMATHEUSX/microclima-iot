#include "cliente_mqtt.h"

#include <Arduino.h>
#include <mqtt_client.h>

namespace mc {
namespace mqtt {

namespace {

esp_mqtt_client_handle_t s_cliente = nullptr;
volatile bool s_conectado = false;
volatile uint32_t s_conexoes = 0;

// Buffer circular com os últimos msg_id confirmados (PUBACK).
constexpr uint8_t N_ACKS = 16;
int s_acks[N_ACKS];
uint8_t s_ack_pos = 0;
portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;

// O esp-mqtt copia as strings da configuração, mas mantemos cópias estáticas
// por segurança durante toda a execução.
char s_uri[96];
char s_client_id[33];
char s_usuario[33];
char s_senha[65];
char s_lwt_topico[96];
char s_lwt_payload[160];

void handler(void*, esp_event_base_t, int32_t id, void* dados) {
    auto* ev = static_cast<esp_mqtt_event_handle_t>(dados);
    switch ((esp_mqtt_event_id_t)id) {
        case MQTT_EVENT_CONNECTED:
            s_conectado = true;
            s_conexoes++;
            Serial.println(F("[mqtt] conectado"));
            break;
        case MQTT_EVENT_DISCONNECTED:
            if (s_conectado) Serial.println(F("[mqtt] desconectado"));
            s_conectado = false;
            break;
        case MQTT_EVENT_PUBLISHED:
            portENTER_CRITICAL(&s_mux);
            s_acks[s_ack_pos] = ev->msg_id;
            s_ack_pos = (s_ack_pos + 1) % N_ACKS;
            portEXIT_CRITICAL(&s_mux);
            break;
        case MQTT_EVENT_ERROR:
            if (ev->error_handle && ev->error_handle->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED)
                Serial.printf("[mqtt] conexao recusada (codigo %d): verifique usuario/senha/ACL\n",
                              (int)ev->error_handle->connect_return_code);
            break;
        default:
            break;
    }
}

}  // namespace

bool iniciar(const ConfigRede& rede, const char* ca_pem, const char* topico_lwt, const char* payload_lwt) {
    if (s_cliente) return true;
    if (rede.mqtt_host[0] == 0) {
        Serial.println(F("[mqtt] broker nao configurado; telemetria fica apenas na fila local"));
        return false;
    }
    if (rede.mqtt_tls && (ca_pem == nullptr || ca_pem[0] == 0)) {
        Serial.println(F("[mqtt] TLS ativo mas /ca.pem ausente no LittleFS; conexao nao sera feita"));
        return false;
    }
    for (uint8_t i = 0; i < N_ACKS; ++i) s_acks[i] = -1;

    snprintf(s_uri, sizeof s_uri, "%s://%s:%u", rede.mqtt_tls ? "mqtts" : "mqtt", rede.mqtt_host,
             (unsigned)rede.mqtt_porta);
    strlcpy(s_client_id, rede.device_id, sizeof s_client_id);
    strlcpy(s_usuario, rede.mqtt_usuario, sizeof s_usuario);
    strlcpy(s_senha, rede.mqtt_senha, sizeof s_senha);
    strlcpy(s_lwt_topico, topico_lwt, sizeof s_lwt_topico);
    strlcpy(s_lwt_payload, payload_lwt, sizeof s_lwt_payload);

    esp_mqtt_client_config_t cfg = {};
    cfg.uri = s_uri;
    cfg.client_id = s_client_id;
    cfg.username = s_usuario[0] ? s_usuario : nullptr;
    cfg.password = s_senha[0] ? s_senha : nullptr;
    cfg.keepalive = 30;
    cfg.disable_clean_session = false;
    cfg.reconnect_timeout_ms = 10000;
    cfg.network_timeout_ms = 10000;
    cfg.lwt_topic = s_lwt_topico;
    cfg.lwt_msg = s_lwt_payload;
    cfg.lwt_qos = 1;
    cfg.lwt_retain = 1;
    cfg.out_buffer_size = 1024;
    cfg.buffer_size = 1024;
    if (rede.mqtt_tls) cfg.cert_pem = ca_pem;  // valida o certificado do broker

    s_cliente = esp_mqtt_client_init(&cfg);
    if (!s_cliente) return false;
    esp_mqtt_client_register_event(s_cliente, (esp_mqtt_event_id_t)ESP_EVENT_ANY_ID, handler, nullptr);
    esp_mqtt_client_start(s_cliente);
    Serial.printf("[mqtt] iniciando conexao com %s\n", s_uri);
    return true;
}

bool conectado() { return s_cliente && s_conectado; }

int publicar(const char* topico, const char* payload, int qos, bool retain) {
    if (!conectado()) return -1;
    return esp_mqtt_client_publish(s_cliente, topico, payload, 0, qos, retain ? 1 : 0);
}

bool confirmado(int msg_id) {
    bool ok = false;
    portENTER_CRITICAL(&s_mux);
    for (uint8_t i = 0; i < N_ACKS; ++i)
        if (s_acks[i] == msg_id) { ok = true; s_acks[i] = -1; break; }
    portEXIT_CRITICAL(&s_mux);
    return ok;
}

uint32_t conexoes() { return s_conexoes; }

}  // namespace mqtt
}  // namespace mc
