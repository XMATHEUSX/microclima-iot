#pragma once
// Página web local de configuração (porta 80, autenticação HTTP Basic).
//
//   GET  /                       página (data/index.html no LittleFS)
//   GET  /api/status             leituras, boia, bombas, autonomia, conectividade
//   GET  /api/config             configuração dos vasos e parâmetros globais
//   POST /api/config             valida e grava na NVS
//   POST /api/reservatorio/volume     {"volume_ml": 5000}
//   POST /api/reservatorio/reposicao  {"adicionado_ml": 1500}
//   POST /api/bomba/teste        {"vaso_id": 1, "duracao_ms": 3000}  (calibração)
//   GET  /api/rede               Wi-Fi/MQTT (senhas omitidas)
//   POST /api/rede               grava e reinicia
//
// A página funciona sem internet: é servida pelo próprio ESP32.

#include "storage/nvs_config.h"

namespace mc {
namespace portal {

void iniciar(ConfigRede& rede);
void manter();

}  // namespace portal
}  // namespace mc
