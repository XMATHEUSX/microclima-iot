# Microclima IoT — irrigação automática para quatro vasos

Projeto da disciplina de Internet das Coisas — Engenharia de Computação, UTFPR Pato Branco.

Sistema de irrigação com ESP32 que mede a umidade de cada vaso, rega **somente o vaso que precisa**, bloqueia as bombas quando o reservatório está baixo, estima quantos dias a água deve durar e envia o histórico para um Grafana na nuvem. **A decisão de regar é sempre local**: com a internet ou a VPS fora do ar, a irrigação continua.

```text
Sensores de umidade (4) + boia
              │
            ESP32 ──── página web local (configuração)
   NVS · LittleFS · RTC DS3231
              │ Wi-Fi + MQTT/TLS (8883)
              ▼
         VPS Hetzner (Docker)
 Mosquitto → Telegraf → InfluxDB → Grafana (HTTPS via Caddy)
```

| Pasta | Conteúdo |
|---|---|
| [`firmware/esp32-irrigacao`](firmware/esp32-irrigacao) | Firmware PlatformIO (Arduino + FreeRTOS), página web e testes unitários |
| [`server`](server) | `docker-compose.yml`, Mosquitto, Telegraf, InfluxDB, Grafana (dashboard provisionado), scripts para o servidor pessoal |
| [`docs`](docs) | Arquitetura, tópicos MQTT, configuração, calibração, offline, testes, instalação da VPS |
| [`docs/handoff.md`](docs/handoff.md) | Especificação original do projeto (objetivo, escopo, critérios de aceite) |
| [`docs/cronograma.md`](docs/cronograma.md) | Cronograma semanal até a apresentação final, marcos e riscos |
| [`docs/apresentacao`](docs/apresentacao) | Slides do pitch |
| [`hardware`](hardware) | Lista de componentes, ligações e a cabeça modular do vaso |
| [`firmware/aula05-mqtt-status`](firmware/aula05-mqtt-status) | Sketch da Aula 5: primeiro contato do ESP32 com MQTT, retained e Last Will |
| [`evidencias`](evidencias) | Registro de testes, erros, soluções e capturas, ligado às Issues |

**Status:** estrutura inicial. Lógica de controle coberta por 24 testes unitários, firmware compila para 1 e 4 canais, pipeline MQTT → Telegraf → InfluxDB → Grafana validado com dados simulados. **Ainda não foi testado em hardware real** — siga a [ordem de implementação](#ordem-de-implementação) começando por um único canal.

---

## 1. Qual problema o sistema resolve?

Plantas em vaso dependem de rega regular, e quem viaja, trabalha fora o dia inteiro ou simplesmente esquece acaba com plantas secas (ou encharcadas por excesso de compensação). O sistema mantém a umidade de cada vaso dentro de uma faixa configurada, sem intervenção, e avisa quando a água do reservatório está acabando.

## 2. Quem é o público?

Pessoas que cultivam plantas em casa — apartamento, varanda, janela — e precisam de alguns dias de autonomia durante ausências. O MVP atende até quatro vasos com um reservatório compartilhado e exige tomada (não há bateria no MVP).

## 3. Quais dados são coletados?

| Dado | Origem | Frequência |
|---|---|---|
| Umidade relativa de cada vaso (%) e leitura bruta (mV) | sensor capacitivo | leitura a cada 2 s; envio a cada 60 s (online) ou gravação a cada 10 min (offline) |
| Estado da boia (`normal`/`baixo`) | boia de nível | contínuo (filtro de 2 s); evento a cada mudança |
| Acionamentos: vaso, duração, vazão, consumo estimado | lógica de controle | a cada pulso |
| Autonomia: água útil, consumo médio diário, dias restantes | cálculo local | junto com a telemetria |
| Falhas e eventos: sensor com falha, vaso sem resposta, reconexões, reposição de água | firmware | quando ocorrem |
| Saúde do dispositivo: RSSI, fila offline, uptime, RTC/NTP | firmware | a cada 60 s (online) |
| Ambiente: temperatura e umidade do ar (SHT31), luminosidade (BH1750) | sensores I²C | leitura a cada 10 s; envio junto com a telemetria |

Todos os dados levam `timestamp` do RTC. Detalhes em [docs/topicos-mqtt.md](docs/topicos-mqtt.md).

## 4. Por que cada sensor é necessário?

- **Sensor capacitivo de umidade (um por vaso):** é a única forma de saber se *aquele* vaso precisa de água. Capacitivo em vez de resistivo porque os eletrodos não ficam expostos e não corroem com a corrente.
- **Boia de nível baixo:** microbombas submersíveis se danificam funcionando a seco. A boia bloqueia todas as bombas antes disso. Ela **não mede litros** — só "normal/baixo".
- **RTC DS3231:** mantém o horário sem internet, para que eventos registrados offline tenham o horário correto e o cálculo de consumo diário vire o dia na hora certa.

## 5. Como o ESP32 decide regar?

Cada vaso tem uma máquina de estados própria ([`irrigation_logic.h`](firmware/esp32-irrigacao/src/irrigation/irrigation_logic.h)):

1. **Boia baixa → nenhuma bomba liga.** Uma bomba ligada é cortada na hora.
2. Umidade **abaixo de `limite_seco`** → o vaso entra em ciclo de rega.
3. A bomba *daquele* vaso liga por um pulso de `min(pulso_ms, tempo_maximo_bomba_ms)`. **Só uma bomba por vez**; os vasos pendentes são atendidos em rodízio.
4. Espera `estabilizacao_ms` (padrão 60 s) para a água se distribuir e mede de novo.
5. Umidade **≥ `limite_retorno`** → ciclo concluído (a histerese evita liga-desliga).
6. Se após `max_pulsos_ciclo` pulsos a umidade não subir, o vaso é marcado **em falha** e bloqueado por `pausa_falha_ms` (sensor fora da terra, mangueira solta...).
7. Leitura inválida do sensor (fio solto/curto) → o vaso **não é regado**.

Camadas de segurança: um temporizador de hardware desliga o GPIO exatamente ao fim de cada pulso (mesmo que o firmware trave), teto absoluto de 30 s por acionamento, watchdog na tarefa de controle e bombas desligadas como primeira instrução do boot.

## 6. Qual é o papel do MQTT?

Levar telemetria e eventos do ESP32 para a VPS. O ESP32 é **apenas publicador** (QoS 1, só remove uma mensagem da fila local após o PUBACK do broker). Ele não assina tópicos de comando: o Grafana e a nuvem **não controlam as bombas**. O tópico `estado` usa mensagem retida e *Last Will* para indicar quando o dispositivo cai.

## 7. Onde fica o broker?

Na VPS da Hetzner, no contêiner Mosquitto, porta **8883 com TLS** (certificado Let's Encrypt emitido pelo Caddy). Cada cliente tem usuário e senha próprios e a ACL limita o ESP32 a *escrever* em `microclima/irrigacao/#` e o Telegraf a *ler*. A porta 1883 sem TLS só existe dentro da rede interna do Docker.

## 8. O que acontece quando a internet cai?

Nada muda na irrigação: sensores, boia, decisão de rega, limites na NVS e página web local continuam funcionando. Telemetria e eventos são gravados em uma **fila no LittleFS** (até ~900 KiB: cerca de 3,5 dias com quatro vasos gravando a cada 10 min, além dos eventos) com horário do RTC. Na reconexão, a fila é reenviada em ordem; reenvios não duplicam dados no InfluxDB porque cada ponto é gravado com o timestamp original. Se faltar **energia**, o MVP para. Ver [docs/funcionamento-offline.md](docs/funcionamento-offline.md).

## 9. Como a autonomia da água é estimada?

```text
consumo de cada pulso  = vazão calibrada da bomba (mL/s) × tempo ligada (s)
água útil restante     = volume informado − consumido desde então − reserva abaixo da boia
consumo médio diário   = média dos últimos 7 dias completos
dias restantes         = água útil restante ÷ consumo médio diário
```

Sem vazão calibrada, sem volume informado ou com menos de 2 dias completos de histórico, a página e o Grafana mostram **"Autonomia indisponível: dados insuficientes"** com o motivo. É uma **estimativa** — não garante um número fixo de dias. Ver [docs/configuracao.md](docs/configuracao.md#reservatório-e-autonomia).

## 10. Como configurar cada vaso?

Pela página local do ESP32 (`http://microclima.local` ou o IP mostrado no monitor serial). Qualquer pessoa na rede local abre a página e vê o estado sem senha; alterar algo pede o usuário `admin` e a senha da página. Para cada vaso: habilitar, limite de solo seco, limite de recuperação, tempo máximo da bomba, calibração do sensor e vazão. A página valida os valores antes de enviar, o firmware valida de novo e só grava na NVS se tudo estiver correto. Ver [docs/configuracao.md](docs/configuracao.md).

## 11. Como calibrar os sensores e as bombas?

- **Sensor:** registrar a leitura (mV) no ar/solo seco e na água/solo encharcado e salvar como pontos seco/molhado — a página tem botões "usar leitura atual".
- **Bomba:** na página, ligar a bomba por um tempo fixo com a saída em um copo medidor, informar os mL medidos e a página calcula a vazão. Repetir 3× e usar a média.

Passo a passo em [docs/calibracao.md](docs/calibracao.md).

## 12. Como executar os serviços na VPS?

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

## 13. Como visualizar os dados no Grafana?

Acesse `https://<GRAFANA_DOMINIO>` com o usuário do `.env`. O dashboard **Microclima — Irrigação** já vem provisionado: autonomia, situação da estimativa, boia, dispositivo online/offline, fila offline, falhas no período, umidade por vaso com o limite de cada um, acionamentos e consumo por dia, água útil, sinal Wi-Fi e a tabela de eventos. Para testar sem hardware: `./scripts/simular-dispositivo.sh`.

## 14. Como reproduzir os testes do MVP?

- **Testes unitários (no PC, sem hardware):** `cd firmware/esp32-irrigacao && pio test -e native`
- **Pipeline de dados sem hardware:** `server/scripts/simular-dispositivo.sh`
- **Testes de bancada e o teste de 72 h:** roteiro com critérios de aprovação em [docs/testes.md](docs/testes.md), mapeado para cada critério de aceite do MVP.

## 15. Como reproduzir o teste MQTT da Aula 5?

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

`secrets.h` está no `.gitignore`. Antes de cada commit, confira com `git status` que ele não aparece. Registre o resultado em [`evidencias`](evidencias) com o modelo de teste.

---

## Ordem de implementação

Primeiro **um único canal funcional**, depois replicar:

1. Firmware mínimo (`pio run -e esp32-1canal`) → 2. ler um sensor → 3. acionar uma bomba por driver → 4. boia e bloqueio → 5. página web → 6. NVS → 7. **quatro vasos** (`esp32-4canais`) → 8. RTC → 9. LittleFS e fila offline → 10. MQTT → 11. VPS → 12. dashboards → 13. consumo e autonomia → 14. teste de queda de internet → 15. documentação de instalação e calibração.

O código dos passos 1–13 já existe; o trabalho agora é validar cada um em bancada, nessa ordem. As datas estão em [docs/cronograma.md](docs/cronograma.md).

## Fora do MVP

Cortina automatizada (Ropener), painel solar e bateria, reposição automática de água, aplicativo mobile, microSD, controle pelo Grafana e Node-RED.

## Avisos

- Nunca ligue as bombas direto no GPIO — use o driver (ver [hardware/ligacoes.md](hardware/ligacoes.md)).
- A umidade exibida é **relativa à calibração**, não umidade volumétrica do solo.
- Nenhuma afirmação de economia de água ou benefício agronômico é feita sem teste.
- O protótipo depende de energia elétrica.
