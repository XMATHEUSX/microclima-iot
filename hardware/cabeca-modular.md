# Cabeça modular do vaso

Peça impressa em 3D que fica sobre cada vaso e reúne **sensor de umidade + saída de água + passagem dos cabos**. Ela padroniza a instalação (mesma profundidade do sensor e mesma posição do gotejamento em todos os vasos), o que deixa a calibração e a comparação entre vasos mais confiáveis.

> Status: v2 modelada em [`modelos/`](modelos) (encaixe em C na borda, braço para o centro do vaso). Dimensões ainda precisam ser validadas com os vasos e sensores reais.

<p align="center">
  <img src="../docs/img/cabeca-modular-vistas.png" alt="Cabeça modular em três vistas" width="100%">
</p>

## Funções

| # | Função | Como a peça resolve |
|---|---|---|
| 1 | **Proteger a eletrônica do sensor** | A luva cobre o circuito e o conector; só a haste fica exposta, até a linha de limite |
| 2 | **Fixar a profundidade do sensor** | Um batente garante que o sensor entre sempre até a mesma marca — a leitura muda com a profundidade |
| 3 | **Posicionar a saída de água** | Braço com canaleta leva a mangueira a uma distância fixa (50 mm) e a saída inclinada a 25° aponta para o centro do vaso |
| 4 | **Aliviar a tensão dos cabos** | Sulco no topo e canal em S na face externa do C prendem o cabo de 3 vias |
| 5 | **Identificar o vaso** | Número 1–4 em pontos rebaixados no topo do braço, para não trocar cabos e mangueiras |

Por que a distância bico → sensor importa: muito perto, o sensor "vê" a água antes de ela se espalhar e o ciclo termina cedo; muito longe, a umidade demora a subir e o vaso pode entrar em falha por "sem resposta".

## Esboço de uso

```text
         cabo 3 vias      mangueira
              │               │
        ┌─────┴─────┐   ┌─────┴──┐
        │  luva     │   │  saída │     ← acima da terra, protegida de respingos
        │ (circuito)│   └────┬───┘
        └─────┬─────┘        │  gotejamento
   ═══════════╪══════════════╪════════  superfície do substrato
              │ haste         ▼
              │ do sensor    (água)
              │  ↕ profundidade fixa pelo batente
              ▼
```

## Requisitos para a modelagem

| Item | Valor na v2 | Observação |
|---|---|---|
| Material | PLA (teste) → PETG/ASA (campo) | PLA deforma com sol e umidade |
| Encaixe do sensor | 23 × 1,6 mm + 0,35 mm de folga | medir o lote comprado (`pcb_w`, `pcb_t`) |
| Vedação | anel de silicone ou cola quente na junção sensor/luva | + verniz no circuito do sensor |
| Mangueira | canaleta para 8 mm externo | `mang_od` − 0,5 mm para encaixe justo |
| Distância parede → saída | 50 mm (faixa 40–60) | registrar no relatório |
| Fixação no vaso | encaixe em C na borda (4 mm) com ressalto de trava | `borda` conforme o vaso |
| Identificação | pontos rebaixados 1–4 | |

## Decisões tomadas e em aberto

| Decisão | Situação |
|---|---|
| Uma cabeça por vaso × módulo geral com quatro mangueiras | **uma por vaso** (v2) |
| Presilha de borda × estaca | **encaixe em C na borda** (v2); estaca fica como alternativa para vasos sem borda |
| Eletrônica central junto ao reservatório × distribuída | **central** (caixa impressa acima do nível da água) |
| Medidas finais (`borda`, `pcb_w`, `mang_od`, `cabo_d`) | em aberto até os componentes chegarem |

Modelo paramétrico, STL dos quatro vasos, parâmetros de impressão e o script que gera as imagens acima: [`modelos/README.md`](modelos/README.md).

**Veja também:** [../docs/calibracao.md](../docs/calibracao.md) · [lista-componentes.md](lista-componentes.md)
