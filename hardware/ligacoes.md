# Ligações

> **Nunca ligue uma bomba diretamente em um GPIO.** O GPIO do ESP32 fornece poucos mA a 3,3 V; a bomba precisa de centenas de mA a 5 V e gera picos de tensão ao desligar.

## Mapa de pinos

Definido em [`include/config.h`](../firmware/esp32-irrigacao/include/config.h).

| Função | GPIO | Por quê |
|---|---|---|
| Sensor vaso 1 | 32 (ADC1_CH4) | ADC1 funciona com Wi-Fi ligado; **ADC2 não** |
| Sensor vaso 2 | 33 (ADC1_CH5) | idem |
| Sensor vaso 3 | 34 (ADC1_CH6) | somente entrada — suficiente para leitura analógica |
| Sensor vaso 4 | 35 (ADC1_CH7) | idem |
| Bomba vaso 1 | 25 | saída sem função de *strapping* |
| Bomba vaso 2 | 26 | idem |
| Bomba vaso 3 | 27 | idem |
| Bomba vaso 4 | 13 | idem |
| Boia | 4 | entrada com pull-up interno |
| RTC SDA / SCL | 21 / 22 | I2C padrão |
| LED de status | 2 | LED da placa |

Evitados de propósito: 0, 5, 12 e 15 (*strapping*: alteram o boot), 6–11 (flash) e 1/3 (serial). Os pinos do ADC2 (0, 2, 4, 12–15, 25–27) perdem a leitura analógica com o Wi-Fi ligado — por isso recebem funções digitais (bombas, boia) e os sensores ficam no ADC1. GPIO 36 e 39 (ADC1, só entrada) ficam livres para expansão, como um futuro sensor de nível analógico.

## Alimentação

```text
Fonte 5 V 3 A ──┬───────────────► +5 V das bombas (via driver)
                ├── 470–1000 µF ── GND
                └───────────────► VIN do ESP32   (regulador da placa gera os 3,3 V)

GND da fonte ═══ GND do ESP32 ═══ GND do driver ═══ GND dos sensores/RTC   (terra comum obrigatório)
```

- Sensores e RTC alimentados em **3,3 V** (pino 3V3 do ESP32), para que a saída analógica nunca passe de 3,3 V no ADC.
- Leve o +5 V e o GND das bombas **direto da fonte** ao driver (fios mais grossos), e não pela protoboard através do ESP32. Isso separa a corrente das bombas da alimentação lógica.
- Se o ESP32 reiniciar quando uma bomba liga (*brownout*), aumente o capacitor, encurte os fios de potência ou use uma fonte separada para as bombas (mantendo o GND comum).

## Opção A — placa ULN2003 (recomendada para o MVP)

```text
ESP32 GPIO25 ──► IN1          OUT1 ──► (−) bomba 1 (+) ──┐
ESP32 GPIO26 ──► IN2          OUT2 ──► (−) bomba 2 (+) ──┤
ESP32 GPIO27 ──► IN3          OUT3 ──► (−) bomba 3 (+) ──┼── +5 V da fonte
ESP32 GPIO13 ──► IN4          OUT4 ──► (−) bomba 4 (+) ──┘
ESP32 GND    ──► GND (−)      COM/+ ──► +5 V da fonte    (liga os diodos de proteção internos)
```

O ULN2003 "puxa" o negativo da bomba para o GND quando o GPIO está em nível alto (`BOMBA_ATIVA_EM_ALTO = true`). A bomba recebe ~4 V por causa da queda do Darlington; isso reduz a vazão, mas a calibração em campo compensa. Os LEDs da placa mostram qual canal está ativo — útil no teste T3.

## Opção B — MOSFET canal N (low-side)

```text
                    +5 V
                     │
             ┌───────┤
   1N5819    ▲       (+)
  (catodo    │      bomba
   no +5 V)  └───────(−)
                     │
                    Dreno
GPIO ── 220 Ω ──► Gate   MOSFET (AO3400 / IRLML2502)
          │          Fonte
        100 kΩ        │
          │          GND
         GND
```

O resistor de 100 kΩ mantém o MOSFET desligado enquanto o ESP32 inicia. Use um MOSFET de **nível lógico** (totalmente ligado com 2,5–3,3 V no gate); o IRFZ44N comum **não** serve.

## Sensores capacitivos

```text
Sensor  VCC ──► 3V3
        GND ──► GND
        AOUT ─► GPIO 32 / 33 / 34 / 35
```

Cabos curtos (≤ 1 m) e longe dos fios das bombas reduzem ruído. O firmware usa a mediana de 15 leituras.

## Boia (à prova de falha)

```text
GPIO4 ──── contato da boia ──── GND        (pull-up interno ativado)
```

Monte a boia para que o contato fique **fechado com água em nível normal**. Assim, nível baixo **e** fio rompido/desconectado produzem a mesma leitura (HIGH = baixo) e as bombas ficam bloqueadas. Se a sua boia funcionar ao contrário, vire-a no eixo (a maioria das boias verticais é invertível) — não mude o firmware.

Posicione a boia de modo que, quando ela indicar "baixo", as bombas ainda estejam **cobertas de água**.

## RTC DS3231

```text
DS3231 VCC ──► 3V3     GND ──► GND     SDA ──► GPIO21     SCL ──► GPIO22
```

## Checklist antes de energizar

- [ ] Multímetro: nenhum curto entre +5 V e GND
- [ ] GND comum entre fonte, ESP32, driver e sensores
- [ ] Sensores em 3,3 V (não em 5 V)
- [ ] Bombas ligadas ao driver, não ao ESP32
- [ ] Diodos (opção B) com o catodo (faixa) no +5 V
- [ ] Primeira energização **com as bombas desconectadas**, conferindo no monitor serial que nenhuma saída liga no boot
