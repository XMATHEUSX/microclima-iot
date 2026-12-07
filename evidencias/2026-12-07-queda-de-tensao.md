# Ocorrência: reinícios por queda de tensão

- **Data:** 07/12/2026
- **Responsável:** Matheus
- **Issue:** sem issue
- **Commit testado:** `d2dfb3f` (primeira ocorrência) e `4a09e89` (segunda)
- **Firmware:** `firmware/esp32-irrigacao`, ambiente `esp32-4canais`

## Objetivo

Registrar duas quedas da placa por tensão baixa, o que foi observado em cada uma e o que resolveu. Não é um teste planejado: é o registro de um defeito de alimentação encontrado durante a bancada.

## Montagem e configuração

ESP32 DevKit com sensores, boia e módulo de relés ligados. Na primeira ocorrência, alimentação por uma fonte de 5 V 3 A no pino VIN, sem capacitor adicional. Na segunda, alimentação pelo USB.

```mermaid
stateDiagram-v2
    direction LR
    [*] --> Ligada: energia_ligada
    Ligada --> Queda: rádio Wi-Fi liga<br/>3,3 V cai
    Queda --> Reinicio: detector de brownout
    Reinicio --> Queda: reinicio = queda_tensao
    Reinicio --> Estavel: alimentação corrigida
    Estavel --> [*]
```

## Passos

1. Deixar a placa ligada pela fonte, sem acionar bombas, e acompanhar `GET /api/status`.
2. Quando a placa sumiu da rede, ligar o USB e ler o Monitor Serial sem reiniciá-la.
3. Mudar a montagem até a placa subir e anotar o que mudou.
4. Repetir a observação com a placa no USB.

## Resultado esperado

Placa estável, com o uptime crescendo e o campo `reinicio` em `energia_ligada`.

## Resultado obtido

Linha do tempo, no horário local:

| Hora | Alimentação | O que aconteceu |
|---|---|---|
| 11:46 a 13:30 | fonte no VIN | estável por 1 h 44 min, sem bomba ligada |
| cerca de 13:30 | fonte no VIN | some da rede; o broker a desconecta às 13:31:19 |
| 14:09 a 14:15 | USB, com a montagem ligada | laço de reinícios visto na serial |
| 14:16 | USB | sobe e conecta depois de mexer na montagem |
| 14:17 | USB | bomba 1 liga por 2 s e a placa continua de pé |
| cerca de 15:16 | USB, cabo preto | fica cerca de 6 min fora da rede |
| 15:23 | USB, cabo azul | volta, informando `reinicio: queda_tensao` |

Laço visto no Monitor Serial às 14:09, repetido 12 vezes em 7 segundos:

```text
14:09:40 [microclima] firmware 0.9.0+d2dfb3f, 4 vaso(s), reinicio: queda_tensao
14:09:40 [relogio] RTC DS3231 nao encontrado; aguardando NTP
14:09:40 Brownout detector was triggered
14:09:40 rst:0xc (SW_CPU_RESET),boot:0x13 (SPI_FAST_FLASH_BOOT)
```

A queda vem sempre depois da linha do relógio, que é o ponto em que o firmware liga o rádio Wi-Fi. O contador de boots foi de cerca de 3290 para 5339, ou seja, por volta de 2000 reinícios em 45 minutos. Nenhuma bomba ligou durante o laço.

Boot limpo às 14:16:

```text
[microclima] firmware 0.9.0+d2dfb3f, 4 vaso(s), reinicio: energia_ligada
[wifi] conectado, IP 192.168.2.109 (http://microclima.local)
[mqtt] conectado
```

Segunda ocorrência, leitura de `GET /api/status` às 15:23:31: `uptime_s: 28`, `reinicio: queda_tensao`, vasos ociosos, nenhuma bomba ligada.

## Erros encontrados e solução

- **Fonte no VIN:** causa não isolada. A placa passou a ser alimentada pelo USB.
- **USB:** a placa só voltou depois da troca do cabo. Com o cabo preto não subia; com o cabo azul subiu de imediato e ficou estável. O cabo é a causa mais provável da segunda ocorrência.
- Um envio de firmware pelo OTA feito durante o laço não permaneceu: sem 60 s de pé, o firmware novo não era confirmado e a placa voltava ao anterior, como projetado.

## Limitações

- Nenhuma medição de tensão com multímetro ou osciloscópio foi feita; a conclusão vem do registro do detector de brownout do ESP32.
- Não se sabe qual mudança na montagem resolveu a primeira ocorrência às 14:16.
- A atribuição ao cabo USB vem de uma troca só, sem repetição com o cabo preto.
- O teste de bomba com a placa na fonte não foi repetido.
- Horários do relógio do computador que lia a serial e do broker, convertidos para o horário local.

## Capturas

- Nenhuma. O registro é o texto do Monitor Serial acima.
