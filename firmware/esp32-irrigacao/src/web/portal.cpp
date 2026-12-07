#include "portal.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_ota_ops.h>
#include <cmath>
#include <limits>
#include <type_traits>
#include "app_state.h"
#include "diag/reinicio.h"
#include "irrigation/bombas.h"
#include "mqtt/telemetria.h"
#include "rtc/relogio.h"
#include "storage/campos_json.h"
#include "storage/nvs_config.h"
#include "storage/validacao.h"

namespace mc {
namespace portal {

namespace {

WebServer s_srv(80);
ConfigRede* s_rede = nullptr;
bool s_reiniciar = false;
uint32_t s_reiniciar_em = 0;
bool s_ota_autorizado = false;
String s_ota_erro;
bool s_ota_em_prova = false;    // firmware recém-chegado por OTA, ainda não confirmado
bool s_ota_sinal_de_vida = false;  // a página foi atendida ou o MQTT conectou neste boot

// Política de acesso: qualquer pessoa na rede local pode ABRIR a página e LER
// estado, leituras e configuração (as rotas GET não exigem senha e não devolvem
// senhas). Só as rotas que ALTERAM algo (salvar configuração, informar volume,
// testar bomba, mudar rede) pedem a senha de admin; o navegador mostra a caixa
// de usuário/senha na primeira alteração e guarda para as seguintes.
bool autenticar() {
    if (s_srv.authenticate("admin", s_rede->admin_senha)) return true;
    // A página (fetch, com X-Requested-With) trata o 401 na própria tela de
    // senha; sem o cabeçalho WWW-Authenticate o navegador não abre o popup
    // nativo. curl e acesso direto continuam recebendo o desafio Basic.
    if (s_srv.hasHeader("X-Requested-With")) {
        s_srv.send(401, "application/json", "{\"erros\":[\"senha necessaria\"]}");
        return false;
    }
    s_srv.requestAuthentication(BASIC_AUTH, "microclima");
    return false;
}

void responder(int codigo, const JsonDocument& doc) {
    String out;
    serializeJson(doc, out);
    s_srv.send(codigo, "application/json", out);
}

void erro(int codigo, const char* msg) {
    JsonDocument doc;
    doc["erros"].to<JsonArray>().add(msg);
    responder(codigo, doc);
}

bool ler_corpo(JsonDocument& doc) {
    if (!s_srv.hasArg("plain")) { erro(400, "corpo JSON ausente"); return false; }
    const DeserializationError e = deserializeJson(doc, s_srv.arg("plain"));
    if (e) { erro(400, "JSON invalido"); return false; }
    return true;
}

bool campo_str(JsonVariantConst o, const char* chave, char* destino, size_t n, JsonArray erros, bool manter_se_vazio) {
    JsonVariantConst v = o[chave];
    if (v.isNull()) return true;
    if (!v.is<const char*>()) { erros.add(String(chave) + " deve ser texto"); return false; }
    const char* s = v.as<const char*>();
    if (manter_se_vazio && s[0] == 0) return true;
    if (strlen(s) >= n) { erros.add(String(chave) + " muito longo"); return false; }
    strlcpy(destino, s, n);
    return true;
}

// ----------------------------------------------------------------------------
void h_index() {
    File f = LittleFS.open("/index.html", "r");
    if (!f) {
        s_srv.send(500, "text/plain",
                   "index.html ausente no LittleFS. Rode: pio run -t uploadfs");
        return;
    }
    s_srv.streamFile(f, "text/html");
    f.close();
}

void h_status() {
    s_ota_sinal_de_vida = true;
    Estado c;
    {
        Trava t;
        c = g_estado;
    }
    JsonDocument doc;
    doc["firmware"] = MC_FIRMWARE_VERSAO;
    doc["compilado"] = MC_FIRMWARE_COMPILADO;
    doc["reinicio"] = motivo_reinicio();
    doc["num_vasos"] = NUM_VASOS;
    doc["uptime_s"] = (uint32_t)(millis() / 1000);
    doc["boia"] = c.boia_baixa ? "baixo" : "normal";
    doc["bomba_ativa"] = c.bomba_ativa >= 0 ? c.bomba_ativa + 1 : 0;
    doc["teste_bomba_ativo"] = c.teste_bomba_ativo;

    JsonArray vasos = doc["vasos"].to<JsonArray>();
    for (uint8_t i = 0; i < NUM_VASOS; ++i) {
        JsonObject o = vasos.add<JsonObject>();
        o["vaso_id"] = c.vasos[i].vaso_id;
        if (c.leitura[i].valida) o["umidade"] = c.leitura[i].umidade;
        else o["umidade"] = nullptr;
        o["leitura_mv"] = c.leitura[i].mv;
        o["sensor_ok"] = c.leitura[i].valida;
        o["estado"] = nome_estado(c.leitura[i].estado);
        o["habilitado"] = c.vasos[i].habilitado;
        o["bomba_ligada"] = c.bomba_ativa == (int8_t)i;
    }

    bool vazoes_ok = true;
    for (uint8_t i = 0; i < NUM_VASOS; ++i)
        if (c.vasos[i].habilitado && c.vasos[i].vazao_ml_s <= 0) vazoes_ok = false;
    Autonomia a(c.autonomia);
    const ResultadoAutonomia r = a.calcular(c.global.reserva_ml, c.boia_baixa, vazoes_ok);
    JsonObject au = doc["autonomia"].to<JsonObject>();
    au["disponivel"] = r.disponivel;
    if (r.disponivel) au["dias_restantes"] = r.dias_restantes;
    if (r.agua_util_ml >= 0) au["agua_util_ml"] = r.agua_util_ml;
    if (r.consumo_medio_dia_ml >= 0) au["consumo_medio_diario_ml"] = r.consumo_medio_dia_ml;
    au["consumo_hoje_ml"] = c.autonomia.consumo_dia_atual_ml;
    au["dias_historico"] = r.dias_historico;
    au["dias_minimos"] = AUTONOMIA_DIAS_MINIMOS;
    au["motivo"] = r.motivo;
    if (c.autonomia.volume_ref_ml >= 0) au["volume_referencia_ml"] = c.autonomia.volume_ref_ml;
    au["consumido_desde_referencia_ml"] = c.autonomia.consumido_ml;
    au["acionamentos_sem_vazao"] = c.autonomia.acionamentos_sem_vazao;

    JsonObject amb = doc["ambiente"].to<JsonObject>();
    if (c.ambiente.sht31_ok) {
        amb["temperatura"] = c.ambiente.temperatura;
        amb["umidade_ar"] = c.ambiente.umidade_ar;
    } else {
        amb["temperatura"] = nullptr;
        amb["umidade_ar"] = nullptr;
    }
    amb["sht31_ok"] = c.ambiente.sht31_ok;
    if (c.ambiente.bh1750_ok) {
        amb["luminosidade"] = c.ambiente.luminosidade;
    } else {
        amb["luminosidade"] = nullptr;
    }
    amb["bh1750_ok"] = c.ambiente.bh1750_ok;

    JsonObject rede = doc["rede"].to<JsonObject>();
    rede["wifi_ok"] = c.wifi_ok;
    rede["ap_ativo"] = c.ap_ativo;
    rede["mqtt_ok"] = c.mqtt_ok;
    rede["rssi"] = c.rssi;
    rede["ip"] = WiFi.localIP().toString();


    JsonObject fila = doc["fila"].to<JsonObject>();
    fila["bytes_pendentes"] = c.fila_bytes;
    fila["mensagens_descartadas"] = c.fila_descartes;

    JsonObject rel = doc["relogio"].to<JsonObject>();
    rel["valido"] = c.relogio_valido;
    rel["rtc_presente"] = c.rtc_presente;
    rel["ntp_sincronizado"] = c.ntp_sincronizado;
    if (c.relogio_valido) {
        char iso[32];
        relogio::formatar_iso(relogio::agora_ms(), iso, sizeof iso);
        rel["agora"] = iso;
    }
    responder(200, doc);
}

void h_get_config() {
    Estado c;
    {
        Trava t;
        c = g_estado;
    }
    JsonDocument doc;
    JsonArray vasos = doc["vasos"].to<JsonArray>();
    for (uint8_t i = 0; i < NUM_VASOS; ++i) {
        const ConfigVaso& v = c.vasos[i];
        JsonObject o = vasos.add<JsonObject>();
        o["vaso_id"] = v.vaso_id;
        o["limite_seco"] = v.limite_seco;
        o["limite_retorno"] = v.limite_retorno;
        o["tempo_maximo_bomba_ms"] = v.tempo_maximo_bomba_ms;
        o["habilitado"] = v.habilitado;
        o["vazao_ml_s"] = v.vazao_ml_s;
        o["cal_seco_mv"] = v.cal_seco_mv;
        o["cal_molhado_mv"] = v.cal_molhado_mv;
    }
    JsonObject g = doc["global"].to<JsonObject>();
    g["pulso_ms"] = c.global.pulso_ms;
    g["estabilizacao_ms"] = c.global.estabilizacao_ms;
    g["max_pulsos_ciclo"] = c.global.max_pulsos_ciclo;
    g["pausa_falha_ms"] = c.global.pausa_falha_ms;
    g["intervalo_telemetria_s"] = c.global.intervalo_telemetria_s;
    g["intervalo_offline_s"] = c.global.intervalo_offline_s;
    g["reserva_ml"] = c.global.reserva_ml;
    doc["limites"]["tempo_bomba_absoluto_max_ms"] = TEMPO_BOMBA_ABSOLUTO_MAX_MS;
    responder(200, doc);
}

void h_post_config() {
    if (!autenticar()) return;
    JsonDocument in;
    if (!ler_corpo(in)) return;

    ConfigVaso vasos[MAX_VASOS];
    ConfigGlobal g;
    {
        Trava t;
        for (uint8_t i = 0; i < MAX_VASOS; ++i) vasos[i] = g_estado.vasos[i];
        g = g_estado.global;
    }

    JsonDocument res;
    JsonArray erros = res["erros"].to<JsonArray>();
    bool vaso_alterado[MAX_VASOS] = {false};

    for (JsonVariantConst ov : in["vasos"].as<JsonArrayConst>()) {
        const int id = ov["vaso_id"] | 0;
        if (id < 1 || id > NUM_VASOS) { erros.add("vaso_id invalido"); continue; }
        ConfigVaso& v = vasos[id - 1];
        campo_num(ov, "limite_seco", v.limite_seco, erros);
        campo_num(ov, "limite_retorno", v.limite_retorno, erros);
        campo_num(ov, "tempo_maximo_bomba_ms", v.tempo_maximo_bomba_ms, erros);
        campo_bool(ov, "habilitado", v.habilitado, erros);
        campo_num(ov, "vazao_ml_s", v.vazao_ml_s, erros);
        campo_num(ov, "cal_seco_mv", v.cal_seco_mv, erros);
        campo_num(ov, "cal_molhado_mv", v.cal_molhado_mv, erros);
        const ErroValidacao e = validar_vaso(v);
        if (!e.ok()) erros.add(e.msg);
        vaso_alterado[id - 1] = true;
    }

    bool global_alterado = false;
    JsonVariantConst og = in["global"];
    if (!og.isNull()) {
        campo_num(og, "pulso_ms", g.pulso_ms, erros);
        campo_num(og, "estabilizacao_ms", g.estabilizacao_ms, erros);
        campo_num(og, "max_pulsos_ciclo", g.max_pulsos_ciclo, erros);
        campo_num(og, "pausa_falha_ms", g.pausa_falha_ms, erros);
        campo_num(og, "intervalo_telemetria_s", g.intervalo_telemetria_s, erros);
        campo_num(og, "intervalo_offline_s", g.intervalo_offline_s, erros);
        campo_num(og, "reserva_ml", g.reserva_ml, erros);
        const ErroValidacao e = validar_global(g);
        if (!e.ok()) erros.add(e.msg);
        global_alterado = true;
    }

    if (erros.size() > 0) { responder(400, res); return; }  // nada é gravado

    bool ok = true;
    for (uint8_t i = 0; i < NUM_VASOS; ++i)
        if (vaso_alterado[i]) ok &= nvs::salvar_vaso(i, vasos[i]);
    if (global_alterado) ok &= nvs::salvar_global(g);
    {
        Trava t;
        for (uint8_t i = 0; i < MAX_VASOS; ++i) g_estado.vasos[i] = vasos[i];
        g_estado.global = g;
    }
    Evento e;
    e.tipo = TipoEvento::ConfigAlterada;
    emitir_evento(e);
    telemetria::marcar_config_alterada();
    if (!ok) { erro(500, "falha ao gravar na NVS"); return; }
    res.clear();
    res["ok"] = true;
    responder(200, res);
}

void h_volume(bool reposicao) {
    if (!autenticar()) return;
    JsonDocument in;
    if (!ler_corpo(in)) return;
    const char* chave = reposicao ? "adicionado_ml" : "volume_ml";
    JsonVariantConst v = in[chave];
    if (!v.is<float>() && !v.is<long>()) { erro(400, reposicao ? "adicionado_ml obrigatorio" : "volume_ml obrigatorio"); return; }
    const float ml = v.as<float>();
    const ErroValidacao ev = validar_volume(ml);
    if (!ev.ok() || (reposicao && ml <= 0)) { erro(400, ev.ok() ? "adicionado_ml deve ser maior que zero" : ev.msg); return; }
    DadosAutonomia copia;
    {
        Trava t;
        Autonomia a(g_estado.autonomia);
        if (reposicao) a.registrar_reposicao(ml);
        else a.informar_volume(ml);
        copia = g_estado.autonomia;
    }
    nvs::salvar_autonomia(copia);  // grava já: é informação do usuário
    Evento e;
    e.tipo = reposicao ? TipoEvento::ReposicaoAgua : TipoEvento::VolumeInformado;
    e.volume_ml = ml;
    emitir_evento(e);
    JsonDocument res;
    res["ok"] = true;
    res["volume_referencia_ml"] = copia.volume_ref_ml;
    responder(200, res);
}

void h_teste_bomba() {
    if (!autenticar()) return;
    JsonDocument in;
    if (!ler_corpo(in)) return;
    const int id = in["vaso_id"] | 0;
    const long dur = in["duracao_ms"] | 0L;
    if (id < 1 || id > NUM_VASOS) { erro(400, "vaso_id invalido"); return; }
    if (dur < 200 || dur > (long)TEMPO_BOMBA_ABSOLUTO_MAX_MS) { erro(400, "duracao_ms fora da faixa"); return; }
    bool boia_baixa, ocupado;
    uint32_t teto;
    {
        Trava t;
        boia_baixa = g_estado.boia_baixa;
        ocupado = g_estado.bomba_ativa >= 0 || g_estado.teste_bomba_ativo;
        teto = g_estado.vasos[id - 1].tempo_maximo_bomba_ms;
    }
    if (boia_baixa) { erro(409, "boia em nivel baixo: bombas bloqueadas"); return; }
    if (ocupado) { erro(409, "outra bomba esta ligada; tente em instantes"); return; }
    Comando c;
    c.tipo = Comando::Tipo::TesteBomba;
    c.vaso_idx = (uint8_t)(id - 1);
    c.duracao_ms = (uint32_t)dur;
    if (xQueueSend(g_fila_comandos, &c, 0) != pdTRUE) { erro(503, "fila de comandos cheia"); return; }
    JsonDocument res;
    res["ok"] = true;
    res["duracao_ms"] = (uint32_t)dur < teto ? (uint32_t)dur : teto;  // limitado ao teto do vaso
    responder(200, res);
}

void h_get_rede() {
    JsonDocument doc;
    doc["wifi_ssid"] = s_rede->wifi_ssid;
    doc["mqtt_host"] = s_rede->mqtt_host;
    doc["mqtt_porta"] = s_rede->mqtt_porta;
    doc["mqtt_tls"] = s_rede->mqtt_tls;
    doc["mqtt_usuario"] = s_rede->mqtt_usuario;
    doc["device_id"] = s_rede->device_id;
    doc["ca_presente"] = LittleFS.exists("/ca.pem");
    responder(200, doc);
}

void h_post_rede() {
    if (!autenticar()) return;
    JsonDocument in;
    if (!ler_corpo(in)) return;
    ConfigRede r = *s_rede;
    JsonDocument res;
    JsonArray erros = res["erros"].to<JsonArray>();
    campo_str(in, "wifi_ssid", r.wifi_ssid, sizeof r.wifi_ssid, erros, false);
    campo_str(in, "wifi_senha", r.wifi_senha, sizeof r.wifi_senha, erros, true);
    campo_str(in, "mqtt_host", r.mqtt_host, sizeof r.mqtt_host, erros, false);
    campo_num(in, "mqtt_porta", r.mqtt_porta, erros);
    campo_bool(in, "mqtt_tls", r.mqtt_tls, erros);
    campo_str(in, "mqtt_usuario", r.mqtt_usuario, sizeof r.mqtt_usuario, erros, false);
    campo_str(in, "mqtt_senha", r.mqtt_senha, sizeof r.mqtt_senha, erros, true);
    campo_str(in, "device_id", r.device_id, sizeof r.device_id, erros, false);
    campo_str(in, "admin_senha", r.admin_senha, sizeof r.admin_senha, erros, true);

    if (r.mqtt_porta == 0) erros.add("mqtt_porta invalida");
    if (r.device_id[0] == 0) erros.add("device_id obrigatorio");
    for (const char* p = r.device_id; *p; ++p)
        if (!isalnum((unsigned char)*p) && *p != '-' && *p != '_') { erros.add("device_id: use apenas letras, numeros, - e _"); break; }
    if (strlen(r.admin_senha) < 8) erros.add("admin_senha deve ter ao menos 8 caracteres");
    if (strlen(r.wifi_senha) > 0 && strlen(r.wifi_senha) < 8) erros.add("wifi_senha deve ter ao menos 8 caracteres");
    if (erros.size() > 0) { responder(400, res); return; }

    if (!nvs::salvar_rede(r)) { erro(500, "falha ao gravar na NVS"); return; }
    *s_rede = r;
    res.clear();
    res["ok"] = true;
    res["mensagem"] = "configuracao gravada; reiniciando em 2 s";
    responder(200, res);
    s_reiniciar = true;
    s_reiniciar_em = millis() + 2000;
}

// ----------------------------------------------------------------------------
// Atualização do firmware pela rede local (OTA): a página envia o firmware.bin
// em multipart para /api/ota. Quem troca o firmware controla as bombas, então
// esta rota é a mais restrita da página. Antes de gravar o primeiro byte:
//   1. a senha de admin tem de estar certa;
//   2. a senha não pode ser a de fábrica (está no código-fonte, que é público);
//   3. o pedido tem de vir da própria página (cabeçalho X-Requested-With): um
//      formulário de outro site, aberto no navegador de quem está na rede, não
//      consegue enviar esse cabeçalho;
//   4. nenhuma bomba ligada nem teste de bomba em andamento.
// A imagem vai para a outra partição de app e só passa a valer se chegar
// inteira e válida (Update.end confere); senão o ESP32 continua no firmware
// atual. A configuração na NVS não é tocada.
#ifndef MC_ADMIN_SENHA_PADRAO
#define MC_ADMIN_SENHA_PADRAO "microclima"
#endif

// Motivo da recusa (nullptr = pode gravar). Não envia resposta: é chamada
// também durante o recebimento do arquivo, quando ainda não se pode responder.
const char* ota_recusa(int& codigo) {
    if (!s_srv.authenticate("admin", s_rede->admin_senha)) { codigo = 401; return "senha necessaria"; }
    if (strcmp(s_rede->admin_senha, MC_ADMIN_SENHA_PADRAO) == 0) {
        codigo = 403;
        return "troque a senha de fabrica da pagina antes de atualizar o firmware";
    }
    if (!s_srv.hasHeader("X-Requested-With")) { codigo = 403; return "atualizacao so pela pagina do dispositivo"; }
    return nullptr;
}

void h_ota_upload() {
    // Um POST que não é multipart também cai aqui (modo "raw" do WebServer),
    // e nesse caso não existe upload: s_srv.upload() leria um ponteiro nulo e
    // a placa reiniciaria. Sem arquivo não há o que receber.
    if (!s_srv.header("Content-Type").startsWith("multipart/form-data")) return;
    HTTPUpload& up = s_srv.upload();
    if (up.status == UPLOAD_FILE_START) {
        s_ota_erro = "";
        int codigo = 0;
        s_ota_autorizado = ota_recusa(codigo) == nullptr;
        if (!s_ota_autorizado) return;
        bool ocupado;
        {
            Trava t;
            ocupado = g_estado.bomba_ativa >= 0 || g_estado.teste_bomba_ativo;
        }
        if (ocupado) { s_ota_erro = "bomba ligada: aguarde a rega terminar"; return; }
        bombas::desligar_todas();
        Serial.printf("[ota] recebendo %s\n", up.filename.c_str());
        if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) s_ota_erro = Update.errorString();
    } else if (up.status == UPLOAD_FILE_WRITE) {
        if (!s_ota_autorizado || s_ota_erro.length()) return;
        if (Update.write(up.buf, up.currentSize) != up.currentSize) {
            s_ota_erro = Update.errorString();
            Update.abort();
        }
    } else if (up.status == UPLOAD_FILE_END) {
        if (!s_ota_autorizado || s_ota_erro.length()) return;
        if (!Update.end(true)) s_ota_erro = Update.errorString();
        else Serial.printf("[ota] %u bytes gravados\n", (unsigned)up.totalSize);
    } else if (up.status == UPLOAD_FILE_ABORTED) {
        if (s_ota_autorizado) Update.abort();
        s_ota_autorizado = false;
        s_ota_erro = "envio interrompido";
    }
}

void h_ota_fim() {
    // Confere tudo de novo neste pedido: a autorização guardada durante o
    // recebimento nunca vale sozinha.
    const bool recebido = s_ota_autorizado;
    s_ota_autorizado = false;
    int codigo = 0;
    const char* recusa = ota_recusa(codigo);
    if (recusa != nullptr || !recebido) {
        if (Update.isRunning()) Update.abort();
        if (recusa == nullptr) erro(400, "arquivo de firmware ausente");
        else if (codigo == 401) autenticar();
        else erro(codigo, recusa);
        return;
    }
    if (s_ota_erro.length() || !Update.isFinished()) {
        if (Update.isRunning()) Update.abort();
        erro(s_ota_erro.startsWith("bomba") ? 409 : 500, s_ota_erro.length() ? s_ota_erro.c_str() : "imagem incompleta");
        return;
    }
    JsonDocument res;
    res["ok"] = true;
    res["mensagem"] = "firmware gravado; reiniciando em 2 s";
    responder(200, res);
    s_reiniciar = true;
    s_reiniciar_em = millis() + 2000;
}

// ----------------------------------------------------------------------------
// Retorno automático depois do OTA. O bootloader marca o firmware recém-gravado
// como "em prova" e só o mantém se o próprio firmware confirmar que está bem.
// Aqui a prova é: ficar OTA_PROVA_MINIMO_MS de pé sem reiniciar E dar um sinal
// de vida pela rede (atender /api/status ou conectar no MQTT), que é o caminho
// por onde se enviaria uma correção. Sem isso em OTA_PROVA_PRAZO_MS, ou se a
// placa reiniciar antes de confirmar (travamento, watchdog, brownout), o
// bootloader volta para o firmware anterior. Gravação pelo USB não entra em
// prova: quem grava pelo cabo está ao lado da placa.
constexpr uint32_t OTA_PROVA_MINIMO_MS = 60UL * 1000UL;
constexpr uint32_t OTA_PROVA_PRAZO_MS = 5UL * 60UL * 1000UL;

void ota_iniciar_prova() {
    esp_ota_img_states_t estado;
    const esp_partition_t* atual = esp_ota_get_running_partition();
    s_ota_em_prova = atual != nullptr && esp_ota_get_state_partition(atual, &estado) == ESP_OK &&
                     estado == ESP_OTA_IMG_PENDING_VERIFY;
    if (s_ota_em_prova) Serial.println(F("[ota] firmware novo em prova: confirma em ate 5 min ou volta ao anterior"));
}

void ota_manter_prova() {
    if (!s_ota_em_prova) return;
    const uint32_t agora = millis();
    if (!s_ota_sinal_de_vida) {
        Trava t;
        s_ota_sinal_de_vida = g_estado.mqtt_ok;
    }
    if (s_ota_sinal_de_vida && agora >= OTA_PROVA_MINIMO_MS) {
        s_ota_em_prova = false;
        esp_ota_mark_app_valid_cancel_rollback();
        Serial.println(F("[ota] firmware novo confirmado"));
    } else if (agora >= OTA_PROVA_PRAZO_MS) {
        Serial.println(F("[ota] sem sinal de vida pela rede: voltando ao firmware anterior"));
        bombas::desligar_todas();
        delay(100);
        esp_ota_mark_app_invalid_rollback_and_reboot();  // só retorna se não houver firmware anterior
        s_ota_em_prova = false;
    }
}

}  // namespace

void iniciar(ConfigRede& rede) {
    s_rede = &rede;
    static const char* cabecalhos[] = {"X-Requested-With", "Content-Type"};
    s_srv.collectHeaders(cabecalhos, 2);  // Authorization já é coletado por padrão
    s_srv.on("/", HTTP_GET, h_index);
    s_srv.on("/api/status", HTTP_GET, h_status);
    s_srv.on("/api/config", HTTP_GET, h_get_config);
    s_srv.on("/api/config", HTTP_POST, h_post_config);
    s_srv.on("/api/reservatorio/volume", HTTP_POST, [] { h_volume(false); });
    s_srv.on("/api/reservatorio/reposicao", HTTP_POST, [] { h_volume(true); });
    s_srv.on("/api/bomba/teste", HTTP_POST, h_teste_bomba);
    s_srv.on("/api/rede", HTTP_GET, h_get_rede);
    s_srv.on("/api/rede", HTTP_POST, h_post_rede);
    s_srv.on("/api/ota", HTTP_POST, h_ota_fim, h_ota_upload);
    s_srv.onNotFound([] { s_srv.send(404, "text/plain", "nao encontrado"); });
    s_srv.begin();
    ota_iniciar_prova();
}

void manter() {
    s_srv.handleClient();
    ota_manter_prova();
    if (s_reiniciar && (int32_t)(millis() - s_reiniciar_em) >= 0) {
        Serial.println(F("[portal] reiniciando para aplicar a configuracao de rede"));
        delay(100);
        ESP.restart();
    }
}

}  // namespace portal
}  // namespace mc

// O Arduino confirma o firmware novo logo no início do boot, antes de qualquer
// teste. Devolver true aqui deixa essa decisão para ota_manter_prova().
extern "C" bool verifyRollbackLater() { return true; }
