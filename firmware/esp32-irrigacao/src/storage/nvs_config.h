#pragma once
// Persistência de parâmetros na NVS (namespace "microclima").
//
//   vaso0..vaso3 -> ConfigVaso        (limites, tempo máximo, vazão, calibração)
//   global       -> ConfigGlobal      (pulso, estabilização, intervalos, reserva)
//   autonomia    -> DadosAutonomia    (volume informado, consumo, histórico diário)
//   rede         -> ConfigRede        (Wi-Fi, MQTT, device_id, senha da página)
//   boot         -> contador de inicializações (compõe o msg_id único)
//
// Cada blob é gravado com um cabeçalho de versão; se o formato mudar, os
// valores padrão são usados em vez de dados corrompidos.

#include <stdint.h>
#include "tipos.h"
#include "autonomy/autonomy_calc.h"

namespace mc {

struct ConfigRede {
    char wifi_ssid[33] = "";
    char wifi_senha[65] = "";
    char mqtt_host[65] = "";
    uint16_t mqtt_porta = 8883;
    bool mqtt_tls = true;
    char mqtt_usuario[33] = "";
    char mqtt_senha[65] = "";
    char device_id[33] = "esp32-irrigacao-01";
    char admin_senha[33] = "";
};

namespace nvs {

void iniciar();
void carregar_vasos(ConfigVaso* vasos);
bool salvar_vaso(uint8_t idx, const ConfigVaso& v);
void carregar_global(ConfigGlobal& g);
bool salvar_global(const ConfigGlobal& g);
void carregar_autonomia(DadosAutonomia& d);
bool salvar_autonomia(const DadosAutonomia& d);
void carregar_rede(ConfigRede& r);
bool salvar_rede(const ConfigRede& r);
uint32_t incrementar_boot();

}  // namespace nvs
}  // namespace mc
