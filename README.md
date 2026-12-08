<div align="center">

# Microclima IoT

**Irrigação automática de vasos, com decisão local no ESP32, histórico na nuvem e aplicativo web**

[![ESP32](https://img.shields.io/badge/ESP32-PlatformIO%20%2B%20Arduino-blue?logo=espressif&logoColor=white)](firmware/esp32-irrigacao)
[![MQTT](https://img.shields.io/badge/MQTT-TLS%208883%20%C2%B7%20QoS%201-purple?logo=eclipsemosquitto&logoColor=white)](docs/topicos-mqtt.md)
[![Grafana](https://img.shields.io/badge/Grafana-dashboard%20%2B%20alertas-orange?logo=grafana&logoColor=white)](server/grafana)
[![Testes](https://img.shields.io/badge/testes%20unit%C3%A1rios-55%20passando-brightgreen)](docs/testes.md)
[![Status](https://img.shields.io/badge/status-teste%20de%2072%20h-yellow)](docs/cronograma.md)

Projeto final da disciplina IC47CP, Internet das Coisas · Engenharia de Computação · UTFPR Pato Branco

[Artigo técnico (PDF)](docs/artigo/microclima.pdf) · [Evidências dos testes](evidencias/README.md) · [Documentação](docs/README.md)

</div>

---

O sistema mede a umidade de cada vaso, rega somente o vaso que precisa de água, bloqueia as bombas quando o reservatório está baixo, estima quantos dias a água deve durar e envia o histórico para um servidor com Grafana. Um aplicativo web mostra os vasos no celular, recebe os alertas e permite pedir uma rega. **A decisão de regar é sempre do ESP32**: o servidor e o aplicativo só enviam pedidos, que a placa aceita ou recusa.

O firmware suporta até quatro vasos. O protótipo montado e testado tem dois, um com tomilho e um com manjericão, e roda o firmware `0.9.0+4a09e89`.

<p align="center">
  <img src="docs/artigo/figuras/foto-conjunto.jpg" alt="Protótipo montado: dois vasos, reservatório e caixa da eletrônica" width="560"><br>
  <sub>Protótipo montado: os dois vasos com a cabeça modular, o reservatório com as bombas e a caixa da eletrônica aberta.</sub>
</p>

O diagrama abaixo mostra o projeto completo, com quatro canais. Na montagem avaliada ficaram de fora o relógio de tempo real (RTC) e os sensores de ambiente, e o acionamento usa o módulo de relés HW-316A.

```mermaid
flowchart LR
    subgraph casa["Casa: rede local"]
        direction LR
        S["4 sensores capacitivos<br/>de umidade do solo"] --> E
        B["Boia de nível<br/>do reservatório"] --> E
        R["RTC DS3231"] --- E
        E["<b>ESP32</b><br/>decisão local de rega<br/>NVS · LittleFS"] --> D["Driver<br/>(relé / ULN2003)"] --> P["4 microbombas<br/>uma por vez"]
        E --- W["Página web local<br/>microclima.local"]
    end
    subgraph vps["Servidor em nuvem: Docker"]
        direction LR
        M["Mosquitto<br/>8883 TLS · ACL"] --> T["Telegraf"] --> I["InfluxDB"] --> G["Grafana<br/>painel e alertas"]
        A["Aplicativo web<br/>backend com login"]
        I --> A
        G -. "alertas" .-> A
        A -. "pedidos" .-> M
    end
    E -- "MQTT · QoS 1 · TLS<br/>telemetria e eventos" --> M
    M -. "comando/config · só parâmetros<br/>comando/regar · pedido com travas" .-> E
    style E fill:#e8f0fe,stroke:#1f6feb,stroke-width:2px
    style G fill:#fff4e5,stroke:#f49d1a
```

## Nesta página

1. [Mapa do repositório](#mapa-do-repositório)
2. [Estado do projeto](#estado-do-projeto)
3. [Perguntas e respostas do MVP](#perguntas-e-respostas-do-mvp): problema, público, dados, sensores, decisão de rega, MQTT, broker, offline, autonomia, configuração, calibração, VPS, Grafana, testes
4. [Gravar o firmware](#gravar-o-firmware)
5. [Teste MQTT da Aula 5](#teste-mqtt-da-aula-5)
6. [Ordem de implementação](#ordem-de-implementação)
7. [Fora do MVP e avisos](#fora-do-mvp)
8. [Autoria e contribuição](#autoria-e-contribuição)

## Mapa do repositório

| Pasta | Conteúdo |
|---|---|
| [`firmware/esp32-irrigacao`](firmware/esp32-irrigacao) | Firmware PlatformIO (Arduino + FreeRTOS), página web local e testes unitários |
| [`server`](server) | `docker-compose.yml`, Mosquitto, Telegraf, InfluxDB, Grafana provisionado, aplicativo web ([`server/app`](server/app)) e scripts de operação |
| [`docs/artigo`](docs/artigo) | Artigo técnico no template SBAI/SBSE: [PDF](docs/artigo/microclima.pdf), fonte em LaTeX e figuras |
| [`docs`](docs) | [Índice da documentação](docs/README.md): arquitetura, MQTT, configuração, calibração, offline, testes, VPS, cronograma |
| [`docs/handoff.md`](docs/handoff.md) | Especificação original (objetivo, escopo, critérios de aceite) |
| [`docs/apresentacao`](docs/apresentacao) | Slides do pitch |
| [`hardware`](hardware) | [Esquema de ligações](hardware/ligacoes.md), [lista de componentes](hardware/lista-componentes.md) e a [cabeça modular](hardware/cabeca-modular.md) impressa em 3D |
| [`firmware/aula05-mqtt-status`](firmware/aula05-mqtt-status) | Sketch da Aula 5: primeiro contato do ESP32 com MQTT, retained e Last Will |
| [`evidencias`](evidencias) | Registro de testes, erros, soluções e capturas, ligado às Issues |

## Estado do projeto

| Pronto | Em andamento |
|---|---|
| Lógica de controle coberta por 55 testes unitários; firmware compila para 1 e 4 canais | Teste de 72 h (T13), iniciado em 07/12 com dois vasos |
| Pipeline MQTT → Telegraf → InfluxDB → Grafana validado com dados simulados e com a placa real; alertas pelo app do celular | Medição diária do reservatório, para comparar o volume estimado com o medido |
| ESP32 real conectado à VPS por MQTT/TLS, fila offline entre boots ([evidência](evidencias/2026-10-22-esp32-real-vps-mqtt-tls.md)) | Apresentação e demonstração em 10/12 |
| Cabeça modular do vaso e caixa da eletrônica modeladas e impressas | Queda de internet de 1 h dentro do T13 (T7 e T8) |
| Bancada com a placa real em 07/12: rega automática, boia, calibração, app do celular e OTA com reversão automática ([evidências](evidencias/README.md)) | |
| [Artigo técnico](docs/artigo/microclima.pdf) com os resultados da bancada | |

Plano semana a semana, marcos e riscos: [docs/cronograma.md](docs/cronograma.md). O que falta, item a item: [docs/pendencias.md](docs/pendencias.md).

### Resultados da bancada

Os testes de 07/12/2026 estão descritos no [artigo](docs/artigo/microclima.pdf) e registrados em [`evidencias/`](evidencias). Em resumo:

- a bomba do vaso seco ligou em pulsos e parou quando a umidade se recuperou;
- com a boia baixa nenhuma bomba ligou, e o aviso de nível baixo chegou ao aplicativo;
- limites, calibração e vazão se mantiveram depois dos reinícios e das trocas de firmware;
- pedidos de rega pelo aplicativo foram aceitos ou recusados pela placa, com o motivo mostrado ao usuário;
- a atualização pela rede local (OTA) confirmou um firmware bom em 60 s e desfez um firmware sem rede em 5 min.

Os testes também mostraram uma queda de tensão na alimentação da placa, só explicada em parte, e dois defeitos do firmware, já corrigidos. Os detalhes estão na seção de problemas do artigo.

<p align="center">
  <img src="docs/artigo/figuras/grafana.jpg" alt="Painel do Grafana com os dados de 07/12/2026" width="900"><br>
  <sub>Painel do Grafana em 07/12/2026: estado do sistema e umidade dos dois vasos, com os acionamentos das bombas marcados.</sub>
</p>

<p align="center">
  <img src="docs/artigo/figuras/app-vaso.jpg" alt="Tela de um vaso no aplicativo" width="230">
  <img src="docs/artigo/figuras/app-recusa.jpg" alt="Pedido de rega recusado pelo ESP32" width="230">
  <img src="docs/artigo/figuras/iphone-notificacao.jpg" alt="Notificação de nível baixo no celular" width="230"><br>
  <sub>Aplicativo: tela de um vaso, pedido de rega recusado porque a terra já estava úmida e notificação de reservatório em nível baixo.</sub>
</p>

<p align="center">
  <img src="docs/img/cabeca-modular-vistas.png" alt="Cabeça modular do vaso em três vistas" width="900"><br>
  <sub>Cabeça modular do vaso (v2): protege a eletrônica do sensor, fixa a profundidade e posiciona a saída de água. <a href="hardware/cabeca-modular.md">Detalhes</a>.</sub>
</p>

---

## Perguntas e respostas do MVP

### 1. Qual problema o sistema resolve?

Vasos cultivados em casa secam quando o morador viaja ou passa alguns dias sem regar, e muitas vezes acabam encharcados quando ele tenta compensar na volta. O sistema mantém a umidade de cada vaso dentro de uma faixa configurada, sem intervenção, e avisa quando a água do reservatório está acabando.

### 2. Quem é o público?

Pessoas que cultivam plantas em casa, em apartamento, varanda ou janela, e precisam de alguns dias de autonomia durante ausências. O MVP atende até quatro vasos com um reservatório compartilhado e exige tomada (não há bateria no MVP).

### 3. Quais dados são coletados?

| Dado | Origem | Frequência |
|---|---|---|
| Umidade relativa de cada vaso (%) e leitura bruta (mV) | sensor capacitivo | leitura a cada 2 s; envio a cada 60 s (online) ou gravação a cada 10 min (offline) |
| Estado da boia (`normal`/`baixo`) | boia de nível | contínuo (filtro de 2 s); evento a cada mudança |
| Acionamentos: vaso, duração, vazão, consumo estimado | lógica de controle | a cada pulso |
| Autonomia: água útil, consumo médio diário, dias restantes | cálculo local | junto com a telemetria |
| Falhas e eventos: sensor com falha, vaso sem resposta, reconexões, reposição de água | firmware | quando ocorrem |
| Saúde do dispositivo: RSSI, fila offline, uptime, RTC/NTP | firmware | a cada 60 s (online) |
| Ambiente: temperatura e umidade do ar (SHT31), luminosidade (BH1750) | sensores I²C | leitura a cada 10 s; envio junto com a telemetria |

Todos os dados levam o horário da placa (`ts_ms`), obtido por NTP; o RTC, quando instalado, mantém esse horário sem internet. Na montagem avaliada o RTC e os sensores de ambiente não foram ligados. Formato de cada mensagem em [docs/topicos-mqtt.md](docs/topicos-mqtt.md).

### 4. Por que cada sensor é necessário?

- **Sensor capacitivo de umidade (um por vaso):** é a única forma de saber se *aquele* vaso precisa de água. Capacitivo em vez de resistivo porque os eletrodos não ficam expostos e não corroem com a corrente.
- **Boia de nível baixo:** microbombas submersíveis se danificam funcionando a seco. A boia bloqueia todas as bombas antes disso. Ela não mede litros, só informa nível normal ou baixo.
- **RTC DS3231 (previsto, não instalado no protótipo):** mantém o horário sem internet, para que eventos registrados offline tenham o horário correto e o cálculo de consumo diário vire o dia na hora certa.
- **SHT31 e BH1750 (opcionais, não instalados no protótipo):** temperatura, umidade do ar e luminosidade dão contexto ao histórico (por que um vaso secou mais rápido em certo dia). Não entram na decisão de rega nem nos critérios de aceite do MVP; sem eles, o firmware apenas omite esses campos da telemetria.

### 5. Como o ESP32 decide regar?

Cada vaso tem uma máquina de estados própria ([`irrigation_logic.h`](firmware/esp32-irrigacao/src/irrigation/irrigation_logic.h)):

```mermaid
stateDiagram-v2
    direction LR
    [*] --> OCIOSO
    OCIOSO --> PENDENTE: umidade abaixo de limite_seco
    PENDENTE --> REGANDO: vez da bomba (uma por vez, rodízio)
    REGANDO --> ESTABILIZANDO: fim do pulso
    ESTABILIZANDO --> OCIOSO: umidade ≥ limite_retorno
    ESTABILIZANDO --> PENDENTE: ainda seco, pulsos abaixo do máximo
    ESTABILIZANDO --> FALHA: max_pulsos_ciclo sem recuperar
    FALHA --> OCIOSO: fim de pausa_falha_ms
    note right of FALHA
        Boia baixa: bomba cortada na hora,
        PENDENTE e ESTABILIZANDO voltam a OCIOSO.
        Sensor inválido: nunca inicia rega.
    end note
```

1. **Boia baixa → nenhuma bomba liga.** Uma bomba ligada é cortada na hora.
2. Umidade **abaixo de `limite_seco`** → o vaso entra em ciclo de rega.
3. A bomba *daquele* vaso liga por um pulso de `min(pulso_ms, tempo_maximo_bomba_ms)`. **Só uma bomba por vez**; os vasos pendentes são atendidos em rodízio.
4. Espera `estabilizacao_ms` (padrão 60 s) para a água se distribuir e mede de novo.
5. Umidade **≥ `limite_retorno`** → ciclo concluído (a histerese evita liga-desliga).
6. Se após `max_pulsos_ciclo` pulsos a umidade não subir, o vaso é marcado **em falha** e bloqueado por `pausa_falha_ms` (sensor fora da terra, mangueira solta...).
7. Leitura inválida do sensor (fio solto/curto) → o vaso **não é regado**.

Camadas de segurança: um temporizador de hardware desliga o GPIO exatamente ao fim de cada pulso (mesmo que o firmware trave), teto absoluto de 30 s por acionamento, watchdog na tarefa de controle e bombas desligadas como primeira instrução do boot.

### 6. Qual é o papel do MQTT?

Levar telemetria e eventos do ESP32 para a VPS (QoS 1; uma mensagem só sai da fila local após o PUBACK do broker). O tópico `estado` usa mensagem retida e *Last Will* para indicar quando o dispositivo cai.

No sentido contrário existem **dois tópicos**. O `comando/config` ajusta parâmetros de fora de casa: limites de umidade, tempos e habilitação de cada vaso, com a mesma validação da página local; não altera calibração nem rede. O `comando/regar` pede **um pulso** de rega em um vaso: o pedido leva só o número do vaso, e o ESP32 recusa, com o motivo na resposta, se a boia está baixa, se o vaso está desabilitado, em falha ou em ciclo, se o sensor não tem leitura, se há bomba ligada, se a umidade já está no limite de retorno ou se o vaso foi regado manualmente há menos de 10 minutos. A duração é sempre a de um pulso normal e não pode vir de fora. Os dois podem ser removidos na compilação (`MC_COMANDO_REMOTO=0`). A rega automática continua decidida **no ESP32**, sem depender da nuvem. Detalhes em [docs/topicos-mqtt.md](docs/topicos-mqtt.md#rega-manual-comandoregar).

### 7. Onde fica o broker?

Na VPS da Hetzner, no contêiner Mosquitto, porta **8883 com TLS** (certificado Let's Encrypt emitido pelo Caddy). Cada cliente tem usuário e senha próprios e a ACL limita o ESP32 a *escrever* em `microclima/irrigacao/#` e *ler* só `comando/config` e `comando/regar`, o Telegraf a *ler*, o operador a *escrever* só em `comando/config`, e o backend do app a *escrever* só nos dois tópicos de comando. A porta 1883 sem TLS só existe dentro da rede interna do Docker. A ACL foi validada em [evidencias/2026-10-22-validacao-acl-mosquitto.md](evidencias/2026-10-22-validacao-acl-mosquitto.md).

### 8. O que acontece quando a internet cai?

Nada muda na irrigação: sensores, boia, decisão de rega, limites na NVS e página web local continuam funcionando. Telemetria e eventos são gravados em uma **fila no LittleFS** (até ~900 KiB: cerca de 3,5 dias com quatro vasos gravando a cada 10 min, além dos eventos) com o horário da placa. Sem RTC, como no protótipo, a placa perde a hora certa se reiniciar sem internet.

```mermaid
sequenceDiagram
    autonumber
    participant C as Tarefa de controle
    participant F as Fila (LittleFS)
    participant M as Mosquitto
    participant I as InfluxDB
    C->>F: grava evento com ts_ms da placa
    Note over F,M: internet fora: a fila cresce, a rega continua
    F-->>M: reconectou: publica QoS 1, em ordem
    M-->>F: PUBACK
    F->>F: remove a mensagem confirmada
    M->>I: Telegraf grava com o ts_ms original
    Note over I: mesmo ponto reenviado sobrescreve: sem duplicação
```

Na reconexão, a fila é reenviada em ordem; reenvios não duplicam dados no InfluxDB porque cada ponto é gravado com o timestamp original. Se faltar **energia**, o MVP para. Ver [docs/funcionamento-offline.md](docs/funcionamento-offline.md).

### 9. Como a autonomia da água é estimada?

```text
consumo de cada pulso  = vazão calibrada da bomba (mL/s) × tempo ligada (s)
água útil restante     = volume informado − consumido desde então − reserva abaixo da boia
consumo médio diário   = média dos últimos 7 dias completos
dias restantes         = água útil restante ÷ consumo médio diário
```

Sem vazão calibrada, sem volume informado ou com menos de 1 dia completo de histórico, a página e o Grafana mostram **"Autonomia indisponível: dados insuficientes"** com o motivo. É uma estimativa e não garante um número fixo de dias. Ver [docs/configuracao.md](docs/configuracao.md#reservatório-e-autonomia).

### 10. Como configurar cada vaso?

Pela página local do ESP32 (`http://microclima.local` ou o IP mostrado no monitor serial). Qualquer pessoa na rede local abre a página e vê o estado sem senha; alterar algo pede o usuário `admin` e a senha da página. Para cada vaso: habilitar, limite de solo seco, limite de recuperação, tempo máximo da bomba, calibração do sensor e vazão. A página valida os valores antes de enviar, o firmware valida de novo e só grava na NVS se tudo estiver correto. Ver [docs/configuracao.md](docs/configuracao.md).

De fora de casa, limites, tempos e habilitação podem ser ajustados por MQTT com `server/scripts/config-remota.sh`; calibração, vazão, volume de água e rede continuam exclusivos da página local. Ver [configuração remota](docs/configuracao.md#configuração-remota-mqtt).

### 11. Como calibrar os sensores e as bombas?

- **Sensor:** registrar a leitura (mV) no ar/solo seco e na água/solo encharcado e salvar como pontos seco/molhado. A página tem botões "usar leitura atual".
- **Bomba:** na página, ligar a bomba por um tempo fixo com a saída em um copo medidor, informar os mL medidos e a página calcula a vazão. Repetir 3× e usar a média.

Passo a passo em [docs/calibracao.md](docs/calibracao.md).

### 12. Como executar os serviços na VPS?

Os serviços rodam no servidor pessoal, compartilhado com outros projetos e com um Caddy já existente que faz o HTTPS. A pasta [`server/`](server) segue as convenções desse servidor (`/opt/microclima`, `.env` fora do Git, backups em `/opt/backups`, cron etiquetado).

```bash
cd server
./scripts/deploy.sh                # do seu computador: rsync para /opt/microclima
# no servidor, em /opt/microclima:
cp .env.example .env               # senhas e token
./scripts/criar-usuarios-mqtt.sh   # gera mosquitto/passwd
# acrescentar server/Caddyfile ao Caddy compartilhado e recarregar
./scripts/copiar-certificados.sh   # entrega o certificado ao Mosquitto
docker compose up -d
```

Guia completo (DNS na Cloudflare, Caddy compartilhado, firewall, cron de certificado e backup): [docs/instalacao-vps.md](docs/instalacao-vps.md).

### 13. Como visualizar os dados no Grafana?

Acesse `https://<GRAFANA_DOMINIO>` com o usuário do `.env`. O dashboard **Microclima — Irrigação** já vem provisionado: autonomia, situação da estimativa, boia, dispositivo online/offline, fila offline, falhas no período, umidade por vaso com o limite de cada um, acionamentos e consumo por dia, água útil, sinal Wi-Fi e a tabela de eventos. Quatro regras de alerta notificam pelo **app do celular** (Web Push): reservatório baixo, dispositivo offline, vaso seco por 2 h e rega sem resposta. Para testar sem hardware: `./scripts/simular-dispositivo.sh`.

### 14. Como reproduzir os testes do MVP?

| Nível | Como | Precisa de |
|---|---|---|
| Unitários (lógica pura) | `cd firmware/esp32-irrigacao && pio test -e native` | só o PC |
| Integração da nuvem | `server/scripts/simular-dispositivo.sh` | VPS |
| Bancada e campo (T1–T13) | roteiro com critérios de aprovação em [docs/testes.md](docs/testes.md) | hardware |

Cada teste de bancada está mapeado para um critério de aceite do MVP e gera um registro em [`evidencias/`](evidencias).

---

## Gravar o firmware

```bash
cd firmware/esp32-irrigacao
./scripts/baixar-ca.sh               # data/ca.pem (raízes Let's Encrypt, para o MQTT/TLS)
cp secrets.ini.example secrets.ini   # opcional: Wi-Fi, broker e usuário MQTT já na 1ª gravação
pio run -e esp32-1canal -t uploadfs  # página web + ca.pem (LittleFS)
pio run -e esp32-1canal -t upload    # firmware
pio device monitor                   # 115200 baud
```

Comece por `esp32-1canal` (um sensor, uma bomba, boia) e passe para `esp32-4canais` depois de validar um canal. Antes de ligar as bombas, confira em [`include/config.h`](firmware/esp32-irrigacao/include/config.h) se `BOMBA_ATIVA_EM_ALTO` corresponde ao seu driver: `false` para o módulo relé HW-316A, `true` para ULN2003 ou MOSFET canal N. Detalhes, ponto de acesso de configuração e avisos sobre o `uploadfs`: [firmware/esp32-irrigacao/README.md](firmware/esp32-irrigacao/README.md).

---

## Teste MQTT da Aula 5

Este teste isola a rede e o MQTT antes de acrescentar sensores. O ESP32 publica seu estado no broker público EMQX, e o MQTTX Web mostra as mensagens.

1. Instale a biblioteca **PubSubClient**, de Nick O'Leary, na IDE Arduino.
2. Na pasta [`firmware/aula05-mqtt-status/Aula05_IoT_01_MQTT_EMQX_Status`](firmware/aula05-mqtt-status/Aula05_IoT_01_MQTT_EMQX_Status), copie `secrets.example.h` para `secrets.h`.
3. No `.ino`, escolha `WIFI_PESSOAL` ou `WIFI_ENTERPRISE` em `TIPO_REDE` e preencha só o bloco correspondente em `secrets.h`.
4. Troque `EQUIPE` e `DISPOSITIVO` para não colidir com outras equipes no broker público.
5. No MQTTX Web, conecte em `wss://broker.emqx.io:8084/mqtt` e assine `utfpr/iot/<EQUIPE>/<DISPOSITIVO>/status`.
6. Grave o ESP32 e abra o Monitor Serial em 115200 bit/s.

| Campo | Valor |
|---|---|
| Broker | `broker.emqx.io`, porta 1883 no ESP32 |
| Tópico | `utfpr/iot/<EQUIPE>/<DISPOSITIVO>/status` |
| Direção | ESP32 → broker |
| Payload online | `{"estado":"online","origem":"esp32-01","numero":15,"tempo_ligado_s":84}` |
| Last Will | `{"estado":"offline","origem":"esp32-01"}`, retido, QoS 0 |

**Resultado esperado:** uma mensagem `online` a cada 5 s no MQTTX, com `numero` crescente. Ao cortar a alimentação do ESP32, o broker publica a mensagem `offline` depois do keep alive de 15 s.

`secrets.h` está no `.gitignore`. Antes de cada commit, confira com `git status` que ele não aparece. Registre o resultado em [`evidencias`](evidencias) com o modelo de teste (Issues [#1](https://github.com/XMATHEUSX/microclima-iot/issues/1) e [#2](https://github.com/XMATHEUSX/microclima-iot/issues/2)).

---

## Ordem de implementação

Primeiro **um único canal funcional**, depois replicar:

```mermaid
flowchart LR
    A["1. firmware mínimo<br/>esp32-1canal"] --> B["2. ler um sensor"] --> C["3. bomba<br/>por driver"] --> D["4. boia e<br/>bloqueio"] --> E2["5. página web"] --> F["6. NVS"]
    F --> G["7. quatro vasos<br/>esp32-4canais"] --> H["8. RTC"] --> I["9. LittleFS<br/>fila offline"] --> J["10. MQTT"] --> K["11. VPS"]
    K --> L["12. dashboards"] --> M["13. consumo e<br/>autonomia"] --> N["14. queda de<br/>internet"] --> O["15. instalação e<br/>calibração"]
    style A fill:#e9f7ef
    style G fill:#e9f7ef
    style N fill:#fff4e5
```

Os passos 1 a 13 foram validados em bancada com dois canais, sem o RTC do passo 8. O passo 14, a queda de internet, faz parte do teste de 72 h. As datas estão em [docs/cronograma.md](docs/cronograma.md).

## Fora do MVP

Cortina automatizada (Ropener), painel solar e bateria, reposição automática de água, aplicativo nativo de celular (o app do projeto é uma aplicação web), microSD, controle pelo Grafana e Node-RED, acionamento remoto de bomba com duração livre (o pedido de rega manual existe, mas com travas no firmware).

## Avisos

- Nunca ligue as bombas direto no GPIO: use o driver (ver [hardware/ligacoes.md](hardware/ligacoes.md)).
- A umidade exibida é **relativa à calibração**, não umidade volumétrica do solo.
- Nenhuma afirmação de economia de água ou benefício agronômico é feita sem teste.
- O protótipo depende de energia elétrica.

## Autoria e contribuição

Projeto individual da disciplina IC47CP, Internet das Coisas (UTFPR Pato Branco, Prof. Dr. Fábio Favarim).

| Integrante | Contribuição |
|---|---|
| Matheus Xavier | Projeto, montagem do hardware, firmware, servidor, app, testes e documentação |

O artigo técnico do projeto está em [docs/artigo/microclima.pdf](docs/artigo/microclima.pdf).
