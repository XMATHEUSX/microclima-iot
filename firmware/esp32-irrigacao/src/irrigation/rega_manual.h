#pragma once
// Rega manual pedida por comando remoto (tópico comando/regar): as travas.
//
// Lógica pura, sem Arduino, testável no PC (pio test -e native). Quem chama é
// a tarefa de CONTROLE, com o estado real do instante em que a bomba ligaria;
// a tarefa de rede só confere o formato do pedido e repassa.
//
// O pedido nunca traz duração: o pulso é sempre min(pulso_ms, teto do vaso,
// teto absoluto), o mesmo de um pulso da rega automática. Quem pede não escolhe
// por quanto tempo a bomba fica ligada.

#include <stdint.h>
#include <cmath>
#include <cstring>
#include "config.h"
#include "tipos.h"
#include "irrigation_logic.h"

namespace mc {

enum class MotivoRecusa : uint8_t {
    Nenhum,             // pedido aceito
    VasoInvalido,
    BoiaBaixa,
    VasoDesabilitado,
    SensorInvalido,
    VasoEmFalha,
    UmidadeSuficiente,  // já está no limite de retorno ou acima
    BombaOcupada,       // outra bomba ligada (rega automática ou teste)
    VasoEmCiclo,        // este vaso está pendente, regando ou estabilizando
    IntervaloMinimo,    // rega manual deste vaso há menos de REGA_MANUAL_INTERVALO_MS
    SemResposta,        // a tarefa de controle não respondeu a tempo (não vem da avaliação)
};

// Código curto, estável, para programas (campo "motivo" da resposta).
inline const char* codigo_motivo(MotivoRecusa m) {
    switch (m) {
        case MotivoRecusa::Nenhum: return "ok";
        case MotivoRecusa::VasoInvalido: return "vaso_invalido";
        case MotivoRecusa::BoiaBaixa: return "boia_baixa";
        case MotivoRecusa::VasoDesabilitado: return "vaso_desabilitado";
        case MotivoRecusa::SensorInvalido: return "sensor_invalido";
        case MotivoRecusa::VasoEmFalha: return "vaso_em_falha";
        case MotivoRecusa::UmidadeSuficiente: return "umidade_suficiente";
        case MotivoRecusa::BombaOcupada: return "bomba_ocupada";
        case MotivoRecusa::VasoEmCiclo: return "vaso_em_ciclo";
        case MotivoRecusa::IntervaloMinimo: return "intervalo_minimo";
        case MotivoRecusa::SemResposta: return "sem_resposta";
    }
    return "desconhecido";
}

// Frase para pessoas (campo "erros" da resposta e log serial). Sem acentos,
// como as demais mensagens do firmware.
inline const char* texto_motivo(MotivoRecusa m) {
    switch (m) {
        case MotivoRecusa::Nenhum: return "rega manual iniciada";
        case MotivoRecusa::VasoInvalido: return "vaso_id invalido";
        case MotivoRecusa::BoiaBaixa: return "reservatorio em nivel baixo: bombas bloqueadas";
        case MotivoRecusa::VasoDesabilitado: return "vaso desabilitado";
        case MotivoRecusa::SensorInvalido: return "sensor sem leitura valida: nao se rega sem medir";
        case MotivoRecusa::VasoEmFalha: return "vaso em falha (regou e a umidade nao subiu): aguarde a pausa";
        case MotivoRecusa::UmidadeSuficiente: return "umidade ja esta no limite de retorno ou acima";
        case MotivoRecusa::BombaOcupada: return "outra bomba esta ligada";
        case MotivoRecusa::VasoEmCiclo: return "vaso ja esta em ciclo de rega";
        case MotivoRecusa::IntervaloMinimo: return "rega manual deste vaso ha menos de 10 minutos";
        case MotivoRecusa::SemResposta: return "o controle nao respondeu a tempo";
    }
    return "motivo desconhecido";
}

// Tudo o que a decisão precisa, copiado no instante da avaliação.
struct ContextoRegaManual {
    uint8_t vaso_idx = 0;            // 0..num_vasos-1
    uint8_t num_vasos = NUM_VASOS;
    bool boia_baixa = true;          // padrão seguro: sem informação, bloqueia
    bool habilitado = false;
    float umidade = NAN;             // NAN = leitura inválida
    float limite_retorno = 0.0f;
    EstadoVaso estado = EstadoVaso::Desabilitado;
    bool bomba_ocupada = true;       // qualquer bomba ligada ou teste em andamento
    bool ja_regou_manual = false;    // houve rega manual deste vaso desde o boot
    uint32_t ms_desde_ultima = 0;    // só vale com ja_regou_manual
};

// A ordem define qual motivo aparece quando há mais de um: primeiro o que
// protege o equipamento (boia), depois o estado do vaso, por fim o intervalo.
inline MotivoRecusa avaliar_rega_manual(const ContextoRegaManual& c) {
    if (c.vaso_idx >= c.num_vasos || c.vaso_idx >= MAX_VASOS) return MotivoRecusa::VasoInvalido;
    if (c.boia_baixa) return MotivoRecusa::BoiaBaixa;
    if (!c.habilitado || c.estado == EstadoVaso::Desabilitado) return MotivoRecusa::VasoDesabilitado;
    if (std::isnan(c.umidade)) return MotivoRecusa::SensorInvalido;
    if (c.estado == EstadoVaso::Falha) return MotivoRecusa::VasoEmFalha;
    if (c.estado == EstadoVaso::Pendente || c.estado == EstadoVaso::Regando ||
        c.estado == EstadoVaso::Estabilizando)
        return MotivoRecusa::VasoEmCiclo;
    if (c.bomba_ocupada) return MotivoRecusa::BombaOcupada;
    if (c.umidade >= c.limite_retorno) return MotivoRecusa::UmidadeSuficiente;
    if (c.ja_regou_manual && c.ms_desde_ultima < REGA_MANUAL_INTERVALO_MS) return MotivoRecusa::IntervaloMinimo;
    return MotivoRecusa::Nenhum;
}

// Duração do pulso único. 0 = configuração não permite ligar.
inline uint32_t duracao_rega_manual(const ConfigVaso& v, const ConfigGlobal& g) {
    uint32_t d = g.pulso_ms;
    if (d > v.tempo_maximo_bomba_ms) d = v.tempo_maximo_bomba_ms;
    if (d > TEMPO_BOMBA_ABSOLUTO_MAX_MS) d = TEMPO_BOMBA_ABSOLUTO_MAX_MS;
    return d;
}

// Campos aceitos no pedido. "duracao_ms" e qualquer outro são recusados, e não
// ignorados: quem tentar escolher o tempo da bomba recebe a recusa por escrito.
inline bool campo_regar_permitido(const char* chave) {
    if (chave == nullptr) return false;
    static const char* const k[] = {"cmd_id", "device_id", "vaso_id"};
    for (const char* p : k)
        if (std::strcmp(chave, p) == 0) return true;
    return false;
}

}  // namespace mc
