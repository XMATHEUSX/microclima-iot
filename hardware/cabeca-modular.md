# Cabeça modular do vaso

Peça impressa em 3D que fica sobre cada vaso e reúne **sensor de umidade + saída de água + passagem dos cabos**. Ela padroniza a instalação (mesma profundidade do sensor e mesma posição do gotejamento em todos os vasos), o que deixa a calibração e a comparação entre vasos mais confiáveis.

> Status: v2 modelada em `modelos/` (encaixe em C na borda, braço para o centro do vaso). Dimensões ainda precisam ser validadas com os vasos e sensores reais.

## Funções

1. **Proteger a eletrônica do sensor.** A parte superior do sensor capacitivo (circuito e conector) não pode molhar. A cabeça cobre essa região e deixa exposta só a haste, até a linha de limite.
2. **Fixar a profundidade do sensor.** Um batente garante que o sensor entre sempre até a mesma marca — a leitura muda com a profundidade.
3. **Posicionar a saída de água.** Um bico para a mangueira de silicone, a uma distância fixa do sensor (sugestão inicial: 4–6 cm). Muito perto, o sensor "vê" a água antes de ela se espalhar e o ciclo termina cedo; muito longe, a umidade demora a subir e o vaso pode entrar em falha por "sem resposta".
4. **Aliviar a tensão dos cabos.** Canal para o cabo de 3 vias e para a mangueira, com trava por abraçadeira.

## Esboço

```text
         cabo 3 vias      mangueira
              │               │
        ┌─────┴─────┐   ┌─────┴──┐
        │  tampa    │   │  bico  │     ← acima da terra, protegida de respingos
        │ (circuito)│   └────┬───┘
        └─────┬─────┘        │  gotejamento
   ═══════════╪══════════════╪════════  superfície do substrato
              │ haste         ▼
              │ do sensor    (água)
              │  ↕ profundidade fixa pelo batente
              ▼
```

## Requisitos para a modelagem

| Item | Valor inicial | Observação |
|---|---|---|
| Material | PETG ou ASA | PLA deforma com sol e umidade |
| Encaixe do sensor | medir o sensor (≈ 23 × 98 mm na v1.2) + 0,3 mm de folga | medir o lote comprado |
| Vedação | anel de silicone ou cola quente na junção sensor/tampa | + verniz no circuito do sensor |
| Bico | diâmetro interno da mangueira − 0,5 mm (encaixe justo) | |
| Distância bico → sensor | 4–6 cm, ajustável em versões | registrar no relatório |
| Fixação no vaso | estaca integrada ou presilha na borda | decidir após escolher os vasos |
| Identificação | número do vaso em relevo (1–4) | evita trocar cabos/mangueiras |

## Decisões em aberto

- Uma cabeça por vaso (padrão deste repositório) **ou** um módulo geral com mangueiras para os quatro vasos.
- Presilha de borda × estaca: depende do formato dos vasos.
- Se a eletrônica (ESP32 + driver) fica numa caixa central junto ao reservatório (atual) ou distribuída.

Salve os arquivos de modelagem (`.step`/`.f3d`/`.scad`) e os `.stl` em `hardware/modelos/` quando existirem.
