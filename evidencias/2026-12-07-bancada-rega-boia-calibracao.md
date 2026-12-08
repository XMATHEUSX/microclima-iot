# Teste: rega automática, boia e calibração na bancada

- **Data:** 07/12/2026
- **Responsável:** Matheus
- **Issue:** sem issue
- **Commit testado:** `36410d5` a `4a09e89` (firmware trocado ao longo do dia; versão final na placa `0.9.0+4a09e89`)
- **Firmware:** `firmware/esp32-irrigacao`, ambiente `esp32-4canais`

## Objetivo

Demonstrar na placa real que a rega automática liga somente a bomba do vaso seco e para quando a umidade se recupera, que a boia baixa bloqueia as bombas, e registrar os valores de calibração dos sensores e das bombas. Cobre os testes T3, T5 (em parte), T6, T10 e T12 de [testes.md](../docs/testes.md).

## Montagem e configuração

ESP32 DevKit com dois canais: sensores capacitivos nos GPIO 32 e 33, módulo de relés HW-316A (IN1 e IN2 nos GPIO 25 e 26, alimentação do módulo no GPIO 27), boia no GPIO 13, duas microbombas em um balde. Vasos 3 e 4 desabilitados. Pulso de 2 s e estabilização de 300 s.

```mermaid
flowchart LR
    S1["Sensor 1<br/>GPIO 32"] --> E["ESP32"]
    S2["Sensor 2<br/>GPIO 33"] --> E
    BO["Boia<br/>GPIO 13"] --> E
    E -->|"IN1 · GPIO 25"| R["Relés HW-316A"]
    E -->|"IN2 · GPIO 26"| R
    R --> B1["Bomba 1"]
    R --> B2["Bomba 2"]
    E -->|"MQTT com TLS"| N["Servidor<br/>InfluxDB e Grafana"]
```

## Passos

1. Calibrar os dois sensores: leitura no ar (seco) e na água (molhado), salvas pela página local.
2. Medir a vazão de cada bomba com a saída em um copo medidor e salvar pela página.
3. Informar o volume do balde.
4. Deixar o sensor 1 no ar, com o limite seco em 45 %, e observar as bombas; depois colocar o sensor na água.
5. Com o sistema ligado, levantar a boia para fora da água.
6. Reiniciar a placa várias vezes e conferir a configuração.

## Resultado esperado

Só a bomba 1 liga com o sensor 1 seco, em pulsos de 2 s, e para quando a umidade passa do limite de recuperação. Com a boia baixa nenhuma bomba liga. A configuração permanece depois de reiniciar. Os eventos aparecem no InfluxDB.

## Resultado obtido

Calibração e vazão gravadas na placa (lidas em `GET /api/config`):

| Vaso | Sensor seco (mV) | Sensor molhado (mV) | Vazão (mL/s) | Tempo máximo da bomba (ms) |
|---|---|---|---|---|
| 1 | 2700 | 1100 | 22 | 5000 |
| 2 | 2700 | 1100 | 44 | 1500 |

Volume de referência do balde: 3000 mL.

Acionamentos registrados no InfluxDB (medição `eventos`), no horário local:

| Hora | Evento | Vaso |
|---|---|---|
| 02:49:59, 02:55:59, 02:57:02 | `bomba_acionada` | 1 |
| 03:46:42 | `bomba_acionada` | 1 |
| 03:50:33, 03:51:07 | `bomba_acionada` | 2 |
| 04:05:25, 04:10:22 | `boia_baixa` | |
| 11:01:31, 11:05:15, 11:11:34 | `bomba_acionada` | 1 |
| 14:21:28, 14:22:12 | `boia_baixa` | |

Totais do dia até as 15:20: 17 acionamentos automáticos no vaso 1, 2 no vaso 2, 4 eventos de boia baixa. Em nenhum intervalo com a boia baixa há `bomba_acionada`.

Rega automática vista no Monitor Serial, com o vaso 1 em 39,8 %:

```text
14:17:31 [evento] ciclo_iniciado vaso=1 dur=0
14:17:31 [evento] bomba_acionada vaso=1 dur=2000
```

A leitura seguinte por `GET /api/status` mostrou o vaso 1 em `estabilizando`, a bomba desligada e o uptime contínuo.

Persistência: depois de dezenas de reinícios e de duas trocas de firmware no dia, a placa manteve a calibração, a vazão, o volume e os limites.

Dados insuficientes: com menos de 1 dia de histórico, a página local e o app mostram "Autonomia indisponível", com o motivo "dados insuficientes: historico de consumo curto" (captura em [capturas/2026-12-07-pagina-local.jpg](capturas/2026-12-07-pagina-local.jpg)).

Gráfico do dia, gerado dos dados do InfluxDB: [umidade-2026-12-07.svg](../docs/img/umidade-2026-12-07.svg).

## Erros encontrados e solução

- A primeira leitura do sensor depois do boot saía seca e disparava um pulso a cada reinício. Corrigido no commit `ba0fc08`: a rega automática espera 20 s após o boot.
- A placa registrou 15 acionamentos feitos antes de a vazão ser gravada (`acionamentos_sem_vazao`). Eles não entram no consumo estimado. A água bombeada neles foi devolvida ao balde; a medição das 18:58 encontrou 2120 mL, contra 2142 mL estimados.

## Limitações

- Os valores de calibração seco e molhado são iguais nos dois sensores; não foi feita uma segunda medição para confirmar.
- A vazão da bomba 2 é o dobro da bomba 1 e foi medida uma vez; o roteiro pede três medições e a média.
- O tempo do pulso não foi medido com cronômetro (T4); vale o `duracao_ms` do evento.
- O corte da bomba pela boia durante um pulso não foi provocado; só o bloqueio antes da rega.
- Teste com dois canais; os quatro canais só têm teste unitário.
- O passo 4 (sensor no ar e depois na água) foi observado na bancada e não tem captura.

## Capturas

- [capturas/2026-12-07-pagina-local.jpg](capturas/2026-12-07-pagina-local.jpg): página local com os dois vasos e a autonomia indisponível.
- [capturas/2026-12-07-app-vaso.jpg](capturas/2026-12-07-app-vaso.jpg): app com o gráfico de 24 h e as regas do dia.

## Rega sem conexão (relato)

Em 07/12, em um momento em que a placa não conseguiu se conectar à internet, o sensor de umidade foi deixado fora do vaso e a bomba ligou mesmo assim. A placa ficou cerca de 5 minutos sem conexão. É um relato de quem fez o teste: o horário não foi anotado, e os dados do InfluxDB não permitem isolar esse intervalo, porque o banco só registra a placa como online. O teste com interrupção longa e conferência do reenvio continua previsto no teste de 72 horas.
