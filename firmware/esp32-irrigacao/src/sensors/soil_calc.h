#pragma once
// Conversão e filtragem da leitura do sensor capacitivo (lógica pura, testável).
//
// O sensor capacitivo produz TENSÃO MAIOR com solo SECO e menor com solo úmido.
// A "umidade" publicada é RELATIVA (0 % = ponto seco calibrado, 100 % = ponto
// molhado calibrado). Não é umidade volumétrica do solo.

#include <stdint.h>
#include <algorithm>
#include <cmath>
#include "config.h"

namespace mc {

struct LeituraSolo {
    uint16_t mv = 0;
    float umidade = NAN;   // NAN quando a leitura é inválida
    bool valida = false;
};

// Mediana de um vetor pequeno (ordena uma cópia local).
inline uint16_t mediana(const uint16_t* amostras, uint8_t n) {
    if (n == 0) return 0;
    uint16_t tmp[32];
    if (n > 32) n = 32;
    std::copy(amostras, amostras + n, tmp);
    std::sort(tmp, tmp + n);
    return tmp[n / 2];
}

inline bool calibracao_valida(uint16_t cal_seco_mv, uint16_t cal_molhado_mv) {
    return cal_seco_mv > cal_molhado_mv + 200 && cal_seco_mv <= 3300;
}

// Converte milivolts em umidade relativa 0..100 %.
inline LeituraSolo converter_leitura(uint16_t mv, uint16_t cal_seco_mv, uint16_t cal_molhado_mv) {
    LeituraSolo r;
    r.mv = mv;
    if (mv < SENSOR_MV_MIN_VALIDO || mv > SENSOR_MV_MAX_VALIDO) return r;  // fio solto/curto
    if (!calibracao_valida(cal_seco_mv, cal_molhado_mv)) return r;
    float pct = 100.0f * (float(cal_seco_mv) - float(mv)) / (float(cal_seco_mv) - float(cal_molhado_mv));
    if (pct < 0.0f) pct = 0.0f;
    if (pct > 100.0f) pct = 100.0f;
    r.umidade = std::round(pct * 10.0f) / 10.0f;
    r.valida = true;
    return r;
}

// Validade do sensor com histerese. Uma leitura fora da faixa elétrica derruba
// a validade na hora (segurança: não regar com sensor duvidoso). Para voltar a
// valer, a leitura precisa ficar dentro da faixa COM margem
// (SENSOR_MV_HISTERESE) por SENSOR_LEITURAS_RECUPERAR leituras seguidas. Sem
// isso, um fio rompido que flutua perto do limite gera dezenas de eventos
// sensor_falha/sensor_recuperado por hora.
class ValidadeSensor {
public:
    bool atualizar(uint16_t mv) {
        if (mv < SENSOR_MV_MIN_VALIDO || mv > SENSOR_MV_MAX_VALIDO) {
            valida_ = false;
            seguidas_ = 0;
            return false;
        }
        if (valida_) return true;
        const bool com_margem = mv >= SENSOR_MV_MIN_VALIDO + SENSOR_MV_HISTERESE &&
                                mv <= SENSOR_MV_MAX_VALIDO - SENSOR_MV_HISTERESE;
        if (!com_margem) {
            seguidas_ = 0;
            return false;
        }
        if (++seguidas_ >= SENSOR_LEITURAS_RECUPERAR) {
            valida_ = true;
            seguidas_ = 0;
        }
        return valida_;
    }
    bool valida() const { return valida_; }

private:
    bool valida_ = true;  // começa válido: sensor bom no boot não gera evento
    uint8_t seguidas_ = 0;
};

// Filtro de estabilidade para a boia: só troca de estado após permanecer
// igual por `estavel_ms`. Começa em "baixo" (seguro) até a primeira confirmação.
class Debounce {
public:
    explicit Debounce(uint32_t estavel_ms, bool inicial = true)
        : estavel_ms_(estavel_ms), estado_(inicial), candidato_(inicial) {}

    // Retorna true quando o estado confirmado muda.
    bool atualizar(bool bruto, uint32_t agora_ms) {
        if (bruto != candidato_) {
            candidato_ = bruto;
            desde_ms_ = agora_ms;
            return false;
        }
        if (candidato_ != estado_ && (uint32_t)(agora_ms - desde_ms_) >= estavel_ms_) {
            estado_ = candidato_;
            return true;
        }
        return false;
    }
    bool estado() const { return estado_; }

private:
    uint32_t estavel_ms_;
    bool estado_;
    bool candidato_;
    uint32_t desde_ms_ = 0;
};

}  // namespace mc
