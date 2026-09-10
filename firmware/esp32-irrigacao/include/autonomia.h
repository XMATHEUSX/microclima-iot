#pragma once
#include <Arduino.h>

// Estimativa de autonomia do reservatório.
//   volume_restante = volume_inicial + reposições − Σ (tempo_bomba × vazão)
//   dias_restantes  = volume_restante ÷ consumo_diario (média exponencial)
namespace Autonomia {
    void iniciar();
    void definirVolumeInicial(float ml);   // usuário informa ao encher
    void registrarReposicao(float ml);     // usuário informa ao repor
    void registrarConsumo(float ml);       // chamado a cada pulso de bomba
    void atualizar(uint32_t epochAgora);   // chamar no loop (fecha o dia)
    float volumeRestanteMl();
    float consumoDiarioMl();
    float diasRestantes();                 // < 0 = sem histórico suficiente
}
