#include "wifi_mgr.h"

#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>

#ifndef MC_AP_SENHA
#define MC_AP_SENHA "microclima123"
#endif

namespace mc {
namespace wifi {

namespace {
constexpr uint32_t TEMPO_ATE_AP_MS = 3UL * 60UL * 1000UL;
bool s_tem_sta = false;
bool s_ap = false;
bool s_mdns = false;
uint32_t s_desconectado_desde = 0;

void abrir_ap() {
    if (s_ap) return;
    char ssid[24];
    const uint64_t mac = ESP.getEfuseMac();
    snprintf(ssid, sizeof ssid, "microclima-%04X", (unsigned)(mac >> 32) & 0xFFFF);
    WiFi.mode(s_tem_sta ? WIFI_AP_STA : WIFI_AP);
    WiFi.softAP(ssid, MC_AP_SENHA);
    s_ap = true;
    Serial.printf("[wifi] ponto de acesso '%s' ativo em http://%s\n", ssid, WiFi.softAPIP().toString().c_str());
}

void fechar_ap() {
    if (!s_ap) return;
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    s_ap = false;
    Serial.println(F("[wifi] ponto de acesso desativado"));
}
}  // namespace

void iniciar(const ConfigRede& rede) {
    WiFi.persistent(false);
    s_tem_sta = rede.wifi_ssid[0] != 0;
    if (!s_tem_sta) {
        abrir_ap();
        return;
    }
    WiFi.mode(WIFI_STA);
    WiFi.setHostname("microclima");
    WiFi.setAutoReconnect(true);
    WiFi.begin(rede.wifi_ssid, rede.wifi_senha);
    s_desconectado_desde = millis();
    Serial.printf("[wifi] conectando a '%s'\n", rede.wifi_ssid);
}

void manter() {
    if (!s_tem_sta) return;
    const uint32_t agora = millis();
    if (WiFi.status() == WL_CONNECTED) {
        if (!s_mdns) {
            s_mdns = MDNS.begin("microclima");
            if (s_mdns) MDNS.addService("http", "tcp", 80);
            Serial.printf("[wifi] conectado, IP %s (http://microclima.local)\n", WiFi.localIP().toString().c_str());
        }
        s_desconectado_desde = agora;
        if (s_ap) fechar_ap();
        return;
    }
    if (!s_ap && (uint32_t)(agora - s_desconectado_desde) > TEMPO_ATE_AP_MS) abrir_ap();
}

bool conectado() { return WiFi.status() == WL_CONNECTED; }
bool ap_ativo() { return s_ap; }
int rssi() { return conectado() ? WiFi.RSSI() : 0; }

}  // namespace wifi
}  // namespace mc
