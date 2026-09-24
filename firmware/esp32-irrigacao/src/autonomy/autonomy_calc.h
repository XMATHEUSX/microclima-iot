#pragma once
// Estimativa de consumo e autonomia do reservatório (lógica pura, testável).
//
//   água útil restante = volume de referência − consumido desde a referência − reserva
//   consumo médio diário = média dos últimos dias COMPLETOS registrados
//   dias restantes = água útil restante / consumo médio diário
//
// O consumo é ESTIMADO a partir da vazão calibrada × tempo de bomba ligada.
// A boia só informa "normal/baixo"; ela não mede litros. Sem dados suficientes
// a estimativa é marcada como indisponível — nunca inventamos uma previsão.

#include <stdint.h>
#include <string.h>
#include "config.h"

namespace mc {

// Estado persistido na NVS (struct POD, gravada como blob).
struct DadosAutonomia {
    static constexpr uint16_t VERSAO = 1;
    uint16_t versao = VERSAO;
    float volume_ref_ml = -1.0f;        // < 0 = volume nunca informado
    float consumido_ml = 0.0f;          // consumido desde a última referência
    float consumo_dia_atual_ml = 0.0f;
    int32_t dia_atual = -1;             // dias desde 1970-01-01 (UTC); -1 = desconhecido
    bool dia_atual_parcial = true;      // o dia atual começou com o aparelho desligado/reiniciado
    uint8_t n_dias = 0;                 // quantos dias completos existem no histórico
    uint8_t pos = 0;                    // próxima posição do buffer circular
    float historico_ml[AUTONOMIA_DIAS_HISTORICO] = {0};
    uint32_t acionamentos_sem_vazao = 0;  // pulsos que não puderam ser contabilizados
};

struct ResultadoAutonomia {
    bool disponivel = false;
    float dias_restantes = 0.0f;
    float agua_util_ml = -1.0f;         // < 0 = desconhecida
    float consumo_medio_dia_ml = -1.0f; // < 0 = desconhecido
    uint8_t dias_historico = 0;
    const char* motivo = "";            // explicação quando indisponível (ou aviso)
};

class Autonomia {
public:
    explicit Autonomia(DadosAutonomia& d) : d_(d) {}

    // Deve ser chamado uma vez após o boot: o dia corrente é parcial.
    void inicializar_boot() { d_.dia_atual_parcial = true; }

    // Atualiza o dia corrente. Retorna true se houve mudança (para persistir).
    bool atualizar_dia(int32_t dia) {
        if (dia < 0) return false;
        if (d_.dia_atual < 0) {
            d_.dia_atual = dia;
            d_.consumo_dia_atual_ml = 0.0f;
            d_.dia_atual_parcial = true;
            return true;
        }
        if (dia == d_.dia_atual) return false;
        if (dia < d_.dia_atual) {  // relógio voltou (ajuste de RTC): recomeça o dia sem registrar
            d_.dia_atual = dia;
            d_.consumo_dia_atual_ml = 0.0f;
            d_.dia_atual_parcial = true;
            return true;
        }
        // Virada de dia observada com o aparelho ligado.
        const bool consecutivo = (dia == d_.dia_atual + 1);
        if (!d_.dia_atual_parcial) empurrar(d_.consumo_dia_atual_ml);
        d_.dia_atual = dia;
        d_.consumo_dia_atual_ml = 0.0f;
        // Só é dia completo se acompanhamos a virada à meia-noite.
        d_.dia_atual_parcial = !consecutivo;
        return true;
    }

    // Registra o consumo de um acionamento. vazao <= 0 => não calibrada.
    void registrar_acionamento(uint32_t duracao_ms, float vazao_ml_s) {
        if (vazao_ml_s <= 0.0f) {
            d_.acionamentos_sem_vazao++;
            return;
        }
        const float ml = vazao_ml_s * (float)duracao_ms / 1000.0f;
        d_.consumido_ml += ml;
        d_.consumo_dia_atual_ml += ml;
    }

    // Usuário informou o volume atual do reservatório (ex.: acabou de encher).
    void informar_volume(float volume_ml) {
        d_.volume_ref_ml = volume_ml;
        d_.consumido_ml = 0.0f;
    }

    // Usuário adicionou água. Se o volume nunca foi informado, vira a referência.
    void registrar_reposicao(float adicionado_ml) {
        if (d_.volume_ref_ml < 0) {
            informar_volume(adicionado_ml);
            return;
        }
        float restante = d_.volume_ref_ml - d_.consumido_ml;
        if (restante < 0) restante = 0;
        d_.volume_ref_ml = restante + adicionado_ml;
        d_.consumido_ml = 0.0f;
    }

    float media_diaria() const {
        if (d_.n_dias == 0) return -1.0f;
        float soma = 0.0f;
        for (uint8_t i = 0; i < d_.n_dias; ++i) soma += d_.historico_ml[i];
        return soma / (float)d_.n_dias;
    }

    ResultadoAutonomia calcular(float reserva_ml, bool boia_baixa, bool vazoes_calibradas) const {
        ResultadoAutonomia r;
        r.dias_historico = d_.n_dias;
        r.consumo_medio_dia_ml = media_diaria();
        if (d_.volume_ref_ml >= 0) {
            float util = d_.volume_ref_ml - d_.consumido_ml - reserva_ml;
            r.agua_util_ml = util > 0 ? util : 0;
        }

        if (boia_baixa) {
            r.disponivel = true;
            r.dias_restantes = 0.0f;
            r.agua_util_ml = 0.0f;
            r.motivo = "reservatorio em nivel baixo";
            return r;
        }
        if (!vazoes_calibradas) { r.motivo = "dados insuficientes: vazao de bomba nao calibrada"; return r; }
        if (d_.volume_ref_ml < 0) { r.motivo = "dados insuficientes: volume do reservatorio nao informado"; return r; }
        if (d_.n_dias < AUTONOMIA_DIAS_MINIMOS) { r.motivo = "dados insuficientes: historico de consumo curto"; return r; }
        if (r.consumo_medio_dia_ml <= 0.0f) { r.motivo = "dados insuficientes: nenhum consumo registrado no periodo"; return r; }

        r.disponivel = true;
        r.dias_restantes = r.agua_util_ml / r.consumo_medio_dia_ml;
        r.motivo = "estimativa";
        return r;
    }

private:
    void empurrar(float ml) {
        d_.historico_ml[d_.pos] = ml;
        d_.pos = (uint8_t)((d_.pos + 1) % AUTONOMIA_DIAS_HISTORICO);
        if (d_.n_dias < AUTONOMIA_DIAS_HISTORICO) d_.n_dias++;
    }

    DadosAutonomia& d_;
};

}  // namespace mc
