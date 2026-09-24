#pragma once
// Validação dos parâmetros antes de gravar na NVS (lógica pura, testável).
// A página web faz a mesma checagem no navegador, mas o firmware é quem decide.

#include <stdint.h>
#include <cmath>
#include <cstdio>
#include "config.h"
#include "tipos.h"

namespace mc {

struct ErroValidacao {
    char msg[96] = {0};
    bool ok() const { return msg[0] == '\0'; }
};

inline bool faixa(float v, float min, float max) { return !std::isnan(v) && v >= min && v <= max; }

inline ErroValidacao validar_vaso(const ConfigVaso& c) {
    ErroValidacao e;
    const int id = c.vaso_id;
    if (c.vaso_id < 1 || c.vaso_id > MAX_VASOS)
        snprintf(e.msg, sizeof e.msg, "vaso_id deve estar entre 1 e %d", MAX_VASOS);
    else if (!faixa(c.limite_seco, 0.0f, 95.0f))
        snprintf(e.msg, sizeof e.msg, "vaso %d: limite_seco deve estar entre 0 e 95", id);
    else if (!faixa(c.limite_retorno, 0.0f, 100.0f))
        snprintf(e.msg, sizeof e.msg, "vaso %d: limite_retorno deve estar entre 0 e 100", id);
    else if (c.limite_retorno < c.limite_seco + 5.0f)
        snprintf(e.msg, sizeof e.msg, "vaso %d: limite_retorno deve ser ao menos 5 acima do limite_seco", id);
    else if (c.tempo_maximo_bomba_ms < 500 || c.tempo_maximo_bomba_ms > TEMPO_BOMBA_ABSOLUTO_MAX_MS)
        snprintf(e.msg, sizeof e.msg, "vaso %d: tempo_maximo_bomba_ms deve estar entre 500 e %lu", id,
                 (unsigned long)TEMPO_BOMBA_ABSOLUTO_MAX_MS);
    else if (!faixa(c.vazao_ml_s, 0.0f, 100.0f))
        snprintf(e.msg, sizeof e.msg, "vaso %d: vazao_ml_s deve estar entre 0 e 100", id);
    else if (c.cal_seco_mv > 3300 || c.cal_molhado_mv > 3300 || c.cal_seco_mv < c.cal_molhado_mv + 200)
        snprintf(e.msg, sizeof e.msg, "vaso %d: calibracao invalida (seco deve ser >= molhado + 200 mV)", id);
    return e;
}

inline ErroValidacao validar_global(const ConfigGlobal& g) {
    ErroValidacao e;
    if (g.pulso_ms < 200 || g.pulso_ms > TEMPO_BOMBA_ABSOLUTO_MAX_MS)
        snprintf(e.msg, sizeof e.msg, "pulso_ms deve estar entre 200 e %lu", (unsigned long)TEMPO_BOMBA_ABSOLUTO_MAX_MS);
    else if (g.estabilizacao_ms < 10000 || g.estabilizacao_ms > 3600000UL)
        snprintf(e.msg, sizeof e.msg, "estabilizacao_ms deve estar entre 10000 e 3600000");
    else if (g.max_pulsos_ciclo < 1 || g.max_pulsos_ciclo > 20)
        snprintf(e.msg, sizeof e.msg, "max_pulsos_ciclo deve estar entre 1 e 20");
    else if (g.pausa_falha_ms < 60000UL || g.pausa_falha_ms > 7UL * 24UL * 3600000UL)
        snprintf(e.msg, sizeof e.msg, "pausa_falha_ms deve estar entre 1 minuto e 7 dias");
    else if (g.intervalo_telemetria_s < 10 || g.intervalo_telemetria_s > 3600)
        snprintf(e.msg, sizeof e.msg, "intervalo_telemetria_s deve estar entre 10 e 3600");
    else if (g.intervalo_offline_s < 60 || g.intervalo_offline_s > 3600)
        snprintf(e.msg, sizeof e.msg, "intervalo_offline_s deve estar entre 60 e 3600");
    else if (!faixa(g.reserva_ml, 0.0f, 50000.0f))
        snprintf(e.msg, sizeof e.msg, "reserva_ml deve estar entre 0 e 50000");
    return e;
}

inline ErroValidacao validar_volume(float ml) {
    ErroValidacao e;
    if (!faixa(ml, 0.0f, 100000.0f)) snprintf(e.msg, sizeof e.msg, "volume deve estar entre 0 e 100000 mL");
    return e;
}

}  // namespace mc
