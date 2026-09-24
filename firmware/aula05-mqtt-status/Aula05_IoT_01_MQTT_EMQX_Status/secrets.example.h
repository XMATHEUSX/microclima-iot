// Modelo de credenciais do sketch da Aula 5.
//
// 1. Copie este arquivo para secrets.h, na mesma pasta do .ino.
// 2. Preencha somente o bloco da rede escolhida em TIPO_REDE.
// 3. secrets.h está no .gitignore: confira com git status antes do commit.
//
// Os campos vazios são intencionais: o sketch detecta a falta de
// credenciais e avisa no Monitor Serial em vez de tentar conectar.
#pragma once

// WPA/WPA2-Personal
#define SECRET_WIFI_SSID ""
#define SECRET_WIFI_CHAVE ""

// WPA2-Enterprise
#define SECRET_WIFI_IDENTIDADE ""
#define SECRET_WIFI_USUARIO ""
#define SECRET_WIFI_SENHA_ENTERPRISE ""
