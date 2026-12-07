# Relatório final: Microclima IoT

**Irrigação automática de vasos com decisão local no ESP32, histórico na nuvem e app no celular**

| | |
|---|---|
| Disciplina | Internet das Coisas (IC47CP) · Engenharia de Computação · UTFPR Pato Branco |
| Autor | Matheus Xavier |
| Professor | Prof. Dr. Fábio Favarim |
| Data da demonstração | 10/12/2026 |
| Repositório | <https://github.com/XMATHEUSX/microclima-iot> |
| Versão do firmware na placa | `0.9.0+4a09e89` |
| Estado deste documento | rascunho de 07/12/2026: falta o resultado do teste de 72 horas (seção 8) |

**Nesta página:** [1. Resumo](#1-resumo) · [2. Problema e objetivos](#2-problema-e-objetivos) · [3. Arquitetura](#3-arquitetura) · [4. Hardware](#4-hardware) · [5. Firmware](#5-firmware) · [6. Nuvem e app](#6-nuvem-e-app) · [7. Testes e resultados](#7-testes-e-resultados) · [8. Teste de 72 horas](#8-teste-de-72-horas-t13) · [9. Problemas encontrados](#9-problemas-encontrados-e-soluções) · [10. Limitações](#10-limitações) · [11. Conclusão](#11-conclusão) · [12. O que falta preencher](#12-o-que-falta-preencher)

## 1. Resumo

O Microclima mede a umidade do solo de cada vaso, rega somente o vaso que precisa, bloqueia as bombas quando o reservatório está baixo e envia o histórico para um servidor. A decisão de regar é tomada no ESP32: sem internet, a irrigação continua. Pelo celular é possível acompanhar os vasos, mudar os limites e pedir uma rega, que o ESP32 aceita ou recusa conforme o estado do momento.

O protótipo está montado com dois vasos (tomilho e manjericão), um balde de 3 litros com boia e duas microbombas. Em 07/12/2026 foram comprovados na placa real: a rega automática de ponta a ponta, o bloqueio pela boia, a rega pedida pelo app com as recusas, a mudança de limites pelo app, o alerta no celular, a atualização do firmware pela rede com retorno automático e o caminho completo dos dados até o Grafana. O teste de 72 horas começou no mesmo dia e termina em 10/12.

## 2. Problema e objetivos

Plantas em vaso dependem de rega regular. Quem viaja, passa o dia fora ou esquece acaba com plantas secas, ou encharcadas por compensação. O sistema mantém a umidade de cada vaso dentro de uma faixa configurada, sem intervenção, e avisa quando a água do reservatório está acabando.

Critérios de sucesso definidos na especificação ([handoff.md](handoff.md#critérios-de-sucesso)) e situação em 07/12:

| Critério | Situação | Onde está a prova |
|---|---|---|
| Somente a bomba do vaso correspondente é acionada | atendido | seção 7.3, rega automática |
| Cada vaso usa limites próprios | atendido | vaso 1 com 30/50 e vaso 2 com 45/65, lidos da placa |
| A bomba não funciona com nível baixo | atendido | seção 7.3, boia |
| A configuração permanece após reiniciar | atendido | seção 7.3, persistência |
| O controle continua sem internet | coberto por teste unitário e pelo projeto; teste de bancada pendente | seção 7.5 |
| Os dados guardados localmente são reenviados | comprovado em 22/10 entre reinícios; repetição no T13 pendente | [evidência de 22/10](../evidencias/2026-10-22-esp32-real-vps-mqtt-tls.md) |
| O Grafana mostra umidade, acionamentos, falhas e autonomia | atendido, exceto a autonomia, que precisa de 1 dia de histórico | seção 6 |
| A previsão de consumo é comparada com o volume medido | em andamento | seção 8 |

## 3. Arquitetura

```mermaid
flowchart LR
    subgraph casa["Casa: rede local"]
        direction TB
        S["Sensores capacitivos<br/>um por vaso"] --> E
        B["Boia do balde"] --> E
        E["<b>ESP32</b><br/>decide a rega<br/>guarda a configuração"] --> R["Módulo de relés"] --> P["Microbombas<br/>uma por vez"]
        E --- W["Página local<br/>configuração e OTA"]
    end
    subgraph nuvem["Servidor: Docker"]
        direction LR
        M["Mosquitto<br/>MQTT com TLS"] --> T["Telegraf"] --> I[("InfluxDB")] --> G["Grafana<br/>painel e alertas"]
        A["App do celular<br/>backend + PWA"]
        M <--> A
        I --> A
        G -- "alerta" --> A
    end
    E -- "telemetria e eventos<br/>MQTT, QoS 1, TLS" --> M
    M -. "pedidos: limites e rega" .-> E
    A -- "notificação" --> C(["Celular"])
    C -- "HTTPS" --> A
    style E fill:#e8f0fe,stroke:#1f6feb,stroke-width:2px
```

Três decisões definem o projeto:

1. **A decisão de regar é do ESP32.** A nuvem observa e pode pedir, mas nunca liga uma bomba. Um pedido de rega leva só o número do vaso; a duração e todas as travas ficam no firmware.
2. **O celular não fala com o broker.** Um backend no servidor faz a ponte, para a senha do MQTT não ficar no aparelho.
3. **A placa não aceita conexões vindas da internet.** É ela que abre a conexão de saída para o broker. A página local só existe dentro da rede de casa.

Detalhes em [arquitetura.md](arquitetura.md), [topicos-mqtt.md](topicos-mqtt.md) e [app-clima.md](app-clima.md).

## 4. Hardware

| Item | Usado no protótipo |
|---|---|
| Microcontrolador | ESP32 DevKit (ESP32-D0WDQ6 rev 1.0), 4 MB de flash |
| Sensores de umidade | 2 capacitivos, nos GPIO 32 e 33 |
| Bombas | 2 microbombas submersíveis de 3 a 5 V |
| Acionamento | módulo de relés HW-316A, ativo em nível baixo: alimentação do módulo no GPIO 27, IN1 e IN2 nos GPIO 25 e 26 |
| Nível do reservatório | boia reed no GPIO 13; fio solto é lido como "baixo" |
| Reservatório | balde com 3000 mL informados; reserva abaixo da boia configurada em 300 mL |
| Alimentação da placa | USB (ver seção 9.1) |
| Peças impressas | cabeça modular do vaso e caixa da eletrônica |

O firmware suporta quatro vasos; os vasos 3 e 4 estão desabilitados nesta montagem. O relógio DS3231 e os sensores de ambiente (SHT31 e BH1750) não foram ligados: a hora vem do NTP e os painéis de ambiente foram retirados do Grafana.

![Esquema de ligações](img/ligacoes-esquema.svg)

![Cabeça modular do vaso em três vistas](img/cabeca-modular-vistas.png)

Esquema completo em [ligacoes.md](../hardware/ligacoes.md); peças em [lista-componentes.md](../hardware/lista-componentes.md) e [cabeca-modular.md](../hardware/cabeca-modular.md).

## 5. Firmware

### 5.1 Como o ESP32 decide regar

```mermaid
stateDiagram-v2
    direction LR
    [*] --> OCIOSO
    OCIOSO --> PENDENTE: umidade abaixo do limite seco
    PENDENTE --> REGANDO: vez da bomba, uma por vez
    REGANDO --> ESTABILIZANDO: fim do pulso
    ESTABILIZANDO --> OCIOSO: umidade no limite de recuperação ou acima
    ESTABILIZANDO --> PENDENTE: ainda seco
    ESTABILIZANDO --> FALHA: máximo de pulsos sem recuperar
    FALHA --> OCIOSO: fim da pausa
```

Parâmetros em uso: pulso de 2 s, estabilização de 300 s, limites 30/50 no vaso 1 (tomilho) e 45/65 no vaso 2 (manjericão). A diferença entre os dois limites é a histerese que evita o liga-desliga.

Camadas de segurança, da mais interna para a mais externa:

| Camada | O que garante |
|---|---|
| Bombas desligadas na primeira instrução do boot | nenhuma bomba liga por acidente ao energizar |
| Temporizador de hardware por pulso | o GPIO desliga no fim do pulso mesmo que o firmware trave |
| Teto absoluto de 30 s por acionamento | nenhuma configuração permite passar disso |
| Boia baixa | corta a bomba na hora e impede novas regas |
| Sensor sem leitura válida | o vaso não é regado sem medir |
| Falha após o máximo de pulsos | vaso bloqueado quando rega e a umidade não sobe |
| Espera de 20 s após o boot | a primeira leitura do sensor, que pode sair seca, não dispara rega |
| Watchdog na tarefa de controle | reinicia o ESP32 se o controle travar |

### 5.2 Rega pedida de fora

O pedido chega pelo tópico `comando/regar` e a tarefa de controle decide com o estado do instante. A ordem das recusas protege primeiro o equipamento: boia baixa, vaso desabilitado, sensor inválido, vaso em falha, vaso em ciclo, bomba ocupada, umidade já suficiente e, por último, intervalo de 10 minutos entre regas manuais. A função é pura e tem um teste unitário para cada motivo.

### 5.3 Atualização pela rede (OTA)

O firmware pode ser enviado pela página local. O envio exige a senha de admin, é recusado enquanto a senha for a de fábrica e enquanto houver bomba ligada. O firmware novo entra em prova: se ficar 60 s de pé com sinal de vida pela rede, é confirmado; se passar 5 minutos sem rede ou reiniciar antes da confirmação, a placa volta sozinha ao firmware anterior.

### 5.4 Diagnóstico

O campo `reinicio`, na página local, no tópico `estado` e na serial, informa o motivo do último reinício: `energia_ligada`, `queda_tensao`, `watchdog`, `pelo_firmware` e outros. A versão do firmware é gerada na compilação a partir do Git.

## 6. Nuvem e app

| Serviço | Função |
|---|---|
| Mosquitto | broker MQTT na porta 8883 com TLS; usuário e senha por cliente; ACL por tópico |
| Telegraf | converte as mensagens JSON em pontos, usando o horário do ESP32 |
| InfluxDB | histórico de umidade, eventos, reservatório, autonomia e estado |
| Grafana | painel com 13 itens e 4 regras de alerta |
| App (`clima.ficalscan.online`) | PWA com login: estado dos vasos, gráfico de 24 h, limites, "regar agora" e notificações |

As quatro regras de alerta são: reservatório em nível baixo, dispositivo sem reportar há 15 minutos, vaso seco por 2 horas e rega sem resposta. Em 07/12 os alertas passaram a ser entregues pelo app, por Web Push, em vez do ntfy.

Tela inicial do app, com os dois vasos, o balde e o dispositivo:

![App: tela inicial](../evidencias/capturas/2026-12-07-app-inicio.jpg)

Tela de um vaso, com o gráfico das últimas 24 horas, os dois limites e as regas do dia:

![App: tela do vaso](../evidencias/capturas/2026-12-07-app-vaso.jpg)

Tela de alertas, com o histórico de boia baixa e de reinícios do dia de testes:

![App: alertas](../evidencias/capturas/2026-12-07-app-alertas.jpg)

Página local do ESP32, acessível só na rede de casa:

![Página local do ESP32](../evidencias/capturas/2026-12-07-pagina-local.jpg)

## 7. Testes e resultados

```mermaid
flowchart LR
    U["Unitários<br/>55 casos no PC"] --> N["Nuvem sem ESP32<br/>ACL e pipeline"] --> B["Bancada<br/>placa, bombas e boia"] --> L["72 horas<br/>T13"]
    style U fill:#e9f7ef
    style B fill:#e8f0fe
    style L fill:#fff4e5
```

### 7.1 Testes unitários

`pio test -e native`: **55 casos, 55 aprovados**, na última execução em 07/12/2026. Cobrem sensor, boia, máquina de estados da rega, rega manual, autonomia, validação de configuração, ambiente e comando remoto. Rodam no computador porque a lógica de decisão não depende do Arduino.

### 7.2 Nuvem e segurança do broker

| Teste | Data | Resultado | Registro |
|---|---|---|---|
| ACL do Mosquitto: Telegraf só lê, ESP32 publica, anônimo recusado | 22/10 | aprovado | [evidência](../evidencias/2026-10-22-validacao-acl-mosquitto.md) |
| ESP32 real no servidor: Wi-Fi, TLS, autenticação, fila entre reinícios, alerta de offline | 22/10 | aprovado | [evidência](../evidencias/2026-10-22-esp32-real-vps-mqtt-tls.md) |
| Configuração remota: ACL do operador e script | 12/11 | aprovado em broker local | [evidência](../evidencias/2026-11-12-config-remota-acl-e-script.md) |

### 7.3 Bancada, com a placa real

| Teste | O que foi feito | Resultado |
|---|---|---|
| Rega automática de ponta a ponta | sensor 1 no ar e depois na terra abaixo do limite | a bomba 1 ligou em pulsos de 2 s e parou quando a umidade passou do limite de recuperação; a bomba 2 não ligou |
| Bomba correta por vaso | regas automáticas e manuais nos dois vasos | 17 acionamentos automáticos no vaso 1 e 2 no vaso 2, cada um na bomba do próprio vaso |
| Boia baixa | boia levantada com o sistema ligado | evento `boia_baixa` registrado 4 vezes; rega pedida pelo app recusada; notificação entregue no tablet |
| Persistência | dezenas de reinícios e duas trocas de firmware no dia | limites, vazão, calibração, volume e senha preservados |
| Caminho completo dos dados | placa online durante o dia | umidade e eventos no InfluxDB, no Grafana e no app |
| Dados insuficientes | autonomia sem 1 dia de histórico | página e app mostram "autonomia indisponível" com o motivo |
| Calibração e vazão | pontos seco e molhado, bomba em copo medidor | sensores: 2700 mV seco e 1100 mV molhado; bombas: 22 mL/s e 44 mL/s |

Registro completo, com horários e limitações: [bancada de 07/12](../evidencias/2026-12-07-bancada-rega-boia-calibracao.md).

Eventos registrados no InfluxDB em 07/12, da 0h às 15h20:

| Evento | Vaso 1 | Vaso 2 | Sem vaso |
|---|---|---|---|
| `bomba_acionada` (rega automática) | 17 | 2 | |
| `rega_manual` (pedido aceito pelo app) | 2 | 3 | |
| `ciclo_iniciado` | 15 | 2 | |
| `ciclo_concluido` | 2 | 0 | |
| `sensor_falha` | 30 | 9 | |
| `sensor_recuperado` | 22 | 2 | |
| `boia_baixa` | | | 4 |
| `config_alterada` (página local) | | | 15 |
| `config_alterada_remota` (app) | | | 5 |
| `inicializacao` | | | 74 |

Os eventos `sensor_falha` vêm dos momentos em que os sensores foram desconectados durante a montagem, e as inicializações incluem os reinícios descritos na seção 9.1.

Umidade dos dois vasos e acionamentos ao longo do dia:

![Umidade e acionamentos em 07/12/2026](img/umidade-2026-12-07.svg)

O gráfico mostra o comportamento esperado: cada grupo de regas é seguido de subida da umidade. Os dois vales do vaso 1, perto das 11h e das 14h, são momentos em que o sensor foi tirado do lugar durante a montagem e os testes; as regas pelo app da tarde foram feitas com o limite de recuperação elevado de propósito.

### 7.4 App com a placa real e OTA

| Teste | Resultado | Registro |
|---|---|---|
| "Regar agora" aceito, com a bomba ligando | aprovado: resposta 200 e umidade do vaso de 76 % para 97 % | [evidência](../evidencias/2026-12-07-app-com-a-placa.md) |
| Rega recusada com o vaso em ciclo | aprovado, com o motivo lido na serial | idem |
| Rega recusada com a boia baixa | aprovado | idem |
| Limites mudados pelo app chegam à placa | aprovado: valores lidos direto da placa | idem |
| Acesso pelo 4G, fora da rede de casa | aprovado; a página da placa não abre de fora, como projetado | idem |
| Aviso de dispositivo offline no app | aprovado | idem |
| OTA: firmware bom confirmado em 60 s | aprovado | [evidência](../evidencias/2026-12-07-ota-rede-local-e-retorno.md) |
| OTA: firmware sem rede desfeito em 5 min | aprovado | idem |
| OTA: pedido sem senha recusado | aprovado, depois de corrigir um defeito (seção 9.2) | idem |

### 7.5 Roteiro T1 a T13

Situação de cada teste do roteiro em [testes.md](testes.md):

| # | Teste | Situação em 07/12 |
|---|---|---|
| T1 | Leitura independente | observado com 2 sensores; não repetido com 4 |
| T2 | Limites próprios | observado: vasos com limites diferentes regam em momentos diferentes |
| T3 | Bomba correta | aprovado com 2 bombas |
| T4 | Tempo máximo | não medido com cronômetro; os eventos registram pulsos de 2000 ms |
| T5 | Bloqueio da boia | aprovado para "nenhuma bomba liga"; o corte durante um pulso não foi medido |
| T6 | Persistência | aprovado |
| T7 | Offline por 2 h | pendente: previsto dentro do T13 |
| T8 | Reenvio sem duplicação | pendente: previsto dentro do T13 |
| T9 | Horário sem internet | não se aplica: o RTC não foi ligado |
| T10 | Caminho completo | aprovado |
| T11 | Vaso sem resposta | não provocado em bancada; coberto por teste unitário |
| T12 | Dados insuficientes | aprovado |
| T13 | 72 horas | em andamento |

## 8. Teste de 72 horas (T13)

| Item | Valor |
|---|---|
| Início | 07/12/2026 às 15:08, hora da última gravação de firmware |
| Fim previsto | 10/12/2026 às 15:08 |
| Firmware | `0.9.0+4a09e89` |
| Limites | vaso 1 (tomilho) 30/50; vaso 2 (manjericão) 45/65 |
| Volume de referência | 3000 mL; reserva de 300 mL |
| Alimentação | USB |

Medições diárias, a preencher:

| Dia | Data e hora | Volume medido (mL) | Volume estimado (mL) | Erro (%) | Autonomia exibida (dias) | Observações |
|---|---|---|---|---|---|---|
| 0 | 07/12 18:58 | 2120 | 2142 | 1,0 | indisponível | estimado = 3000 mL informados menos 858 mL consumidos; nenhuma rega entre 15:08 e a medição; os 15 acionamentos anteriores à vazão não entram na conta da placa, e a água deles foi devolvida ao balde |
| 1 | 08/12 | | | | | |
| 2 | 09/12 | | | | | |
| 3 | 10/12 | | | | | |

Critérios de aprovação: nenhuma rega manual necessária, nenhuma bomba ligada com a boia baixa, dados das 72 horas sem lacunas além das quedas registradas, e o erro entre o volume estimado e o medido registrado e discutido. Durante o teste está prevista uma queda de internet de 1 hora, que cobre o T7 e o T8.

## 9. Problemas encontrados e soluções

### 9.1 Reinícios por queda de tensão

Com a placa alimentada pela fonte de 5 V no pino VIN, ela ficou estável por 1 hora e 44 minutos e depois entrou em um laço de reinícios: cerca de 2000 em 45 minutos, sempre no instante em que o rádio Wi-Fi liga. A serial mostrava `Brownout detector was triggered` e o campo `reinicio` passou de `energia_ligada` para `queda_tensao`. Depois de mexer na montagem, a placa voltou a subir pelo USB, e a alimentação passou a ser pelo USB.

No USB o problema diminuiu, mas não sumiu: às 15:16 do mesmo dia a placa ficou cerca de 6 minutos fora do ar e voltou informando `queda_tensao`, com as duas bombas desligadas. A placa só voltou depois que o cabo USB foi trocado: com o cabo preto usado até então ela não subia, e com outro cabo, azul, subiu de imediato. O cabo é a causa mais provável dessa queda no USB. Para a queda na fonte, a causa exata não foi isolada. Registro completo: [ocorrência de 07/12](../evidencias/2026-12-07-queda-de-tensao.md).

### 9.2 Reinício por pedido de OTA sem arquivo

Um pedido para `/api/ota` que não fosse `multipart/form-data` fazia o firmware ler um ponteiro nulo e reiniciar, antes de conferir a senha. Qualquer aparelho da rede local derrubava a placa. O defeito apareceu no teste do OTA e foi corrigido no commit `4f24e7f`.

### 9.3 Rega logo após ligar

A primeira leitura do sensor capacitivo depois do boot pode sair seca e disparar um pulso a cada reinício. A rega automática passou a esperar 20 s após o boot (commit `ba0fc08`).

### 9.4 Atualização que não ficava

Um envio de firmware pelo OTA não permaneceu na placa. A causa foi o laço de reinícios da seção 9.1: sem ficar 60 s de pé, o firmware novo não era confirmado e a placa voltava ao anterior. O mecanismo de retorno funcionou como projetado.

## 10. Limitações

- A umidade é relativa à calibração, e não a umidade volumétrica do solo.
- A autonomia é uma estimativa a partir da vazão calibrada e do tempo de bomba; a boia só informa "normal" ou "baixo".
- O protótipo depende de energia elétrica e não tem bateria.
- A montagem final tem dois vasos; os quatro canais só foram exercitados nos testes unitários.
- O RTC não foi ligado: sem internet após um corte de energia, a placa não tem a hora certa.
- A causa da queda de tensão na fonte não foi identificada; a do USB foi atribuída ao cabo, sem medição que confirme. Os testes de bomba valem para a alimentação por USB.
- A senha da página local trafega em HTTP na rede de casa, e a imagem do firmware não é assinada.
- A recusa por intervalo de 10 minutos e a notificação de offline com o app fechado não foram observadas isoladamente.
- Nenhuma afirmação de economia de água ou de benefício para as plantas é feita.

## 11. Conclusão

O sistema cumpre o que a especificação pede no que já foi testado: rega só o vaso que precisa, respeita a boia, guarda a configuração, entrega os dados na nuvem e aceita pedidos de fora sem abrir mão das travas locais. Manter a decisão no ESP32 se mostrou a escolha certa na prática: durante um dia inteiro de testes, com dezenas de reinícios, duas trocas de firmware e uma falha de alimentação, nenhuma bomba ficou ligada além do pulso configurado.

Os testes também encontraram defeitos reais, o que é o papel deles: um reinício provocável pela rede local e uma rega indevida ao ligar, ambos corrigidos. O que resta em aberto é o teste de 72 horas, que vai dizer quanto a estimativa de consumo se afasta do volume medido, e o comportamento com a internet fora do ar por um período longo.

## 12. O que falta preencher

| Item | Quando |
|---|---|
| Formato exigido pela disciplina (não está na página; confirmar com o professor) | antes da entrega |
| Tabela de medições do T13 e discussão do erro | 08 a 10/12 |
| Resultado da queda de internet de 1 hora (T7 e T8) | durante o T13 |
| Autonomia exibida, depois de 1 dia de histórico | a partir de 08/12 |
| Fotos da montagem: caixa, vasos e balde | antes da entrega |
| Captura do painel do Grafana | antes da entrega |
| Capturas do app com o texto de cada recusa | antes da entrega |

**Veja também:** [testes.md](testes.md) · [arquitetura.md](arquitetura.md) · [../evidencias/README.md](../evidencias/README.md) · [pendencias.md](pendencias.md)
