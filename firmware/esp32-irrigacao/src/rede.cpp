#include "rede.h"
#include "config.h"
#include "secrets.h"
#include "armazenamento.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <RTClib.h>
#include <time.h>

namespace {
    WiFiClientSecure tls;
    PubSubClient mqtt(tls);
    RTC_DS3231 rtc;
    bool rtcOk = false;
    bool ntpSincronizado = false;
    uint32_t ultimaTentativaWifiMs = 0;
    uint32_t ultimaTentativaMqttMs = 0;
    size_t totalReenviadas = 0;
    constexpr uint32_t RETRY_WIFI_MS = 15000;
    constexpr uint32_t RETRY_MQTT_MS = 10000;

    String topicoCompleto(const char* sub) { return String(MQTT_PREFIXO) + sub; }

    void conectarWifi() {
        if (WiFi.status() == WL_CONNECTED) return;
        if (millis() - ultimaTentativaWifiMs < RETRY_WIFI_MS) return;
        ultimaTentativaWifiMs = millis();
        Serial.println("[WiFi] conectando...");
        WiFi.mode(WIFI_STA);
        WiFi.setHostname(HOSTNAME);
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);   // não bloqueante
    }

    void sincronizarRelogio() {
        if (ntpSincronizado || WiFi.status() != WL_CONNECTED) return;
        configTime(-3 * 3600, 0, "pool.ntp.org", "time.google.com");
        time_t agora = time(nullptr);
        if (agora > 1700000000) {              // NTP respondeu
            ntpSincronizado = true;
            if (rtcOk) rtc.adjust(DateTime((uint32_t)agora));
            Serial.printf("[RTC] sincronizado via NTP: %lu\n", (unsigned long)agora);
        }
    }

    void conectarMqtt() {
        if (WiFi.status() != WL_CONNECTED || mqtt.connected()) return;
        if (millis() - ultimaTentativaMqttMs < RETRY_MQTT_MS) return;
        ultimaTentativaMqttMs = millis();
        Serial.println("[MQTT] conectando...");
        String lwtTopico = topicoCompleto("estado");
        bool ok = mqtt.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASSWORD,
                               lwtTopico.c_str(), 1, true, "{\"online\":false}");
        if (ok) {
            Serial.println("[MQTT] conectado");
            mqtt.publish(lwtTopico.c_str(), "{\"online\":true}", true);
        } else {
            Serial.printf("[MQTT] falha rc=%d\n", mqtt.state());
        }
    }

    bool publicarDireto(const char* topico, const char* payload) {
        return mqtt.connected() && mqtt.publish(topico, payload, false);
    }

    void reenviarFila() {
        if (!mqtt.connected() || Armazenamento::tamanhoFila() == 0) return;
        size_t n = Armazenamento::reenviar(publicarDireto, REENVIO_LOTE);
        totalReenviadas += n;
        if (n && Armazenamento::tamanhoFila() == 0) {
            String ev = "{\"ts\":" + String(Rede::epoch()) + ",\"tipo\":\"reenvio\",\"mensagens\":" + String(totalReenviadas) + "}";
            mqtt.publish(topicoCompleto("eventos").c_str(), ev.c_str());
            totalReenviadas = 0;
        }
    }
}

namespace Rede {

void iniciar() {
    rtcOk = rtc.begin();
    if (!rtcOk) Serial.println("[RTC] DS3231 não encontrado; usando relógio interno");
    else if (rtc.lostPower()) Serial.println("[RTC] perdeu energia; aguardando NTP");
    tls.setCACert(MQTT_CA_CERT);
    mqtt.setServer(MQTT_HOST, MQTT_PORT);
    mqtt.setBufferSize(1024);               // payload de "estado" é grande
    mqtt.setKeepAlive(30);
    conectarWifi();
}

void atualizar() {
    conectarWifi();
    sincronizarRelogio();
    conectarMqtt();
    if (mqtt.connected()) { mqtt.loop(); reenviarFila(); }
}

bool conectado() { return mqtt.connected(); }

bool publicar(const char* sub, const String& payload, bool retain) {
    String t = topicoCompleto(sub);
    if (mqtt.connected() && mqtt.publish(t.c_str(), payload.c_str(), retain)) return true;
    Armazenamento::enfileirar(t.c_str(), payload.c_str());
    return false;
}

uint32_t epoch() {
    if (rtcOk) return rtc.now().unixtime();
    time_t t = time(nullptr);
    return t > 1700000000 ? (uint32_t)t : millis() / 1000;
}

int rssi() { return WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0; }
size_t mensagensReenviadas() { return totalReenviadas; }

}
