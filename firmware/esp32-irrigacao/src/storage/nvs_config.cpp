#include "nvs_config.h"

#include <Arduino.h>
#include <Preferences.h>
#include "storage/validacao.h"

#ifndef MC_ADMIN_SENHA_PADRAO
#define MC_ADMIN_SENHA_PADRAO "microclima"
#endif

namespace mc {
namespace nvs {

namespace {

constexpr const char* NS = "microclima";
// Incrementar quando o layout de alguma struct persistida mudar.
constexpr uint16_t VERSAO_LAYOUT = 1;

Preferences prefs;

template <typename T>
struct Blob {
    uint16_t versao;
    uint16_t tamanho;
    T dados;
};

template <typename T>
bool ler(const char* chave, T& destino) {
    Blob<T> b;
    if (prefs.getBytesLength(chave) != sizeof(b)) return false;
    prefs.getBytes(chave, &b, sizeof(b));
    if (b.versao != VERSAO_LAYOUT || b.tamanho != sizeof(T)) return false;
    destino = b.dados;
    return true;
}

template <typename T>
bool gravar(const char* chave, const T& origem) {
    Blob<T> b{VERSAO_LAYOUT, (uint16_t)sizeof(T), origem};
    return prefs.putBytes(chave, &b, sizeof(b)) == sizeof(b);
}

}  // namespace

void iniciar() { prefs.begin(NS, false); }

void carregar_vasos(ConfigVaso* vasos) {
    char chave[8];
    for (uint8_t i = 0; i < MAX_VASOS; ++i) {
        snprintf(chave, sizeof chave, "vaso%u", i);
        ConfigVaso v;
        if (!ler(chave, v) || !validar_vaso(v).ok() || v.vaso_id != i + 1) {
            v = ConfigVaso{};
            v.vaso_id = i + 1;
        }
        vasos[i] = v;
    }
}

bool salvar_vaso(uint8_t idx, const ConfigVaso& v) {
    char chave[8];
    snprintf(chave, sizeof chave, "vaso%u", idx);
    return gravar(chave, v);
}

void carregar_global(ConfigGlobal& g) {
    if (!ler("global", g) || !validar_global(g).ok()) g = ConfigGlobal{};
}

bool salvar_global(const ConfigGlobal& g) { return gravar("global", g); }

void carregar_autonomia(DadosAutonomia& d) {
    if (!ler("autonomia", d) || d.versao != DadosAutonomia::VERSAO) d = DadosAutonomia{};
}

bool salvar_autonomia(const DadosAutonomia& d) { return gravar("autonomia", d); }

void carregar_rede(ConfigRede& r) {
    if (!ler("rede", r)) r = ConfigRede{};
    // garante terminação das strings mesmo com dados inesperados
    r.wifi_ssid[sizeof r.wifi_ssid - 1] = 0;
    r.wifi_senha[sizeof r.wifi_senha - 1] = 0;
    r.mqtt_host[sizeof r.mqtt_host - 1] = 0;
    r.mqtt_usuario[sizeof r.mqtt_usuario - 1] = 0;
    r.mqtt_senha[sizeof r.mqtt_senha - 1] = 0;
    r.device_id[sizeof r.device_id - 1] = 0;
    r.admin_senha[sizeof r.admin_senha - 1] = 0;
    if (r.admin_senha[0] == 0) strlcpy(r.admin_senha, MC_ADMIN_SENHA_PADRAO, sizeof r.admin_senha);
    if (r.device_id[0] == 0) strlcpy(r.device_id, "esp32-irrigacao-01", sizeof r.device_id);
}

bool salvar_rede(const ConfigRede& r) { return gravar("rede", r); }

uint32_t incrementar_boot() {
    const uint32_t n = prefs.getUInt("boot", 0) + 1;
    prefs.putUInt("boot", n);
    return n;
}

}  // namespace nvs
}  // namespace mc
