#include "relogio.h"

#include <Arduino.h>
#include <Wire.h>
#include <RTClib.h>
#include <sys/time.h>
#include <time.h>
#include <esp_sntp.h>
#include "config.h"

namespace mc {
namespace relogio {

static RTC_DS3231 s_rtc;
static bool s_rtc_ok = false;
static volatile bool s_ntp_evento = false;
static volatile bool s_ntp_ok = false;

static void cb_ntp(struct timeval*) {
    s_ntp_evento = true;
    s_ntp_ok = true;
}

bool iniciar() {
    Wire.begin(PINO_I2C_SDA, PINO_I2C_SCL);
    s_rtc_ok = s_rtc.begin(&Wire);
    if (!s_rtc_ok) {
        Serial.println(F("[relogio] RTC DS3231 nao encontrado; aguardando NTP"));
        return false;
    }
    if (s_rtc.lostPower()) {
        Serial.println(F("[relogio] RTC perdeu a alimentacao (bateria?); horario invalido ate o NTP"));
        return true;
    }
    const DateTime agora = s_rtc.now();
    if ((int64_t)agora.unixtime() < EPOCH_MINIMO_VALIDO) {
        Serial.println(F("[relogio] RTC com data implausivel; aguardando NTP"));
        return true;
    }
    struct timeval tv = {(time_t)agora.unixtime(), 0};
    settimeofday(&tv, nullptr);
    Serial.printf("[relogio] horario carregado do RTC: %lu\n", (unsigned long)agora.unixtime());
    return true;
}

void iniciar_ntp() {
    static bool iniciado = false;
    if (iniciado) return;
    iniciado = true;
    sntp_set_time_sync_notification_cb(cb_ntp);
    // Horário em UTC; a conversão para o fuso local fica para o Grafana/página.
    configTime(0, 0, "pool.ntp.org", "a.st1.ntp.br", "time.google.com");
}

void manter() {
    if (!s_ntp_evento) return;
    s_ntp_evento = false;
    if (!s_rtc_ok || !valido()) return;
    const time_t t = time(nullptr);
    s_rtc.adjust(DateTime((uint32_t)t));
    Serial.printf("[relogio] NTP sincronizado, RTC ajustado: %lu\n", (unsigned long)t);
}

bool valido() { return (int64_t)time(nullptr) >= EPOCH_MINIMO_VALIDO; }
bool rtc_presente() { return s_rtc_ok; }
bool ntp_sincronizado() { return s_ntp_ok; }

int64_t agora_ms() {
    struct timeval tv;
    gettimeofday(&tv, nullptr);
    return (int64_t)tv.tv_sec * 1000LL + tv.tv_usec / 1000;
}

int32_t dia_utc() {
    if (!valido()) return -1;
    return (int32_t)(time(nullptr) / 86400);
}

void formatar_iso(int64_t ms, char* buf, size_t n) {
    const time_t s = (time_t)(ms / 1000);
    struct tm tm;
    gmtime_r(&s, &tm);
    snprintf(buf, n, "%04d-%02d-%02dT%02d:%02d:%02d.%03dZ", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
             tm.tm_hour, tm.tm_min, tm.tm_sec, (int)(ms % 1000));
}

}  // namespace relogio
}  // namespace mc
