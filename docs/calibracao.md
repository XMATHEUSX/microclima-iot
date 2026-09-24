# Calibração

Sem calibração, a "umidade" é só uma escala arbitrária e a autonomia fica indisponível. Calibre **cada sensor e cada bomba individualmente** — há variação entre unidades do mesmo modelo.

## Sensor capacitivo de umidade

O sensor entrega **tensão maior com solo seco** e menor com solo úmido. O firmware converte para 0–100 % entre dois pontos:

```text
umidade (%) = 100 × (cal_seco_mv − leitura_mv) / (cal_seco_mv − cal_molhado_mv)     (limitada a 0–100)
```

### Método rápido (ar / água)

1. Sensor limpo e seco, no ar. Na página, abra **Calibração** do vaso, espere a leitura estabilizar (~10 s) e clique **Usar leitura atual como seco**.
2. Mergulhe o sensor em um copo de água **até a linha de limite** (nunca a parte eletrônica). Clique **Usar leitura atual como molhado**.
3. **Salvar**.

Resultado: 0 % = ar, 100 % = água. Os limites passam a ser relativos a essa faixa.

### Método no substrato (recomendado para o MVP)

Mais representativo, porque a faixa útil de um substrato fica bem longe dos extremos ar/água.

1. Separe duas porções do substrato que será usado: uma seca ao ar por alguns dias e outra encharcada e escorrida por 30 min.
2. Enterre o sensor até a linha de limite, compacte levemente, espere 1 min e use a leitura como **seco** e **molhado**, respectivamente.
3. Registre as leituras em `docs/testes.md` (tabela de calibração) para o relatório.

### Cuidados

- A parte eletrônica e as bordas do sensor **não são à prova d'água**: proteja com verniz/esmalte ou com a [cabeça modular](../hardware/cabeca-modular.md).
- Mantenha a mesma profundidade e o mesmo contato com o solo depois de calibrar — mudar isso altera a leitura.
- Leituras abaixo de 150 mV ou acima de 3150 mV são tratadas como **falha** (fio solto ou curto) e o vaso não é regado.
- Alguns sensores "v1.2" vêm com regulador/resistor incorretos e não funcionam em 3,3 V. Se a leitura não mudar entre ar e água, troque o sensor.

## Vazão das bombas

A vazão depende da bomba, da altura até o vaso, do comprimento da mangueira e do nível de água. Calibre **com a instalação final**.

1. Reservatório no nível normal, mangueira do vaso na posição final, **saída dentro de um copo medidor** (ou pese: 1 g ≈ 1 mL).
2. Na página, em **Calibração** do vaso: duração do teste (ex.: `5000` ms) → **Ligar bomba**.
3. Meça o volume, digite em **mL medidos no copo** → **Calcular vazão**.
4. Repita **3 vezes**, faça a média e digite o valor final em **Vazão da bomba** → **Salvar**.

A bomba não liga no teste se a boia estiver baixa ou se outra bomba estiver ligada. O teste respeita o `tempo_maximo_bomba_ms` do vaso.

Registre na tabela:

| Vaso | Teste 1 (mL) | Teste 2 (mL) | Teste 3 (mL) | Duração (s) | Vazão média (mL/s) |
|---|---|---|---|---|---|
| 1 | | | | 5 | |
| 2 | | | | 5 | |
| 3 | | | | 5 | |
| 4 | | | | 5 | |

## Reserva da boia (`reserva_ml`)

1. Encha o reservatório e vá retirando água medida até a boia indicar **baixo** (a página mostra em ~2 s).
2. Meça o volume que ainda sobrou no fundo — esse é o `reserva_ml`.
3. Confira que as bombas ainda estão **submersas** nesse nível; se não estiverem, baixe a boia.

## Verificação da estimativa

Depois de alguns dias: compare o volume **medido** no reservatório com o volume estimado (`volume_referencia_ml − consumido_desde_referencia_ml` em `/api/status`). Diferenças acima de ~10 % indicam vazão desatualizada (recalibre) ou perdas (vazamento, evaporação). Esse comparativo é um dos critérios de aceite — ver [testes.md](testes.md).
