#pragma once
// Relógio do sistema com RTC DS3231 e sincronização NTP.
//
//  * No boot, o horário do RTC (UTC) é copiado para o relógio do sistema.
//  * Quando há internet, o SNTP ajusta o relógio do sistema e, a cada
//    sincronização, o horário é gravado de volta no RTC.
//  * Todo o firmware lê o horário do relógio do sistema (gettimeofday), que é
//    barato e seguro entre tarefas. Somente a tarefa de rede acessa o I2C.

#include <stdint.h>
#include <stddef.h>

namespace mc {
namespace relogio {

bool iniciar();                 // I2C + RTC; retorna true se o RTC respondeu
void iniciar_ntp();             // chamar após o Wi-Fi obter IP
void manter();                  // tarefa de rede: grava RTC após sincronização NTP

bool valido();                  // relógio do sistema com data plausível
bool rtc_presente();
bool ntp_sincronizado();
int64_t agora_ms();             // UTC em milissegundos
int32_t dia_utc();              // dias desde 1970-01-01, -1 se inválido

// "2026-09-23T15:30:00.123Z"
void formatar_iso(int64_t ms, char* buf, size_t n);

}  // namespace relogio
}  // namespace mc
