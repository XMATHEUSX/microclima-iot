#pragma once
// Tipos compartilhados entre os módulos. Sem dependência do Arduino para
// poderem ser usados nos testes nativos.

#include <stdint.h>
#include "config.h"

namespace mc {

// Configuração independente de cada vaso (persistida na NVS).
struct ConfigVaso {
    uint8_t vaso_id = 1;                    // 1..4
    float limite_seco = 35.0f;              // abaixo disso inicia um ciclo de rega (%, relativo)
    float limite_retorno = 55.0f;           // ciclo termina quando a umidade volta a este valor
    uint32_t tempo_maximo_bomba_ms = 5000;  // teto de cada acionamento deste vaso
    bool habilitado = true;
    float vazao_ml_s = 0.0f;                // 0 = não calibrada
    uint16_t cal_seco_mv = 2600;            // leitura com o sensor no ar/solo seco
    uint16_t cal_molhado_mv = 1100;         // leitura com o sensor na água/solo encharcado
};

// Parâmetros comuns a todos os vasos.
struct ConfigGlobal {
    uint32_t pulso_ms = 3000;               // duração nominal de cada pulso (limitada pelo teto do vaso)
    uint32_t estabilizacao_ms = 60000;      // espera para a água se distribuir antes de medir de novo
    uint8_t max_pulsos_ciclo = 5;           // se não recuperar após N pulsos => falha
    uint32_t pausa_falha_ms = 6UL * 3600UL * 1000UL;  // vaso fica bloqueado após falha
    uint32_t intervalo_telemetria_s = 60;   // publicação com MQTT online
    uint32_t intervalo_offline_s = 600;     // gravação de leituras na fila quando offline (~3,5 dias em 900 KiB)
    float reserva_ml = 300.0f;              // volume abaixo da boia, considerado inutilizável
};

enum class TipoEvento : uint8_t {
    BombaAcionada,        // pulso concluído (duração, consumo)
    BombaInterrompida,    // pulso cortado antes do fim (boia, sensor, desabilitado)
    CicloIniciado,
    CicloConcluido,
    FalhaSemResposta,     // N pulsos sem recuperar a umidade
    FalhaLiberada,        // fim da pausa após falha
    SensorFalha,
    SensorRecuperado,
    BoiaBaixa,
    BoiaNormal,
    TesteBomba,           // acionamento manual para calibração de vazão
    ReposicaoAgua,
    VolumeInformado,
    ConfigAlterada,
    ConfigAlteradaRemota,  // parâmetros alterados por comando MQTT (comando/config)
    Inicializacao,
    MqttReconectado,
    RegaManual,           // pulso único pedido por comando MQTT (comando/regar)
};

inline const char* nome_evento(TipoEvento t) {
    switch (t) {
        case TipoEvento::BombaAcionada: return "bomba_acionada";
        case TipoEvento::BombaInterrompida: return "bomba_interrompida";
        case TipoEvento::CicloIniciado: return "ciclo_iniciado";
        case TipoEvento::CicloConcluido: return "ciclo_concluido";
        case TipoEvento::FalhaSemResposta: return "falha_sem_resposta";
        case TipoEvento::FalhaLiberada: return "falha_liberada";
        case TipoEvento::SensorFalha: return "sensor_falha";
        case TipoEvento::SensorRecuperado: return "sensor_recuperado";
        case TipoEvento::BoiaBaixa: return "boia_baixa";
        case TipoEvento::BoiaNormal: return "boia_normal";
        case TipoEvento::TesteBomba: return "teste_bomba";
        case TipoEvento::ReposicaoAgua: return "reposicao_agua";
        case TipoEvento::VolumeInformado: return "volume_informado";
        case TipoEvento::ConfigAlterada: return "config_alterada";
        case TipoEvento::ConfigAlteradaRemota: return "config_alterada_remota";
        case TipoEvento::Inicializacao: return "inicializacao";
        case TipoEvento::MqttReconectado: return "mqtt_reconectado";
        case TipoEvento::RegaManual: return "rega_manual";
    }
    return "desconhecido";
}

// Evento gerado pela lógica de controle. vaso_id = 0 quando não se aplica.
struct Evento {
    TipoEvento tipo = TipoEvento::Inicializacao;
    uint8_t vaso_id = 0;
    uint32_t duracao_ms = 0;
    float umidade = -1.0f;        // < 0 = não informado
    float vazao_ml_s = 0.0f;
    float consumo_ml = -1.0f;     // < 0 = não informado
    uint8_t pulsos = 0;           // ciclo_concluido / falha_sem_resposta
    float volume_ml = -1.0f;      // reposicao_agua / volume_informado
    int64_t ts_ms = 0;            // horário UTC em ms; 0 = relógio ainda inválido na criação
    uint32_t millis_criacao = 0;  // permite corrigir ts_ms quando o relógio ficar válido
};

}  // namespace mc
