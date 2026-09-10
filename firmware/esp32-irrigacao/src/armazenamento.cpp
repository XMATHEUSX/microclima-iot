#include "armazenamento.h"
#include <Preferences.h>
#include <LittleFS.h>

namespace {
    Preferences prefs;
    const char* NS = "microclima";
    size_t contagemFila = 0;

    String chave(uint8_t i, const char* nome) { return "v" + String(i) + "_" + nome; }

    size_t contarLinhas() {
        File f = LittleFS.open(ARQUIVO_FILA, "r");
        if (!f) return 0;
        size_t n = 0;
        while (f.available()) { if (f.read() == '\n') n++; }
        f.close();
        return n;
    }

    // Remove as primeiras `n` linhas reescrevendo o arquivo.
    void removerPrimeiras(size_t n) {
        File f = LittleFS.open(ARQUIVO_FILA, "r");
        if (!f) return;
        File tmp = LittleFS.open("/fila.tmp", "w");
        size_t puladas = 0;
        while (f.available()) {
            String linha = f.readStringUntil('\n');
            if (puladas < n) { puladas++; continue; }
            if (linha.length()) tmp.println(linha);
        }
        f.close(); tmp.close();
        LittleFS.remove(ARQUIVO_FILA);
        LittleFS.rename("/fila.tmp", ARQUIVO_FILA);
        contagemFila = contarLinhas();
    }
}

namespace Armazenamento {

void iniciar() {
    prefs.begin(NS, false);
    if (!LittleFS.begin(true)) Serial.println("[FS] falha ao montar LittleFS");
    contagemFila = contarLinhas();
    Serial.printf("[FS] fila offline: %u mensagens\n", contagemFila);
}

ConfigVaso carregarConfigVaso(uint8_t i) {
    ConfigVaso c;   // padrões
    c.limiteMinimo      = prefs.getUChar(chave(i, "min").c_str(), c.limiteMinimo);
    c.limiteRecuperacao = prefs.getUChar(chave(i, "rec").c_str(), c.limiteRecuperacao);
    c.pulsoMs           = prefs.getUInt (chave(i, "pulso").c_str(), c.pulsoMs);
    c.esperaMs          = prefs.getUInt (chave(i, "espera").c_str(), c.esperaMs);
    c.tempoMaxBombaMs   = prefs.getUInt (chave(i, "tmax").c_str(), c.tempoMaxBombaMs);
    c.vazaoMlS          = prefs.getFloat(chave(i, "vazao").c_str(), c.vazaoMlS);
    c.adcSeco           = prefs.getUShort(chave(i, "seco").c_str(), c.adcSeco);
    c.adcMolhado        = prefs.getUShort(chave(i, "molh").c_str(), c.adcMolhado);
    c.habilitado        = prefs.getBool (chave(i, "on").c_str(), c.habilitado);
    return c;
}

void salvarConfigVaso(uint8_t i, const ConfigVaso& c) {
    prefs.putUChar (chave(i, "min").c_str(), c.limiteMinimo);
    prefs.putUChar (chave(i, "rec").c_str(), c.limiteRecuperacao);
    prefs.putUInt  (chave(i, "pulso").c_str(), c.pulsoMs);
    prefs.putUInt  (chave(i, "espera").c_str(), c.esperaMs);
    prefs.putUInt  (chave(i, "tmax").c_str(), c.tempoMaxBombaMs);
    prefs.putFloat (chave(i, "vazao").c_str(), c.vazaoMlS);
    prefs.putUShort(chave(i, "seco").c_str(), c.adcSeco);
    prefs.putUShort(chave(i, "molh").c_str(), c.adcMolhado);
    prefs.putBool  (chave(i, "on").c_str(), c.habilitado);
}

float carregarVolumeMl()          { return prefs.getFloat("vol_ml", 0.0f); }
void  salvarVolumeMl(float ml)    { prefs.putFloat("vol_ml", ml); }
float carregarConsumoDiarioMl()   { return prefs.getFloat("cons_ml", 0.0f); }
void  salvarConsumoDiarioMl(float ml) { prefs.putFloat("cons_ml", ml); }

bool enfileirar(const char* topico, const char* payload) {
    File f = LittleFS.open(ARQUIVO_FILA, "a");
    if (!f) return false;
    // Se passou do limite, descarta as mensagens mais antigas
    if (f.size() > FILA_TAMANHO_MAX_BYTES) { f.close(); removerPrimeiras(contagemFila / 4); f = LittleFS.open(ARQUIVO_FILA, "a"); }
    f.print(topico); f.print('\t'); f.println(payload);
    f.close();
    contagemFila++;
    return true;
}

size_t reenviar(CallbackMensagem cb, size_t max) {
    if (contagemFila == 0) return 0;
    File f = LittleFS.open(ARQUIVO_FILA, "r");
    if (!f) return 0;
    size_t enviadas = 0;
    while (f.available() && enviadas < max) {
        String linha = f.readStringUntil('\n');
        int sep = linha.indexOf('\t');
        if (sep < 0) { enviadas++; continue; }   // linha corrompida: descarta
        String topico = linha.substring(0, sep);
        String payload = linha.substring(sep + 1);
        if (!cb(topico.c_str(), payload.c_str())) break;   // conexão caiu de novo
        enviadas++;
    }
    f.close();
    if (enviadas) removerPrimeiras(enviadas);
    return enviadas;
}

size_t tamanhoFila() { return contagemFila; }

}
