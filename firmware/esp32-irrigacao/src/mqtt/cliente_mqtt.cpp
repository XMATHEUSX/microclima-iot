#include "cliente_mqtt.h"

#include <Arduino.h>
#include <mqtt_client.h>
#include <string.h>
#include "config.h"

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

// Comandos remotos: uma caixa de entrada de uma posição por tópico. O handler
// roda na tarefa do esp-mqtt e só copia os bytes; JSON, validação e NVS ficam
// na tarefa de rede.
struct Caixa {
    char topico[96] = "";
    char buf[COMANDO_TAM_MAX + 1];
    volatile Recebido estado = Recebido::Nada;
};
Caixa s_caixa[MAX_TOPICOS_COMANDO];
volatile uint32_t s_cmd_descartados = 0;

void receber_dados(esp_mqtt_event_handle_t ev) {
    // Mensagem maior que o buffer do esp-mqtt chega em pedaços: trata só o primeiro.
    if (ev->current_data_offset != 0 || ev->topic == nullptr) return;
    Caixa* cx = nullptr;
    for (auto& c : s_caixa)
        if (c.topico[0] && ev->topic_len == (int)strlen(c.topico) && memcmp(ev->topic, c.topico, ev->topic_len) == 0)
            cx = &c;
    if (cx == nullptr) return;
    // Retida: seria reaplicada a cada reconexão. Comando vale só no momento do envio.
    Recebido novo = Recebido::Comando;
    if (ev->retain) novo = Recebido::Retido;
    else if (ev->data_len != ev->total_data_len || ev->total_data_len > (int)COMANDO_TAM_MAX) novo = Recebido::Grande;
    else if (ev->data_len <= 0) return;  // vazio (é assim que se apaga uma retida): nada a fazer
    bool guardado = false;
    portENTER_CRITICAL(&s_mux);
    if (cx->estado == Recebido::Nada) {
        if (novo == Recebido::Comando) {
            memcpy(cx->buf, ev->data, ev->data_len);
            cx->buf[ev->data_len] = '\0';
        }
        cx->estado = novo;
        guardado = true;
    }
    if (!guardado || novo != Recebido::Comando) s_cmd_descartados++;
    portEXIT_CRITICAL(&s_mux);
    if (!guardado || novo != Recebido::Comando)
        Serial.printf("[mqtt] comando ignorado (retido=%d, %d de %d bytes, max %u, caixa %s)\n", (int)ev->retain,
                      ev->data_len, ev->total_data_len, (unsigned)COMANDO_TAM_MAX, guardado ? "livre" : "ocupada");
}

void handler(void*, esp_event_base_t, int32_t id, void* dados) {
    auto* ev = static_cast<esp_mqtt_event_handle_t>(dados);
    switch ((esp_mqtt_event_id_t)id) {
        case MQTT_EVENT_CONNECTED:
            s_conectado = true;
            s_conexoes++;
            Serial.println(F("[mqtt] conectado"));
            // Sessão limpa: a assinatura é refeita a cada conexão e comandos
            // enviados com o dispositivo fora do ar não ficam guardados no broker.
            for (auto& c : s_caixa)
                if (c.topico[0]) esp_mqtt_client_subscribe(s_cliente, c.topico, 1);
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
        case MQTT_EVENT_DATA:
            receber_dados(ev);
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

void definir_topico_comando(uint8_t canal, const char* topico) {
    if (canal >= MAX_TOPICOS_COMANDO) return;
    strlcpy(s_caixa[canal].topico, topico ? topico : "", sizeof s_caixa[canal].topico);
}

Recebido receber_comando(uint8_t canal, char* buf, size_t n) {
    if (canal >= MAX_TOPICOS_COMANDO || buf == nullptr || n == 0) return Recebido::Nada;
    Caixa& cx = s_caixa[canal];
    buf[0] = '\0';
    Recebido r;
    portENTER_CRITICAL(&s_mux);
    r = cx.estado;
    if (r == Recebido::Comando) {
        // Buffer do chamador pequeno demais: o comando é descartado, nunca truncado.
        if (strlen(cx.buf) < n) {
            strcpy(buf, cx.buf);
        } else {
            s_cmd_descartados++;
            r = Recebido::Grande;
        }
    }
    cx.estado = Recebido::Nada;
    portEXIT_CRITICAL(&s_mux);
    return r;
}

uint32_t comandos_descartados() { return s_cmd_descartados; }

}  // namespace mqtt
}  // namespace mc
