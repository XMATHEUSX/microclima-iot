# Firmware — ESP32 irrigação

PlatformIO + framework Arduino (ESP32 core 2.x / ESP-IDF 4.4) com FreeRTOS. Arquitetura em [docs/arquitetura.md](../../docs/arquitetura.md).

## Ambientes

| Ambiente | Uso |
|---|---|
| `esp32-1canal` (padrão) | **comece por aqui**: um sensor, uma bomba, boia |
| `esp32-4canais` | MVP completo |
| `native` | testes unitários no PC |

## Gravar

```bash
pip install platformio              # ou a extensão PlatformIO do VS Code

./scripts/baixar-ca.sh              # data/ca.pem (raízes Let's Encrypt, para MQTT/TLS)
cp secrets.ini.example secrets.ini  # opcional: Wi-Fi, broker e usuário MQTT já na 1ª gravação
pio run -e esp32-1canal -t uploadfs # página web + ca.pem (LittleFS)
pio run -e esp32-1canal -t upload   # firmware
pio device monitor                  # 115200 baud
```

Sem `secrets.ini`, o ESP32 abre o ponto de acesso `microclima-XXXX` (senha `MC_AP_SENHA`) e a configuração é feita em `http://192.168.4.1`. Com ele, a placa já entra na sua rede e a página fica em `http://microclima.local`; só falta digitar a **senha do MQTT** em *Rede e MQTT* (ela nunca vai para o `secrets.ini`). A semente vale só enquanto a NVS está vazia; depois, a página manda.

Antes de gravar para uso real, troque `MC_AP_SENHA` e `MC_ADMIN_SENHA_PADRAO` no `platformio.ini` (e depois troque a senha da página por ela mesma).

> `uploadfs` sobrescreve o LittleFS inteiro, **incluindo a fila offline**. Com dados pendentes, deixe a fila esvaziar antes (`fila_bytes = 0` na página).

## Testar sem hardware

```bash
pio test -e native
```

## Estrutura

```text
include/config.h        pinos, tetos de segurança, tamanhos
include/tipos.h         ConfigVaso, ConfigGlobal, Evento
src/main.cpp            ordem de inicialização
src/app_state.*         estado compartilhado, mutex, filas FreeRTOS
src/sensors/            soil_calc.h (lógica pura) + sensores.cpp (ADC, boia)
src/irrigation/         irrigation_logic.h (lógica pura) + bombas.cpp + controle.cpp (tarefa)
src/autonomy/           autonomy_calc.h (lógica pura)
src/storage/            validacao.h (lógica pura) + nvs_config.cpp + fila_offline.cpp
src/rtc/                relogio.cpp (DS3231 + NTP)
src/mqtt/               cliente_mqtt.cpp (esp-mqtt) + telemetria.cpp (payloads, fila, publicação)
src/net/                wifi_mgr.cpp (estação + ponto de acesso, mDNS)
src/web/                portal.cpp (API) + data/index.html (página)
test/test_logica/       testes Unity
```

## Monitor serial — mensagens esperadas no primeiro boot

```text
[microclima] firmware 0.1.0, 1 vaso(s)
[relogio] horario carregado do RTC: ...      (ou "RTC DS3231 nao encontrado")
[fila] cabeca=1 cauda=1 desloc=0 pendente=0 B descartes=0
[wifi] ponto de acesso 'microclima-XXXX' ativo em http://192.168.4.1
[microclima] boot #1 pronto
```

## Passo a passo em bancada (canal único)

1. **Sem bomba conectada:** gravar, abrir o monitor e a página; conferir que a leitura do sensor muda entre ar e água.
2. Ligar a boia; conferir `boia normal/baixo` na página ao mover a boia e ao desconectar o fio (deve indicar **baixo**).
3. Ligar o driver com um LED/multímetro no lugar da bomba; usar **Ligar bomba** (teste) e conferir o tempo.
4. Conectar a bomba, calibrar sensor e vazão ([calibracao.md](../../docs/calibracao.md)).
5. Com tudo validado, gravar `esp32-4canais` e repetir 1–4 para cada canal.
