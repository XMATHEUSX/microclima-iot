# Evidências

Registro dos testes, limitações, erros e soluções do projeto. Cada teste recebe um arquivo próprio, ligado à Issue ou ao teste de [docs/testes.md](../docs/testes.md) que o justificou.

## Como registrar um teste

```mermaid
flowchart LR
    A["copiar modelo-teste.md<br/>para AAAA-MM-DD-nome-curto.md"] --> B["preencher objetivo, montagem,<br/>passos, resultado esperado"] --> C["executar e colar<br/>o resultado obtido"] --> D["capturas em capturas/<br/>com o mesmo prefixo de data"] --> E["citar commit testado<br/>e Issue/teste"] --> F["commit no mesmo dia"]
```

1. Copie [`modelo-teste.md`](modelo-teste.md) para `AAAA-MM-DD-nome-curto.md`.
2. Preencha objetivo, montagem, passos, resultado esperado e resultado obtido.
3. Guarde capturas em `capturas/` com o mesmo prefixo de data.
4. Cite o commit testado e a Issue ou o número do teste (T1–T13).

Nunca inclua senhas, tokens, SSID privado ou dados pessoais em capturas. Recorte o Monitor Serial antes de salvar a imagem, se necessário.

## Registros

| Data | Teste | Resultado | Arquivo |
|---|---|---|---|
| 2026-10-22 | ACL do Mosquitto: usuário `telegraf` somente leitura, `esp32-irrigacao-01` publica | aprovado | [2026-10-22-validacao-acl-mosquitto.md](2026-10-22-validacao-acl-mosquitto.md) |
| 2026-11-12 | Configuração remota por MQTT: ACL do `operador` e script `config-remota.sh` em broker local (sem ESP32) | aprovado em broker local; falta hardware e servidor | [2026-11-12-config-remota-acl-e-script.md](2026-11-12-config-remota-acl-e-script.md) |
| 2026-10-22 | Primeira conexão do ESP32 real com a VPS: Wi-Fi, TLS, autenticação, Telegraf, fila offline entre boots, alerta de offline | aprovado | [2026-10-22-esp32-real-vps-mqtt-tls.md](2026-10-22-esp32-real-vps-mqtt-tls.md) |
| 2026-12-07 | OTA pela rede local: firmware bom confirmado em 60 s, firmware sem rede desfeito em 5 min, pedido sem senha recusado | aprovado; achou e corrigiu um reinício por pedido sem arquivo | [2026-12-07-ota-rede-local-e-retorno.md](2026-12-07-ota-rede-local-e-retorno.md) |
| 2026-12-07 | App do celular com a placa real: rega aceita, recusas por ciclo e boia baixa, limites pelo app, alerta da boia e acesso pelo 4G | aprovado; faltam capturas e a recusa por intervalo de 10 min | [2026-12-07-app-com-a-placa.md](2026-12-07-app-com-a-placa.md) |
| 2026-12-07 | Bancada: rega automática só no vaso seco, boia baixa bloqueando, persistência, calibração dos sensores e vazão das bombas | aprovado com 2 canais; faltam T4 e o corte durante o pulso | [2026-12-07-bancada-rega-boia-calibracao.md](2026-12-07-bancada-rega-boia-calibracao.md) |
| 2026-12-07 | Ocorrência: reinícios por queda de tensão na fonte e no USB | resolvido com alimentação por USB e troca do cabo; causa na fonte não isolada | [2026-12-07-queda-de-tensao.md](2026-12-07-queda-de-tensao.md) |

## Pendentes

A lista completa de pendências do projeto (hardware, documentação, servidor) está em [docs/pendencias.md](../docs/pendencias.md); aqui ficam só os testes a registrar.

| Teste | Origem | Precisa de | Previsto |
|---|---|---|---|
| Publicação de estado MQTT da Aula 5 no broker EMQX | Issue [#1](https://github.com/XMATHEUSX/microclima-iot/issues/1) | só o ESP32 | S0 do [cronograma](../docs/cronograma.md) |
| Last Will após desligamento abrupto do ESP32 | Issue [#2](https://github.com/XMATHEUSX/microclima-iot/issues/2) | só o ESP32 | S0 |
| T3, T4, T5, T6, T9 (um canal) | [testes.md](../docs/testes.md) | sensor, bomba, boia, RTC | S1 |
| T1, T2, T11, T12 (quatro canais) | testes.md | 4 sensores, 4 bombas | S2 |
| T7, T8, T10 (integração e offline) | testes.md | montagem completa | S3 |
| T13 (72 horas) | testes.md | vasos instalados e calibrados | S4 |
