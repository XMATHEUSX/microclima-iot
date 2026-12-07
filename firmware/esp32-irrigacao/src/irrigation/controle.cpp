#include "controle.h"

#include <Arduino.h>
#include <esp_task_wdt.h>
#include <cmath>
#include "app_state.h"
#include "bombas.h"
#include "irrigation_logic.h"
#include "rega_manual.h"
#include "autonomy/autonomy_calc.h"
#include "rtc/relogio.h"
#include "sensors/sensores.h"
#include "sensors/soil_calc.h"

namespace mc {
namespace controle {

namespace {

struct TesteEmAndamento {
    bool ativo = false;
    uint8_t idx = 0;
    uint32_t inicio = 0;
    uint32_t duracao = 0;
    bool manual = false;          // true = rega manual (comando/regar); false = teste da página
    float umidade_inicio = NAN;   // só rega manual: leitura que justificou o pulso
};

void registrar_consumo(uint32_t duracao_ms, float vazao) {
    Trava t;
    Autonomia a(g_estado.autonomia);
    a.registrar_acionamento(duracao_ms, vazao);
    g_estado.autonomia_alterada = true;
}

void tarefa(void*) {
    esp_task_wdt_add(nullptr);  // reinicia o ESP32 se esta tarefa travar

    ControladorIrrigacao ctl(NUM_VASOS);
    Debounce boia(BOIA_DEBOUNCE_MS, true);  // começa em "baixo": bombas bloqueadas até confirmar
    ConfigVaso cfg[MAX_VASOS];
    ConfigGlobal g;
    float umidade[MAX_VASOS];
    uint16_t mv[MAX_VASOS] = {0};
    int8_t sensor_ok_ant[MAX_VASOS];
    for (uint8_t i = 0; i < MAX_VASOS; ++i) { umidade[i] = NAN; sensor_ok_ant[i] = -1; }
    ValidadeSensor validade[MAX_VASOS];

    TesteEmAndamento teste;
    // Rega manual: instante da última de cada vaso (intervalo mínimo por vaso).
    bool manual_ja[MAX_VASOS] = {false};
    uint32_t manual_quando[MAX_VASOS] = {0};
    uint32_t ultima_leitura = 0;
    bool primeira_leitura = true;
    TickType_t proximo = xTaskGetTickCount();

    for (;;) {
        esp_task_wdt_reset();
        const uint32_t agora = millis();

        {   // cópia local da configuração
            Trava t;
            for (uint8_t i = 0; i < NUM_VASOS; ++i) cfg[i] = g_estado.vasos[i];
            g = g_estado.global;
        }

        // --- Boia -----------------------------------------------------------
        if (boia.atualizar(sensores::boia_baixa_bruto(), agora)) {
            Evento e;
            e.tipo = boia.estado() ? TipoEvento::BoiaBaixa : TipoEvento::BoiaNormal;
            emitir_evento(e);
        }
        const bool boia_baixa = boia.estado();
        if (boia_baixa && bombas::ativa() >= 0) bombas::desligar_todas();  // corte imediato

        // --- Sensores de umidade ---------------------------------------------
        if (primeira_leitura || (uint32_t)(agora - ultima_leitura) >= PERIODO_LEITURA_SENSOR_MS) {
            primeira_leitura = false;
            ultima_leitura = agora;
            for (uint8_t i = 0; i < NUM_VASOS; ++i) {
                mv[i] = sensores::ler_umidade_mv(i);
                const bool eletricamente_ok = validade[i].atualizar(mv[i]);  // com histerese
                const LeituraSolo l = converter_leitura(mv[i], cfg[i].cal_seco_mv, cfg[i].cal_molhado_mv);
                const bool valida = eletricamente_ok && l.valida;
                umidade[i] = valida ? l.umidade : NAN;
                const int8_t ok = valida ? 1 : 0;
                // Vaso desabilitado (canal sem sensor) não gera eventos de sensor:
                // o pino flutua e encheria o Grafana de falha/recuperado. Ao
                // habilitar, o estado volta a "desconhecido" e não dispara alarme falso.
                if (!cfg[i].habilitado) { sensor_ok_ant[i] = -1; continue; }
                if (ok != sensor_ok_ant[i] && !(sensor_ok_ant[i] == -1 && ok == 1)) {
                    Evento e;
                    e.tipo = ok ? TipoEvento::SensorRecuperado : TipoEvento::SensorFalha;
                    e.vaso_id = i + 1;
                    e.umidade = ok ? l.umidade : -1.0f;
                    emitir_evento(e);
                }
                sensor_ok_ant[i] = ok;
            }
        }

        // --- Comandos vindos da rede -------------------------------------------
        // Esquece a rega manual antiga assim que o intervalo passa: mantém a
        // conta de tempo correta mesmo com o millis() dando a volta.
        for (uint8_t i = 0; i < NUM_VASOS; ++i)
            if (manual_ja[i] && (uint32_t)(agora - manual_quando[i]) >= REGA_MANUAL_INTERVALO_MS) manual_ja[i] = false;

        Comando cmd;
        if (xQueuePeek(g_fila_comandos, &cmd, 0) == pdTRUE) {
            const bool livre = !teste.ativo && ctl.bomba_ativa() < 0 && bombas::ativa() < 0;
            if (cmd.tipo == Comando::Tipo::RegaManual) {
                // Rega manual (comando/regar): sai da fila na hora, mesmo com a
                // bomba ocupada, porque a resposta nesse caso é a recusa. A
                // decisão é tomada AQUI, com a boia e a leitura deste instante.
                xQueueReceive(g_fila_comandos, &cmd, 0);
                const uint8_t i = cmd.vaso_idx;
                ContextoRegaManual c;
                c.vaso_idx = i;
                c.num_vasos = NUM_VASOS;
                c.boia_baixa = boia_baixa;
                c.bomba_ocupada = !livre;
                if (i < NUM_VASOS) {
                    c.habilitado = cfg[i].habilitado;
                    c.umidade = umidade[i];
                    c.limite_retorno = cfg[i].limite_retorno;
                    c.estado = ctl.estado(i);
                    c.ja_regou_manual = manual_ja[i];
                    c.ms_desde_ultima = (uint32_t)(agora - manual_quando[i]);
                }
                ResultadoComando r;
                r.seq = cmd.seq;
                r.motivo = avaliar_rega_manual(c);
                // Pedido que ficou preso na fila (atrás de um teste de bomba, por
                // exemplo) não vale mais: rega atrasada seria uma surpresa.
                if ((uint32_t)(agora - cmd.criado_ms) >= REGA_MANUAL_VALIDADE_MS) r.motivo = MotivoRecusa::SemResposta;
                r.umidade = c.umidade;
                if (r.motivo == MotivoRecusa::Nenhum) {
                    const uint32_t dur = duracao_rega_manual(cfg[i], g);  // nunca vem do pedido
                    if (dur > 0 && bombas::ligar(i, dur)) {
                        teste = {true, i, agora, dur, true, umidade[i]};
                        manual_ja[i] = true;
                        manual_quando[i] = agora;
                        r.duracao_ms = dur;
                    } else {
                        r.motivo = MotivoRecusa::BombaOcupada;
                    }
                }
                xQueueSend(g_fila_resultados, &r, 0);
            } else if (livre) {
                // Teste manual de bomba (calibração de vazão, pela página local).
                xQueueReceive(g_fila_comandos, &cmd, 0);
                if (cmd.tipo == Comando::Tipo::TesteBomba && !boia_baixa && cmd.vaso_idx < NUM_VASOS) {
                    uint32_t dur = cmd.duracao_ms;
                    if (dur > cfg[cmd.vaso_idx].tempo_maximo_bomba_ms) dur = cfg[cmd.vaso_idx].tempo_maximo_bomba_ms;
                    if (bombas::ligar(cmd.vaso_idx, dur)) {
                        teste = {true, cmd.vaso_idx, agora, dur, false, NAN};
                    }
                }
            }
        }

        if (teste.ativo) {
            const uint32_t decorrido = agora - teste.inicio;
            const bool acabou = decorrido >= teste.duracao;
            if (acabou || boia_baixa) {
                bombas::desligar_todas();
                const uint32_t dur = acabou ? teste.duracao : decorrido;
                const float vazao = cfg[teste.idx].vazao_ml_s;
                registrar_consumo(dur, vazao);
                Evento e;
                e.tipo = teste.manual ? TipoEvento::RegaManual : TipoEvento::TesteBomba;
                if (teste.manual) e.umidade = teste.umidade_inicio;
                e.vaso_id = teste.idx + 1;
                e.duracao_ms = dur;
                e.vazao_ml_s = vazao;
                e.consumo_ml = vazao > 0 ? vazao * dur / 1000.0f : -1.0f;
                emitir_evento(e);
                teste.ativo = false;
            }
        } else {
            // --- Decisão de rega ---------------------------------------------
            EntradasControle in;
            // Aquecimento: logo depois de ligar, o sensor capacitivo ainda está
            // estabilizando e a primeira leitura pode sair "seca". Até
            // AQUECIMENTO_SENSOR_MS a decisão automática enxerga leitura inválida
            // (nunca inicia rega); página, MQTT e rega manual veem a leitura real.
            const bool aquecendo = agora < AQUECIMENTO_SENSOR_MS;
            for (uint8_t i = 0; i < MAX_VASOS; ++i) in.umidade[i] = (i < NUM_VASOS && !aquecendo) ? umidade[i] : NAN;
            in.boia_baixa = boia_baixa;
            const SaidaControle s = ctl.passo(agora, in, cfg, g);

            if (s.bomba_iniciada_agora) {
                bombas::ligar((uint8_t)s.bomba_ligada, s.duracao_alvo_ms);
            } else if (s.bomba_ligada < 0 && bombas::ativa() >= 0) {
                bombas::desligar_todas();
            }

            for (uint8_t k = 0; k < s.n_eventos; ++k) {
                const Evento& e = s.eventos[k];
                if (e.tipo == TipoEvento::BombaAcionada || e.tipo == TipoEvento::BombaInterrompida)
                    registrar_consumo(e.duracao_ms, e.vazao_ml_s);
                emitir_evento(e);
            }
        }

        // --- Estado compartilhado + virada de dia da autonomia ----------------
        {
            Trava t;
            for (uint8_t i = 0; i < NUM_VASOS; ++i) {
                g_estado.leitura[i].mv = mv[i];
                g_estado.leitura[i].umidade = umidade[i];
                g_estado.leitura[i].valida = !std::isnan(umidade[i]);
                g_estado.leitura[i].estado = ctl.estado(i);
            }
            g_estado.boia_baixa = boia_baixa;
            g_estado.bomba_ativa = bombas::ativa();
            g_estado.teste_bomba_ativo = teste.ativo;
            Autonomia a(g_estado.autonomia);
            if (a.atualizar_dia(relogio::dia_utc())) g_estado.autonomia_alterada = true;
        }

        vTaskDelayUntil(&proximo, pdMS_TO_TICKS(PERIODO_CONTROLE_MS));
    }
}

}  // namespace

void iniciar_tarefa() {
    // Núcleo 1, prioridade 5 (acima do loop do Arduino, que é 1).
    xTaskCreatePinnedToCore(tarefa, "controle", 6144, nullptr, 5, nullptr, 1);
}

}  // namespace controle
}  // namespace mc
