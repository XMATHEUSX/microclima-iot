# Cronograma

Plano semanal de 29/10/2026 até a apresentação final. Semanas de segunda a domingo.

> **Prazo assumido:** apresentação final na semana de **7 a 11 de dezembro** (semana 17 do semestre, contando a partir da "Semana 6" de 24/09 registrada em `evidencias/`). Se a data real for outra, desloque as semanas S5 e S6 e mantenha a ordem.

## Onde o projeto está (29/10)

| Pronto | Pendente |
|---|---|
| Firmware dos passos 1–13 da [ordem de implementação](../README.md#ordem-de-implementação), 24 testes unitários passando | Nenhum passo validado com sensor, bomba, boia ou RTC reais |
| Pipeline Mosquitto → Telegraf → InfluxDB → Grafana com dados simulados; alertas por ntfy | Dashboards e alertas ainda não viram dados de sensor real |
| ESP32 real conectado à VPS por MQTT/TLS, fila offline entre boots ([evidência](../evidencias/2026-10-22-esp32-real-vps-mqtt-tls.md)) | Testes de bancada T1–T12 e o teste de 72 h (T13) de [testes.md](testes.md) |
| Cabeça modular v2 modelada (`hardware/modelos/`) | Imprimir, conferir encaixe, ajustar medidas |
| Sketch da Aula 5 | Issues [#1](https://github.com/XMATHEUSX/microclima-iot/issues/1) e [#2](https://github.com/XMATHEUSX/microclima-iot/issues/2) sem evidência registrada |
| Slides do pitch (10/09) | Slides finais, relatório final |

## Marcos

| Marco | Data limite | Como saber que foi atingido |
|---|---|---|
| M1 Pendências sem hardware fechadas | 01/11 (dom) | Issues #1 e #2 com evidência; cabeça v2 commitada; inventário dos componentes em `hardware/` |
| M2 Um canal completo validado | 08/11 (dom) | T3, T4, T5, T6 e T9 aprovados com 1 sensor + 1 bomba + boia + RTC |
| M3 Quatro canais calibrados e montados | 15/11 (dom) | T1, T2, T11, T12 aprovados; tabela de calibração preenchida; 4 cabeças impressas |
| M4 Integração e offline validados | 22/11 (dom) | T7, T8 e T10 aprovados; histórico de ≥ 2 dias acumulando para a autonomia |
| M5 Teste de 72 h concluído | 29/11 (dom) | T13 com a tabela de volume medido × estimado preenchida |
| M6 Relatório e documentação fechados | 06/12 (dom) | README com status final; todas as evidências em `evidencias/`; tag `v1.0.0` |
| M7 Apresentação final | semana de 07/12 | Slides atualizados e demonstração ensaiada |

## Semana a semana

### S0 — 29/10 a 01/11: fechar o que não depende de periféricos

- [ ] Commitar a cabeça modular v2 (`hardware/modelos/` e `cabeca-modular.md`).
- [ ] Issue #1: gravar o sketch da Aula 5, capturar o MQTTX Web e registrar em `evidencias/`.
- [ ] Issue #2: cortar a alimentação e capturar a mensagem `offline` do Last Will; registrar e fechar as duas issues.
- [ ] Inventário: o que já chegou e o que falta da [lista de componentes](../hardware/lista-componentes.md). Comprar o que faltar **nesta semana**, com 1 sensor reserva.
- [ ] Imprimir **uma** cabeça (vaso 1) e conferir `pcb_w`, `borda`, `mang_od` e `cabo_d` com as peças reais.

### S1 — 02/11 a 08/11: um canal funcional (passos 1–6 e 8)

Firmware em `pio run -e esp32-1canal`.

- [ ] Sensor 1 em 3,3 V: leitura no ar e na água, pontos seco/molhado ([calibracao.md](calibracao.md)).
- [ ] Driver + bomba 1 pela fonte de 5 V/3 A, com o capacitor; conferir se o ESP32 não reinicia ao ligar a bomba (*brownout*).
- [ ] T3 bomba correta e T4 tempo máximo (cronometrar o pulso).
- [ ] T5 bloqueio da boia, inclusive durante um pulso e com o fio solto.
- [ ] T6 persistência na NVS após botão EN e após tirar da tomada.
- [ ] RTC DS3231 no I²C e T9 horário sem internet.
- [ ] Vazão da bomba 1 pela página (3 medições, média).

Entrega: evidência `2026-11-0X-bancada-um-canal.md` com os cinco testes.

### S2 — 09/11 a 15/11: quatro canais, calibração e montagem (passo 7)

Firmware em `pio run -e esp32-4canais`.

- [ ] T1 leitura independente (4 sensores em copos com níveis diferentes; desconectar um gera `sensor_falha` só nele).
- [ ] T2 limites próprios e T11 vaso sem resposta.
- [ ] T12 dados insuficientes após `pio run -t erase`.
- [ ] Calibrar os 4 sensores e as 4 bombas; preencher a tabela de calibração de [testes.md](testes.md).
- [ ] Imprimir as 4 cabeças com as medidas corrigidas na S0; vedar o circuito dos sensores.
- [ ] Montagem física: reservatório com tampa, mangueiras, boia, caixa da eletrônica acima do nível da água, cabos identificados 1–4.
- [ ] Vasos com substrato e plantas instalados com as cabeças.

Entrega: evidência da bancada de 4 canais, fotos da montagem em `evidencias/capturas/`.

### S3 — 16/11 a 22/11: integração e queda de internet (passos 10–14)

- [ ] T10 caminho completo: 1 h online com dados reais; revisar painéis e alertas do Grafana com valores de verdade (limites por vaso, escala de mV).
- [ ] T7 offline: roteador desligado por 2 h com um vaso regando.
- [ ] T8 reenvio sem duplicação, com reinício do ESP32 durante a drenagem; rodar a consulta Flux de `msg_id`.
- [ ] Encher o reservatório, **medir** o volume, informar na página e registrar `reserva_ml`.
- [ ] A partir de **20/11 (sex)**: sistema ligado continuamente para acumular os 2 dias completos de histórico que a autonomia exige antes do T13.

Entrega: evidências de T7, T8 e T10; dashboard capturado com dados reais.

### S4 — 23/11 a 29/11: teste de 72 horas (T13)

- [ ] Início **segunda 23/11** de manhã; fim quinta 26/11 no mesmo horário.
- [ ] Anotar início, volume inicial, limites de cada vaso e versão do firmware (`/api/status`).
- [ ] Uma queda de internet de ≥ 1 h durante o teste (T7/T8 dentro do T13).
- [ ] Medição diária, no mesmo horário: volume medido, volume estimado, autonomia exibida.
- [ ] Sem rega manual e sem reposição.
- [ ] Sexta a domingo: reserva para **repetir** o teste se algum critério falhar (por exemplo, bomba com a boia baixa ou lacuna de dados fora das quedas registradas).

Entrega: evidência do T13 com a tabela de 4 dias e o erro entre estimado e medido discutido.

### S5 — 30/11 a 06/12: análise, correções e relatório

- [ ] Discutir o erro volume estimado × medido: recalibrar vazão ou apontar perdas (evaporação, vazamento).
- [ ] Corrigir o que o T13 mostrou; se a correção mudar a lógica, rodar `pio test -e native` e repetir os testes afetados.
- [ ] Relatório final: problema, público, dados, arquitetura, decisões de segurança, resultados de T1–T13, tabela de calibração, limitações.
- [ ] README: trocar o status "ainda não foi testado em hardware real" pelo resultado; passo 15 (instalação e calibração) revisado com o que a bancada ensinou.
- [ ] Tag `v1.0.0` no commit testado.

### S6 — 07/12 a 13/12: apresentação

- [ ] Atualizar os slides de `docs/apresentacao/` com fotos da montagem, dashboard real e tabela do T13.
- [ ] Ensaiar a demonstração ao vivo: secar um sensor, ver a bomba certa ligar, baixar a boia, ver o corte e o evento no Grafana.
- [ ] Plano B para a demo: vídeo curto gravado na S4, caso o Wi-Fi do local não funcione.

## Riscos e o que fazer

| Risco | Impacto | Resposta |
|---|---|---|
| Componentes atrasam | S1 e S2 escorregam e comprimem o T13 | Comprar na S0; enquanto não chegam, adiantar S5 (relatório, slides) e as Issues #1/#2. Limite: se nada chegar até 08/11, encurtar S2 e S3 em uma semana juntas e manter o T13 em 23/11 |
| T13 falha e precisa repetir | Consome a reserva de S4 | Reserva já prevista (27 a 29/11); se precisar de uma terceira rodada, ela entra na S5 e o relatório é escrito em paralelo |
| ESP32 reinicia ao ligar a bomba (*brownout*) | Trava a S1 | Capacitor maior, fios de potência curtos, fonte separada para as bombas com GND comum ([ligacoes.md](../hardware/ligacoes.md)) |
| Sensor não funciona em 3,3 V | Leitura errada, calibração inválida | Testar cada sensor na S1 antes de instalar; usar o reserva |
| Cabeça impressa não encaixa | Atrasa a montagem da S2 | Por isso a S0 imprime só uma e mede antes das quatro |
| PLA deforma no sol | Falha em campo durante o T13 | Varanda coberta; reimprimir em PETG se deformar |

## Regras do cronograma

1. Cada teste aprovado ou reprovado gera um arquivo em `evidencias/` pelo `modelo-teste.md`, no mesmo dia.
2. Cada semana termina com commit e com esta página atualizada (marcar as caixas; anotar o que escorregou e por quê).
3. Não pular etapas da ordem de implementação: um canal validado antes de quatro, quatro canais antes do offline, offline antes do T13.
4. O T13 só começa com a tabela de calibração completa e o volume do reservatório medido.
