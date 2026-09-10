// Microclima — irrigação automática de vasos
// Controle local no ESP32: a rega nunca depende da VPS.
#include <Arduino.h>
#include "config.h"
#include "irrigacao.h"
#include "armazenamento.h"
#include "autonomia.h"
#include "rede.h"
#include "web.h"

namespace {
    uint32_t ultimaPublicacaoMs = 0;
    uint32_t ultimaAutonomiaMs = 0;
    float volumeBombeadoContabilizado = 0.0f;

    void publicarUmidade() {
        for (uint8_t i = 0; i < NUM_VASOS; i++) {
            Vaso& v = Irrigacao::vaso(i);
            String p = "{\"ts\":" + String(Rede::epoch()) + ",\"vaso\":" + String(i + 1) +
                       ",\"umidade\":" + String(v.umidade, 1) + ",\"adc\":" + String(v.adc) +
                       ",\"estado\":\"" + estadoParaTexto(v.estado) + "\"}";
            String sub = "vaso" + String(i + 1) + "/umidade";
            Rede::publicar(sub.c_str(), p);
        }
    }

    void publicarReservatorio() {
        String p = "{\"ts\":" + String(Rede::epoch()) + ",\"nivel\":\"" +
                   (Irrigacao::reservatorioBaixo() ? "baixo" : "normal") +
                   "\",\"volume_estimado_ml\":" + String(Autonomia::volumeRestanteMl(), 0) + "}";
        Rede::publicar("reservatorio", p, true);
    }

    void publicarAutonomia() {
        String p = "{\"ts\":" + String(Rede::epoch()) +
                   ",\"dias_restantes\":" + String(Autonomia::diasRestantes(), 1) +
                   ",\"consumo_diario_ml\":" + String(Autonomia::consumoDiarioMl(), 0) +
                   ",\"volume_estimado_ml\":" + String(Autonomia::volumeRestanteMl(), 0) + "}";
        Rede::publicar("autonomia", p, true);
    }

    void publicarEstado() {
        String p = "{\"ts\":" + String(Rede::epoch()) + ",\"online\":true,\"uptime_s\":" + String(millis() / 1000) +
                   ",\"wifi_rssi\":" + String(Rede::rssi()) + ",\"fila_offline\":" + String(Armazenamento::tamanhoFila()) +
                   ",\"vasos\":[";
        for (uint8_t i = 0; i < NUM_VASOS; i++) {
            Vaso& v = Irrigacao::vaso(i);
            if (i) p += ",";
            p += "{\"vaso\":" + String(i + 1) + ",\"umidade\":" + String(v.umidade, 1) +
                 ",\"estado\":\"" + estadoParaTexto(v.estado) + "\",\"limite_minimo\":" + String(v.cfg.limiteMinimo) +
                 ",\"limite_recuperacao\":" + String(v.cfg.limiteRecuperacao) + "}";
        }
        p += "]}";
        Rede::publicar("estado", p, true);
    }

    // Chamado pela máquina de estados a cada evento (rega, bloqueio, erro...)
    void aoEvento(const char* tipo, uint8_t vaso, const char* extra) {
        String p = "{\"ts\":" + String(Rede::epoch()) + ",\"tipo\":\"" + tipo + "\"";
        if (vaso) p += ",\"vaso\":" + String(vaso);
        if (extra && *extra) p += String(",") + extra;
        p += "}";
        Serial.printf("[EV] %s\n", p.c_str());
        Rede::publicar("eventos", p);

        // Contabiliza consumo no reservatório após cada pulso
        float total = Irrigacao::volumeTotalBombeadoMl();
        if (total > volumeBombeadoContabilizado) {
            Autonomia::registrarConsumo(total - volumeBombeadoContabilizado);
            volumeBombeadoContabilizado = total;
        }
        if (strcmp(tipo, "rega_concluida") == 0 || strcmp(tipo, "tempo_max_atingido") == 0) {
            publicarAutonomia();
            publicarReservatorio();
        }
    }
}

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("\n[Microclima] iniciando");

    Armazenamento::iniciar();
    Irrigacao::iniciar(aoEvento);            // bombas desligadas antes de qualquer outra coisa
    for (uint8_t i = 0; i < NUM_VASOS; i++)
        Irrigacao::aplicarConfig(i, Armazenamento::carregarConfigVaso(i));
    Autonomia::iniciar();
    Rede::iniciar();
    Web::iniciar();

    String motivo = String("\"motivo\":\"") + esp_reset_reason() + "\"";
    aoEvento("boot", 0, motivo.c_str());
    publicarEstado();
}

void loop() {
    Irrigacao::atualizar();      // 1º: controle local, sempre
    Rede::atualizar();           // 2º: rede, nunca bloqueia
    Web::atualizar();
    Autonomia::atualizar(Rede::epoch());

    uint32_t agora = millis();
    if (agora - ultimaPublicacaoMs >= INTERVALO_PUBLICACAO_MS) {
        ultimaPublicacaoMs = agora;
        publicarUmidade();
        publicarReservatorio();
        publicarEstado();
    }
    if (agora - ultimaAutonomiaMs >= INTERVALO_AUTONOMIA_MS) {
        ultimaAutonomiaMs = agora;
        publicarAutonomia();
    }
}
