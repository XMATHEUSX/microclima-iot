#include "autonomia.h"
#include "armazenamento.h"

namespace {
    float volumeMl = 0.0f;
    float consumoDiaMl = 0.0f;        // média exponencial (persistida)
    float consumoParcialMl = 0.0f;    // acumulado do dia atual
    uint32_t inicioDiaEpoch = 0;
    constexpr uint32_t UM_DIA = 86400;
    constexpr float ALFA = 0.3f;      // peso do dia mais recente na média
}

namespace Autonomia {

void iniciar() {
    volumeMl = Armazenamento::carregarVolumeMl();
    consumoDiaMl = Armazenamento::carregarConsumoDiarioMl();
}

void definirVolumeInicial(float ml) { volumeMl = max(0.0f, ml); Armazenamento::salvarVolumeMl(volumeMl); }
void registrarReposicao(float ml)   { volumeMl += max(0.0f, ml); Armazenamento::salvarVolumeMl(volumeMl); }

void registrarConsumo(float ml) {
    volumeMl = max(0.0f, volumeMl - ml);
    consumoParcialMl += ml;
    Armazenamento::salvarVolumeMl(volumeMl);
}

void atualizar(uint32_t epochAgora) {
    if (inicioDiaEpoch == 0) { inicioDiaEpoch = epochAgora; return; }
    if (epochAgora - inicioDiaEpoch >= UM_DIA) {
        // Fecha o dia: média exponencial suaviza dias atípicos (chuva, calor)
        consumoDiaMl = (consumoDiaMl <= 0.0f) ? consumoParcialMl
                                              : ALFA * consumoParcialMl + (1.0f - ALFA) * consumoDiaMl;
        Armazenamento::salvarConsumoDiarioMl(consumoDiaMl);
        consumoParcialMl = 0.0f;
        inicioDiaEpoch = epochAgora;
    }
}

float volumeRestanteMl() { return volumeMl; }
float consumoDiarioMl()  { return consumoDiaMl; }
float diasRestantes() {
    if (consumoDiaMl <= 0.0f) return -1.0f;
    return volumeMl / consumoDiaMl;
}

}
