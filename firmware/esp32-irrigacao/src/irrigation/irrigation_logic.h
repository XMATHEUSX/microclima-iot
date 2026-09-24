#pragma once
// Máquina de estados da irrigação (lógica pura, sem Arduino, testável no PC).
//
// Regras:
//  * Boia em nível baixo => nenhuma bomba liga; bomba ligada é desligada na hora.
//  * Apenas UMA bomba ligada por vez (simplifica alimentação e validação).
//  * Umidade < limite_seco      => vaso entra em ciclo de rega (PENDENTE).
//  * Cada pulso dura min(pulso_ms, tempo_maximo_bomba_ms do vaso, teto absoluto).
//  * Após o pulso: ESTABILIZANDO por estabilizacao_ms, depois mede de novo.
//  * Umidade >= limite_retorno  => ciclo concluído (histerese).
//  * max_pulsos_ciclo sem recuperar => FALHA (bloqueia o vaso por pausa_falha_ms).
//    Protege contra sensor fora do vaso, mangueira solta ou reservatório vazio
//    com boia travada.
//  * Leitura inválida do sensor => o vaso não rega (nunca regar "no escuro").

#include <stdint.h>
#include <cmath>
#include "config.h"
#include "tipos.h"

namespace mc {

enum class EstadoVaso : uint8_t {
    Ocioso,
    Pendente,       // precisa de água, aguardando a vez da bomba
    Regando,
    Estabilizando,
    Falha,          // bloqueado temporariamente após falha sem resposta
    Desabilitado,
};

inline const char* nome_estado(EstadoVaso e) {
    switch (e) {
        case EstadoVaso::Ocioso: return "ocioso";
        case EstadoVaso::Pendente: return "pendente";
        case EstadoVaso::Regando: return "regando";
        case EstadoVaso::Estabilizando: return "estabilizando";
        case EstadoVaso::Falha: return "falha";
        case EstadoVaso::Desabilitado: return "desabilitado";
    }
    return "?";
}

struct EntradasControle {
    float umidade[MAX_VASOS];   // NAN = leitura inválida
    bool boia_baixa = true;
};

struct SaidaControle {
    int8_t bomba_ligada = -1;          // índice do vaso (0..N-1) ou -1
    uint32_t duracao_alvo_ms = 0;      // quando uma bomba acabou de ser ligada
    bool bomba_iniciada_agora = false;
    static constexpr uint8_t MAX_EVENTOS = 12;
    Evento eventos[MAX_EVENTOS];
    uint8_t n_eventos = 0;

    void emitir(const Evento& e) {
        if (n_eventos < MAX_EVENTOS) eventos[n_eventos++] = e;
    }
};

class ControladorIrrigacao {
public:
    explicit ControladorIrrigacao(uint8_t num_vasos = NUM_VASOS) : n_(num_vasos) {}

    // Executa um passo. `cfg` contém a configuração de cada vaso (n_ entradas).
    SaidaControle passo(uint32_t agora, const EntradasControle& in,
                        const ConfigVaso* cfg, const ConfigGlobal& g) {
        SaidaControle out;

        // 1) Bloqueio pela boia -------------------------------------------------
        if (in.boia_baixa) {
            if (ativo_ >= 0) parar_bomba(agora, cfg, out, TipoEvento::BombaInterrompida);
            for (uint8_t i = 0; i < n_; ++i) {
                // ciclos em andamento são cancelados; recomeçam quando a água voltar
                if (v_[i].estado == EstadoVaso::Pendente || v_[i].estado == EstadoVaso::Estabilizando)
                    v_[i].estado = EstadoVaso::Ocioso;
            }
            out.bomba_ligada = -1;
            return out;
        }

        // 2) Bomba ligada: verificar fim do pulso -------------------------------
        if (ativo_ >= 0) {
            const uint8_t i = (uint8_t)ativo_;
            const bool sensor_ok = !std::isnan(in.umidade[i]);
            if (!cfg[i].habilitado || !sensor_ok) {
                parar_bomba(agora, cfg, out, TipoEvento::BombaInterrompida);
                v_[i].estado = cfg[i].habilitado ? EstadoVaso::Ocioso : EstadoVaso::Desabilitado;
            } else if ((uint32_t)(agora - v_[i].desde) >= alvo_ms_) {
                parar_bomba(agora, cfg, out, TipoEvento::BombaAcionada);
                v_[i].estado = EstadoVaso::Estabilizando;
                v_[i].desde = agora;
            } else {
                out.bomba_ligada = ativo_;
                return out;  // ainda regando: nada mais a decidir neste passo
            }
        }

        // 3) Transições de cada vaso -------------------------------------------
        for (uint8_t i = 0; i < n_; ++i) {
            Vaso& v = v_[i];
            const float u = in.umidade[i];
            const bool ok = !std::isnan(u);

            if (!cfg[i].habilitado) {
                v.estado = EstadoVaso::Desabilitado;
                continue;
            }
            if (v.estado == EstadoVaso::Desabilitado) v.estado = EstadoVaso::Ocioso;

            switch (v.estado) {
                case EstadoVaso::Ocioso:
                    if (ok && u < cfg[i].limite_seco) {
                        v.estado = EstadoVaso::Pendente;
                        v.pulsos = 0;
                        out.emitir(evento(TipoEvento::CicloIniciado, i, u));
                    }
                    break;
                case EstadoVaso::Pendente:
                    if (!ok) v.estado = EstadoVaso::Ocioso;  // sem leitura confiável, não rega
                    break;
                case EstadoVaso::Estabilizando:
                    if ((uint32_t)(agora - v.desde) < g.estabilizacao_ms) break;
                    if (!ok) {
                        v.estado = EstadoVaso::Ocioso;
                    } else if (u >= cfg[i].limite_retorno) {
                        v.estado = EstadoVaso::Ocioso;
                        Evento e = evento(TipoEvento::CicloConcluido, i, u);
                        e.pulsos = v.pulsos;
                        out.emitir(e);
                    } else if (v.pulsos >= g.max_pulsos_ciclo) {
                        v.estado = EstadoVaso::Falha;
                        v.desde = agora;
                        Evento e = evento(TipoEvento::FalhaSemResposta, i, u);
                        e.pulsos = v.pulsos;
                        out.emitir(e);
                    } else {
                        v.estado = EstadoVaso::Pendente;
                    }
                    break;
                case EstadoVaso::Falha:
                    if ((uint32_t)(agora - v.desde) >= g.pausa_falha_ms) {
                        v.estado = EstadoVaso::Ocioso;
                        out.emitir(evento(TipoEvento::FalhaLiberada, i, ok ? u : -1.0f));
                    }
                    break;
                default:
                    break;
            }
        }

        // 4) Escolher um vaso pendente (rodízio) --------------------------------
        for (uint8_t k = 1; k <= n_; ++k) {
            const uint8_t i = (uint8_t)((ultimo_ + k) % n_);
            if (v_[i].estado != EstadoVaso::Pendente) continue;
            uint32_t alvo = g.pulso_ms;
            if (alvo > cfg[i].tempo_maximo_bomba_ms) alvo = cfg[i].tempo_maximo_bomba_ms;
            if (alvo > TEMPO_BOMBA_ABSOLUTO_MAX_MS) alvo = TEMPO_BOMBA_ABSOLUTO_MAX_MS;
            if (alvo == 0) continue;
            v_[i].estado = EstadoVaso::Regando;
            v_[i].desde = agora;
            v_[i].pulsos++;
            umidade_inicio_ = in.umidade[i];
            ativo_ = (int8_t)i;
            ultimo_ = i;
            alvo_ms_ = alvo;
            out.bomba_iniciada_agora = true;
            out.duracao_alvo_ms = alvo;
            break;
        }

        out.bomba_ligada = ativo_;
        return out;
    }

    EstadoVaso estado(uint8_t i) const { return v_[i].estado; }
    int8_t bomba_ativa() const { return ativo_; }
    uint8_t pulsos(uint8_t i) const { return v_[i].pulsos; }

private:
    struct Vaso {
        EstadoVaso estado = EstadoVaso::Ocioso;
        uint32_t desde = 0;
        uint8_t pulsos = 0;
    };

    Evento evento(TipoEvento t, uint8_t i, float u) const {
        Evento e;
        e.tipo = t;
        e.vaso_id = (uint8_t)(i + 1);
        e.umidade = u;
        return e;
    }

    void parar_bomba(uint32_t agora, const ConfigVaso* cfg, SaidaControle& out, TipoEvento tipo) {
        const uint8_t i = (uint8_t)ativo_;
        uint32_t dur = (uint32_t)(agora - v_[i].desde);
        if (dur > alvo_ms_) dur = alvo_ms_;  // o timer de hardware desliga o GPIO exatamente no alvo
        Evento e = evento(tipo, i, umidade_inicio_);
        e.duracao_ms = dur;
        e.vazao_ml_s = cfg[i].vazao_ml_s;
        e.consumo_ml = cfg[i].vazao_ml_s > 0 ? cfg[i].vazao_ml_s * (float)dur / 1000.0f : -1.0f;
        out.emitir(e);
        ativo_ = -1;
    }

    uint8_t n_;
    Vaso v_[MAX_VASOS];
    int8_t ativo_ = -1;
    uint8_t ultimo_ = MAX_VASOS - 1;
    uint32_t alvo_ms_ = 0;
    float umidade_inicio_ = NAN;
};

}  // namespace mc
