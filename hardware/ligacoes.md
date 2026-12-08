# Ligações

Esquema elétrico do MVP, mapa de pinos, opções de driver das bombas e o checklist antes de energizar.

> **Nunca ligue uma bomba diretamente em um GPIO.** O GPIO do ESP32 fornece poucos mA a 3,3 V; a bomba precisa de centenas de mA a 5 V e gera picos de tensão ao desligar.

**Nesta página:** [Esquema](#esquema-geral) · [Mapa de pinos](#mapa-de-pinos) · [Alimentação](#alimentação) · [Driver A: ULN2003](#opção-a--placa-uln2003) · [Driver B: MOSFET](#opção-b--mosfet-canal-n-low-side) · [Driver C: relé HW-316A](#opção-c--módulo-relé-de-4-canais-hw-316a-hardware-comprado) · [Sensores](#sensores-capacitivos) · [Boia](#boia-à-prova-de-falha) · [RTC](#rtc-ds3231) · [Checklist](#checklist-antes-de-energizar)

## Esquema geral

<p align="center">
  <img src="../docs/img/ligacoes-esquema.svg" alt="Esquema de ligações do MVP" width="100%">
  <br><sub>Gerado por <code>docs/img/gerar/esquema_ligacoes.py</code> a partir dos pinos de <code>include/config.h</code>. Mostra o driver a relé (opção C, o hardware comprado); as opções A e B estão abaixo.</sub>
</p>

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
| Bomba vaso 3 | 18 | idem; sem hardware na montagem de dois vasos |
| Bomba vaso 4 | 19 | idem |
| VCC do módulo de relés | 27 | lado lógico do módulo; desligado durante o boot |
| Boia | 13 | entrada com pull-up interno; fica ao lado de um GND |
| RTC SDA / SCL | 21 / 22 | I2C padrão (compartilhado: DS3231 0x68, SHT31 0x44, BH1750 0x23) |
| LED de status | 2 | LED da placa |

Evitados de propósito: 0, 5, 12 e 15 (*strapping*: alteram o boot), 6–11 (flash) e 1/3 (serial). Os pinos do ADC2 (0, 2, 4, 12–15, 25–27) perdem a leitura analógica com o Wi-Fi ligado — por isso recebem funções digitais (bombas, boia) e os sensores ficam no ADC1. GPIO 36 e 39 (ADC1, só entrada) ficam livres para expansão, como um futuro sensor de nível analógico.

## Alimentação

```mermaid
flowchart LR
    F["Fonte 5 V · 3 A"] --> CAP["470–1000 µF"]
    F -- "+5 V" --> DRV["driver → bombas<br/>fios grossos, direto da fonte"]
    F -- "+5 V" --> VIN["VIN do ESP32<br/>regulador da placa gera 3V3"]
    VIN -- "3V3" --> S["sensores · RTC · SHT31 · BH1750<br/>saída analógica nunca passa de 3,3 V"]
    F -. "GND comum obrigatório" .- DRV & VIN & S
    style F fill:#fde8ea,stroke:#d7263d
```

> **Montagem avaliada (dezembro de 2026):** a placa é alimentada pela porta USB, e as bombas e as bobinas dos relés (JD-VCC) têm uma fonte de 5 V própria, com o GND em comum. Com a fonte única no VIN, como no diagrama acima, a placa entrou em reinícios por queda de tensão ([evidência](../evidencias/2026-12-07-queda-de-tensao.md)).

- Sensores e RTC alimentados em **3,3 V** (pino 3V3 do ESP32), para que a saída analógica nunca passe de 3,3 V no ADC.
- Leve o +5 V e o GND das bombas **direto da fonte** ao driver (fios mais grossos), e não pela protoboard através do ESP32. Isso separa a corrente das bombas da alimentação lógica.
- Se o ESP32 reiniciar quando uma bomba liga (*brownout*), aumente o capacitor, encurte os fios de potência ou use uma fonte separada para as bombas (mantendo o GND comum).

## Opção A — placa ULN2003

```text
ESP32 GPIO25 ──► IN1          OUT1 ──► (−) bomba 1 (+) ──┐
ESP32 GPIO26 ──► IN2          OUT2 ──► (−) bomba 2 (+) ──┤
ESP32 GPIO18 ──► IN3          OUT3 ──► (−) bomba 3 (+) ──┼── +5 V da fonte
ESP32 GPIO19 ──► IN4          OUT4 ──► (−) bomba 4 (+) ──┘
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

## Opção C — módulo relé de 4 canais HW-316A (hardware comprado)

O módulo HW-316A possui 4 relés eletromecânicos de 5 V acionados por optoacopladores, com isolamento galvânico entre a bobina e os contatos.

### Esquema de ligação

```text
ESP32 GPIO27 (fica em HIGH) ─────────► VCC (lado lógico; jumper VCC–JD-VCC removido; desde 06/12 sai do GPIO27 e não do 3V3: fita D27/D26/D25 e relé sem energia no boot)
Fonte 5V (+) ─────┬──────────────────► JD-VCC (bobinas dos relés)
                  └──────► COM (1..4)  (contato comum de todos os relés)

ESP32 GPIO25 ────────────────────────► IN1 (bomba vaso 1)
ESP32 GPIO26 ────────────────────────► IN2 (bomba vaso 2)
ESP32 GPIO18 ────────────────────────► IN3 (bomba vaso 3)
ESP32 GPIO19 ────────────────────────► IN4 (bomba vaso 4)
GND comum    ────────────────────────► GND do módulo relé

Contatos dos relés (lado de potência):
Relé 1: NO (Normalmente Aberto) ─────► (+) bomba 1 (−) ──┐
Relé 2: NO (Normalmente Aberto) ─────► (+) bomba 2 (−) ──┤
Relé 3: NO (Normalmente Aberto) ─────► (+) bomba 3 (−) ──┼── GND da fonte
Relé 4: NO (Normalmente Aberto) ─────► (+) bomba 4 (−) ──┘
```

- **Alimentação e jumpers:** o ESP32 trabalha em 3,3 V e o módulo em 5 V. Na opção **ativa em nível baixo**, o LED do optoacoplador fica entre VCC e IN; com VCC em 5 V e o GPIO em nível alto (3,3 V) sobram 1,7 V sobre o LED e o resistor, o que em alguns módulos basta para o relé ficar meio ligado ou tremer. A ligação recomendada é **remover o jumper VCC–JD-VCC**, alimentar **VCC com o 3V3 do ESP32** (lado lógico) e **JD-VCC com os 5 V da fonte** (bobinas). Assim o LED enxerga 3,3 V dos dois lados quando o GPIO está alto e desliga de verdade. Só mantenha o jumper (VCC = JD-VCC = 5 V) se o teste de bancada mostrar os relés totalmente desligados com o GPIO em alto.
- **Diodo flyback opcional:** bombas DC são cargas indutivas e geram arcos elétricos ao abrir o contato do relé. Recomenda-se colocar um diodo de roda-livre (flyback), como 1N4007 ou 1N5819, em paralelo com os terminais de cada bomba, com o **catodo (faixa branca) voltado para o polo positivo** e o anodo no polo negativo.

### Atenção: polaridade de acionamento (Active LOW vs Active HIGH)

```mermaid
flowchart TD
    A["alimentar só o módulo<br/>5 V em JD-VCC, 3V3 em VCC, GND comum<br/>IN desconectados, bombas fora"] --> B{"LEDs dos canais<br/>apagados?"}
    B -- não --> X["módulo com defeito ou<br/>jumper/alimentação errados"]
    B -- sim --> C["ligar IN1 ao GND<br/>por jumper ou 1 kΩ"]
    C --> D{"LED acende e<br/>relé estala?"}
    D -- sim --> E["<b>ativo em nível BAIXO</b><br/>config.h: BOMBA_ATIVA_EM_ALTO = false"]
    D -- não --> F["ligar IN1 ao 3V3"] --> G{"aciona agora?"}
    G -- sim --> H["<b>ativo em nível ALTO</b><br/>config.h: BOMBA_ATIVA_EM_ALTO = true"]
    G -- não --> X
    E --> I["confirmar com multímetro:<br/>COM–NO aberto em repouso, ~0 Ω acionado"]
    H --> I
    style E fill:#fff4e5
    style H fill:#e9f7ef
```

Desde 11/11/2026 o firmware está configurado para nível baixo, que foi o que o módulo comprado mostrou na bancada (IN1 no GND: clique e LED):
```cpp
// include/config.h
constexpr bool BOMBA_ATIVA_EM_ALTO = false;
```
Para ULN2003 (opção A) ou MOSFET canal N (opção B), volte o valor para `true`.

**Problema:** a maioria esmagadora dos módulos relé comerciais de 4 canais (incluindo o HW-316A) utiliza lógica **ativa em nível baixo (Active LOW)**. Nesses módulos, o LED do optoacoplador é ligado entre o VCC e o pino de entrada IN: quando o GPIO vai para nível lógico BAIXO (GND / 0 V), a corrente flui pelo LED interno, o optoacoplador conduz e a bobina do relé é energizada. Quando o GPIO está em nível ALTO, a diferença de tensão é insuficiente ou nula, e o relé fica desligado.

Se a polaridade do firmware não corresponder à do módulo (por exemplo, módulo Active LOW com `BOMBA_ATIVA_EM_ALTO = true`), as bombas funcionarão de forma invertida: permanecerão ligadas o tempo todo e só desligarão durante o pulso de rega!

#### Como conferir com multímetro (antes de conectar as bombas)

1. **Alimente apenas o módulo relé** conectando 5 V em JD-VCC, 3V3 em VCC e GND ao terra da fonte. Mantenha os pinos IN desconectados e as bombas desligadas.
2. Observe os LEDs indicadores de cada canal: eles devem estar **apagados**.
3. Com um cabo jumper (ou resistor de 1 kΩ), conecte temporariamente o pino **IN1 ao GND**:
   - Se o LED do canal 1 acender e o relé fizer o clique mecânico ("estalo"), o módulo é **ativo em nível baixo (Active LOW)**.
   - Se nada acontecer ao aterrar, conecte o pino IN1 ao 3V3: se acionar agora, é ativo em nível alto (Active HIGH).
4. Confirme com o multímetro na escala de **continuidade / resistência (bip)** entre os bornes **COM** e **NO** do canal 1:
   - Sem acionamento: circuito aberto (sem bip, OL).
   - Com acionamento: curto-circuito (bip sonoro, ~0 Ω).

#### O que mudar no firmware

O valor em `firmware/esp32-irrigacao/include/config.h` deve acompanhar o resultado do teste acima:
```cpp
constexpr bool BOMBA_ATIVA_EM_ALTO = false;  // HW-316A, ativo em nível baixo
```
> **Situação em 11/11/2026:** o passo 3 foi feito com o módulo comprado (IN1 no GND: clique e LED) e o valor passou para `false`. A conferência de continuidade COM–NO do passo 4 ainda não foi registrada; faça-a antes de conectar as bombas. Se trocar o módulo ou o driver, repita o teste antes de gravar.

### Risco de acionamento espúrio no boot

Durante a reinicialização e nos primeiros milissegundos de boot do ESP32 (antes de carregar o bootloader e o sketch), os pinos GPIO ficam em estado de alta impedância (*tri-state* / flutuantes) ou com resistores internos de pull-up/pull-down fracos ativos.

- Se o módulo for ativo em nível baixo, pinos que flutuam ou puxam para baixo durante o reset podem disparar os relés por uma fração de segundo, ligando as bombas no momento em que a fonte é plugada.
- No firmware, a primeira linha executada no `setup()` é `bombas::iniciar()`, que configura imediatamente os pinos como saída e escreve o estado de repouso (`desligar_todas()`). Porém, o tempo anterior a essa linha depende do hardware.
- **Regra obrigatória:** o primeiro teste com o ESP32 deve ser realizado **com as bombas desconectadas dos relés**, observando apenas os cliques e os LEDs indicadores da placa de relé durante o boot e reboot (botão EN/Reset).
- Caso note estalos nos relés durante o boot da placa, adicione resistores de pull-up externos de 4,7 kΩ a 10 kΩ entre cada GPIO (IN1..IN4) e o pino 3V3 do ESP32.

## Sensores capacitivos

```text
Sensor  VCC ──► 3V3
        GND ──► GND
        AOUT ─► GPIO 32 / 33 / 34 / 35
```

Cabos curtos (≤ 1 m) e longe dos fios das bombas reduzem ruído. O firmware usa a mediana de 15 leituras e trata como falha qualquer leitura fora de 150–3150 mV.

## Boia (à prova de falha)

```text
GPIO13 ──── contato da boia ──── GND       (pull-up interno ativado; GND e D13 são vizinhos: conector de 2 pinos)
```

| Situação | Contato | GPIO13 lê | Firmware entende | Bombas |
|---|---|---|---|---|
| Água em nível normal | fechado | LOW | normal | liberadas |
| Nível baixo | aberto | HIGH | baixo | bloqueadas |
| Fio rompido ou desconectado | aberto | HIGH | baixo | bloqueadas |

Monte a boia para que o contato fique **fechado com água em nível normal**. Assim, nível baixo **e** fio rompido produzem a mesma leitura e as bombas ficam bloqueadas. Se a sua boia funcionar ao contrário, vire-a no eixo (a maioria das boias verticais é invertível) — não mude o firmware.

Posicione a boia de modo que, quando ela indicar "baixo", as bombas ainda estejam **cobertas de água**.

## RTC DS3231

```text
DS3231 VCC ──► 3V3     GND ──► GND     SDA ──► GPIO21     SCL ──► GPIO22
```

O SHT31 (0x44) e o BH1750 (0x23) entram no mesmo barramento, também em 3V3.

## Checklist antes de energizar

- [ ] Multímetro: nenhum curto entre +5 V e GND
- [ ] GND comum entre fonte, ESP32, driver e sensores
- [ ] Sensores em 3,3 V (não em 5 V)
- [ ] Bombas ligadas ao driver, não ao ESP32
- [ ] Diodos (opção B) com o catodo (faixa) no +5 V
- [ ] Relé (opção C): polaridade conferida com multímetro e `BOMBA_ATIVA_EM_ALTO` ajustado
- [ ] Primeira energização **com as bombas desconectadas**, conferindo no monitor serial que nenhuma saída liga no boot

**Veja também:** [lista-componentes.md](lista-componentes.md) · [cabeca-modular.md](cabeca-modular.md) · [../docs/calibracao.md](../docs/calibracao.md)
