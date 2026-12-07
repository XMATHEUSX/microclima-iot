# Pendências

Lista exata do que falta para o MVP, levantada em 29/10/2026. O que já está pronto ficou de fora de propósito; o estado geral está em [cronograma.md](cronograma.md#onde-o-projeto-está-2910). Cada item aponta o documento que descreve como fazê-lo e a semana do cronograma em que entra.

**Nesta página:** [Caminho crítico](#caminho-crítico) · [Hardware e bancada](#1-hardware-e-bancada) · [Testes e evidências](#2-testes-e-evidências) · [Documentação, relatório e apresentação](#3-documentação-relatório-e-apresentação) · [Servidor e firmware](#4-servidor-e-firmware-opcionais) · [Configuração remota](#5-configuração-remota-por-mqtt-fora-do-mvp) · [App do celular](#6-app-do-celular-bônus-fora-do-mvp) · [Como manter esta lista](#como-manter-esta-lista)

## Caminho crítico

```mermaid
flowchart LR
    H1["H1 conferir pedido<br/>e comprar o que falta"] --> HW(["componentes<br/>chegam após 10/11"])
    TA["T-A, T-B<br/>Issues 1 e 2"] --> HW
    TC["T-C arquivos de<br/>evidência T1–T12"] --> HW
    D5["D5 rascunho<br/>do relatório"] --> HW
    HW --> S1["S1 um canal<br/>H2 H4 H5 H6<br/>T3 T4 T5 T6 T9"]
    S1 --> S2["S2 quatro canais<br/>H3 H7 H8<br/>T1 T2 T11 T12<br/>calibração"]
    S2 --> S3["S3 integração<br/>T10 T7 T8<br/>histórico 2 dias"]
    S3 --> S4["S4 T13 72 h<br/>D1 D2 D7"]
    S4 --> S5["S5 D5 D6 D8 D10<br/>apresentação"]
    style HW fill:#fff3cd,stroke:#d39e00
    style S4 fill:#f8d7da,stroke:#c9302c
```

Resumo: H1 hoje; T-A, T-B, T-C e o rascunho do relatório (D5) até 10/11; depois H2 a H8 e os testes na ordem acima até 29/11; T13 de 30/11 a 03/12; entrega na semana de 07/12. O único item sem data que depende só de uma decisão é o desenho no Fritzing (D4).

## 1. Hardware e bancada

Bloqueado até os componentes chegarem, exceto H1.

| # | Item | Depende de | Onde está descrito | Semana |
|---|---|---|---|---|
| H1 | Conferir o pedido contra a lista de componentes e comprar localmente o que não veio: fonte 5 V 3 A, capacitor 470–1000 µF, reservatório com tampa, mangueira de silicone, protoboard ou placa de bornes, diodos 1N4007, conector P4 | nada | [lista-componentes.md](../hardware/lista-componentes.md) | S0 |
| H2 | Imprimir uma cabeça modular (vaso 1) e conferir o encaixe do sensor, da borda do vaso, da mangueira e do cabo | impressora 3D | [modelos/README.md](../hardware/modelos/README.md) | S1 |
| H3 | Corrigir `pcb_w`, `borda`, `mang_od` e `cabo_d` no modelo e imprimir as quatro | H2 e sensores reais | idem | S2 |
| H4 | Testar cada um dos 5 sensores em 3,3 V no ar e na água; separar o reserva | sensores | [calibracao.md](calibracao.md) | S1 |
| H5 | ~~Conferir se o relé HW-316A é ativo em nível baixo; se for, trocar `BOMBA_ATIVA_EM_ALTO` para `false` em `config.h`~~ Feito em 11/11: ativo em nível baixo (IN1 no GND: clique e LED), `config.h` corrigido no commit `3633083`. Falta a conferência de continuidade COM–NO com multímetro | relé | [ligacoes.md](../hardware/ligacoes.md) | S1 |
| H6 | Primeiro boot com as bombas desconectadas, observando se algum relé estala no reset; se estalar, pull-ups de 4,7–10 kΩ | H5 | idem | S1 |
| H7 | Montagem completa: fonte, ESP32, relé, 4 bombas, 4 sensores, boia, RTC, caixa da eletrônica acima do nível da água, cabos identificados | H1–H6 | [ligacoes.md](../hardware/ligacoes.md) | S2 |
| H8 | Vasos com substrato e plantas, cabeças instaladas, mangueiras passadas | H3 e H7 | [cabeca-modular.md](../hardware/cabeca-modular.md) | S2 |
| H9 | Decidir se o SHT31 e o BH1750 entram na montagem (opcionais, fora dos critérios de aceite) | terem sido comprados | [topicos-mqtt.md](topicos-mqtt.md) | S2 |

## 2. Testes e evidências

Nenhum teste de bancada foi executado ainda. A pasta `evidencias/` tem só os dois registros de 22/10 (ESP32 real na VPS e ACL do Mosquitto).

| # | Item | Precisa de | Semana |
|---|---|---|---|
| T-A | Issue [#1](https://github.com/XMATHEUSX/microclima-iot/issues/1): rodar o sketch da Aula 5 no EMQX, capturar o MQTTX Web, registrar em `evidencias/` e fechar | só o ESP32 | S0 |
| T-B | Issue [#2](https://github.com/XMATHEUSX/microclima-iot/issues/2): cortar a alimentação, medir o tempo até o Last Will, verificar que o `online` retido sobrescreve o `offline` antigo, registrar e fechar | só o ESP32 | S0 |
| T-C | Criar os 12 arquivos de evidência de T1 a T12 a partir de [modelo-teste.md](../evidencias/modelo-teste.md), já com objetivo, montagem e passos preenchidos | nada | S0 |
| Nuvem | Marcar formalmente os três primeiros itens da integração da nuvem em [testes.md](testes.md#2-integração-da-nuvem-sem-esp32): 48 pontos de umidade, deduplicação do evento repetido e todos os painéis com dados. Só a ACL tem evidência | VPS | S0 |
| T3, T4, T5, T6, T9 | Um canal: bomba correta, tempo máximo, boia (inclusive fio solto e corte durante o pulso), persistência na NVS, horário sem internet | H4 a H6 | S1 |
| Calibração 1 | Pontos seco e molhado do sensor 1 e vazão da bomba 1 em 3 medições | S1 | S1 |
| T1, T2, T11, T12 | Quatro canais: leitura independente, limites próprios, vaso sem resposta, dados insuficientes | H7 | S2 |
| Calibração 2 | Tabela de calibração completa dos 4 sensores e das 4 bombas, mais `reserva_ml` da boia | H7 | S2 |
| T10, T7, T8 | Caminho completo por 1 h, 2 h sem roteador, reenvio sem duplicação com reinício durante a drenagem e consulta Flux de `msg_id` | H8 | S3 |
| Histórico | Sistema ligado sem interrupção a partir de 27/11 para os 2 dias que a autonomia exige | T10 | S3 |
| T13 | 72 h de 30/11 a 03/12: medição diária de volume medido e estimado, uma queda de internet de 1 h ou mais, tabela de erro preenchida | tudo acima | S4 |

## 3. Documentação, relatório e apresentação

| # | Item | Situação | Semana |
|---|---|---|---|
| D1 | Fotos reais: bancada montada, vasos com as cabeças, caixa da eletrônica | não existem; `evidencias/capturas/` está vazia | S2–S3 |
| D2 | Captura do dashboard do Grafana com dados de sensor real | o InfluxDB só tem dados simulados e os do ESP32 sem sensores de 22/10 | S3 |
| D3 | Captura da página local do ESP32 com os quatro vasos | precisa do ESP32 ligado com `esp32-4canais` | S2 |
| D4 | Desenho de protoboard no Fritzing, além do [esquema em SVG](img/ligacoes-esquema.svg) | opcional; exportar PNG para `docs/img/` e referenciar em `hardware/ligacoes.md` | decisão |
| D5 | Relatório final. Não existe rascunho. Seções que já podem ser escritas hoje: problema, público, dados, arquitetura, decisão local de rega, camadas de segurança, MQTT/TLS, offline, autonomia, VPS. Seções que esperam a bancada: resultados de T1 a T13, tabela de calibração, erro estimado × medido, limitações | 0 % | S0 e S4 |
| D6 | Slides finais. O único arquivo é o pitch de 10/09, anterior a todo o firmware e à VPS | desatualizado | S0 e S5 |
| D7 | Vídeo de reserva da demonstração, gravado durante o T13 | — | S4 |
| D8 | Atualizar o README ao fim: trocar o status "validação em bancada" pelo resultado, badge de testes com o número final, passo 15 da ordem de implementação revisado | — | S5 |
| D9 | `handoff.md` ficou no formato original por ser a especificação de entrada. Receber o mesmo padrão visual é opcional | decisão | — |
| D10 | Tag `v1.0.0` no commit testado. O merge de `feature/status-mqtt` em `main` foi feito em 29/10; dali em diante `main` recebe os commits da bancada conforme forem validados | tag pendente | S5 |

## 4. Servidor e firmware (opcionais)

Não bloqueiam o MVP; estão listados como limitações em [instalacao-vps.md](instalacao-vps.md#segurança--limitações-conhecidas-do-mvp).

- **Tokens com escopo no InfluxDB** para o Telegraf e o Grafana, em vez do token de administrador.
- **Cópia dos backups para fora do servidor** de tempos em tempos.
- **Senhas padrão** `MC_AP_SENHA` e `MC_ADMIN_SENHA_PADRAO` trocadas no `platformio.ini` antes da gravação de uso real.
- **Alerta de dispositivo offline** fica disparado no ntfy enquanto o ESP32 não estiver conectado de forma contínua. É esperado; silenciar até a S3 se incomodar.

## 5. Configuração remota por MQTT (fora do MVP)

Adicionada em 12/11. O código compila para os dois ambientes, as guardas têm testes unitários e a ACL e o script foram testados em um broker local ([evidência](../evidencias/2026-11-12-config-remota-acl-e-script.md)). A parte do servidor foi aplicada e verificada em 12/11. **Ainda não rodou no ESP32.**

| # | Item | Depende de |
|---|---|---|
| R1 | Gravar o firmware com `MC_COMANDO_REMOTO=1` e conferir no monitor serial a linha `[comando] configuracao remota ativa` | ESP32 |
| R2 | ~~No servidor: preencher `MQTT_OPERADOR_SENHA` no `.env`, enviar a ACL nova, rodar `criar-usuarios-mqtt.sh` e recarregar o Mosquitto~~ Feito em 12/11, com backup em `/opt/backups/microclima/config-remota-20261112-222712` ([evidência](../evidencias/2026-11-12-config-remota-acl-e-script.md#no-servidor-1211)) | acesso ao servidor |
| R3 | Teste de ponta a ponta: `config-remota.sh vaso 1 limite_seco=30`, conferir a resposta, o tópico `config` e o evento `config_alterada_remota` no Grafana | R1 e R2 |
| R4 | Testes negativos no ESP32 real: campo `cal_seco_mv`, valor fora da faixa, JSON inválido, mensagem retida, dois comandos em menos de 5 s | R3 |
| R5 | Conferir que a rega e a fila offline não mudam de comportamento com a assinatura ativa (repetir T7 e T10) | S3 |

## 6. App do celular (bônus, fora do MVP)

Adicionado em 06/12. O firmware (`comando/regar`), o backend e o PWA estão no repositório, com testes: 55 no firmware e 29 no backend. O app foi percorrido em uma bancada local com dispositivo simulado. **Nada foi aplicado no servidor nem gravado na placa.** Descrição completa em [app-clima.md](app-clima.md).

| # | Item | Depende de |
|---|---|---|
| A1 | Criar o registro DNS `clima.ficalscan.online` (tipo A, somente DNS) | nada |
| A2 | Deploy, `preparar-app.sh`, usuário e senha do app, usuário MQTT `app-clima` e ativar o perfil `app` ([passo a passo](app-clima.md#instalação-no-servidor)) | acesso ao servidor |
| A3 | Colar o bloco `clima.*` no Caddy compartilhado e recarregar | A1 e A2 |
| A4 | Gravar o firmware com `comando/regar` na placa | fim do teste contínuo |
| A5 | No Android e no iPhone: abrir, entrar, instalar na tela inicial e ver os 2 vasos atualizando | A3 |
| A6 | Mudar um limite pelo app e conferir na página local do ESP32 e no tópico `config` | A5 |
| A7 | Regar agora: aceito com o vaso abaixo do limite de retorno; recusado com boia baixa, com o vaso úmido e na segunda tentativa antes de 10 minutos; evento `rega_manual` no Grafana | A4 e A5 |
| A8 | ~~Ativar as notificações, enviar o teste e trocar a política de alertas do ntfy para `app-microclima`~~ feito em 07/12/2026; falta só provocar um alerta real (boia baixa) e ver chegar | A5 |
| A9 | Conferir nos logs do Grafana, depois do deploy, se o ponto de contato `app-microclima` foi provisionado sem erro | A2 |

## Como manter esta lista

1. Ao concluir um item, risque a linha (`~~texto~~`) e aponte a evidência ou o commit.
2. Item novo entra na tabela da frente correspondente, com dependência e semana.
3. Ao fim de cada semana, conferir esta página junto com as caixas do [cronograma](cronograma.md#semana-a-semana).

**Veja também:** [cronograma.md](cronograma.md) · [testes.md](testes.md) · [../evidencias/README.md](../evidencias/README.md#pendentes)
