# Firmware — ESP32 irrigação

PlatformIO + framework Arduino (ESP32 core 2.x / ESP-IDF 4.4) com FreeRTOS. Arquitetura em [docs/arquitetura.md](../../docs/arquitetura.md); ligações em [hardware/ligacoes.md](../../hardware/ligacoes.md).

## Ambientes

| Ambiente | Uso |
|---|---|
| `esp32-1canal` (padrão) | **comece por aqui**: um sensor, uma bomba, boia |
| `esp32-4canais` | MVP completo |
| `native` | testes unitários no PC |

## Gravar

```mermaid
flowchart LR
    A["pip install platformio"] --> B["./scripts/baixar-ca.sh<br/>data/ca.pem"] --> C["cp secrets.ini.example secrets.ini<br/>(opcional: Wi-Fi, broker, usuário)"] --> D["pio run -e esp32-1canal -t uploadfs<br/>página + ca.pem no LittleFS"] --> E["pio run -e esp32-1canal -t upload<br/>firmware"] --> F["pio device monitor<br/>115200"]
```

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
>
> A velocidade de gravação está em 115200: 921600 falhou na verificação do flash com o conversor CH343 da placa usada.

## Configuração remota

O `platformio.ini` compila com `-DMC_COMANDO_REMOTO=1`: o ESP32 assina o tópico `microclima/irrigacao/comando/config` e aceita alterações de limites, tempos e habilitação dos vasos, validadas como na página local. Assina também `microclima/irrigacao/comando/regar`, que pede um pulso de rega em um vaso; o pedido só leva o vaso, e as travas (boia, sensor, umidade, bomba ocupada, 10 minutos por vaso) ficam em `src/irrigation/rega_manual.h`, com testes. Troque o valor para `0` e o firmware volta a ser apenas publicador. Uso e regras: [docs/configuracao.md](../../docs/configuracao.md#configuração-remota-mqtt).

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
src/sensors/            soil_calc.h (lógica pura) + ambiente_calc.h (lógica pura) + sensores.cpp (ADC, boia, I²C)
src/irrigation/         irrigation_logic.h (lógica pura) + bombas.cpp + controle.cpp (tarefa)
src/autonomy/           autonomy_calc.h (lógica pura)
src/storage/            validacao.h (lógica pura) + nvs_config.cpp + fila_offline.cpp
src/rtc/                relogio.cpp (DS3231 + NTP)
src/mqtt/               cliente_mqtt.cpp (esp-mqtt) + telemetria.cpp (payloads, fila, publicação)
                        + comando_remoto.cpp (configuração remota por MQTT)
src/storage/campos_json.h   leitura de campos JSON, comum à página e ao comando remoto
src/net/                wifi_mgr.cpp (estação + ponto de acesso, mDNS)
src/web/                portal.cpp (API) + data/index.html (página)
test/test_logica/       testes Unity
```

## Ordem de inicialização

```mermaid
flowchart LR
    A["bombas::iniciar()<br/>todas desligadas"] --> B["NVS: configuração,<br/>autonomia, rede, boot"] --> C["LittleFS: fila,<br/>página, ca.pem"] --> D["RTC DS3231<br/>→ relógio do sistema"] --> E["tarefa de controle<br/>(watchdog)"] --> F["Wi-Fi / AP<br/>mDNS"] --> G["página web<br/>MQTT/TLS · NTP"]
    style A fill:#fde8ea,stroke:#d7263d
```

A primeira instrução do `setup()` desliga as bombas; tudo o que depende de rede vem por último e nunca bloqueia a tarefa de controle.

## Monitor serial — mensagens esperadas no primeiro boot

```text
[microclima] firmware 0.1.0, 1 vaso(s)
[relogio] horario carregado do RTC: ...      (ou "RTC DS3231 nao encontrado")
[fila] cabeca=1 cauda=1 desloc=0 pendente=0 B descartes=0
[wifi] ponto de acesso 'microclima-XXXX' ativo em http://192.168.4.1
[microclima] boot #1 pronto
```

Com `secrets.ini` e a VPS no ar, a sequência completa (Wi-Fi, TLS, recusa sem senha, conexão, fila) está registrada em [evidencias/2026-10-22-esp32-real-vps-mqtt-tls.md](../../evidencias/2026-10-22-esp32-real-vps-mqtt-tls.md).

## Passo a passo em bancada (canal único)

1. **Sem bomba conectada:** gravar, abrir o monitor e a página; conferir que a leitura do sensor muda entre ar e água.
2. Ligar a boia; conferir `boia normal/baixo` na página ao mover a boia e ao desconectar o fio (deve indicar **baixo**).
3. Ligar o driver com um LED/multímetro no lugar da bomba; usar **Ligar bomba** (teste) e conferir o tempo.
4. Conectar a bomba, calibrar sensor e vazão ([calibracao.md](../../docs/calibracao.md)).
5. Com tudo validado, gravar `esp32-4canais` e repetir 1–4 para cada canal.

Os critérios de aprovação de cada etapa estão em [docs/testes.md](../../docs/testes.md) (T3 a T9).
