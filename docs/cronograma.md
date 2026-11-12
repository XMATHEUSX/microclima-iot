# Cronograma

Plano semanal de 29/10/2026 até a apresentação final. Semanas de segunda a domingo.

> **Restrições assumidas:**
> - **Componentes chegam depois de 10/11.** Até lá só há o ESP32; nenhum teste com sensor, bomba, boia ou RTC é possível.
> - **Apresentação final na semana de 7 a 11 de dezembro** (semana 17 do semestre, contando a partir da "Semana 6" de 24/09 registrada em `evidencias/`). Se a data real for outra, desloque S5 e mantenha a ordem.
>
> Entre a chegada dos componentes e a apresentação há **menos de 4 semanas**, e o teste de 72 h consome uma delas. Por isso relatório e slides são escritos **antes** do hardware chegar e durante o teste de 72 h, não no fim.

```mermaid
gantt
    title Microclima IoT · 29/10 a 11/12/2026
    dateFormat YYYY-MM-DD
    axisFormat %d/%m
    todayMarker stroke-width:2px,stroke:#d7263d
    section Sem hardware
    S0 pendências, bancada preparada, relatório e slides em rascunho :active, s0, 2026-10-29, 2026-11-10
    Chegada dos componentes                                          :milestone, m0, 2026-11-10, 0d
    section Bancada
    S1 um canal (T3 T4 T5 T6 T9)                                     :s1, 2026-11-11, 2026-11-15
    S2 quatro canais, calibração, montagem (T1 T2 T11 T12)           :s2, 2026-11-16, 2026-11-22
    S3 integração e offline (T10 T7 T8)                              :s3, 2026-11-23, 2026-11-29
    Sistema ligado para 2 dias de histórico                          :crit, h, 2026-11-27, 2026-11-30
    section Campo
    S4 teste de 72 h (T13)                                           :crit, s4, 2026-11-30, 2026-12-03
    Análise e decisão de repetir                                     :s4b, 2026-12-04, 2026-12-06
    section Entrega
    S5 relatório final, README, tag v1.0.0, apresentação             :s5, 2026-12-07, 2026-12-11
```

## Onde o projeto está (29/10)

A lista item a item, com dependências e documento de referência, está em [pendencias.md](pendencias.md).

| Pronto | Pendente |
|---|---|
| Firmware dos passos 1–13 da [ordem de implementação](../README.md#ordem-de-implementação), 40 testes unitários passando | Nenhum passo validado com sensor, bomba, boia ou RTC reais |
| Pipeline Mosquitto → Telegraf → InfluxDB → Grafana com dados simulados; alertas por ntfy | Dashboards e alertas ainda não viram dados de sensor real |
| ESP32 real conectado à VPS por MQTT/TLS, fila offline entre boots ([evidência](../evidencias/2026-10-22-esp32-real-vps-mqtt-tls.md)) | Testes de bancada T1–T12 e o teste de 72 h (T13) de [testes.md](testes.md) |
| Cabeça modular v2 modelada (`hardware/modelos/`) | Imprimir, conferir encaixe, ajustar medidas |
| Sketch da Aula 5 | Issues [#1](https://github.com/XMATHEUSX/microclima-iot/issues/1) e [#2](https://github.com/XMATHEUSX/microclima-iot/issues/2) sem evidência registrada |
| Slides do pitch (10/09) | Slides finais, relatório final |

## Marcos

| Marco | Data limite | Como saber que foi atingido |
|---|---|---|
| M1 Tudo que não depende de componentes pronto | 10/11 (ter) | Issues #1 e #2 fechadas com evidência; cabeça v2 commitada e 1 peça impressa; rascunho do relatório e dos slides; bancada preparada |
| M2 Um canal completo validado | 15/11 (dom) | T3, T4, T5, T6 e T9 aprovados com 1 sensor + 1 bomba + boia + RTC |
| M3 Quatro canais calibrados e montados | 22/11 (dom) | T1, T2, T11, T12 aprovados; tabela de calibração preenchida; 4 cabeças impressas; vasos instalados |
| M4 Integração e offline validados | 29/11 (dom) | T7, T8 e T10 aprovados; sistema ligado desde 27/11 acumulando histórico |
| M5 Teste de 72 h concluído | 06/12 (dom) | T13 com a tabela de volume medido × estimado preenchida; relatório quase fechado |
| M6 Apresentação final | semana de 07/12 | Relatório entregue, README com status final, tag `v1.0.0`, demo ensaiada |

## Semana a semana

### S0 — 29/10 a 10/11: sem hardware, adiantar tudo o que der

Duas semanas em que o único hardware é o ESP32. Objetivo: chegar em 10/11 sem nenhuma tarefa de escrita ou preparação pendente.

Fechar pendências:
- [x] Commitar a cabeça modular v2 (`hardware/modelos/` e `cabeca-modular.md`). *(29/10)*
- [ ] Issue #1: gravar o sketch da Aula 5 no ESP32, capturar o MQTTX Web e registrar em `evidencias/`.
- [ ] Issue #2: cortar a alimentação e capturar a mensagem `offline` do Last Will; registrar e fechar as duas issues.

Preparar a bancada:
- [ ] Conferir o pedido contra a [lista de componentes](../hardware/lista-componentes.md): o que chega em 10/11 e o que **não** está no pedido (fonte 5 V/3 A, capacitor, reservatório, mangueira, protoboard, jumpers). Comprar localmente o que faltar, para não esperar outra entrega.
- [ ] Imprimir **uma** cabeça (vaso 1) com as medidas padrão; o encaixe do sensor e da mangueira só se confere quando eles chegarem.
- [ ] Deixar prontos: 4 copos para o T1, copo medidor ou balança para a vazão, cronômetro, multímetro, substrato e vasos.
- [ ] Criar os arquivos de evidência de T1 a T12 a partir de `modelo-teste.md`, já com objetivo, montagem e passos preenchidos. Na bancada só se preenche o resultado.

Escrever antes do hardware:
- [ ] Relatório final, rascunho completo das seções que não dependem de resultado: problema, público, dados coletados, arquitetura, decisão de regar local, camadas de segurança, MQTT/TLS, funcionamento offline, autonomia, VPS. Deixar as seções de resultados com a estrutura das tabelas vazias.
- [ ] Slides finais, rascunho com a mesma estrutura; espaços marcados para fotos da montagem, dashboard real e tabela do T13.
- [x] Revisar `docs/` com o olhar de quem vai ler o relatório: índice em `docs/README.md`, diagramas Mermaid em todos os documentos, esquema de ligações em SVG e renders da cabeça modular. *(29/10)*
- [ ] Fotos reais para os lugares marcados: montagem na bancada, vasos com as cabeças, dashboard do Grafana com dados reais (S2 e S3).

### S1 — 11/11 a 15/11: um canal funcional em cinco dias (passos 1–6 e 8)

Componentes chegam entre 10 e 13/11. Firmware em `pio run -e esp32-1canal`. Se chegarem na sexta, S1 vira o fim de semana 14–15/11.

- [x] Polaridade do módulo relé HW-316A conferida: ativo em nível baixo (IN1 no GND: clique e LED); `BOMBA_ATIVA_EM_ALTO = false` em `config.h`. *(11/11, commit `3633083`)*
- [ ] Testar **cada** sensor em 3,3 V no ar e na água antes de montar qualquer coisa; separar o reserva.
- [ ] Sensor 1: pontos seco/molhado ([calibracao.md](calibracao.md)).
- [ ] Driver + bomba 1 pela fonte de 5 V/3 A, com o capacitor; conferir se o ESP32 não reinicia ao ligar a bomba (*brownout*).
- [ ] T3 bomba correta e T4 tempo máximo (cronometrar o pulso).
- [ ] T5 bloqueio da boia, inclusive durante um pulso e com o fio solto.
- [ ] T6 persistência na NVS após botão EN e após tirar da tomada.
- [ ] RTC DS3231 no I²C e T9 horário sem internet.
- [ ] Vazão da bomba 1 pela página (3 medições, média).
- [ ] Conferir o encaixe da cabeça impressa na S0 com o sensor e a mangueira reais; corrigir `pcb_w`, `mang_od`, `cabo_d` e mandar imprimir as 4 ainda nesta semana.

Entrega: evidências de T3, T4, T5, T6 e T9.

### S2 — 16/11 a 22/11: quatro canais, calibração e montagem (passo 7)

Firmware em `pio run -e esp32-4canais`.

- [ ] T1 leitura independente (4 sensores em copos com níveis diferentes; desconectar um gera `sensor_falha` só nele).
- [ ] T2 limites próprios e T11 vaso sem resposta.
- [ ] T12 dados insuficientes após `pio run -t erase`.
- [ ] Calibrar os 4 sensores e as 4 bombas; preencher a tabela de calibração de [testes.md](testes.md).
- [ ] Vedar o circuito dos sensores; montar as 4 cabeças.
- [ ] Montagem física: reservatório com tampa, mangueiras, boia, caixa da eletrônica acima do nível da água, cabos identificados 1–4.
- [ ] Vasos com substrato e plantas instalados com as cabeças.

Entrega: evidências de T1, T2, T11, T12; fotos da montagem em `evidencias/capturas/`; fotos já colocadas nos slides.

### S3 — 23/11 a 29/11: integração e queda de internet (passos 10–14)

- [ ] T10 caminho completo: 1 h online com dados reais; revisar painéis e alertas do Grafana com valores de verdade (limites por vaso, escala de mV).
- [ ] T7 offline: roteador desligado por 2 h com um vaso regando.
- [ ] T8 reenvio sem duplicação, com reinício do ESP32 durante a drenagem; rodar a consulta Flux de `msg_id`.
- [ ] Encher o reservatório, **medir** o volume, informar na página e registrar `reserva_ml`.
- [ ] A partir de **27/11 (sex)**: sistema ligado continuamente, sem mais `uploadfs` nem `erase`, para acumular os 2 dias de histórico que a autonomia exige antes do T13.

Entrega: evidências de T7, T8 e T10; dashboard capturado com dados reais e já nos slides.

### S4 — 30/11 a 06/12: teste de 72 horas (T13) e relatório

- [ ] Início **segunda 30/11** de manhã; fim quinta 03/12 no mesmo horário.
- [ ] Anotar início, volume inicial, limites de cada vaso e versão do firmware (`/api/status`).
- [ ] Uma queda de internet de ≥ 1 h durante o teste (T7/T8 dentro do T13).
- [ ] Medição diária, no mesmo horário: volume medido, volume estimado, autonomia exibida.
- [ ] Sem rega manual e sem reposição.
- [ ] Enquanto o teste roda: fechar o relatório com os resultados de T1–T12, gravar o **vídeo de reserva** da demo (sensor seco liga a bomba certa; boia baixa corta e gera evento no Grafana).
- [ ] Sexta a domingo: analisar o erro estimado × medido; se um critério do T13 falhou, decidir entre repetir 48 h no fim de semana ou documentar a falha e a causa.

Entrega: evidência do T13 com a tabela de 4 dias; relatório com todos os resultados.

### S5 — 07/12 a 11/12: apresentação

- [ ] Discussão do erro volume estimado × medido no relatório e nos slides (recalibrar vazão ou apontar perdas).
- [ ] README: trocar o status "ainda não foi testado em hardware real" pelo resultado; tag `v1.0.0` no commit testado.
- [ ] Ensaiar a demonstração ao vivo com o vídeo de reserva pronto.

## Se os componentes atrasarem mais

| Chegam até | O que muda |
|---|---|
| 13/11 | Plano acima, sem mudança |
| 20/11 | S1 e S2 viram uma única semana (20 a 26/11): um canal em 2 dias, quatro canais e calibração em 3; T7/T8/T10 em 27–29/11; T13 mantido em 30/11 **sem** os 2 dias de histórico prévio (a autonomia aparece durante o teste, o que [testes.md](testes.md) aceita) |
| 27/11 | T13 cai para 48 h (01 a 03/12) e o relatório registra o motivo; T7/T8 ficam dentro do T13; T11 e T12 são dispensados se faltar tempo, pois cobrem critérios sem aceite obrigatório |
| depois de 27/11 | Apresentar com bancada de um canal e o pipeline validado; T13 documentado como não executado, com o roteiro pronto |

## Riscos e o que fazer

| Risco | Impacto | Resposta |
|---|---|---|
| Faltam itens que não estão no pedido (fonte, reservatório, mangueira) | S1 trava mesmo com os sensores em mãos | Conferir o pedido na S0 e comprar o resto localmente antes de 10/11 |
| T13 falha e precisa repetir | Não há semana de reserva | Repetir como 48 h no fim de semana 05–06/12 ou documentar a causa; a decisão é tomada na sexta 04/12 |
| ESP32 reinicia ao ligar a bomba (*brownout*) | Trava a S1 | Capacitor maior, fios de potência curtos, fonte separada para as bombas com GND comum ([ligacoes.md](../hardware/ligacoes.md)) |
| Sensor não funciona em 3,3 V | Leitura errada, calibração inválida | Testar todos no primeiro dia da S1; usar o reserva |
| Cabeça impressa não encaixa | Atrasa a montagem | A S0 imprime uma com as medidas padrão; a S1 corrige e manda as quatro no mesmo dia da conferência |
| PLA deforma no sol | Falha em campo durante o T13 | Varanda coberta; reimprimir em PETG se deformar |

## Regras do cronograma

1. Cada teste aprovado ou reprovado gera um arquivo em `evidencias/` no mesmo dia; os arquivos já ficam preparados na S0.
2. Cada semana termina com commit e com esta página atualizada (marcar as caixas; anotar o que escorregou e por quê).
3. Não pular etapas da ordem de implementação: um canal validado antes de quatro, quatro canais antes do offline, offline antes do T13.
4. O T13 só começa com a tabela de calibração completa e o volume do reservatório medido. A data limite de início é 30/11; o que não estiver pronto até lá entra na tabela "Se os componentes atrasarem mais".
