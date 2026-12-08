<div align="center">

# Microclima IoT

**Irrigação automática de vasos, com decisão local no ESP32, histórico na nuvem e aplicativo web**

[![ESP32](https://img.shields.io/badge/ESP32-PlatformIO%20%2B%20Arduino-blue?logo=espressif&logoColor=white)](firmware/esp32-irrigacao)
[![MQTT](https://img.shields.io/badge/MQTT-TLS%208883%20%C2%B7%20QoS%201-purple?logo=eclipsemosquitto&logoColor=white)](docs/topicos-mqtt.md)
[![Grafana](https://img.shields.io/badge/Grafana-dashboard%20%2B%20alertas-orange?logo=grafana&logoColor=white)](server/grafana)
[![Testes](https://img.shields.io/badge/testes%20unit%C3%A1rios-55%20passando-brightgreen)](docs/testes.md)
[![Firmware](https://img.shields.io/badge/firmware-0.9.0-informational)](firmware/esp32-irrigacao)

Projeto final da disciplina IC47CP, Internet das Coisas · Engenharia de Computação · UTFPR Pato Branco

[Artigo técnico (PDF)](docs/artigo/microclima.pdf) · [Evidências dos testes](evidencias/README.md) · [Documentação](docs/README.md)

</div>

---

O Microclima mede a umidade do solo de cada vaso, rega somente o vaso que precisa de água, bloqueia as bombas quando o reservatório está baixo e envia o histórico para um servidor com Grafana. Um aplicativo web mostra os vasos no celular, recebe os alertas e permite pedir uma rega.

**A decisão de regar é sempre do ESP32.** O servidor e o aplicativo só enviam pedidos, que a placa aceita ou recusa com base nos sensores.

<p align="center">
  <img src="docs/artigo/figuras/foto-conjunto.jpg" alt="Protótipo montado: dois vasos, reservatório e caixa da eletrônica" width="560"><br>
  <sub>Protótipo montado: dois vasos com a cabeça modular, o reservatório com as bombas e a caixa da eletrônica aberta.</sub>
</p>

O firmware suporta até quatro vasos. O protótipo montado e testado tem dois, um com tomilho e um com manjericão, e roda o firmware `0.9.0+4a09e89`.

[Visão geral](#visão-geral) · [Resultados](#resultados) · [Como replicar](#como-replicar-o-projeto) · [Como funciona](#como-funciona) · [Testes](#testes) · [Mapa do repositório](#mapa-do-repositório) · [Limitações](#limitações-e-avisos) · [Autoria](#autoria-e-contribuição)

## Visão geral

| Função | Como é feita |
|---|---|
| Medir a umidade de cada vaso | sensor capacitivo, lido a cada 2 s |
| Regar só o vaso seco | uma microbomba por vaso, em pulsos curtos, uma bomba por vez |
| Proteger as bombas | boia no reservatório: com nível baixo, nenhuma bomba liga |
| Guardar o histórico | MQTT com TLS até um servidor com Mosquitto, Telegraf e InfluxDB |
| Acompanhar e ser avisado | painel no Grafana e aplicativo web com notificações |
| Ajustar de longe | limites e pedido de rega pelo aplicativo, sempre validados pela placa |
| Configurar em casa | página web local do ESP32, com calibração e atualização do firmware |

O diagrama mostra o projeto completo, com quatro canais. Na montagem avaliada ficaram de fora o relógio de tempo real (RTC) e os sensores de ambiente, e o acionamento usa o módulo de relés HW-316A.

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

## Resultados

Nos testes de bancada de 07/12/2026, a bomba do vaso seco ligou em pulsos e parou quando a umidade se recuperou; com a boia baixa nenhuma bomba ligou e o alerta chegou ao aplicativo; a configuração se manteve depois dos reinícios; os pedidos de rega foram aceitos ou recusados pela placa, com o motivo na tela; e a atualização pela rede (OTA) confirmou um firmware bom e desfez um firmware sem rede. Os testes também mostraram uma queda de tensão na alimentação da placa e dois defeitos do firmware, já corrigidos.

A análise completa está no [artigo técnico](docs/artigo/microclima.pdf), e os registros de cada teste, em [`evidencias/`](evidencias).

<p align="center">
  <img src="docs/artigo/figuras/grafana.jpg" alt="Painel do Grafana com os dados de 07/12/2026" width="820"><br>
  <sub>Painel do Grafana em 07/12/2026: estado do sistema e umidade dos dois vasos, com os acionamentos das bombas marcados.</sub>
</p>

<p align="center">
  <img src="docs/artigo/figuras/app-vaso.jpg" alt="Tela de um vaso no aplicativo" width="220">
  <img src="docs/artigo/figuras/app-recusa.jpg" alt="Pedido de rega recusado pelo ESP32" width="220">
  <img src="docs/artigo/figuras/iphone-notificacao.jpg" alt="Notificação de nível baixo no celular" width="220"><br>
  <sub>Aplicativo: tela de um vaso, pedido de rega recusado com o solo úmido e notificação de nível baixo.</sub>
</p>

## Como replicar o projeto

Os passos abaixo reproduzem a montagem testada, com dois vasos. Para quatro vasos, repita os itens por vaso e use os pinos indicados para os canais 3 e 4.

### 1. Materiais

| Qtd | Item | Observação |
|---|---|---|
| 1 | ESP32 DevKit v1 (ESP32-WROOM-32), 4 MB de flash | alimentado pela porta USB |
| 2 | Sensor capacitivo de umidade do solo, saída analógica | alimentado em 3,3 V |
| 2 | Microbomba submersível de 3 a 5 V | uma por vaso |
| 1 | Módulo de relés HW-316A, optoacoplado | aciona com a entrada em nível baixo |
| 1 | Boia de nível vertical (reed) | contato fechado com água em nível normal |
| 1 | Fonte de 5 V para as bombas e as bobinas dos relés | separada da alimentação da placa |
| 1 | Reservatório com tampa | no protótipo, um balde abastecido com 3000 mL |
| 2 | Mangueira de silicone, do reservatório até cada vaso | diâmetro da saída da bomba |
| 2 | Cabeça modular do vaso, impressa em 3D | segura o sensor e a saída de água |
| 1 | Caixa da eletrônica, impressa em 3D | acima do nível do reservatório |
| 1 | Protoboard, jumpers e cabo USB de boa qualidade | um cabo ruim causou reinícios nos testes |

Lista completa, com alternativas de driver e itens opcionais (RTC, sensores de ambiente): [hardware/lista-componentes.md](hardware/lista-componentes.md). Modelos 3D e parâmetros de impressão: [hardware/cabeca-modular.md](hardware/cabeca-modular.md).

### 2. Ligações

| Ligação | Pino do ESP32 | Observação |
|---|---|---|
| Sensor do vaso 1 | GPIO 32 | entradas do ADC1, que funcionam com o Wi-Fi ligado |
| Sensor do vaso 2 | GPIO 33 | |
| Sensores dos vasos 3 e 4 | GPIO 34 e 35 | só na montagem com quatro vasos |
| Alimentação dos sensores | 3V3 e GND | a saída analógica não pode passar de 3,3 V |
| Relé 1 (bomba do vaso 1) | GPIO 25, em IN1 | |
| Relé 2 (bomba do vaso 2) | GPIO 26, em IN2 | |
| Relés 3 e 4 | GPIO 18 e 19, em IN3 e IN4 | só na montagem com quatro vasos |
| VCC do módulo de relés | GPIO 27 | lado lógico; fica desligado durante o boot |
| JD-VCC do módulo de relés | +5 V da fonte das bombas | remova o jumper entre VCC e JD-VCC |
| Boia | GPIO 13 e GND | fio solto é lido como nível baixo |
| Bombas | contato normalmente aberto de cada relé | alimentadas pela fonte de 5 V |
| GND | comum entre a placa, o módulo e a fonte | obrigatório |

Os pinos estão definidos em [`include/config.h`](firmware/esp32-irrigacao/include/config.h). Esquemas, outras opções de driver e a lista de conferência antes de energizar: [hardware/ligacoes.md](hardware/ligacoes.md).

Faça um furo pequeno no ponto mais alto de cada mangueira (furo antissifão). Sem ele, se a saída ficar abaixo do nível da água do reservatório, a água continua escorrendo por efeito sifão depois que a bomba desliga.

Nunca ligue uma bomba direto em um GPIO. Antes de conectar as bombas, confirme a polaridade do seu módulo: o HW-316A aciona com a entrada em 0 V, e o firmware está configurado para isso (`BOMBA_ATIVA_EM_ALTO = false`). Para ULN2003 ou MOSFET canal N, use `true`.

### 3. Servidor

É necessário um servidor Linux com Docker, um domínio e um proxy HTTPS (o projeto usa Caddy). A pasta [`server/`](server) traz o `docker-compose.yml` com Mosquitto, Telegraf, InfluxDB, Grafana e o aplicativo.

```bash
cd server
./scripts/deploy.sh                # do seu computador: copia para /opt/microclima
# no servidor, em /opt/microclima:
cp .env.example .env               # preencha domínios, senhas e token
./scripts/criar-usuarios-mqtt.sh   # gera mosquitto/passwd
# acrescente server/Caddyfile ao seu Caddy e recarregue
./scripts/copiar-certificados.sh   # entrega o certificado ao Mosquitto
docker compose up -d
```

O arquivo `.env` guarda todas as senhas e nunca vai para o Git. Guia completo, com DNS, firewall, certificado e backup: [docs/instalacao-vps.md](docs/instalacao-vps.md). Para ativar o aplicativo do celular: [docs/app-clima.md](docs/app-clima.md).

Para conferir o servidor antes de ter a placa, `./scripts/simular-dispositivo.sh` publica dados de teste, que devem aparecer no Grafana.

### 4. Firmware

Requer o [PlatformIO](https://platformio.org/).

```bash
cd firmware/esp32-irrigacao
./scripts/baixar-ca.sh               # data/ca.pem, para validar o certificado do broker
cp secrets.ini.example secrets.ini   # opcional: Wi-Fi, broker e usuário MQTT já na 1ª gravação
pio run -e esp32-4canais -t uploadfs # página web e ca.pem (LittleFS)
pio run -e esp32-4canais -t upload   # firmware
pio device monitor                   # 115200 baud
```

O ambiente `esp32-4canais` é o usado no protótipo: os canais sem hardware ficam desabilitados na página. Para validar um único sensor e uma bomba primeiro, use `esp32-1canal`. Antes do uso real, troque `MC_AP_SENHA` e `MC_ADMIN_SENHA_PADRAO` no `platformio.ini`. Mais detalhes: [firmware/esp32-irrigacao/README.md](firmware/esp32-irrigacao/README.md).

### 5. Primeira configuração

1. Sem `secrets.ini`, a placa abre o ponto de acesso `microclima-XXXX`. Conecte-se a ele e abra `http://192.168.4.1` para informar o Wi-Fi. Depois disso a página fica em `http://microclima.local`.
2. Em "Rede e MQTT", informe o endereço do broker, o usuário e a senha do dispositivo criados no servidor.
3. Troque a senha de administrador da página.
4. Habilite os vasos montados e defina, para cada um, o limite de solo seco e o limite de recuperação. No protótipo: 30 % e 50 % para o tomilho, 45 % e 65 % para o manjericão, com pulso de 2 s e espera de 300 s entre pulsos.

Todos os parâmetros e a configuração remota por MQTT: [docs/configuracao.md](docs/configuracao.md).

### 6. Calibração

1. **Sensores:** com o sensor no ar, use "usar leitura atual" para o ponto seco; com o sensor na água, para o ponto molhado.
2. **Bombas:** ligue cada bomba pela página por um tempo fixo, com a saída em um copo medidor, e informe os mililitros medidos. Repita três vezes e use a média.
3. **Reservatório:** informe o volume abastecido e a reserva que fica abaixo da boia.

Passo a passo: [docs/calibracao.md](docs/calibracao.md).

### 7. Conferir o funcionamento

| Verificação | Resultado esperado |
|---|---|
| Abrir `http://microclima.local/api/status` | `wifi_ok` e `mqtt_ok` em `true`; umidade dos vasos habilitados |
| Abrir o painel **Microclima — Irrigação** no Grafana | dispositivo online e curva de umidade em até 1 min |
| Tirar o sensor de um vaso do solo | a bomba daquele vaso liga em pulsos; a de outro vaso não liga |
| Levantar a boia | nenhuma bomba liga, e o alerta de nível baixo é emitido |
| Pedir uma rega pelo aplicativo com o solo úmido | pedido recusado, com o motivo na tela |

O roteiro completo, com critérios de aprovação, está em [docs/testes.md](docs/testes.md).

## Como funciona

Cada vaso tem uma máquina de estados própria. Quando a umidade cai abaixo do limite de solo seco, a bomba daquele vaso liga em pulsos curtos, uma bomba por vez. Depois de cada pulso o firmware espera a água se espalhar e mede de novo, até a umidade alcançar o limite de recuperação. Se a umidade não subir depois do número máximo de pulsos, o vaso é bloqueado por um tempo e um evento de falha é registrado.

As proteções ficam todas no firmware: bombas desligadas no início do boot, temporizador por pulso, teto de 30 s por acionamento, bloqueio com a boia baixa, nenhuma rega sem leitura válida do sensor e watchdog na tarefa de controle.

A placa publica telemetria e eventos por MQTT com TLS e QoS 1. Sem conexão, as mensagens ficam em uma fila na memória flash, de até 900 KiB, e são reenviadas na reconexão com o horário original. No sentido contrário há dois tópicos de comando: um muda limites e tempos, o outro pede um pulso de rega, que a placa recusa com o motivo se a boia estiver baixa, se o solo já estiver úmido ou se houver outro impedimento.

A autonomia é a água útil do reservatório dividida pelo consumo médio dos últimos dias completos. Sem vazão calibrada, sem volume informado ou com menos de um dia de histórico, o sistema mostra "indisponível" com o motivo.

| Assunto | Documento |
|---|---|
| Arquitetura, tarefas e máquina de estados | [docs/arquitetura.md](docs/arquitetura.md) |
| Tópicos e formato das mensagens MQTT | [docs/topicos-mqtt.md](docs/topicos-mqtt.md) |
| Fila e comportamento sem internet | [docs/funcionamento-offline.md](docs/funcionamento-offline.md) |
| Parâmetros, autonomia e configuração remota | [docs/configuracao.md](docs/configuracao.md) |
| Aplicativo web | [docs/app-clima.md](docs/app-clima.md) |

## Testes

| Nível | Como executar | Precisa de |
|---|---|---|
| Unitários, 55 casos de lógica pura | `cd firmware/esp32-irrigacao && pio test -e native` | só o computador |
| Integração do servidor | `server/scripts/simular-dispositivo.sh` | servidor |
| Bancada e campo (T1 a T13) | roteiro em [docs/testes.md](docs/testes.md) | hardware |

Cada teste de bancada tem um registro em [`evidencias/`](evidencias), com o commit testado, os passos, o resultado e as limitações.

## Mapa do repositório

| Pasta | Conteúdo |
|---|---|
| [`firmware/esp32-irrigacao`](firmware/esp32-irrigacao) | Firmware PlatformIO (Arduino e FreeRTOS), página web local e testes unitários |
| [`server`](server) | `docker-compose.yml`, Mosquitto, Telegraf, InfluxDB, Grafana provisionado, aplicativo web ([`server/app`](server/app)) e scripts de operação |
| [`hardware`](hardware) | [Ligações](hardware/ligacoes.md), [lista de componentes](hardware/lista-componentes.md) e a [cabeça modular](hardware/cabeca-modular.md) impressa em 3D |
| [`docs`](docs) | [Índice da documentação](docs/README.md): arquitetura, MQTT, configuração, calibração, funcionamento offline, testes e instalação do servidor |
| [`docs/artigo`](docs/artigo) | Artigo técnico no template SBAI/SBSE: [PDF](docs/artigo/microclima.pdf), fonte em LaTeX e figuras |
| [`evidencias`](evidencias) | Registros dos testes, com dados exportados e capturas de tela |
| [`firmware/aula05-mqtt-status`](firmware/aula05-mqtt-status) | Exercício da disciplina: primeiro teste do ESP32 com MQTT |

## Limitações e avisos

- A umidade exibida é relativa à calibração, e não a umidade volumétrica do solo.
- A boia só distingue nível normal de nível baixo. A autonomia é uma estimativa e depende da vazão calibrada.
- Sem RTC, a placa perde a hora certa se reiniciar sem internet.
- O protótipo depende de energia elétrica e foi testado com a placa no USB e as bombas em fonte própria. Alimentada por uma fonte de 5 V no pino VIN, a placa entrou em reinícios por queda de tensão.
- A senha da página local trafega sem criptografia na rede de casa, e a imagem do firmware não é assinada.
- Nenhuma afirmação de economia de água ou de benefício para as plantas é feita.
- Ficam fora do escopo: operação por bateria, reposição automática de água, medição contínua do nível e aplicativo nativo de celular.

## Autoria e contribuição

Projeto individual da disciplina IC47CP, Internet das Coisas (UTFPR Pato Branco, Prof. Dr. Fábio Favarim).

| Integrante | Contribuição |
|---|---|
| Matheus Xavier | Projeto, montagem do hardware, firmware, servidor, app, testes e documentação |

O artigo técnico do projeto está em [docs/artigo/microclima.pdf](docs/artigo/microclima.pdf).
