# Testes

Três níveis: **unitários** (lógica pura no PC), **integração da nuvem** (sem hardware) e **bancada/campo** (com hardware). Cada teste de bancada tem critério de aprovação objetivo e está ligado a um critério de aceite do MVP.

## 1. Testes unitários

```bash
cd firmware/esp32-irrigacao
pio test -e native
```

24 casos em `test/test_logica/test_main.cpp`, cobrindo: conversão mV → %, detecção de sensor desconectado, mediana, debounce da boia, acionamento somente do vaso seco, teto de tempo por vaso, uma bomba por vez, bloqueio e interrupção pela boia, histerese, falha após N pulsos, sensor inválido, vaso desabilitado, estouro do `millis()`, autonomia (sem volume, histórico curto, estimativa, vazão não calibrada, boia baixa, reposição, lacuna de dias) e validação de parâmetros.

## 2. Integração da nuvem (sem ESP32)

```bash
cd infraestrutura
docker compose up -d mosquitto influxdb telegraf grafana
./scripts/simular-dispositivo.sh
```

Verificar no Grafana (ou via `influx query`):

- [ ] 48 pontos de `umidade` (12 instantes × 4 vasos), com `vaso_id` 1–4
- [ ] evento `bomba_acionada` enviado 2× aparece **1×** (deduplicação)
- [ ] todos os painéis do dashboard retornam dados
- [ ] publicação com usuário `telegraf` é descartada pela ACL; conexão anônima é recusada

## 3. Bancada e campo

Registre data, versão do firmware (`/api/status`) e resultado de cada teste.

| # | Teste | Procedimento | Aprovado se | Critério de aceite |
|---|---|---|---|---|
| T1 | Leitura independente | Sensores 1–4 em copos com níveis diferentes de água | cada vaso mostra leitura diferente e coerente; desconectar um sensor gera `sensor_falha` só nele | leitura independente por vaso |
| T2 | Limites próprios | Vaso 1 com `limite_seco` 30, vaso 2 com 60; ambos no mesmo solo com ~45 % | só o vaso 2 inicia ciclo | limites próprios por vaso |
| T3 | Bomba correta | Secar o sensor do vaso 3 (ar) | só a bomba 3 liga; LEDs/multímetro nas outras saídas em 0 V | só a bomba do vaso selecionado |
| T4 | Tempo máximo | `tempo_maximo_bomba_ms` = 1000, `pulso_ms` = 5000 | bomba liga ~1,0 s (cronometrar/osciloscópio); evento com `duracao_ms` 1000 | — |
| T5 | Bloqueio da boia | Com um vaso pedindo água, baixar a boia; depois, baixar a boia **durante** um pulso; depois, desconectar o fio da boia | nenhuma bomba liga; pulso é cortado em ≤ 0,2 s + evento `bomba_interrompida`; fio solto = "baixo" | bombas não ligam com a boia baixa |
| T6 | Persistência | Alterar limites e vazão, reiniciar (botão EN e tirar da tomada) | valores iguais após o boot | parâmetros continuam após reinicialização |
| T7 | Offline | Desligar o roteador por 2 h com um vaso regando periodicamente | irrigação continua; `fila_bytes` cresce; página local responde | ESP32 funciona sem internet |
| T8 | Reenvio sem duplicação | Religar o roteador após T7; na sequência, reiniciar o ESP32 durante a drenagem | fila zera; no InfluxDB, `count(msg_id)` = `count(distinct msg_id)` no período; eventos com horário do momento em que ocorreram | fila offline reenviada sem duplicação; eventos com timestamp |
| T9 | Horário sem internet | Tirar o ESP32 da tomada, esperar 10 min, ligar **sem** Wi-Fi | `/api/status` mostra relógio válido (RTC) e hora correta ±2 s | eventos possuem timestamp |
| T10 | Caminho completo | ESP32 online por 1 h | dados de umidade, eventos e autonomia no Grafana | dados chegam ao InfluxDB via MQTT e Telegraf; Grafana mostra umidade, acionamentos, falhas e autonomia |
| T11 | Vaso sem resposta | Sensor fora da terra, dentro de um copo seco, com a mangueira fora do vaso | após `max_pulsos_ciclo` pulsos: `falha_sem_resposta`, vaso em `falha`, sem novas regas até o fim da pausa | — |
| T12 | Dados insuficientes | Após `pio run -t erase`, sem volume informado | página e Grafana: "Autonomia indisponível: dados insuficientes" + motivo | sistema informa quando não há dados suficientes |
| T13 | **72 horas** | Ver abaixo | ver abaixo | teste de 72 h sem rega manual; previsão comparada com volume medido; estimativa usa vazão calibrada e volume informado |

Consulta para T8 (no Data Explorer do InfluxDB ou `influx query`):

```flux
dados = from(bucket: "microclima")
  |> range(start: -1d)
  |> filter(fn: (r) => r._field == "msg_id")
  |> group()
total = dados |> count() |> findRecord(fn: (key) => true, idx: 0)
distintos = dados |> distinct() |> count() |> findRecord(fn: (key) => true, idx: 0)
array.from(rows: [{total: total._value, distintos: distintos._value}])
```

(adicione `import "array"` no início.) Aprovado se `total == distintos`.

## T13 — teste de 72 horas

Preparação:

1. 4 vasos com plantas/substrato, sensores calibrados ([calibracao.md](calibracao.md)), vazões calibradas.
2. Encher o reservatório, **medir** o volume e informar na página. Registrar `reserva_ml`.
3. Anotar: início, volume inicial, limites de cada vaso, versão do firmware.
4. Pelo menos 2 dias completos de histórico antes do início, para a autonomia estar disponível (ou aceite que ela aparece durante o teste).

Durante 72 h (sem rega manual e sem reposição):

- ao menos uma queda de internet de ≥ 1 h (T7/T8 dentro do T13);
- registrar diariamente, no mesmo horário: volume **medido** no reservatório e volume **estimado** (`/api/status`), autonomia exibida.

Ao final:

| Dia | Volume medido (mL) | Volume estimado (mL) | Erro (%) | Autonomia exibida (dias) | Observações |
|---|---|---|---|---|---|
| 0 | | | | | |
| 1 | | | | | |
| 2 | | | | | |
| 3 | | | | | |

Aprovado se:

- [ ] nenhuma rega manual foi necessária e nenhum vaso ficou abaixo do `limite_seco` por mais de um ciclo sem gerar `falha_sem_resposta`;
- [ ] nenhuma bomba ligou com a boia baixa;
- [ ] todos os dados das 72 h estão no InfluxDB, sem lacunas além das quedas registradas (preenchidas pela fila) e sem duplicação;
- [ ] erro entre volume estimado e medido registrado e discutido. O objetivo é documentar a precisão, não garantir um valor — diferenças grandes apontam vazão a recalibrar ou perdas (vazamento/evaporação).

## Tabela de calibração (anexar ao relatório)

| Vaso | Sensor seco (mV) | Sensor molhado (mV) | Substrato | Vazão média (mL/s) | Data |
|---|---|---|---|---|---|
| 1 | | | | | |
| 2 | | | | | |
| 3 | | | | | |
| 4 | | | | | |
