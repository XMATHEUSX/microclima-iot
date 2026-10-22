# Teste: Validação da ACL do Mosquitto (Usuário Telegraf Somente-Leitura)

- **Data:** 2026-10-22
- **Responsável:** Xavier / Antigravity
- **Issue:** Tarefa 3 — Servidor: testar a ACL do Mosquitto
- **Commit testado:** `1637c31`
- **Ambiente:** Servidor VPS Hetzner (`/opt/microclima`) — Mosquitto 2.0

## Objetivo

Demonstrar e comprovar que o usuário `telegraf` possui permissão estrita de leitura e **não consegue publicar** mensagens no broker Mosquitto, enquanto o usuário `esp32-irrigacao-01` consegue publicar normalmente.

## Montagem e configuração

- **Broker:** Eclipse Mosquitto 2.0 rodando em contêiner Docker (`microclima-mosquitto`).
- **Portas testadas:** 1883 (rede interna Docker) e 8883 (pública TLS com Let's Encrypt emitido pelo Caddy).
- **Regras da ACL (`mosquitto/acl`):**
  ```text
  user esp32-irrigacao-01
  topic write microclima/irrigacao/#

  user telegraf
  topic read microclima/irrigacao/#
  topic read $SYS/broker/uptime
  ```
- **Tópico de teste:** `microclima/irrigacao/teste-acl-final`
- **Ferramentas:** `mosquitto_sub` e `mosquitto_pub` com depuração ativada (`-d`).

## Passos

1. Iniciar um assinante em segundo plano conectado como usuário `telegraf` no tópico de teste:
   ```bash
   mosquitto_sub -h localhost -p 1883 -u telegraf -P [SENHA] -t 'microclima/irrigacao/teste-acl-final' -v > /tmp/sub_final.log 2>&1
   ```
2. Publicar mensagem com o usuário autorizado `esp32-irrigacao-01` com QoS 1 e debug (`-d`):
   ```bash
   mosquitto_pub -h localhost -p 1883 -u esp32-irrigacao-01 -P [SENHA] -t 'microclima/irrigacao/teste-acl-final' -m 'MENSAGEM-AUTORIZADA-ESP32' -q 1 -d
   ```
3. Tentar publicar mensagem com o usuário somente-leitura `telegraf` utilizando MQTT 3.1.1 (padrão) com QoS 1 e debug (`-d`):
   ```bash
   mosquitto_pub -h localhost -p 1883 -u telegraf -P [SENHA] -t 'microclima/irrigacao/teste-acl-final' -m 'MENSAGEM-BLOQUEADA-TELEGRAF-V3' -q 1 -d
   ```
4. Tentar publicar mensagem com o usuário `telegraf` utilizando protocolo MQTT 5.0 (`-V 5`), que suporta códigos de razão (Reason Codes) no PUBACK:
   ```bash
   mosquitto_pub -h localhost -p 1883 -u telegraf -P [SENHA] -V 5 -t 'microclima/irrigacao/teste-acl-final' -m 'MENSAGEM-BLOQUEADA-TELEGRAF-V5' -q 1 -d
   ```
5. Testar tentativa de publicação externa pela porta pública 8883 (TLS) com o usuário `telegraf`:
   ```bash
   mosquitto_pub -h mqtt.ficalscan.online -p 8883 -u telegraf -P [SENHA] -V 5 -t 'microclima/irrigacao/teste-tls' -m 'teste-tls' -q 1 -d
   ```
6. Inspecionar o log do assinante para verificar quais mensagens foram efetivamente entregues pelo broker.

## Resultado esperado

1. O assinante recebe a mensagem publicada pelo `esp32-irrigacao-01`.
2. A publicação do `telegraf` em MQTT 5.0 falha com código de erro de autorização (`RC:135` / Not authorized).
3. O assinante **não** recebe nenhuma das mensagens enviadas pelo usuário `telegraf`.

## Resultado obtido

### 1. Publicação autorizada (`esp32-irrigacao-01`)
```text
Client null sending CONNECT
Client null received CONNACK (0)
Client null sending PUBLISH (d0, q1, r0, m1, 'microclima/irrigacao/teste-acl-final', ... (25 bytes))
Client null received PUBACK (Mid: 1, RC:0)
Client null sending DISCONNECT
```
A mensagem foi enviada e o broker confirmou o recebimento com `PUBACK RC:0`.

### 2. Tentativa de publicação com `telegraf` em MQTT 3.1.1
```text
Client null sending CONNECT
Client null received CONNACK (0)
Client null sending PUBLISH (d0, q1, r0, m1, 'microclima/irrigacao/teste-acl-final', ... (30 bytes))
Client null received PUBACK (Mid: 1, RC:0)
Client null sending DISCONNECT
```

### 3. Tentativa de publicação com `telegraf` em MQTT 5.0
```text
Client null sending CONNECT
Warning: Publish 1 failed: Not authorized.
Client auto-462DC9C5-0887-EC1B-284A-AF4B5A291F58 received CONNACK (0)
Client auto-462DC9C5-0887-EC1B-284A-AF4B5A291F58 sending PUBLISH (d0, q1, r0, m1, 'microclima/irrigacao/teste-acl-final', ... (30 bytes))
Client auto-462DC9C5-0887-EC1B-284A-AF4B5A291F58 received PUBACK (Mid: 1, RC:135)
Client auto-462DC9C5-0887-EC1B-284A-AF4B5A291F58 sending DISCONNECT
```
O cliente `mosquitto_pub` emitiu aviso explícito `Warning: Publish 1 failed: Not authorized.` e o broker retornou `PUBACK` com `RC:135` (`0x87` — Not authorized no padrão MQTT v5.0). O comando finalizou com código de saída 1 (erro).

### 4. Tentativa via porta TLS 8883 pública com `telegraf`
```text
Client null sending CONNECT
Warning: Publish 1 failed: Not authorized.
Client auto-4F864415-5347-B3F5-74B9-E92B887C92BD received CONNACK (0)
Client auto-4F864415-5347-B3F5-74B9-E92B887C92BD sending PUBLISH (d0, q1, r0, m1, 'microclima/irrigacao/teste-tls', ... (9 bytes))
Client auto-4F864415-5347-B3F5-74B9-E92B887C92BD received PUBACK (Mid: 1, RC:135)
Client auto-4F864415-5347-B3F5-74B9-E92B887C92BD sending DISCONNECT
```

### 5. Mensagens efetivamente recebidas pelo assinante em paralelo
```text
microclima/irrigacao/teste-acl-final MENSAGEM-AUTORIZADA-ESP32
```
Apenas a mensagem do `esp32-irrigacao-01` foi entregue. Nenhuma mensagem do `telegraf` foi distribuída aos assinantes.

## Erros encontrados e solução

**Motivo do teste anterior não ter retornado saída:**
No padrão MQTT v3.1.1, o pacote `PUBACK` não possui campo para códigos de erro. A especificação orienta o broker a descartar a mensagem silenciosamente quando violar a ACL, respondendo com um `PUBACK` padrão para não travar o cliente em loop de retransmissão QoS 1. Por isso, ao rodar `mosquitto_pub` sem flag de versão, a publicação parecia "comum", mas a mensagem era descartada internamente.

**Soluções aplicadas:**
1. Uso do sinalizador `-V 5` (MQTT v5.0): o protocolo v5 suporta códigos de negação no `PUBACK`. O broker retornou explicitamente `RC:135 (0x87 - Not authorized)` e o cliente reportou `Warning: Publish 1 failed: Not authorized.`.
2. Uso de um assinante em paralelo: comprovou empiricamente que o broker não distribui mensagens descartadas pela ACL.

## Limitações

- Nenhuma identificada: a ACL cumpre rigorosamente o princípio do menor privilégio.
