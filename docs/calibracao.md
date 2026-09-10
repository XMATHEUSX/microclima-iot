# Calibração

## 1. Sensores capacitivos de solo

Os sensores capacitivos (tipo v1.2 / v2.0) entregam uma tensão analógica que **diminui** quando a umidade aumenta. O ESP32 lê no ADC de 12 bits (0 a 4095).

### Procedimento

1. Com o sensor limpo e seco, ao ar, anote a leitura: `adc_seco` (tipicamente 2800 a 3300).
2. Com o sensor mergulhado em água até a linha marcada, anote: `adc_molhado` (tipicamente 1200 a 1600).
3. Repita 5 vezes cada e use a média.
4. Registre na tabela abaixo e nos parâmetros do vaso.

A umidade é calculada por interpolação linear:

```text
umidade_% = 100 × (adc_seco − adc) ÷ (adc_seco − adc_molhado)
```

limitada a [0, 100].

### Tabela de calibração

| Vaso | Sensor | adc_seco | adc_molhado | Data |
|------|--------|----------|-------------|------|
| 1 | | | | |
| 2 | | | | |
| 3 | | | | |
| 4 | | | | |

### Cuidados

- Nunca deixe a parte eletrônica do sensor molhar. Use a cabeça impressa para manter o sensor vertical e afastar a saída de água.
- Cada sensor tem valores um pouco diferentes. Calibre um a um.
- O substrato influencia: substrato com muita fibra de coco lê diferente de terra vegetal. Se possível, calibre com o substrato do vaso: seco ao forno vs. saturado.
- Use uma média de várias leituras (o firmware faz 10 amostras) para reduzir ruído do ADC do ESP32.

## 2. Vazão das bombas

A estimativa de autonomia depende da vazão real de cada bomba em mL/s. Bombas submersas de 3 a 5 V variam muito entre unidades e com a altura da mangueira.

### Procedimento

1. Monte a bomba no reservatório e a mangueira na altura real do vaso.
2. Coloque a saída em um copo medidor vazio.
3. Pela página web, use **Calibrar bomba** para acionar por exatamente 10 s.
4. Meça o volume coletado em mL.
5. Repita 3 vezes e use a média.
6. `vazao_ml_s = volume_ml ÷ 10`.
7. Salve o valor nos parâmetros do vaso.

### Tabela de calibração

| Vaso | Bomba | Volume em 10 s (mL) | Vazão (mL/s) | Data |
|------|-------|---------------------|--------------|------|
| 1 | | | | |
| 2 | | | | |
| 3 | | | | |
| 4 | | | | |

### Recalibração

Recalibre quando:

- Trocar a bomba ou a mangueira.
- Mudar a altura do vaso em relação ao reservatório.
- A estimativa de autonomia divergir mais de 20% do volume real observado.

## 3. Validação da autonomia

Para verificar a estimativa:

1. Encha o reservatório com um volume conhecido e informe na página web.
2. Deixe o sistema funcionar por alguns dias.
3. Quando a boia acusar nível baixo, meça o volume que restou.
4. Compare `volume_inicial − volume_medido` com o consumo estimado no Grafana.
5. Se houver desvio, ajuste as vazões proporcionalmente.

## 4. Boia

A boia é um contato digital: fechado = normal, aberto = baixo (ou o inverso, conforme o modelo). Ajuste `BOIA_ATIVO_BAIXO` no firmware conforme o modelo. Posicione a boia de forma que "baixo" ainda deixe água suficiente para as bombas não trabalharem a seco.
