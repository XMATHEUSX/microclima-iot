# Modelos 3D

## Cabeça modular do vaso (v2)

Peça única que prende na borda do vaso (encaixe em C), segura o sensor logo depois da parede e leva a mangueira por cima da borda até uma saída voltada para o centro do vaso. Especificação em [`../cabeca-modular.md`](../cabeca-modular.md).

| Arquivo | Conteúdo |
|---|---|
| `cabeca_modular.py` | Modelo paramétrico (gera o STL) |
| `cabeca_modular_vaso1.stl` … `vaso4.stl` | Uma peça por vaso; o número aparece em pontos rebaixados no topo do braço |

### Partes
- **Encaixe em C**: entra por cima da parede do vaso, com chanfros dos dois lados e ressalto de trava.
- **Luva e batente**: logo depois da parede; a placa entra por cima e para nos componentes; janela frontal para ver a linha de limite.
- **Braço com canaleta**: a mangueira passa por cima da borda; saída a 50 mm da parede.
- **Clipe inclinado**: encaixe por pressão, saída a 25° para o centro do vaso.
- **Alívio de tração**: o cabo cruza a borda por um sulco no topo e desce por um canal em S na face de fora do C, preso por lábios (encaixe por pressão).

### Medidas a conferir antes de imprimir
| Parâmetro | Padrão | O que medir |
|---|---|---|
| `pcb_w`, `pcb_t` | 23 × 1,6 mm | placa do sensor do lote comprado |
| `borda` | 4 mm | espessura da borda do vaso |
| `mang_od` | 8 mm | diâmetro externo da mangueira de silicone |
| `dist` | 50 mm | distância parede → saída (spec: 40–60) |
| `cabo_d` | 2,6 mm | diâmetro do cabo de 3 vias do sensor |

### Gerar de novo
```bash
pip install --user manifold3d trimesh networkx numpy
python3 cabeca_modular.py borda=3.2 mang_od=7 vaso=1
```

### Impressão
PLA, 0,2 mm, 4 paredes, 30% de preenchimento. O STL já vem deitado sobre a face da frente, que é plana. Sem suportes. Imprima uma, teste o encaixe e só então as quatro.

PLA amolece com sol forte e calor; numa varanda coberta tende a funcionar, mas se a peça deformar, reimprima em PETG.
