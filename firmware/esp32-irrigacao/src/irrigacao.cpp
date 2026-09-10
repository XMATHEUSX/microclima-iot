#include "irrigacao.h"

namespace {
    Vaso vasos[NUM_VASOS];
    CallbackEvento onEvento = nullptr;
    uint32_t ultimaLeituraMs = 0;
    bool nivelBaixoAnterior = false;
    float volumeTotalMl = 0.0f;

    void bomba(uint8_t i, bool ligar) {
        digitalWrite(PINO_BOMBA[i], (ligar != BOMBA_ATIVA_BAIXO) ? HIGH : LOW);
    }

    void mudarEstado(Vaso& v, EstadoVaso novo) {
        v.estado = novo;
        v.inicioEstadoMs = millis();
    }

    uint16_t lerAdcMedia(uint8_t pino) {
        uint32_t soma = 0;
        for (uint8_t k = 0; k < AMOSTRAS_ADC; k++) { soma += analogRead(pino); delay(2); }
        return soma / AMOSTRAS_ADC;
    }

    float adcParaUmidade(const ConfigVaso& c, uint16_t adc) {
        if (c.adcSeco == c.adcMolhado) return 0.0f;
        float u = 100.0f * (float)(c.adcSeco - adc) / (float)(c.adcSeco - c.adcMolhado);
        return constrain(u, 0.0f, 100.0f);
    }

    void evento(const char* tipo, uint8_t vaso, const String& extra = "") {
        if (onEvento) onEvento(tipo, vaso, extra.c_str());
    }

    void encerrarCiclo(uint8_t i, const char* motivo) {
        Vaso& v = vasos[i];
        bomba(i, false);
        String extra = "\"tempo_total_ms\":" + String(v.tempoBombaCicloMs) +
                       ",\"volume_ml\":" + String(v.volumeCicloMl, 1);
        evento(motivo, i + 1, extra);
        v.tempoBombaCicloMs = 0;
        v.volumeCicloMl = 0.0f;
        mudarEstado(v, EstadoVaso::MEDINDO);
    }
}

const char* estadoParaTexto(EstadoVaso e) {
    switch (e) {
        case EstadoVaso::MEDINDO:      return "medindo";
        case EstadoVaso::REGANDO:      return "regando";
        case EstadoVaso::AGUARDANDO:   return "aguardando";
        case EstadoVaso::BLOQUEADO:    return "bloqueado";
        case EstadoVaso::ERRO_SENSOR:  return "erro_sensor";
        case EstadoVaso::DESABILITADO: return "desabilitado";
    }
    return "?";
}

namespace Irrigacao {

void iniciar(CallbackEvento cb) {
    onEvento = cb;
    analogReadResolution(12);
    analogSetAttenuation(ADC_11db);   // faixa completa 0–3,3 V
    pinMode(PINO_BOIA, INPUT_PULLUP);
    for (uint8_t i = 0; i < NUM_VASOS; i++) {
        pinMode(PINO_BOMBA[i], OUTPUT);
        bomba(i, false);              // garante bombas desligadas no boot
        pinMode(PINO_SENSOR[i], INPUT);
    }
    nivelBaixoAnterior = reservatorioBaixo();
    lerSensores();
}

bool reservatorioBaixo() {
    bool nivelAlto = digitalRead(PINO_BOIA) == HIGH;
    return BOIA_ATIVO_BAIXO ? nivelAlto : !nivelAlto;
}

Vaso& vaso(uint8_t i) { return vasos[i]; }

void aplicarConfig(uint8_t i, const ConfigVaso& c) {
    vasos[i].cfg = c;
    if (!c.habilitado) { bomba(i, false); mudarEstado(vasos[i], EstadoVaso::DESABILITADO); }
    else if (vasos[i].estado == EstadoVaso::DESABILITADO) mudarEstado(vasos[i], EstadoVaso::MEDINDO);
}

void lerSensores() {
    for (uint8_t i = 0; i < NUM_VASOS; i++) {
        Vaso& v = vasos[i];
        v.adc = lerAdcMedia(PINO_SENSOR[i]);
        bool valido = v.adc >= ADC_MIN_VALIDO && v.adc <= ADC_MAX_VALIDO;
        if (!valido) {
            if (v.estado != EstadoVaso::ERRO_SENSOR && v.estado != EstadoVaso::DESABILITADO) {
                bomba(i, false);
                mudarEstado(v, EstadoVaso::ERRO_SENSOR);
                evento("erro_sensor", i + 1, "\"adc\":" + String(v.adc));
            }
            continue;
        }
        v.umidade = adcParaUmidade(v.cfg, v.adc);
        if (v.estado == EstadoVaso::ERRO_SENSOR) mudarEstado(v, EstadoVaso::MEDINDO);
    }
}

void atualizar() {
    uint32_t agora = millis();

    // Boia: detecta transições e publica eventos
    bool baixo = reservatorioBaixo();
    if (baixo != nivelBaixoAnterior) {
        evento(baixo ? "reservatorio_baixo" : "reservatorio_normal", 0);
        nivelBaixoAnterior = baixo;
    }

    if (agora - ultimaLeituraMs >= INTERVALO_LEITURA_MS) {
        ultimaLeituraMs = agora;
        lerSensores();
    }

    for (uint8_t i = 0; i < NUM_VASOS; i++) {
        Vaso& v = vasos[i];
        const ConfigVaso& c = v.cfg;
        uint32_t noEstado = agora - v.inicioEstadoMs;

        switch (v.estado) {
        case EstadoVaso::MEDINDO:
            if (v.umidade < c.limiteMinimo) {
                if (baixo) { mudarEstado(v, EstadoVaso::BLOQUEADO); break; }
                bomba(i, true);
                mudarEstado(v, EstadoVaso::REGANDO);
            }
            break;

        case EstadoVaso::REGANDO:
            // Segurança: se a boia cair no meio do pulso, desliga imediatamente
            if (baixo) { bomba(i, false); encerrarCiclo(i, "reservatorio_baixo"); break; }
            if (noEstado >= c.pulsoMs) {
                bomba(i, false);
                float ml = c.vazaoMlS * (c.pulsoMs / 1000.0f);
                v.tempoBombaCicloMs += c.pulsoMs;
                v.volumeCicloMl += ml;
                volumeTotalMl += ml;
                evento("rega", i + 1, "\"duracao_ms\":" + String(c.pulsoMs) + ",\"volume_ml\":" + String(ml, 1));
                if (v.tempoBombaCicloMs >= c.tempoMaxBombaMs) { encerrarCiclo(i, "tempo_max_atingido"); break; }
                mudarEstado(v, EstadoVaso::AGUARDANDO);
            }
            break;

        case EstadoVaso::AGUARDANDO:
            if (noEstado >= c.esperaMs) {
                lerSensores();
                if (v.estado != EstadoVaso::AGUARDANDO) break;   // virou erro_sensor
                if (v.umidade >= c.limiteRecuperacao) { encerrarCiclo(i, "rega_concluida"); break; }
                if (baixo) { encerrarCiclo(i, "reservatorio_baixo"); break; }
                bomba(i, true);
                mudarEstado(v, EstadoVaso::REGANDO);
            }
            break;

        case EstadoVaso::BLOQUEADO:
            if (!baixo) mudarEstado(v, EstadoVaso::MEDINDO);
            break;

        case EstadoVaso::ERRO_SENSOR:
        case EstadoVaso::DESABILITADO:
            break;
        }
    }
}

bool calibrarBomba(uint8_t i, uint32_t ms) {
    if (i >= NUM_VASOS || reservatorioBaixo()) return false;
    bomba(i, true);
    delay(ms);           // bloqueante de propósito: calibração é manual e curta
    bomba(i, false);
    evento("calibracao_bomba", i + 1, "\"duracao_ms\":" + String(ms));
    return true;
}

float volumeTotalBombeadoMl() { return volumeTotalMl; }

}
