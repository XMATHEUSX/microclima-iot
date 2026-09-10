# Diagrama de ligação

## Pinagem do ESP32

| Função | GPIO | Observação |
|--------|------|------------|
| Sensor de solo 1 | 34 | ADC1_CH6, apenas entrada |
| Sensor de solo 2 | 35 | ADC1_CH7, apenas entrada |
| Sensor de solo 3 | 32 | ADC1_CH4 |
| Sensor de solo 4 | 33 | ADC1_CH5 |
| Boia do reservatório | 27 | Entrada com pull-up interno |
| Bomba 1 (relé/MOSFET) | 16 | Saída |
| Bomba 2 (relé/MOSFET) | 17 | Saída |
| Bomba 3 (relé/MOSFET) | 18 | Saída |
| Bomba 4 (relé/MOSFET) | 19 | Saída |
| RTC DS3231 SDA | 21 | I2C |
| RTC DS3231 SCL | 22 | I2C |

**Por que ADC1?** O ADC2 do ESP32 é compartilhado com o rádio Wi-Fi e fica indisponível enquanto o Wi-Fi está ativo. Os GPIOs 32 a 39 pertencem ao ADC1 e funcionam com Wi-Fi ligado.

**Por que não usar GPIO 0, 2, 12, 15?** São pinos de strapping que afetam o boot. Uma bomba ligada neles pode impedir o ESP32 de iniciar.

## Esquema

```text
                          ┌─────────────────────┐
   Sensor solo 1 (AOUT) ──┤ GPIO34              │
   Sensor solo 2 (AOUT) ──┤ GPIO35              │
   Sensor solo 3 (AOUT) ──┤ GPIO32              │
   Sensor solo 4 (AOUT) ──┤ GPIO33     ESP32    │
                          │                     │
   Boia ──────────────────┤ GPIO27  (pull-up)   │
   (outro lado no GND)    │                     │
                          │ GPIO16 ├──► IN1 ─┐  │
                          │ GPIO17 ├──► IN2 ─┤  Módulo relé 4 canais
                          │ GPIO18 ├──► IN3 ─┤  (VCC 5 V, GND comum)
                          │ GPIO19 ├──► IN4 ─┘  │
                          │                     │
   RTC DS3231 SDA ────────┤ GPIO21              │
   RTC DS3231 SCL ────────┤ GPIO22              │
                          │                     │
   3V3 ───────────────────┤ 3V3 (sensores, RTC) │
   GND ───────────────────┤ GND                 │
                          └─────────────────────┘

   Fonte 5 V 3 A ──┬──► VIN do ESP32
                   ├──► VCC do módulo relé
                   └──► COM dos relés ──► bomba N ──► GND
```

## Alimentação

- Os sensores capacitivos funcionam em 3,3 V. Alimentar em 5 V pode levar o AOUT acima de 3,3 V e danificar o ADC.
- As bombas devem ter GND comum com o ESP32, mas a alimentação deve vir direto da fonte, não do pino 3V3 nem do 5V do módulo.
- Coloque um capacitor de 100 µF próximo à alimentação das bombas para evitar quedas de tensão que reiniciam o ESP32.

## Lógica do relé

Módulos relé comuns são **ativos em nível baixo** (LOW liga). O firmware tem a constante `BOMBA_ATIVA_BAIXO` para inverter a lógica conforme o módulo. Verifique no boot: as bombas devem permanecer desligadas.

## Boia

Um lado da boia no GPIO27, o outro no GND. Com o pull-up interno:

- Contato fechado → GPIO lê LOW.
- Contato aberto → GPIO lê HIGH.

Conforme o modelo, "nível baixo" pode ser fechado ou aberto. Ajuste `BOIA_ATIVO_BAIXO` no firmware.
