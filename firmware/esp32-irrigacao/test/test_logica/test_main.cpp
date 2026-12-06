// Testes da lógica pura (rodam no PC): pio test -e native
#include <unity.h>
#include <cmath>
#include <cstring>
#include "sensors/soil_calc.h"
#include "sensors/ambiente_calc.h"
#include "irrigation/irrigation_logic.h"
#include "autonomy/autonomy_calc.h"
#include "storage/validacao.h"
#include "irrigation/rega_manual.h"

using namespace mc;

static ConfigVaso cfg[MAX_VASOS];
static ConfigGlobal g;

static EntradasControle entradas(float u0, float u1 = 60, float u2 = 60, float u3 = 60, bool boia_baixa = false) {
    EntradasControle in;
    in.umidade[0] = u0; in.umidade[1] = u1; in.umidade[2] = u2; in.umidade[3] = u3;
    in.boia_baixa = boia_baixa;
    return in;
}

static bool tem_evento(const SaidaControle& s, TipoEvento t, uint8_t vaso = 0) {
    for (uint8_t i = 0; i < s.n_eventos; ++i)
        if (s.eventos[i].tipo == t && (vaso == 0 || s.eventos[i].vaso_id == vaso)) return true;
    return false;
}

void setUp() {
    for (uint8_t i = 0; i < MAX_VASOS; ++i) {
        cfg[i] = ConfigVaso{};
        cfg[i].vaso_id = i + 1;
        cfg[i].vazao_ml_s = 8.5f;
    }
    g = ConfigGlobal{};
    g.pulso_ms = 3000;
    g.estabilizacao_ms = 60000;
    g.max_pulsos_ciclo = 3;
}
void tearDown() {}

// ---------------- sensor ----------------
void test_conversao_limites() {
    TEST_ASSERT_EQUAL_FLOAT(0.0f, converter_leitura(2600, 2600, 1100).umidade);
    TEST_ASSERT_EQUAL_FLOAT(100.0f, converter_leitura(1100, 2600, 1100).umidade);
    TEST_ASSERT_EQUAL_FLOAT(50.0f, converter_leitura(1850, 2600, 1100).umidade);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, converter_leitura(2900, 2600, 1100).umidade);  // mais seco que o ar: satura
}
void test_conversao_sensor_desconectado() {
    TEST_ASSERT_FALSE(converter_leitura(40, 2600, 1100).valida);
    TEST_ASSERT_FALSE(converter_leitura(3290, 2600, 1100).valida);
    TEST_ASSERT_TRUE(std::isnan(converter_leitura(40, 2600, 1100).umidade));
}
void test_conversao_calibracao_invalida() {
    TEST_ASSERT_FALSE(converter_leitura(1500, 1200, 1100).valida);
}
void test_mediana_ignora_picos() {
    uint16_t a[] = {1500, 1510, 3300, 1490, 0, 1505, 1502};
    TEST_ASSERT_EQUAL_UINT16(1502, mediana(a, 7));
}
void test_debounce_boia() {
    Debounce d(2000, true);  // começa "baixo" por segurança
    TEST_ASSERT_TRUE(d.estado());
    d.atualizar(false, 0);
    TEST_ASSERT_FALSE(d.atualizar(false, 1999));
    TEST_ASSERT_TRUE(d.estado());
    TEST_ASSERT_TRUE(d.atualizar(false, 2000));
    TEST_ASSERT_FALSE(d.estado());
    d.atualizar(true, 2100);   // oscilação curta não muda o estado
    d.atualizar(false, 2200);
    d.atualizar(false, 5000);
    TEST_ASSERT_FALSE(d.estado());
}

// ---------------- irrigação ----------------
void test_nao_rega_com_umidade_ok() {
    ControladorIrrigacao c(4);
    auto s = c.passo(0, entradas(60), cfg, g);
    TEST_ASSERT_EQUAL_INT8(-1, s.bomba_ligada);
}
void test_liga_somente_bomba_do_vaso_seco() {
    ControladorIrrigacao c(4);
    auto s = c.passo(0, entradas(60, 20, 60, 60), cfg, g);
    TEST_ASSERT_EQUAL_INT8(1, s.bomba_ligada);
    TEST_ASSERT_TRUE(s.bomba_iniciada_agora);
    TEST_ASSERT_EQUAL_UINT32(3000, s.duracao_alvo_ms);
    TEST_ASSERT_TRUE(tem_evento(s, TipoEvento::CicloIniciado, 2));
}
void test_respeita_tempo_maximo_do_vaso() {
    cfg[0].tempo_maximo_bomba_ms = 1200;
    ControladorIrrigacao c(4);
    auto s = c.passo(0, entradas(10), cfg, g);
    TEST_ASSERT_EQUAL_UINT32(1200, s.duracao_alvo_ms);
    s = c.passo(1000, entradas(10), cfg, g);
    TEST_ASSERT_EQUAL_INT8(0, s.bomba_ligada);
    s = c.passo(1200, entradas(10), cfg, g);
    TEST_ASSERT_EQUAL_INT8(-1, s.bomba_ligada);
    TEST_ASSERT_TRUE(tem_evento(s, TipoEvento::BombaAcionada, 1));
    TEST_ASSERT_EQUAL_UINT32(1200, s.eventos[0].duracao_ms);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 10.2f, s.eventos[0].consumo_ml);  // 8.5 mL/s * 1.2 s
}
void test_uma_bomba_por_vez() {
    ControladorIrrigacao c(4);
    auto s = c.passo(0, entradas(10, 10, 10, 10), cfg, g);
    TEST_ASSERT_EQUAL_INT8(0, s.bomba_ligada);
    for (uint32_t t = 200; t < 3000; t += 200) {
        s = c.passo(t, entradas(10, 10, 10, 10), cfg, g);
        TEST_ASSERT_EQUAL_INT8(0, s.bomba_ligada);
    }
    s = c.passo(3000, entradas(10, 10, 10, 10), cfg, g);  // termina vaso 1 e passa para o vaso 2
    TEST_ASSERT_EQUAL_INT8(1, s.bomba_ligada);
    TEST_ASSERT_EQUAL(EstadoVaso::Estabilizando, c.estado(0));
    TEST_ASSERT_EQUAL(EstadoVaso::Pendente, c.estado(2));
}
void test_boia_baixa_bloqueia_e_interrompe() {
    ControladorIrrigacao c(4);
    auto s = c.passo(0, entradas(10, 60, 60, 60, true), cfg, g);
    TEST_ASSERT_EQUAL_INT8(-1, s.bomba_ligada);
    s = c.passo(200, entradas(10), cfg, g);
    TEST_ASSERT_EQUAL_INT8(0, s.bomba_ligada);
    s = c.passo(1000, entradas(10, 60, 60, 60, true), cfg, g);
    TEST_ASSERT_EQUAL_INT8(-1, s.bomba_ligada);
    TEST_ASSERT_TRUE(tem_evento(s, TipoEvento::BombaInterrompida, 1));
    TEST_ASSERT_EQUAL_UINT32(800, s.eventos[0].duracao_ms);
}
void test_histerese_e_ciclo_concluido() {
    ControladorIrrigacao c(1);
    c.passo(0, entradas(30), cfg, g);           // < 35: rega
    c.passo(3000, entradas(40), cfg, g);        // fim do pulso
    auto s = c.passo(30000, entradas(45), cfg, g);
    TEST_ASSERT_EQUAL_INT8(-1, s.bomba_ligada);  // ainda estabilizando
    s = c.passo(63000, entradas(50), cfg, g);    // 50 < 55 (retorno): novo pulso mesmo acima do limite seco
    TEST_ASSERT_EQUAL_INT8(0, s.bomba_ligada);
    c.passo(66000, entradas(56), cfg, g);
    s = c.passo(126000, entradas(56), cfg, g);
    TEST_ASSERT_TRUE(tem_evento(s, TipoEvento::CicloConcluido, 1));
    TEST_ASSERT_EQUAL(EstadoVaso::Ocioso, c.estado(0));
}
void test_falha_sem_resposta_bloqueia_vaso() {
    ControladorIrrigacao c(1);
    uint32_t t = 0;
    SaidaControle s;
    for (int pulso = 0; pulso < 3; ++pulso) {
        s = c.passo(t, entradas(10), cfg, g);
        TEST_ASSERT_EQUAL_INT8(0, s.bomba_ligada);
        t += 3000; c.passo(t, entradas(10), cfg, g);
        t += 60000; s = c.passo(t, entradas(10), cfg, g);
    }
    TEST_ASSERT_TRUE(tem_evento(s, TipoEvento::FalhaSemResposta, 1));
    TEST_ASSERT_EQUAL(EstadoVaso::Falha, c.estado(0));
    s = c.passo(t + 1000, entradas(10), cfg, g);
    TEST_ASSERT_EQUAL_INT8(-1, s.bomba_ligada);
    s = c.passo(t + g.pausa_falha_ms, entradas(10), cfg, g);
    TEST_ASSERT_TRUE(tem_evento(s, TipoEvento::FalhaLiberada, 1));
}
void test_sensor_invalido_nao_rega() {
    ControladorIrrigacao c(1);
    auto s = c.passo(0, entradas(NAN), cfg, g);
    TEST_ASSERT_EQUAL_INT8(-1, s.bomba_ligada);
    s = c.passo(200, entradas(10), cfg, g);
    TEST_ASSERT_EQUAL_INT8(0, s.bomba_ligada);
    s = c.passo(400, entradas(NAN), cfg, g);     // sensor caiu durante a rega
    TEST_ASSERT_EQUAL_INT8(-1, s.bomba_ligada);
    TEST_ASSERT_TRUE(tem_evento(s, TipoEvento::BombaInterrompida, 1));
}
void test_vaso_desabilitado() {
    cfg[0].habilitado = false;
    ControladorIrrigacao c(1);
    auto s = c.passo(0, entradas(5), cfg, g);
    TEST_ASSERT_EQUAL_INT8(-1, s.bomba_ligada);
    TEST_ASSERT_EQUAL(EstadoVaso::Desabilitado, c.estado(0));
}
void test_millis_overflow() {
    ControladorIrrigacao c(1);
    const uint32_t t0 = 0xFFFFFF00u;
    c.passo(t0, entradas(10), cfg, g);
    auto s = c.passo(t0 + 1000, entradas(10), cfg, g);  // passa por zero
    TEST_ASSERT_EQUAL_INT8(0, s.bomba_ligada);
    s = c.passo(t0 + 3000, entradas(10), cfg, g);
    TEST_ASSERT_EQUAL_INT8(-1, s.bomba_ligada);
}

// ---------------- autonomia ----------------
void test_autonomia_sem_volume() {
    DadosAutonomia d; Autonomia a(d);
    auto r = a.calcular(0, false, true);
    TEST_ASSERT_FALSE(r.disponivel);
}
void test_autonomia_historico_curto() {
    DadosAutonomia d; Autonomia a(d);
    a.informar_volume(5000);
    a.atualizar_dia(100);
    a.registrar_acionamento(10000, 10);  // 100 mL
    a.atualizar_dia(101);                // dia 100 era parcial: não entra
    auto r = a.calcular(0, false, true);
    TEST_ASSERT_FALSE(r.disponivel);
    TEST_ASSERT_EQUAL_UINT8(0, r.dias_historico);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 4900.0f, r.agua_util_ml);
}
void test_autonomia_estimativa() {
    DadosAutonomia d; Autonomia a(d);
    a.informar_volume(3000);
    a.atualizar_dia(100);
    a.atualizar_dia(101);                            // 101 completo a partir daqui
    a.registrar_acionamento(20000, 10);              // 200 mL
    a.atualizar_dia(102);
    a.registrar_acionamento(10000, 10);              // 100 mL
    a.atualizar_dia(103);
    auto r = a.calcular(300, false, true);
    TEST_ASSERT_TRUE(r.disponivel);
    TEST_ASSERT_EQUAL_UINT8(2, r.dias_historico);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 150.0f, r.consumo_medio_dia_ml);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 2400.0f, r.agua_util_ml);  // 3000 - 300 - 300 reserva
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 16.0f, r.dias_restantes);
}
void test_autonomia_vazao_nao_calibrada() {
    DadosAutonomia d; Autonomia a(d);
    a.registrar_acionamento(1000, 0);
    TEST_ASSERT_EQUAL_UINT32(1, d.acionamentos_sem_vazao);
    auto r = a.calcular(0, false, false);
    TEST_ASSERT_FALSE(r.disponivel);
}
void test_autonomia_boia_baixa_zera() {
    DadosAutonomia d; Autonomia a(d);
    a.informar_volume(3000);
    auto r = a.calcular(0, true, true);
    TEST_ASSERT_TRUE(r.disponivel);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, r.dias_restantes);
}
void test_autonomia_reposicao() {
    DadosAutonomia d; Autonomia a(d);
    a.informar_volume(2000);
    a.registrar_acionamento(50000, 10);  // 500 mL
    a.registrar_reposicao(1000);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 2500.0f, d.volume_ref_ml);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, d.consumido_ml);
}
void test_autonomia_lacuna_de_dias() {
    DadosAutonomia d; Autonomia a(d);
    a.atualizar_dia(100);
    a.atualizar_dia(101);
    a.atualizar_dia(105);  // aparelho desligado de 102 a 104: dia 101 entra, 105 é parcial
    TEST_ASSERT_EQUAL_UINT8(1, d.n_dias);
    TEST_ASSERT_TRUE(d.dia_atual_parcial);
}

// ---------------- validação ----------------
void test_validacao_vaso() {
    ConfigVaso c; c.vaso_id = 1;
    TEST_ASSERT_TRUE(validar_vaso(c).ok());
    c.limite_retorno = c.limite_seco + 1;
    TEST_ASSERT_FALSE(validar_vaso(c).ok());
    c = ConfigVaso{}; c.tempo_maximo_bomba_ms = 60000;
    TEST_ASSERT_FALSE(validar_vaso(c).ok());
    c = ConfigVaso{}; c.limite_seco = NAN;
    TEST_ASSERT_FALSE(validar_vaso(c).ok());
    c = ConfigVaso{}; c.vaso_id = 5;
    TEST_ASSERT_FALSE(validar_vaso(c).ok());
}
void test_validacao_global() {
    ConfigGlobal gg;
    TEST_ASSERT_TRUE(validar_global(gg).ok());
    gg.estabilizacao_ms = 1000;
    TEST_ASSERT_FALSE(validar_global(gg).ok());
}

// ---------------- sensores ambientais (SHT31 / BH1750) ----------------
void test_sht31_conversao_valida() {
    // 0x6666 = 26214 -> temp ~25.0 °C, crc = 0x93
    // 0x8000 = 32768 -> hum  ~50.0 %,  crc = 0xa2
    uint8_t raw[6] = {0x66, 0x66, 0x93, 0x80, 0x00, 0xa2};
    float t = 0, h = 0;
    TEST_ASSERT_TRUE(converter_sht31(raw, t, h));
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 25.0f, t);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 50.0f, h);
}

void test_sht31_crc_invalido() {
    uint8_t raw[6] = {0x66, 0x66, 0x00, 0x80, 0x00, 0xa2};  // CRC de temperatura incorreto
    float t = 0, h = 0;
    TEST_ASSERT_FALSE(converter_sht31(raw, t, h));
}

void test_bh1750_conversao_valida() {
    uint8_t raw[2] = {0x04, 0xb0};  // 1200 / 1.2 = 1000.0 lux
    float lux = 0;
    TEST_ASSERT_TRUE(converter_bh1750(raw, lux));
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 1000.0f, lux);
}

void test_ambiente_sensores_ausentes() {
    LeituraAmbiente amb = processar_leitura_ambiente(false, nullptr, false, nullptr);
    TEST_ASSERT_FALSE(amb.sht31_ok);
    TEST_ASSERT_FALSE(amb.bh1750_ok);
    TEST_ASSERT_TRUE(std::isnan(amb.temperatura));
    TEST_ASSERT_TRUE(std::isnan(amb.umidade_ar));
    TEST_ASSERT_TRUE(std::isnan(amb.luminosidade));
}

void test_ambiente_apenas_sht31_presente() {
    uint8_t raw[6] = {0x66, 0x66, 0x93, 0x80, 0x00, 0xa2};
    LeituraAmbiente amb = processar_leitura_ambiente(true, raw, false, nullptr);
    TEST_ASSERT_TRUE(amb.sht31_ok);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 25.0f, amb.temperatura);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 50.0f, amb.umidade_ar);
    TEST_ASSERT_FALSE(amb.bh1750_ok);
    TEST_ASSERT_TRUE(std::isnan(amb.luminosidade));
}

void test_ambiente_apenas_bh1750_presente() {
    uint8_t raw[2] = {0x04, 0xb0};
    LeituraAmbiente amb = processar_leitura_ambiente(false, nullptr, true, raw);
    TEST_ASSERT_FALSE(amb.sht31_ok);
    TEST_ASSERT_TRUE(std::isnan(amb.temperatura));
    TEST_ASSERT_TRUE(amb.bh1750_ok);
    TEST_ASSERT_FLOAT_WITHIN(0.1f, 1000.0f, amb.luminosidade);
}

void test_sht31_crc_umidade_invalido() {
    uint8_t raw[6] = {0x66, 0x66, 0x93, 0x80, 0x00, 0x00};  // CRC da umidade incorreto
    float t = 0, h = 0;
    TEST_ASSERT_FALSE(converter_sht31(raw, t, h));
}

void test_sht31_extremos_da_escala() {
    // 0x0000 -> -45 °C / 0 %; 0xFFFF -> 130 °C / 100 % (crc8 de 00 00 = 0x81, de FF FF = 0xAC)
    uint8_t minimo[6] = {0x00, 0x00, 0x81, 0x00, 0x00, 0x81};
    uint8_t maximo[6] = {0xFF, 0xFF, 0xAC, 0xFF, 0xFF, 0xAC};
    float t = 0, h = 0;
    TEST_ASSERT_TRUE(converter_sht31(minimo, t, h));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, -45.0f, t);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, h);
    TEST_ASSERT_TRUE(converter_sht31(maximo, t, h));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 130.0f, t);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 100.0f, h);
}

void test_validade_sensor_histerese() {
    ValidadeSensor v;
    TEST_ASSERT_TRUE(v.atualizar(1800));   // sensor normal
    TEST_ASSERT_FALSE(v.atualizar(140));   // fio solto: cai na hora
    TEST_ASSERT_FALSE(v.atualizar(160));   // dentro da faixa, mas sem margem: continua inválido
    TEST_ASSERT_FALSE(v.atualizar(300));   // 1ª leitura com margem
    TEST_ASSERT_FALSE(v.atualizar(300));   // 2ª
    TEST_ASSERT_TRUE(v.atualizar(300));    // 3ª: recupera
    TEST_ASSERT_FALSE(v.atualizar(3200));  // curto no 3,3 V
    TEST_ASSERT_FALSE(v.atualizar(300));
    TEST_ASSERT_FALSE(v.atualizar(140));   // sequência interrompida zera a contagem
    TEST_ASSERT_FALSE(v.atualizar(300));
    TEST_ASSERT_FALSE(v.atualizar(300));
    TEST_ASSERT_TRUE(v.atualizar(300));
}

void test_validade_sensor_oscilando_no_limite() {
    // Fio rompido flutuando em torno de 150 mV: uma falha, e nenhum vai-e-volta depois.
    ValidadeSensor v;
    int mudancas = 0;
    bool ant = v.valida();
    for (int i = 0; i < 200; ++i) {
        const bool a = v.atualizar(i % 2 ? 140 : 165);
        if (a != ant) ++mudancas;
        ant = a;
    }
    TEST_ASSERT_EQUAL_INT(1, mudancas);
    TEST_ASSERT_FALSE(v.valida());
}

// ---------------------------------------------------------------------------
// Comando remoto (MQTT): lista de campos permitidos e guarda antes/depois
// ---------------------------------------------------------------------------
void test_remoto_campos_permitidos() {
    TEST_ASSERT_TRUE(campo_remoto_vaso_permitido("vaso_id"));
    TEST_ASSERT_TRUE(campo_remoto_vaso_permitido("limite_seco"));
    TEST_ASSERT_TRUE(campo_remoto_vaso_permitido("limite_retorno"));
    TEST_ASSERT_TRUE(campo_remoto_vaso_permitido("tempo_maximo_bomba_ms"));
    TEST_ASSERT_TRUE(campo_remoto_vaso_permitido("habilitado"));
    TEST_ASSERT_TRUE(campo_remoto_global_permitido("pulso_ms"));
    TEST_ASSERT_TRUE(campo_remoto_global_permitido("intervalo_telemetria_s"));
    TEST_ASSERT_TRUE(campo_remoto_raiz_permitido("cmd_id"));
    TEST_ASSERT_TRUE(campo_remoto_raiz_permitido("vasos"));
    TEST_ASSERT_TRUE(campo_remoto_raiz_permitido("global"));
}

void test_remoto_campos_so_locais_recusados() {
    // Calibração, vazão e reserva dependem de medição ao lado do equipamento.
    TEST_ASSERT_FALSE(campo_remoto_vaso_permitido("cal_seco_mv"));
    TEST_ASSERT_FALSE(campo_remoto_vaso_permitido("cal_molhado_mv"));
    TEST_ASSERT_FALSE(campo_remoto_vaso_permitido("vazao_ml_s"));
    TEST_ASSERT_FALSE(campo_remoto_global_permitido("reserva_ml"));
    // Nada que acione bomba, mexa em rede ou informe volume existe no canal.
    TEST_ASSERT_FALSE(campo_remoto_raiz_permitido("bomba"));
    TEST_ASSERT_FALSE(campo_remoto_raiz_permitido("teste_bomba"));
    TEST_ASSERT_FALSE(campo_remoto_raiz_permitido("rede"));
    TEST_ASSERT_FALSE(campo_remoto_raiz_permitido("volume_ml"));
    TEST_ASSERT_FALSE(campo_remoto_vaso_permitido("duracao_ms"));
    // Comparação exata: sem prefixo, sem diferença de caixa, sem ponteiro nulo.
    TEST_ASSERT_FALSE(campo_remoto_vaso_permitido("limite"));
    TEST_ASSERT_FALSE(campo_remoto_vaso_permitido("Limite_Seco"));
    TEST_ASSERT_FALSE(campo_remoto_vaso_permitido("limite_seco "));
    TEST_ASSERT_FALSE(campo_remoto_vaso_permitido(""));
    TEST_ASSERT_FALSE(campo_remoto_vaso_permitido(nullptr));
}

void test_remoto_cmd_id() {
    TEST_ASSERT_TRUE(cmd_id_valido("a"));
    TEST_ASSERT_TRUE(cmd_id_valido("cfg-1794503058_Ab"));
    TEST_ASSERT_TRUE(cmd_id_valido("0123456789012345678901234567890123456789"));    // 40
    TEST_ASSERT_FALSE(cmd_id_valido("01234567890123456789012345678901234567890"));  // 41
    TEST_ASSERT_FALSE(cmd_id_valido(""));
    TEST_ASSERT_FALSE(cmd_id_valido(nullptr));
    TEST_ASSERT_FALSE(cmd_id_valido("com espaco"));
    TEST_ASSERT_FALSE(cmd_id_valido("aspas\""));
    TEST_ASSERT_FALSE(cmd_id_valido("quebra\n"));
}

void test_remoto_guarda_vaso() {
    ConfigVaso antes = cfg[0];
    ConfigVaso depois = antes;
    depois.limite_seco = 30;
    depois.limite_retorno = 50;
    depois.tempo_maximo_bomba_ms = 4000;
    depois.habilitado = false;
    TEST_ASSERT_TRUE(validar_alteracao_remota(antes, depois).ok());   // só campos remotos mudaram

    depois = antes; depois.cal_seco_mv = antes.cal_seco_mv + 1;
    TEST_ASSERT_FALSE(validar_alteracao_remota(antes, depois).ok());
    depois = antes; depois.cal_molhado_mv = antes.cal_molhado_mv + 1;
    TEST_ASSERT_FALSE(validar_alteracao_remota(antes, depois).ok());
    depois = antes; depois.vazao_ml_s = antes.vazao_ml_s + 0.1f;
    TEST_ASSERT_FALSE(validar_alteracao_remota(antes, depois).ok());
    depois = antes; depois.vaso_id = 2;
    TEST_ASSERT_FALSE(validar_alteracao_remota(antes, depois).ok());
}

void test_remoto_guarda_global() {
    ConfigGlobal depois = g;
    depois.pulso_ms = 2500;
    depois.estabilizacao_ms = 90000;
    depois.max_pulsos_ciclo = 4;
    depois.pausa_falha_ms = 3600000UL;
    depois.intervalo_telemetria_s = 120;
    depois.intervalo_offline_s = 900;
    TEST_ASSERT_TRUE(validar_alteracao_remota(g, depois).ok());
    depois.reserva_ml = g.reserva_ml + 50;
    TEST_ASSERT_FALSE(validar_alteracao_remota(g, depois).ok());
}

void test_remoto_respeita_tetos_da_validacao_local() {
    // O comando remoto passa pela mesma validar_vaso/validar_global da página:
    // nenhum valor remoto ultrapassa o teto absoluto da bomba.
    ConfigVaso v = cfg[0];
    v.tempo_maximo_bomba_ms = TEMPO_BOMBA_ABSOLUTO_MAX_MS + 1;
    TEST_ASSERT_TRUE(validar_alteracao_remota(cfg[0], v).ok());   // campo permitido...
    TEST_ASSERT_FALSE(validar_vaso(v).ok());                      // ...mas o valor é recusado
    ConfigGlobal gg = g;
    gg.pulso_ms = TEMPO_BOMBA_ABSOLUTO_MAX_MS + 1;
    TEST_ASSERT_FALSE(validar_global(gg).ok());
}

// ---------------- rega manual (comando/regar) ----------------
// Contexto em que a rega manual é aceita; cada teste estraga um item.
static ContextoRegaManual rega_ok() {
    ContextoRegaManual c;
    c.vaso_idx = 0;
    c.num_vasos = 4;
    c.boia_baixa = false;
    c.habilitado = true;
    c.umidade = 40.0f;          // entre o limite seco (35) e o de retorno (55)
    c.limite_retorno = 55.0f;
    c.estado = EstadoVaso::Ocioso;
    c.bomba_ocupada = false;
    c.ja_regou_manual = false;
    c.ms_desde_ultima = 0;
    return c;
}

void test_rega_manual_aceita() {
    TEST_ASSERT_TRUE(avaliar_rega_manual(rega_ok()) == MotivoRecusa::Nenhum);
    // Abaixo do limite seco também vale (o ciclo automático ainda não começou).
    ContextoRegaManual c = rega_ok();
    c.umidade = 10.0f;
    TEST_ASSERT_TRUE(avaliar_rega_manual(c) == MotivoRecusa::Nenhum);
}
void test_rega_manual_padrao_recusa() {
    // Contexto sem preencher (falha de programação) nunca liga bomba.
    TEST_ASSERT_FALSE(avaliar_rega_manual(ContextoRegaManual{}) == MotivoRecusa::Nenhum);
}
void test_rega_manual_vaso_invalido() {
    ContextoRegaManual c = rega_ok();
    c.vaso_idx = 4;
    TEST_ASSERT_TRUE(avaliar_rega_manual(c) == MotivoRecusa::VasoInvalido);
    c.vaso_idx = 1;
    c.num_vasos = 1;  // firmware de um canal
    TEST_ASSERT_TRUE(avaliar_rega_manual(c) == MotivoRecusa::VasoInvalido);
    c.vaso_idx = 200;
    c.num_vasos = 255;  // nunca indexa além de MAX_VASOS
    TEST_ASSERT_TRUE(avaliar_rega_manual(c) == MotivoRecusa::VasoInvalido);
}
void test_rega_manual_boia_baixa() {
    ContextoRegaManual c = rega_ok();
    c.boia_baixa = true;
    TEST_ASSERT_TRUE(avaliar_rega_manual(c) == MotivoRecusa::BoiaBaixa);
}
void test_rega_manual_vaso_desabilitado() {
    ContextoRegaManual c = rega_ok();
    c.habilitado = false;
    TEST_ASSERT_TRUE(avaliar_rega_manual(c) == MotivoRecusa::VasoDesabilitado);
    c = rega_ok();
    c.estado = EstadoVaso::Desabilitado;
    TEST_ASSERT_TRUE(avaliar_rega_manual(c) == MotivoRecusa::VasoDesabilitado);
}
void test_rega_manual_sensor_invalido() {
    ContextoRegaManual c = rega_ok();
    c.umidade = NAN;
    TEST_ASSERT_TRUE(avaliar_rega_manual(c) == MotivoRecusa::SensorInvalido);
}
void test_rega_manual_vaso_em_falha() {
    ContextoRegaManual c = rega_ok();
    c.estado = EstadoVaso::Falha;
    TEST_ASSERT_TRUE(avaliar_rega_manual(c) == MotivoRecusa::VasoEmFalha);
}
void test_rega_manual_umidade_suficiente() {
    ContextoRegaManual c = rega_ok();
    c.umidade = 55.0f;  // exatamente no limite de retorno: já recusa
    TEST_ASSERT_TRUE(avaliar_rega_manual(c) == MotivoRecusa::UmidadeSuficiente);
    c.umidade = 80.0f;
    TEST_ASSERT_TRUE(avaliar_rega_manual(c) == MotivoRecusa::UmidadeSuficiente);
    c.umidade = 54.9f;
    TEST_ASSERT_TRUE(avaliar_rega_manual(c) == MotivoRecusa::Nenhum);
}
void test_rega_manual_bomba_ocupada() {
    ContextoRegaManual c = rega_ok();
    c.bomba_ocupada = true;
    TEST_ASSERT_TRUE(avaliar_rega_manual(c) == MotivoRecusa::BombaOcupada);
}
void test_rega_manual_vaso_em_ciclo() {
    const EstadoVaso em_ciclo[] = {EstadoVaso::Pendente, EstadoVaso::Regando, EstadoVaso::Estabilizando};
    for (EstadoVaso e : em_ciclo) {
        ContextoRegaManual c = rega_ok();
        c.estado = e;
        TEST_ASSERT_TRUE(avaliar_rega_manual(c) == MotivoRecusa::VasoEmCiclo);
        c.bomba_ocupada = true;  // o próprio vaso regando: o motivo é o ciclo dele
        TEST_ASSERT_TRUE(avaliar_rega_manual(c) == MotivoRecusa::VasoEmCiclo);
    }
}
void test_rega_manual_intervalo_minimo() {
    ContextoRegaManual c = rega_ok();
    c.ja_regou_manual = true;
    c.ms_desde_ultima = 0;
    TEST_ASSERT_TRUE(avaliar_rega_manual(c) == MotivoRecusa::IntervaloMinimo);
    c.ms_desde_ultima = REGA_MANUAL_INTERVALO_MS - 1;
    TEST_ASSERT_TRUE(avaliar_rega_manual(c) == MotivoRecusa::IntervaloMinimo);
    c.ms_desde_ultima = REGA_MANUAL_INTERVALO_MS;
    TEST_ASSERT_TRUE(avaliar_rega_manual(c) == MotivoRecusa::Nenhum);
    // Sem rega manual anterior, o tempo decorrido não importa.
    c = rega_ok();
    c.ms_desde_ultima = 0;
    TEST_ASSERT_TRUE(avaliar_rega_manual(c) == MotivoRecusa::Nenhum);
    TEST_ASSERT_EQUAL_UINT32(600000UL, REGA_MANUAL_INTERVALO_MS);  // 10 minutos
    // Pedido velho expira no controle antes de a rede desistir de esperar.
    TEST_ASSERT_TRUE(REGA_MANUAL_VALIDADE_MS < REGA_MANUAL_TIMEOUT_RESPOSTA_MS);
}
void test_rega_manual_boia_vence_os_outros_motivos() {
    // Com tudo errado ao mesmo tempo, o motivo informado é a boia.
    ContextoRegaManual c = rega_ok();
    c.boia_baixa = true;
    c.habilitado = false;
    c.umidade = NAN;
    c.bomba_ocupada = true;
    c.ja_regou_manual = true;
    TEST_ASSERT_TRUE(avaliar_rega_manual(c) == MotivoRecusa::BoiaBaixa);
}
void test_rega_manual_duracao_nunca_passa_dos_tetos() {
    ConfigVaso v = cfg[0];
    ConfigGlobal gg = g;
    gg.pulso_ms = 3000;
    v.tempo_maximo_bomba_ms = 5000;
    TEST_ASSERT_EQUAL_UINT32(3000, duracao_rega_manual(v, gg));  // pulso normal
    v.tempo_maximo_bomba_ms = 1200;
    TEST_ASSERT_EQUAL_UINT32(1200, duracao_rega_manual(v, gg));  // teto do vaso
    gg.pulso_ms = 999999;
    v.tempo_maximo_bomba_ms = 999999;
    TEST_ASSERT_EQUAL_UINT32(TEMPO_BOMBA_ABSOLUTO_MAX_MS, duracao_rega_manual(v, gg));  // teto absoluto
}
void test_rega_manual_campos_do_pedido() {
    TEST_ASSERT_TRUE(campo_regar_permitido("cmd_id"));
    TEST_ASSERT_TRUE(campo_regar_permitido("device_id"));
    TEST_ASSERT_TRUE(campo_regar_permitido("vaso_id"));
    // O tempo da bomba não pode vir no pedido, com nenhum nome.
    TEST_ASSERT_FALSE(campo_regar_permitido("duracao_ms"));
    TEST_ASSERT_FALSE(campo_regar_permitido("pulso_ms"));
    TEST_ASSERT_FALSE(campo_regar_permitido("tempo_maximo_bomba_ms"));
    TEST_ASSERT_FALSE(campo_regar_permitido("forcar"));
    TEST_ASSERT_FALSE(campo_regar_permitido(""));
    TEST_ASSERT_FALSE(campo_regar_permitido(nullptr));
}
void test_rega_manual_motivos_tem_codigo_e_texto() {
    const MotivoRecusa todos[] = {MotivoRecusa::Nenhum, MotivoRecusa::VasoInvalido, MotivoRecusa::BoiaBaixa,
                                  MotivoRecusa::VasoDesabilitado, MotivoRecusa::SensorInvalido,
                                  MotivoRecusa::VasoEmFalha, MotivoRecusa::UmidadeSuficiente,
                                  MotivoRecusa::BombaOcupada, MotivoRecusa::VasoEmCiclo,
                                  MotivoRecusa::IntervaloMinimo, MotivoRecusa::SemResposta};
    for (MotivoRecusa m : todos) {
        TEST_ASSERT_NOT_EQUAL(0, strlen(codigo_motivo(m)));
        TEST_ASSERT_NOT_EQUAL(0, strlen(texto_motivo(m)));
        TEST_ASSERT_NOT_EQUAL(0, strcmp("desconhecido", codigo_motivo(m)));
    }
    TEST_ASSERT_EQUAL_STRING("boia_baixa", codigo_motivo(MotivoRecusa::BoiaBaixa));
    TEST_ASSERT_EQUAL_STRING("rega_manual", nome_evento(TipoEvento::RegaManual));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_conversao_limites);
    RUN_TEST(test_conversao_sensor_desconectado);
    RUN_TEST(test_conversao_calibracao_invalida);
    RUN_TEST(test_mediana_ignora_picos);
    RUN_TEST(test_debounce_boia);
    RUN_TEST(test_validade_sensor_histerese);
    RUN_TEST(test_validade_sensor_oscilando_no_limite);
    RUN_TEST(test_nao_rega_com_umidade_ok);
    RUN_TEST(test_liga_somente_bomba_do_vaso_seco);
    RUN_TEST(test_respeita_tempo_maximo_do_vaso);
    RUN_TEST(test_uma_bomba_por_vez);
    RUN_TEST(test_boia_baixa_bloqueia_e_interrompe);
    RUN_TEST(test_histerese_e_ciclo_concluido);
    RUN_TEST(test_falha_sem_resposta_bloqueia_vaso);
    RUN_TEST(test_sensor_invalido_nao_rega);
    RUN_TEST(test_vaso_desabilitado);
    RUN_TEST(test_millis_overflow);
    RUN_TEST(test_autonomia_sem_volume);
    RUN_TEST(test_autonomia_historico_curto);
    RUN_TEST(test_autonomia_estimativa);
    RUN_TEST(test_autonomia_vazao_nao_calibrada);
    RUN_TEST(test_autonomia_boia_baixa_zera);
    RUN_TEST(test_autonomia_reposicao);
    RUN_TEST(test_autonomia_lacuna_de_dias);
    RUN_TEST(test_validacao_vaso);
    RUN_TEST(test_validacao_global);
    RUN_TEST(test_sht31_conversao_valida);
    RUN_TEST(test_sht31_crc_invalido);
    RUN_TEST(test_bh1750_conversao_valida);
    RUN_TEST(test_ambiente_sensores_ausentes);
    RUN_TEST(test_ambiente_apenas_sht31_presente);
    RUN_TEST(test_ambiente_apenas_bh1750_presente);
    RUN_TEST(test_sht31_crc_umidade_invalido);
    RUN_TEST(test_sht31_extremos_da_escala);
    RUN_TEST(test_remoto_campos_permitidos);
    RUN_TEST(test_remoto_campos_so_locais_recusados);
    RUN_TEST(test_remoto_cmd_id);
    RUN_TEST(test_remoto_guarda_vaso);
    RUN_TEST(test_remoto_guarda_global);
    RUN_TEST(test_remoto_respeita_tetos_da_validacao_local);
    RUN_TEST(test_rega_manual_aceita);
    RUN_TEST(test_rega_manual_padrao_recusa);
    RUN_TEST(test_rega_manual_vaso_invalido);
    RUN_TEST(test_rega_manual_boia_baixa);
    RUN_TEST(test_rega_manual_vaso_desabilitado);
    RUN_TEST(test_rega_manual_sensor_invalido);
    RUN_TEST(test_rega_manual_vaso_em_falha);
    RUN_TEST(test_rega_manual_umidade_suficiente);
    RUN_TEST(test_rega_manual_bomba_ocupada);
    RUN_TEST(test_rega_manual_vaso_em_ciclo);
    RUN_TEST(test_rega_manual_intervalo_minimo);
    RUN_TEST(test_rega_manual_boia_vence_os_outros_motivos);
    RUN_TEST(test_rega_manual_duracao_nunca_passa_dos_tetos);
    RUN_TEST(test_rega_manual_campos_do_pedido);
    RUN_TEST(test_rega_manual_motivos_tem_codigo_e_texto);
    return UNITY_END();
}
