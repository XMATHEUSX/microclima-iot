// Microclima IoT — firmware de irrigação automática (ESP32)
//
// Ordem de inicialização pensada para segurança:
//   1. bombas desligadas antes de qualquer outra coisa;
//   2. configuração da NVS carregada;
//   3. tarefa de controle iniciada (rega funciona mesmo sem rede);
//   4. rede, MQTT, página web e fila offline no loop() do Arduino.

#include <Arduino.h>
#include <LittleFS.h>
#include "app_state.h"
#include "diag/reinicio.h"
#include "config.h"
#include "irrigation/bombas.h"
#include "irrigation/controle.h"
#include "mqtt/telemetria.h"
#include "net/wifi_mgr.h"
#include "rtc/relogio.h"
#include "sensors/sensores.h"
#include "storage/nvs_config.h"
#include "web/portal.h"

using namespace mc;

static ConfigRede s_rede;

void setup() {
    bombas::iniciar();  // 1) nenhuma bomba liga por acidente durante o boot

    Serial.begin(115200);
    delay(50);
    Serial.printf("\n[microclima] firmware %s, %u vaso(s), reinicio: %s\n", MC_FIRMWARE_VERSAO, (unsigned)NUM_VASOS, motivo_reinicio());
    pinMode(PINO_LED, OUTPUT);

    iniciar_estado();
    nvs::iniciar();
    const uint32_t boot = nvs::incrementar_boot();

    {   // 2) parâmetros persistidos
        Trava t;
        nvs::carregar_vasos(g_estado.vasos);
        nvs::carregar_global(g_estado.global);
        nvs::carregar_autonomia(g_estado.autonomia);
        Autonomia(g_estado.autonomia).inicializar_boot();
        g_estado.boot = boot;
    }
    nvs::carregar_rede(s_rede);
#ifdef MC_WIFI_SSID
    // Semente opcional vinda da compilação (secrets.ini): só vale enquanto a
    // NVS não tem Wi-Fi gravado; depois a página web manda.
    if (s_rede.wifi_ssid[0] == 0) {
        strlcpy(s_rede.wifi_ssid, MC_WIFI_SSID, sizeof s_rede.wifi_ssid);
#ifdef MC_WIFI_SENHA
        strlcpy(s_rede.wifi_senha, MC_WIFI_SENHA, sizeof s_rede.wifi_senha);
#endif
#ifdef MC_MQTT_HOST
        strlcpy(s_rede.mqtt_host, MC_MQTT_HOST, sizeof s_rede.mqtt_host);
#endif
#ifdef MC_MQTT_USUARIO
        strlcpy(s_rede.mqtt_usuario, MC_MQTT_USUARIO, sizeof s_rede.mqtt_usuario);
        strlcpy(s_rede.device_id, MC_MQTT_USUARIO, sizeof s_rede.device_id);
#endif
        nvs::salvar_rede(s_rede);
        Serial.println(F("[rede] configuracao inicial gravada a partir do secrets.ini"));
    }
#endif

    if (!LittleFS.begin(true)) Serial.println(F("[fs] falha ao montar o LittleFS"));

    const bool rtc = relogio::iniciar();
    {
        Trava t;
        g_estado.rtc_presente = rtc;
        g_estado.relogio_valido = relogio::valido();
    }

    sensores::iniciar();
    controle::iniciar_tarefa();  // 3) irrigação independente da rede

    Evento e;
    e.tipo = TipoEvento::Inicializacao;
    emitir_evento(e);

    wifi::iniciar(s_rede);       // 4) conectividade
    telemetria::iniciar(s_rede, boot);
    portal::iniciar(s_rede);
    Serial.printf("[microclima] boot #%lu pronto\n", (unsigned long)boot);
}

void loop() {
    wifi::manter();
    telemetria::manter();
    portal::manter();
    sensores::manter_ambiente();  // I2C só nesta tarefa (junto com o RTC)

    // LED: aceso = MQTT conectado; piscando = operando offline.
    bool mqtt_ok;
    {
        Trava t;
        mqtt_ok = g_estado.mqtt_ok;
    }
    digitalWrite(PINO_LED, mqtt_ok ? HIGH : ((millis() / 500) % 2 ? HIGH : LOW));
    delay(5);
}
