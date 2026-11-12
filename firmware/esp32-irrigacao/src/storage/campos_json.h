#pragma once
// Leitura de campos opcionais de um JSON de configuração, com acúmulo de erros.
// Usado pela página local (web/portal.cpp) e pelo comando remoto
// (mqtt/comando_remoto.cpp), para que os dois caminhos tratem tipos e faixas
// exatamente da mesma forma. Depende do Arduino (String) e do ArduinoJson.

#include <Arduino.h>
#include <ArduinoJson.h>
#include <cmath>
#include <limits>
#include <type_traits>

namespace mc {

// Lê um campo numérico opcional. Campo presente com tipo errado => erro.
template <typename T>
inline bool campo_num(JsonVariantConst o, const char* chave, T& destino, JsonArray erros) {
    JsonVariantConst v = o[chave];
    if (v.isNull()) return true;
    if (!v.is<float>() && !v.is<long>()) {
        String m = String(chave) + " deve ser numerico";
        erros.add(m);
        return false;
    }
    const double d = v.as<double>();
    if (std::isnan(d) || std::isinf(d)) { erros.add(String(chave) + " invalido"); return false; }
    if (std::is_integral<T>::value && (d < 0 || d > (double)std::numeric_limits<T>::max())) {
        erros.add(String(chave) + " fora da faixa");
        return false;
    }
    destino = (T)d;
    return true;
}

inline bool campo_bool(JsonVariantConst o, const char* chave, bool& destino, JsonArray erros) {
    JsonVariantConst v = o[chave];
    if (v.isNull()) return true;
    if (!v.is<bool>()) { erros.add(String(chave) + " deve ser true/false"); return false; }
    destino = v.as<bool>();
    return true;
}

}  // namespace mc
