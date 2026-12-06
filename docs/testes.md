# Testes

Três níveis: **unitários** (lógica pura no PC), **integração da nuvem** (sem hardware) e **bancada/campo** (com hardware). Cada teste de bancada tem critério de aprovação objetivo e está ligado a um critério de aceite do MVP.

```mermaid
flowchart TB
    subgraph n3["3. Bancada e campo · com hardware"]
        T13["T13 · 72 horas<br/>sem rega manual, queda de internet, estimado × medido"]
        T1T12["T1–T12 · bancada<br/>um canal, quatro canais, offline, horário"]
    end
    subgraph n2["2. Integração da nuvem · VPS, sem ESP32"]
        SIM["simular-dispositivo.sh<br/>48 pontos, deduplicação, painéis, ACL"]
    end
    subgraph n1["1. Unitários · só o PC"]
        UT["pio test -e native<br/>24 casos de lógica pura"]
    end
    UT --> SIM --> T1T12 --> T13
    style UT fill:#e9f7ef
    style SIM fill:#e8f0fe
    style T13 fill:#fff4e5
```

**Nesta página:** [Unitários](#1-testes-unitários) · [Integração da nuvem](#2-integração-da-nuvem-sem-esp32) · [Bancada e campo](#3-bancada-e-campo) · [T13 · 72 horas](#t13--teste-de-72-horas) · [Tabela de calibração](#tabela-de-calibração-anexar-ao-relatório)

## 1. Testes unitários

```bash
cd firmware/esp32-irrigacao
pio test -e native
```

55 casos em `test/test_logica/test_main.cpp`:

| Área | Casos |
|---|---|
| Sensor | conversão mV → %, detecção de sensor desconectado, mediana |
| Boia | debounce |
| Rega | acionamento somente do vaso seco, teto de tempo por vaso, uma bomba por vez, bloqueio e interrupção pela boia, histerese, falha após N pulsos, sensor inválido, vaso desabilitado, estouro do `millis()` |
| Rega manual | cada motivo de recusa (boia, vaso desabilitado, sensor, falha, ciclo, bomba ocupada, umidade no limite de retorno, intervalo de 10 min), ordem dos motivos, duração limitada pelos tetos, campos aceitos no pedido |
| Autonomia | sem volume, histórico curto, estimativa, vazão não calibrada, boia baixa, reposição, lacuna de dias |
| Configuração | validação de parâmetros |
| Ambiente | conversão e CRC do SHT31, conversão do BH1750, sensores ausentes |
| Comando remoto | lista de campos permitidos, recusa de campos só-locais, formato do `cmd_id`, guarda antes/depois de vaso e de parâmetros gerais, tetos da validação local |

## 2. Integração da nuvem (sem ESP32)

```bash
cd server
docker compose up -d mosquitto influxdb telegraf grafana
./scripts/simular-dispositivo.sh
```

Verificar no Grafana (ou via `influx query`):

- [ ] 48 pontos de `umidade` (12 instantes × 4 vasos), com `vaso_id` 1–4
- [ ] evento `bomba_acionada` enviado 2× aparece **1×** (deduplicação)
- [ ] todos os painéis do dashboard retornam dados
- [ ] publicação com usuário `telegraf` é descartada pela ACL; conexão anônima é recusada — **feito**: [evidência de 22/10](../evidencias/2026-10-22-validacao-acl-mosquitto.md)
- [ ] ACL do comando remoto: `operador` só escreve em `comando/config` e só lê `comando/resposta`, `config` e `estado`; o dispositivo só lê `comando/config` — **feito em broker local**: [evidência de 12/11](../evidencias/2026-11-12-config-remota-acl-e-script.md). Falta repetir no servidor e com o ESP32 real

## 3. Bancada e campo

Registre data, versão do firmware (`/api/status`) e resultado de cada teste em [`../evidencias/`](../evidencias) pelo [modelo](../evidencias/modelo-teste.md).

```mermaid
flowchart LR
    subgraph c1["um canal · esp32-1canal"]
        T3["T3 bomba correta"] --> T4["T4 tempo máximo"] --> T5["T5 boia"] --> T6["T6 NVS"] --> T9["T9 RTC"]
    end
    subgraph c4["quatro canais · esp32-4canais"]
        T1["T1 leitura independente"] --> T2["T2 limites próprios"] --> T11["T11 sem resposta"] --> T12["T12 dados insuficientes"]
    end
    subgraph nuvem["integração"]
        T10["T10 caminho completo"] --> T7["T7 offline 2 h"] --> T8["T8 reenvio sem duplicação"]
    end
    T9 --> T1
    T12 --> T10
    T8 --> T13["T13 · 72 h"]
```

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
import "array"
dados = from(bucket: "microclima")
  |> range(start: -1d)
  |> filter(fn: (r) => r._field == "msg_id")
  |> group()
total = dados |> count() |> findRecord(fn: (key) => true, idx: 0)
distintos = dados |> distinct() |> count() |> findRecord(fn: (key) => true, idx: 0)
array.from(rows: [{total: total._value, distintos: distintos._value}])
```

Aprovado se `total == distintos`.

## T13 — teste de 72 horas

```mermaid
gantt
    title T13 · linha do tempo (datas do cronograma: início segunda 30/11)
    dateFormat YYYY-MM-DD HH:mm
    axisFormat %d/%m %Hh
    section Preparação
    2 dias de histórico para a autonomia      :done, prep, 2026-11-27 09:00, 2026-11-30 09:00
    section 72 h
    Dia 0 · medir e anotar volume inicial     :milestone, d0, 2026-11-30 09:00, 0h
    Dia 1 · medição diária                    :milestone, d1, 2026-12-01 09:00, 0h
    Queda de internet ≥ 1 h (T7/T8 dentro)    :crit, q, 2026-12-01 14:00, 2h
    Dia 2 · medição diária                    :milestone, d2, 2026-12-02 09:00, 0h
    Dia 3 · fim e medição final               :milestone, d3, 2026-12-03 09:00, 0h
    section Análise
    Erro estimado × medido, relatório         :an, 2026-12-03 09:00, 2026-12-04 18:00
```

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

**Veja também:** [cronograma.md](cronograma.md) · [../evidencias/README.md](../evidencias/README.md) · [handoff.md](handoff.md#critérios-de-sucesso)
