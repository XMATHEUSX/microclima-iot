# Funcionamento offline

O que continua funcionando sem internet, sem Wi-Fi e sem energia, e como a telemetria chega à nuvem depois sem duplicar dados.

## O que continua funcionando

| Função | Sem internet / VPS | Sem Wi-Fi | Sem energia |
|---|---|---|---|
| Leitura dos sensores e da boia | ✅ | ✅ | ❌ |
| Decisão de rega e bloqueio pela boia | ✅ | ✅ | ❌ |
| Configurações (NVS) | ✅ | ✅ | ✅ preservadas |
| Página web local | ✅ | ✅ pelo ponto de acesso (após 3 min) | ❌ |
| Horário (RTC DS3231 com bateria) | ✅ | ✅ | ✅ preservado |
| Telemetria e eventos | gravados na fila | gravados na fila | ❌ não gerados |
| Grafana | mostra o dispositivo como **offline** (LWT) | idem | idem |

## Fila offline (write-ahead)

Toda mensagem de telemetria e evento segue o mesmo caminho, com ou sem conexão:

```mermaid
flowchart LR
    A["evento ou leitura"] --> B["JSON com ts_ms<br/>(horário do RTC)"] --> C[("grava no LittleFS<br/>/fila/NNNNNNNN.log")]
    C --> D{"MQTT<br/>conectado?"}
    D -- não --> E["fica na fila<br/>até 900 KiB"]
    D -- sim --> F["publica QoS 1"] --> G{"PUBACK<br/>em 15 s?"}
    G -- sim --> H["remove da fila<br/>avança /fila/estado"]
    G -- não --> F
    E -. reconectou .-> F
    style C fill:#fff4e5
```

- Arquivos `/fila/NNNNNNNN.log`, uma mensagem por linha (`tópico<TAB>json`), rotação a cada 16 KiB.
- `/fila/estado` guarda qual arquivo e qual posição enviar a seguir (gravado a cada 20 confirmações e a cada troca de arquivo).
- Limite total **900 KiB**. Acima disso, o arquivo mais antigo é descartado e o número de mensagens perdidas aparece em `fila_descartes` (página e Grafana).
- Offline, as leituras periódicas passam a ser gravadas a cada `intervalo_offline_s` (padrão 10 min) para economizar espaço: com 4 vasos isso dá ~256 KiB/dia, ou **cerca de 3,5 dias** até o limite. Eventos continuam sendo gravados todos.
- Linhas corrompidas por queda de energia no meio da escrita são detectadas e puladas.

## Reenvio sem duplicação

A entrega é "pelo menos uma vez": após um reboot ou uma queda entre o PUBLISH e o PUBACK, a mesma mensagem pode chegar duas vezes ao broker.

```mermaid
sequenceDiagram
    autonumber
    participant E as ESP32 (fila)
    participant M as Mosquitto
    participant T as Telegraf
    participant I as InfluxDB
    E->>M: PUBLISH msg_id 12-3456, ts_ms = T0
    M->>T: entrega
    T->>I: ponto (umidade, vaso 1, T0)
    Note over E,M: queda antes do PUBACK chegar
    E->>M: PUBLISH msg_id 12-3456, ts_ms = T0 (de novo)
    M-->>E: PUBACK
    M->>T: entrega
    T->>I: ponto (umidade, vaso 1, T0)
    Note over I: mesma série + mesmo timestamp:<br/>o ponto é sobrescrito, não duplicado
```

Isso **não duplica dados** porque:

1. cada mensagem carrega `ts_ms`, o horário do momento em que foi gerada (não o do envio);
2. o Telegraf usa `ts_ms` como timestamp do ponto;
3. no InfluxDB, um ponto com a mesma medição + tags + timestamp **sobrescreve** o anterior.

O `msg_id` (`<boot>-<sequência>`) é gravado como campo, permitindo auditar: `count()` de `msg_id` por série deve ser igual ao número de `msg_id` distintos. O teste está em [testes.md](testes.md#3-bancada-e-campo) (T8) e o script `server/scripts/simular-dispositivo.sh` demonstra isso reenviando o mesmo evento.

## Relógio

```mermaid
flowchart LR
    B["boot"] --> R{"DS3231<br/>presente?"}
    R -- sim --> H["relógio do sistema<br/>= RTC"]
    R -- não --> X["horário inválido<br/>até o NTP"]
    H --> N{"internet?"}
    X --> N
    N -- sim --> S["NTP corrige o sistema<br/>e regrava o DS3231<br/>a cada 3 h"]
    N -- não --> K["segue com o RTC"]
    X -. sem RTC e sem NTP .-> Q["leituras periódicas não gravadas;<br/>eventos retidos na RAM (até 48)<br/>e datados quando o relógio acertar"]
```

- No boot, o horário vem do **DS3231**.
- Com internet, o **NTP** corrige o relógio do sistema e o valor é regravado no DS3231 a cada sincronização (a cada 3 horas, padrão do SNTP do ESP-IDF).
- Se o RTC estiver ausente **e** não houver NTP (horário inválido), a irrigação funciona normalmente, mas:
  - leituras periódicas **não** são gravadas (não teriam horário confiável);
  - eventos ficam retidos na RAM (até 48) e recebem o horário correto quando o relógio for acertado, calculado a partir do tempo decorrido desde que ocorreram.

## Reconexão

- Wi-Fi: reconexão automática do ESP32; ponto de acesso de contingência após 3 min.
- MQTT: o esp-mqtt tenta de novo a cada 10 s. A cada nova conexão, o firmware publica `estado` e `config` (retidos), registra o evento `mqtt_reconectado` e começa a esvaziar a fila.
- A drenagem é sequencial (uma mensagem aguardando PUBACK por vez), o que mantém a ordem e é suficiente para esvaziar ~1 dia de fila em poucos minutos.

## Falta de energia

No MVP, o sistema para. Ao voltar: bombas desligadas no boot, configurações e autonomia recuperadas da NVS, fila recuperada do LittleFS, horário do RTC. O dia em curso é marcado como parcial na média de consumo. Alimentação solar com bateria está fora do MVP.

**Veja também:** [arquitetura.md](arquitetura.md) · [topicos-mqtt.md](topicos-mqtt.md) · [testes.md](testes.md) (T7, T8, T9)
