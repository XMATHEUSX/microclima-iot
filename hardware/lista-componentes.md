# Lista de componentes (MVP)

Escolhas priorizando **pouca solda** e peças fáceis de achar. Preços variam muito; confira antes de comprar.

## Eletrônica

| Qtd | Componente | Especificação | Observações |
|---|---|---|---|
| 1 | ESP32 DevKit v1 (ESP32-WROOM-32) | 30 ou 38 pinos, 4 MB de flash | os pinos usados estão em `include/config.h` |
| 4 | Sensor capacitivo de umidade do solo | v1.2 ou v2.0, alimentação 3,3–5 V, saída analógica | testar cada um em 3,3 V antes (ver [calibracao.md](../docs/calibracao.md#cuidados)); comprar 1 reserva |
| 4 | Microbomba submersível | 3–5 V DC, ~100–200 mA, saída para mangueira de ~8 mm | medir a corrente real com multímetro |
| 1 | Driver das bombas — **opção A (sem solda)** | placa ULN2003 (a mesma dos motores de passo 28BYJ-48) | 4 dos 7 canais; diodos de proteção já internos (ligar COM ao +5 V); queda de ~1 V na bomba |
| 4 | Driver das bombas — **opção B** | módulo MOSFET canal N de nível lógico 3,3 V (ex.: AO3400, IRLML2502) | menor perda; exige diodo externo por bomba |
| 4 | Diodo Schottky (só na opção B) | 1N5819 | em antiparalelo com cada bomba |
| 1 | Boia de nível | chave boia vertical (reed), NA/NF invertível | ligar de forma que **fechado = água normal** |
| 1 | RTC | módulo DS3231 (ex.: ZS-042) + bateria | o ZS-042 tem circuito de recarga para LIR2032: com CR2032 comum, remova o diodo/resistor de carga ou use LIR2032 |
| 1 | Fonte | 5 V, **3 A**, com plugue P4 ou bornes | dimensionada para 1 bomba + ESP32 com folga |
| 1 | Capacitor eletrolítico | 470–1000 µF / 10 V | junto à alimentação das bombas |
| 1 | Capacitor cerâmico | 100 nF | entre 3,3 V e GND perto dos sensores (opcional) |
| 1 | Protoboard grande ou placa de bornes | — | ou placa de expansão (shield) para DevKit com bornes |
| — | Jumpers macho-fêmea/fêmea-fêmea, cabos | cabo de 3 vias para cada sensor | cabos de sensor com até ~1 m |
| 1 | Conector P4 fêmea com borne | — | evita solda na entrada da fonte |

## Hidráulica e mecânica

| Qtd | Item | Observações |
|---|---|---|
| 1 | Reservatório com tampa | 5–10 L; tampa reduz evaporação e sujeira |
| ~4 m | Mangueira de silicone | diâmetro compatível com a saída da bomba |
| 4 | Suporte/estaca de gotejamento | pode ser impresso — ver [cabeca-modular.md](cabeca-modular.md) |
| 4 | Cabeça modular do vaso (impressa) | protege a eletrônica do sensor e fixa a saída de água |
| 1 | Caixa para a eletrônica (impressa) | longe de respingos, **acima** do nível do reservatório |
| — | Braçadeiras, abraçadeiras de nylon | organização e alívio de tensão dos cabos |

## Ferramentas

Multímetro (obrigatório para conferir tensões e a corrente das bombas), copo medidor ou balança de cozinha (calibração de vazão), impressora 3D.

## Consumo estimado de energia

| Carga | Corrente típica |
|---|---|
| ESP32 com Wi-Fi | 80–250 mA (picos na transmissão) |
| 1 bomba ligada | 100–200 mA (medir; na partida pode dobrar) |
| 4 sensores + RTC | < 30 mA |

Como só uma bomba liga por vez, o pico fica abaixo de 1 A. A fonte de 3 A dá folga para a partida da bomba e para versões futuras.
