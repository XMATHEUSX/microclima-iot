#include "telemetria.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <cmath>
#include "app_state.h"
#include "diag/reinicio.h"
#include "cliente_mqtt.h"
#include "comando_remoto.h"
#include "net/wifi_mgr.h"
#include "rtc/relogio.h"
#include "storage/nvs_config.h"

namespace mc {
namespace telemetria {

namespace {

constexpr const char* PREFIXO = "microclima/irrigacao";
constexpr uint32_t TIMEOUT_PUBACK_MS = 15000;
constexpr uint32_t ATRASO_SALVAR_AUTONOMIA_MS = 5000;

ConfigRede s_rede;
uint32_t s_boot = 0;
uint32_t s_seq = 0;
FilaOffline s_fila;
String s_ca;
bool s_mqtt_iniciado = false;
uint32_t s_conexoes_vistas = 0;
bool s_config_alterada = true;

int s_inflight = -1;
uint32_t s_inflight_desde = 0;
uint32_t s_ult_telemetria = 0;
uint32_t s_ult_estado = 0;
bool s_primeira_telemetria = true;
uint32_t s_autonomia_alterada_em = 0;
bool s_autonomia_pendente = false;

char s_top_eventos[64], s_top_estado[64], s_top_config[64], s_top_nivel[64], s_top_autonomia[64], s_top_ambiente[64];

void topico_umidade(uint8_t vaso_id, char* buf, size_t n) {
    snprintf(buf, n, "%s/vaso/%u/umidade", PREFIXO, (unsigned)vaso_id);
}

// Campos comuns: device_id, msg_id, timestamp (ISO 8601) e ts_ms (epoch ms).
void cabecalho(JsonDocument& doc, int64_t ts_ms, bool com_msg_id = true) {
    doc["device_id"] = s_rede.device_id;
    if (com_msg_id) {
        char id[24];
        snprintf(id, sizeof id, "%lu-%lu", (unsigned long)s_boot, (unsigned long)++s_seq);
        doc["msg_id"] = id;
    }
    char iso[32];
    relogio::formatar_iso(ts_ms, iso, sizeof iso);
    doc["timestamp"] = iso;
    doc["ts_ms"] = ts_ms;
}

float arred(float v, float casas = 10.0f) { return std::round(v * casas) / casas; }

bool enfileirar_doc(const char* topico, const JsonDocument& doc) {
    char buf[768];
    const size_t n = serializeJson(doc, buf, sizeof buf);
    if (n == 0 || n >= sizeof buf) return false;
    const bool ok = s_fila.enfileirar(topico, buf);
    if (!ok) Serial.println(F("[telemetria] falha ao gravar na fila offline"));
    return ok;
}

// ----------------------------------------------------------------------------
void processar_eventos() {
    // Eventos esperam na fila da RAM até o relógio ficar válido (RTC/NTP), para
    // nunca irem ao InfluxDB com data de 1970. Se a fila da RAM encher, o
    // evento mais antigo é descartado em emitir_evento().
    if (!relogio::valido()) return;
    Evento e;
    while (xQueueReceive(g_fila_eventos, &e, 0) == pdTRUE) {
        int64_t ts = e.ts_ms;
        if (ts == 0) ts = relogio::agora_ms() - (int64_t)(uint32_t)(millis() - e.millis_criacao);

        JsonDocument doc;
        cabecalho(doc, ts);
        if (e.vaso_id) doc["vaso_id"] = e.vaso_id;
        doc["evento"] = nome_evento(e.tipo);
        if (e.duracao_ms) doc["duracao_ms"] = e.duracao_ms;
        if (e.vazao_ml_s > 0) doc["vazao_ml_s"] = arred(e.vazao_ml_s, 100.0f);
        if (e.consumo_ml >= 0) doc["consumo_estimado_ml"] = arred(e.consumo_ml);
        if (e.umidade >= 0 && !std::isnan(e.umidade)) doc["umidade"] = arred(e.umidade);
        if (e.pulsos) doc["pulsos"] = e.pulsos;
        if (e.volume_ml >= 0) doc["volume_ml"] = arred(e.volume_ml);
        char top[64];
        strlcpy(top, s_top_eventos, sizeof top);
        enfileirar_doc(top, doc);
        Serial.printf("[evento] %s vaso=%u dur=%lu\n", nome_evento(e.tipo), e.vaso_id, (unsigned long)e.duracao_ms);
    }
}

// ----------------------------------------------------------------------------
void enfileirar_leituras() {
    if (!relogio::valido()) return;
    const int64_t ts = relogio::agora_ms();

    Estado copia;
    {
        Trava t;
        copia = g_estado;
    }
    const char* boia = copia.boia_baixa ? "baixo" : "normal";

    for (uint8_t i = 0; i < NUM_VASOS; ++i) {
        const ConfigVaso& c = copia.vasos[i];
        // Vaso desabilitado não publica leitura: o pino sem sensor flutua e
        // geraria dados sem sentido no Grafana. Volta a publicar ao habilitar.
        if (!c.habilitado) continue;
        const LeituraVaso& l = copia.leitura[i];
        JsonDocument doc;
        cabecalho(doc, ts);
        doc["vaso_id"] = c.vaso_id;
        if (l.valida) doc["umidade"] = arred(l.umidade);
        doc["leitura_mv"] = l.mv;
        doc["sensor_ok"] = l.valida;
        doc["limite_seco"] = arred(c.limite_seco);
        doc["limite_retorno"] = arred(c.limite_retorno);
        doc["habilitado"] = c.habilitado;
        doc["bomba_ligada"] = copia.bomba_ativa == (int8_t)i;
        doc["boia"] = boia;
        doc["estado"] = nome_estado(l.estado);
        char top[64];
        topico_umidade(c.vaso_id, top, sizeof top);
        enfileirar_doc(top, doc);
    }

    {
        JsonDocument doc;
        cabecalho(doc, ts);
        doc["boia"] = boia;
        doc["nivel_baixo"] = copia.boia_baixa;
        enfileirar_doc(s_top_nivel, doc);
    }

    {
        bool vazoes_ok = true;
        for (uint8_t i = 0; i < NUM_VASOS; ++i)
            if (copia.vasos[i].habilitado && copia.vasos[i].vazao_ml_s <= 0) vazoes_ok = false;
        Autonomia a(copia.autonomia);
        const ResultadoAutonomia r = a.calcular(copia.global.reserva_ml, copia.boia_baixa, vazoes_ok);
        JsonDocument doc;
        cabecalho(doc, ts);
        doc["disponivel"] = r.disponivel;
        if (r.disponivel) doc["dias_restantes"] = arred(r.dias_restantes);
        if (r.agua_util_ml >= 0) doc["agua_util_ml"] = arred(r.agua_util_ml, 1.0f);
        if (r.consumo_medio_dia_ml >= 0) doc["consumo_medio_diario_ml"] = arred(r.consumo_medio_dia_ml);
        doc["consumo_hoje_ml"] = arred(copia.autonomia.consumo_dia_atual_ml);
        doc["dias_historico"] = r.dias_historico;
        doc["acionamentos_sem_vazao"] = copia.autonomia.acionamentos_sem_vazao;
        doc["motivo"] = r.motivo;
        enfileirar_doc(s_top_autonomia, doc);
    }

    {
        JsonDocument doc;
        cabecalho(doc, ts);
        // Campos ausentes quando o sensor falha (como "umidade" em vaso/<n>/umidade):
        // o Telegraf os declara optional e o InfluxDB não grava zero no lugar.
        if (copia.ambiente.sht31_ok && !std::isnan(copia.ambiente.temperatura)) {
            doc["temperatura"] = arred(copia.ambiente.temperatura);
            doc["umidade_ar"] = arred(copia.ambiente.umidade_ar);
        }
        doc["sht31_ok"] = copia.ambiente.sht31_ok;
        if (copia.ambiente.bh1750_ok && !std::isnan(copia.ambiente.luminosidade)) {
            doc["luminosidade"] = arred(copia.ambiente.luminosidade, 1.0f);
        }
        doc["bh1750_ok"] = copia.ambiente.bh1750_ok;
        enfileirar_doc(s_top_ambiente, doc);
    }
}

// ----------------------------------------------------------------------------
// Estado e config são "o valor atual": publicados direto (retidos), sem fila.
void publicar_estado() {
    Estado copia;
    {
        Trava t;
        copia = g_estado;
    }
    JsonDocument doc;
    doc["device_id"] = s_rede.device_id;
    if (relogio::valido()) {
        char iso[32];
        relogio::formatar_iso(relogio::agora_ms(), iso, sizeof iso);
        doc["timestamp"] = iso;
    }
    doc["online"] = true;
    doc["firmware"] = MC_FIRMWARE_VERSAO;
    doc["compilado"] = MC_FIRMWARE_COMPILADO;
    doc["reinicio"] = motivo_reinicio();
    doc["boot"] = s_boot;
    doc["uptime_s"] = (uint32_t)(millis() / 1000);
    doc["rssi"] = wifi::rssi();
    doc["ip"] = WiFi.localIP().toString();
    doc["fila_bytes"] = s_fila.bytes_pendentes();
    doc["fila_descartes"] = s_fila.descartes();
    doc["rtc_presente"] = copia.rtc_presente;
    doc["ntp_sincronizado"] = copia.ntp_sincronizado;
    doc["boia"] = copia.boia_baixa ? "baixo" : "normal";
    doc["bomba_ativa"] = copia.bomba_ativa >= 0 ? copia.bomba_ativa + 1 : 0;
    doc["num_vasos"] = NUM_VASOS;
    doc["comando_remoto"] = MC_COMANDO_REMOTO != 0;
    doc["rega_manual"] = MC_COMANDO_REMOTO != 0;  // aceita comando/regar
    doc["heap_livre"] = ESP.getFreeHeap();
    char buf[512];
    serializeJson(doc, buf, sizeof buf);
    mqtt::publicar(s_top_estado, buf, 1, true);
}

void publicar_config() {
    Estado copia;
    {
        Trava t;
        copia = g_estado;
    }
    JsonDocument doc;
    doc["device_id"] = s_rede.device_id;
    JsonArray vasos = doc["vasos"].to<JsonArray>();
    for (uint8_t i = 0; i < NUM_VASOS; ++i) {
        const ConfigVaso& c = copia.vasos[i];
        JsonObject o = vasos.add<JsonObject>();
        o["vaso_id"] = c.vaso_id;
        o["limite_seco"] = c.limite_seco;
        o["limite_retorno"] = c.limite_retorno;
        o["tempo_maximo_bomba_ms"] = c.tempo_maximo_bomba_ms;
        o["habilitado"] = c.habilitado;
        o["vazao_ml_s"] = c.vazao_ml_s;
        o["cal_seco_mv"] = c.cal_seco_mv;
        o["cal_molhado_mv"] = c.cal_molhado_mv;
    }
    JsonObject g = doc["global"].to<JsonObject>();
    g["pulso_ms"] = copia.global.pulso_ms;
    g["estabilizacao_ms"] = copia.global.estabilizacao_ms;
    g["max_pulsos_ciclo"] = copia.global.max_pulsos_ciclo;
    g["pausa_falha_ms"] = copia.global.pausa_falha_ms;
    g["intervalo_telemetria_s"] = copia.global.intervalo_telemetria_s;
    g["intervalo_offline_s"] = copia.global.intervalo_offline_s;
    g["reserva_ml"] = copia.global.reserva_ml;
    char buf[1024];
    serializeJson(doc, buf, sizeof buf);
    if (mqtt::publicar(s_top_config, buf, 1, true) >= 0) s_config_alterada = false;
}

// ----------------------------------------------------------------------------
void drenar_fila() {
    if (!mqtt::conectado()) {
        s_inflight = -1;  // será republicada após a reconexão
        return;
    }
    const uint32_t agora = millis();
    if (s_inflight >= 0) {
        if (mqtt::confirmado(s_inflight)) {
            s_fila.confirmar();
            s_inflight = -1;
        } else if ((uint32_t)(agora - s_inflight_desde) > TIMEOUT_PUBACK_MS) {
            s_inflight = -1;  // sem PUBACK: reenvia a mesma mensagem
        } else {
            return;
        }
    }
    String topico, payload;
    if (!s_fila.espiar(topico, payload)) return;
    const int id = mqtt::publicar(topico.c_str(), payload.c_str(), 1, false);
    if (id > 0) {
        s_inflight = id;
        s_inflight_desde = agora;
    }
}

void carregar_ca() {
    File f = LittleFS.open("/ca.pem", "r");
    if (!f) return;
    s_ca = f.readString();
    f.close();
}

}  // namespace

// ============================================================================
void iniciar(const ConfigRede& rede, uint32_t boot) {
    s_rede = rede;
    s_boot = boot;
    snprintf(s_top_eventos, sizeof s_top_eventos, "%s/eventos", PREFIXO);
    snprintf(s_top_estado, sizeof s_top_estado, "%s/estado", PREFIXO);
    snprintf(s_top_config, sizeof s_top_config, "%s/config", PREFIXO);
    snprintf(s_top_nivel, sizeof s_top_nivel, "%s/reservatorio/nivel", PREFIXO);
    snprintf(s_top_autonomia, sizeof s_top_autonomia, "%s/autonomia", PREFIXO);
    snprintf(s_top_ambiente, sizeof s_top_ambiente, "%s/ambiente", PREFIXO);
    s_fila.iniciar();
    carregar_ca();
    comando_remoto::iniciar(PREFIXO, s_rede.device_id);  // sem efeito com MC_COMANDO_REMOTO=0
}

void manter() {
    const uint32_t agora = millis();

    // Inicia NTP e MQTT na primeira vez que o Wi-Fi conectar.
    if (!s_mqtt_iniciado && wifi::conectado()) {
        relogio::iniciar_ntp();
        char lwt[128];
        snprintf(lwt, sizeof lwt, "{\"device_id\":\"%s\",\"online\":false}", s_rede.device_id);
        s_mqtt_iniciado = mqtt::iniciar(s_rede, s_ca.c_str(), s_top_estado, lwt);
        if (!s_mqtt_iniciado) s_mqtt_iniciado = true;  // sem broker configurado: não tenta de novo
    }
    relogio::manter();

    // Nova conexão MQTT: estado, config e registro da reconexão.
    const uint32_t conexoes = mqtt::conexoes();
    if (conexoes != s_conexoes_vistas && mqtt::conectado()) {
        if (s_conexoes_vistas > 0) {
            Evento e;
            e.tipo = TipoEvento::MqttReconectado;
            emitir_evento(e);
        }
        s_conexoes_vistas = conexoes;
        s_config_alterada = true;
        s_ult_estado = agora - 3600000UL;  // força publicar estado agora
    }

    comando_remoto::manter();  // antes dos eventos: a alteração remota já sai nesta volta
    processar_eventos();

    ConfigGlobal g;
    {
        Trava t;
        g = g_estado.global;
    }
    const bool online = mqtt::conectado();
    const uint32_t intervalo_ms = (online ? g.intervalo_telemetria_s : g.intervalo_offline_s) * 1000UL;
    if (s_primeira_telemetria || (uint32_t)(agora - s_ult_telemetria) >= intervalo_ms) {
        if (relogio::valido()) {
            enfileirar_leituras();
            s_ult_telemetria = agora;
            s_primeira_telemetria = false;
        }
    }

    if (online) {
        if ((uint32_t)(agora - s_ult_estado) >= g.intervalo_telemetria_s * 1000UL) {
            publicar_estado();
            s_ult_estado = agora;
        }
        if (s_config_alterada) publicar_config();
    }

    drenar_fila();

    // Persistência da autonomia (agrupa várias alterações em uma gravação).
    bool alterada = false;
    DadosAutonomia copia_aut;
    {
        Trava t;
        if (g_estado.autonomia_alterada) {
            g_estado.autonomia_alterada = false;
            alterada = true;
        }
        copia_aut = g_estado.autonomia;
    }
    if (alterada && !s_autonomia_pendente) {
        s_autonomia_pendente = true;
        s_autonomia_alterada_em = agora;
    }
    if (s_autonomia_pendente && (uint32_t)(agora - s_autonomia_alterada_em) >= ATRASO_SALVAR_AUTONOMIA_MS) {
        nvs::salvar_autonomia(copia_aut);
        s_autonomia_pendente = false;
    }

    // Estado de conectividade para a página web.
    {
        Trava t;
        g_estado.wifi_ok = wifi::conectado();
        g_estado.ap_ativo = wifi::ap_ativo();
        g_estado.mqtt_ok = online;
        g_estado.rssi = wifi::rssi();
        g_estado.fila_bytes = s_fila.bytes_pendentes();
        g_estado.fila_descartes = s_fila.descartes();
        g_estado.relogio_valido = relogio::valido();
        g_estado.rtc_presente = relogio::rtc_presente();
        g_estado.ntp_sincronizado = relogio::ntp_sincronizado();
    }
}

void marcar_config_alterada() { s_config_alterada = true; }
const FilaOffline& fila() { return s_fila; }
const char* prefixo() { return PREFIXO; }

}  // namespace telemetria
}  // namespace mc
