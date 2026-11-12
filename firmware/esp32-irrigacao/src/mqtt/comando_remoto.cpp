#include "comando_remoto.h"

#include "config.h"

#if MC_COMANDO_REMOTO

#include <Arduino.h>
#include <ArduinoJson.h>
#include "app_state.h"
#include "cliente_mqtt.h"
#include "rtc/relogio.h"
#include "storage/campos_json.h"
#include "storage/nvs_config.h"
#include "storage/validacao.h"
#include "telemetria.h"

namespace mc {
namespace comando_remoto {

namespace {

char s_top_comando[96];
char s_top_resposta[96];
char s_device_id[33];
char s_entrada[COMANDO_TAM_MAX + 1];  // estático: fora da pilha da tarefa de rede
bool s_ja_aplicou = false;
uint32_t s_ult_aplicado = 0;

void responder(const char* cmd_id, JsonDocument& res, bool ok) {
    res["device_id"] = s_device_id;
    res["cmd_id"] = cmd_id;
    res["ok"] = ok;
    if (relogio::valido()) {
        char iso[32];
        relogio::formatar_iso(relogio::agora_ms(), iso, sizeof iso);
        res["timestamp"] = iso;
    }
    char buf[768];
    size_t n = serializeJson(res, buf, sizeof buf);
    if (n == 0 || n >= sizeof buf - 1) {
        // Lista de erros longa demais para uma mensagem: resposta curta, nunca truncada.
        JsonDocument curto;
        curto["device_id"] = s_device_id;
        curto["cmd_id"] = cmd_id;
        curto["ok"] = ok;
        curto["erros"].to<JsonArray>().add("comando recusado: erros demais para listar");
        serializeJson(curto, buf, sizeof buf);
    }
    mqtt::publicar(s_top_resposta, buf, 1, false);
    const char* primeiro = res["erros"][0] | "";
    Serial.printf("[comando] %s: %s %s\n", cmd_id[0] ? cmd_id : "(sem cmd_id)", ok ? "aplicado" : "recusado", primeiro);
}

// Recusa qualquer chave fora da lista em vez de ignorá-la: quem envia
// "cal_seco_mv" pela nuvem precisa saber que o valor não foi aplicado.
template <typename Permitido>
void conferir_chaves(JsonObjectConst o, Permitido permitido, const char* onde, JsonArray erros) {
    for (JsonPairConst kv : o) {
        if (permitido(kv.key().c_str())) continue;
        erros.add(String(onde) + ": campo '" + kv.key().c_str() + "' nao pode ser alterado por comando remoto");
    }
}

void processar(const char* texto) {
    JsonDocument res;
    JsonArray erros = res["erros"].to<JsonArray>();

    JsonDocument in;
    if (deserializeJson(in, texto) || !in.is<JsonObjectConst>()) {
        erros.add("JSON invalido");
        responder("", res, false);
        return;
    }
    JsonObjectConst raiz = in.as<JsonObjectConst>();

    char cmd_id[41] = "";
    {
        const char* id = raiz["cmd_id"] | "";
        if (!cmd_id_valido(id)) {
            erros.add("cmd_id ausente ou invalido (1 a 40 caracteres: letras, digitos, - e _)");
            responder("", res, false);
            return;
        }
        strlcpy(cmd_id, id, sizeof cmd_id);
    }

    if (!raiz["device_id"].isNull() && strcmp(raiz["device_id"] | "", s_device_id) != 0) {
        erros.add("device_id nao corresponde a este dispositivo");
        responder(cmd_id, res, false);
        return;
    }
    if (s_ja_aplicou && (uint32_t)(millis() - s_ult_aplicado) < COMANDO_INTERVALO_MIN_MS) {
        erros.add("aguarde alguns segundos entre dois comandos");
        responder(cmd_id, res, false);
        return;
    }

    conferir_chaves(raiz, campo_remoto_raiz_permitido, "comando", erros);

    ConfigVaso vasos[MAX_VASOS];
    ConfigGlobal g;
    {
        Trava t;
        for (uint8_t i = 0; i < MAX_VASOS; ++i) vasos[i] = g_estado.vasos[i];
        g = g_estado.global;
    }
    bool vaso_alterado[MAX_VASOS] = {false};
    bool global_alterado = false;

    JsonVariantConst jv = raiz["vasos"];
    if (!jv.isNull() && !jv.is<JsonArrayConst>()) erros.add("vasos deve ser uma lista");
    for (JsonVariantConst ov : jv.as<JsonArrayConst>()) {
        if (!ov.is<JsonObjectConst>()) { erros.add("cada item de vasos deve ser um objeto"); continue; }
        const int id = ov["vaso_id"] | 0;
        if (id < 1 || id > NUM_VASOS) { erros.add("vaso_id invalido"); continue; }
        conferir_chaves(ov.as<JsonObjectConst>(), campo_remoto_vaso_permitido, "vaso", erros);
        ConfigVaso& v = vasos[id - 1];
        const ConfigVaso antes = v;
        campo_num(ov, "limite_seco", v.limite_seco, erros);
        campo_num(ov, "limite_retorno", v.limite_retorno, erros);
        campo_num(ov, "tempo_maximo_bomba_ms", v.tempo_maximo_bomba_ms, erros);
        campo_bool(ov, "habilitado", v.habilitado, erros);
        const ErroValidacao e = validar_vaso(v);
        if (!e.ok()) erros.add(e.msg);
        const ErroValidacao r = validar_alteracao_remota(antes, v);
        if (!r.ok()) erros.add(r.msg);
        vaso_alterado[id - 1] = true;
    }

    JsonVariantConst og = raiz["global"];
    if (!og.isNull()) {
        if (!og.is<JsonObjectConst>()) {
            erros.add("global deve ser um objeto");
        } else {
            conferir_chaves(og.as<JsonObjectConst>(), campo_remoto_global_permitido, "global", erros);
            const ConfigGlobal antes = g;
            campo_num(og, "pulso_ms", g.pulso_ms, erros);
            campo_num(og, "estabilizacao_ms", g.estabilizacao_ms, erros);
            campo_num(og, "max_pulsos_ciclo", g.max_pulsos_ciclo, erros);
            campo_num(og, "pausa_falha_ms", g.pausa_falha_ms, erros);
            campo_num(og, "intervalo_telemetria_s", g.intervalo_telemetria_s, erros);
            campo_num(og, "intervalo_offline_s", g.intervalo_offline_s, erros);
            const ErroValidacao e = validar_global(g);
            if (!e.ok()) erros.add(e.msg);
            const ErroValidacao r = validar_alteracao_remota(antes, g);
            if (!r.ok()) erros.add(r.msg);
            global_alterado = true;
        }
    }

    bool algum = global_alterado;
    for (uint8_t i = 0; i < NUM_VASOS; ++i) algum |= vaso_alterado[i];
    if (!algum && erros.size() == 0) erros.add("nada a alterar: informe vasos ou global");

    if (erros.size() > 0) {  // tudo ou nada: com qualquer erro, nada é gravado
        responder(cmd_id, res, false);
        return;
    }

    bool ok = true;
    for (uint8_t i = 0; i < NUM_VASOS; ++i)
        if (vaso_alterado[i]) ok &= nvs::salvar_vaso(i, vasos[i]);
    if (global_alterado) ok &= nvs::salvar_global(g);
    {
        Trava t;
        for (uint8_t i = 0; i < MAX_VASOS; ++i) g_estado.vasos[i] = vasos[i];
        g_estado.global = g;
    }
    s_ja_aplicou = true;
    s_ult_aplicado = millis();

    Evento ev;
    ev.tipo = TipoEvento::ConfigAlteradaRemota;
    emitir_evento(ev);
    telemetria::marcar_config_alterada();  // republica o tópico config (retido) com os novos valores

    if (!ok) erros.add("falha ao gravar na NVS: os valores valem ate o proximo reinicio");
    JsonArray alterados = res["vasos_alterados"].to<JsonArray>();
    for (uint8_t i = 0; i < NUM_VASOS; ++i)
        if (vaso_alterado[i]) alterados.add(i + 1);
    res["global_alterado"] = global_alterado;
    responder(cmd_id, res, ok);
}

}  // namespace

void iniciar(const char* prefixo, const char* device_id) {
    snprintf(s_top_comando, sizeof s_top_comando, "%s/comando/config", prefixo);
    snprintf(s_top_resposta, sizeof s_top_resposta, "%s/comando/resposta", prefixo);
    strlcpy(s_device_id, device_id, sizeof s_device_id);
    mqtt::definir_topico_comando(s_top_comando);
    Serial.printf("[comando] configuracao remota ativa em %s\n", s_top_comando);
}

void manter() {
    if (!mqtt::receber_comando(s_entrada, sizeof s_entrada)) return;
    processar(s_entrada);
}

}  // namespace comando_remoto
}  // namespace mc

#else  // MC_COMANDO_REMOTO == 0: o firmware não assina nenhum tópico.

namespace mc {
namespace comando_remoto {
void iniciar(const char*, const char*) {}
void manter() {}
}  // namespace comando_remoto
}  // namespace mc

#endif
