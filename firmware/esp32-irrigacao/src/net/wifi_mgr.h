#pragma once
// Gerência do Wi-Fi.
//
//  * Sem rede configurada: abre o ponto de acesso "microclima-XXXX" para a
//    configuração inicial pela página (http://192.168.4.1).
//  * Com rede configurada: modo estação com reconexão automática. Se ficar
//    mais de 3 minutos sem conectar, o ponto de acesso também é aberto para
//    permitir corrigir a senha — a irrigação continua funcionando normalmente.

#include "storage/nvs_config.h"

namespace mc {
namespace wifi {

void iniciar(const ConfigRede& rede);
void manter();
bool conectado();
bool ap_ativo();
int rssi();

}  // namespace wifi
}  // namespace mc
