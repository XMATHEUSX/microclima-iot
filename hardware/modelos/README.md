# Modelos 3D

## Cabeça modular do vaso (v2)

Peça única que prende na borda do vaso (encaixe em C), segura o sensor logo depois da parede e leva a mangueira por cima da borda até uma saída voltada para o centro do vaso. Especificação em [`../cabeca-modular.md`](../cabeca-modular.md).

| Vista isométrica | Perfil | Topo |
|---|---|---|
| ![iso](../../docs/img/cabeca-modular-iso.png) | ![perfil](../../docs/img/cabeca-modular-perfil.png) | ![topo](../../docs/img/cabeca-modular-topo.png) |

Dimensões externas da v2 com os parâmetros padrão: **70 × 20 × 24 mm**.

| Arquivo | Conteúdo |
|---|---|
| `cabeca_modular.py` | Modelo paramétrico (gera o STL) |
| `cabeca_modular_vaso1.stl` … `vaso4.stl` | Uma peça por vaso; o número aparece em pontos rebaixados no topo do braço |
| `renderizar.py` | Gera as imagens de `docs/img/` a partir do STL |

### Partes

```mermaid
flowchart LR
    C["Encaixe em C<br/>entra por cima da parede,<br/>chanfros e ressalto de trava"] --> L["Luva e batente<br/>a placa entra por cima e para<br/>nos componentes; janela frontal"]
    L --> B["Braço com canaleta<br/>mangueira por cima da borda,<br/>saída a 50 mm da parede"]
    B --> S["Clipe inclinado<br/>encaixe por pressão,<br/>saída a 25° para o centro"]
    C --- A["Alívio de tração<br/>sulco no topo e canal em S<br/>na face externa, com lábios"]
```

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
python3 cabeca_modular.py borda=3.2 mang_od=7 vaso=1      # STL
pip install --user matplotlib
python3 renderizar.py                                     # imagens em docs/img/
```

### Impressão

PLA, 0,2 mm, 4 paredes, 30 % de preenchimento. O STL já vem deitado sobre a face da frente, que é plana. Sem suportes. Imprima uma, teste o encaixe e só então as quatro.

PLA amolece com sol forte e calor; numa varanda coberta tende a funcionar, mas se a peça deformar, reimprima em PETG.
