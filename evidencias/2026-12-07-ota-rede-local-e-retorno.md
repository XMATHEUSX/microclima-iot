# Teste: OTA pela rede local e retorno automático

- **Data:** 07/12/2026
- **Responsável:** Matheus
- **Issue:** sem issue
- **Commit testado:** `4f24e7f` (com `5eae2e4` e `64ecc3b`)
- **Firmware:** `firmware/esp32-irrigacao`, ambiente `esp32-4canais`

## Objetivo

Demonstrar que a atualização pela página (`POST /api/ota`) grava e confirma um firmware bom, desfaz sozinha um firmware que perde a rede, e não pode ser usada sem a senha de admin.

## Montagem e configuração

ESP32 DevKit (ESP32-D0WDQ6 rev 1.0) na bancada, alimentado pelo USB do computador, com boia e sensores 1 e 2 ligados. Wi-Fi doméstico, broker `mqtt.ficalscan.online` por MQTT com TLS. Observação pelo Monitor Serial (115200 baud) e por `curl` em `/api/status`. Senha de admin da página já trocada (a de fábrica bloqueia o OTA).

```mermaid
sequenceDiagram
    participant P as Página
    participant E as ESP32
    participant B as Bootloader
    P->>E: POST /api/ota (firmware.bin + senha)
    E->>E: grava na outra partição de app
    E->>B: reinicia
    B->>E: boot no firmware novo, em prova
    alt 60 s de pé e sinal de vida pela rede
        E->>B: confirma o firmware novo
    else 5 min sem rede, ou reinício antes de confirmar
        E->>B: marca como inválido e reinicia
        B->>E: boot no firmware anterior
    end
```

## Passos

1. Enviar `POST /api/ota` sem senha e sem arquivo, com a placa no firmware `64ecc3b`.
2. Corrigir o defeito encontrado no passo 1, compilar e enviar o `firmware.bin` corrigido pela seção "Atualizar firmware" da página.
3. Repetir o pedido do passo 1.
4. Compilar um firmware de teste que tenta entrar em uma rede Wi-Fi inexistente (alteração local, não versionada) e enviá-lo pela página.
5. Aguardar 5 minutos sem tocar na placa.

## Resultado esperado

Firmware bom confirmado após 60 s. Firmware sem rede desfeito aos 5 minutos, com a placa de volta ao firmware anterior e à rede. Pedido sem senha recusado com 401, sem efeito na placa.

## Resultado obtido

Passo 1, defeito encontrado: o pedido reiniciou a placa.

```text
03:15:52 Guru Meditation Error: Core  1 panic'ed (LoadProhibited). Exception was unhandled.
03:15:52 EXCVADDR: 0x00000000
   WebServer::upload() ... h_ota_upload at src/web/portal.cpp:417
03:15:52 Rebooting...
```

Passo 2, firmware bom enviado pela página e confirmado:

```text
03:19:43 [ota] recebendo firmware.bin
03:19:54 [ota] 1126256 bytes gravados
03:19:56 rst:0xc (SW_CPU_RESET),boot:0x13 (SPI_FAST_FLASH_BOOT)
03:19:57 [ota] firmware novo em prova: confirma em ate 5 min ou volta ao anterior
03:19:57 [microclima] boot #1668 pronto
03:20:00 [wifi] conectado, IP 192.168.2.109 (http://microclima.local)
03:20:06 [mqtt] conectado
03:20:56 [ota] firmware novo confirmado
```

Passo 3, o mesmo pedido já não derruba a placa (uptime de 90 s para 94 s):

```text
$ curl -X POST -H "X-Requested-With: fetch" http://192.168.2.109/api/ota
{"erros":["senha necessaria"]} -> HTTP 401
```

Passos 4 e 5, firmware sem rede desfeito sozinho:

```text
03:24:44 [ota] recebendo firmware-QUEBRADO-teste.bin
03:24:55 [ota] 1126368 bytes gravados
03:24:57 rst:0xc (SW_CPU_RESET),boot:0x13 (SPI_FAST_FLASH_BOOT)
03:24:58 [TESTE] firmware quebrado de proposito: Wi-Fi errado
03:24:58 [ota] firmware novo em prova: confirma em ate 5 min ou volta ao anterior
03:24:58 [microclima] boot #1670 pronto
03:25:00 [evento] boia_normal vaso=0 dur=0
03:27:58 [wifi] ponto de acesso 'microclima-88E4' ativo em http://192.168.4.1
03:29:58 [ota] sem sinal de vida pela rede: voltando ao firmware anterior
03:29:58 rst:0xc (SW_CPU_RESET),boot:0x13 (SPI_FAST_FLASH_BOOT)
03:29:59 [microclima] boot #1671 pronto
03:30:03 [wifi] conectado, IP 192.168.2.109 (http://microclima.local)
03:30:09 [mqtt] conectado
```

Depois do retorno: `uptime 48 s`, Wi-Fi e MQTT conectados, boia normal, nenhuma bomba ligada, configuração e senha preservadas.

## Erros encontrados e solução

Um `POST` em `/api/ota` que não fosse multipart caía no modo "raw" do `WebServer`, em que não existe upload, e o handler lia um ponteiro nulo. A placa reiniciava antes de conferir a senha, então qualquer aparelho da rede a derrubava. Corrigido no commit `4f24e7f`: o handler ignora pedidos que não sejam `multipart/form-data`.

## Limitações

- O retorno foi provado só pelo prazo de 5 minutos. O outro caminho, reinício antes da confirmação, não foi provocado.
- A recusa com a senha de fábrica (403) e a recusa com bomba ligada (409) não foram exercitadas na placa; só compilam e foram revisadas no código.
- A senha trafega em HTTP simples na rede local e a imagem não é assinada.
- Um firmware que conecta normalmente mas rega errado passa na prova.
- Horários do relógio do computador que lia a serial.

## Capturas

- Nenhuma. O registro é o texto do Monitor Serial acima.
