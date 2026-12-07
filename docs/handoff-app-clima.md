# Handoff: app Microclima no celular (clima.ficalscan.online)

## Contexto

- Projeto final de IoT da UTFPR. Um ESP32 monitora e rega vasos numa varanda a partir de um balde. **Demonstração na quinta, 10/12/2026.**
- Repositório: `~/dev/microclima-iot` (GitHub `XMATHEUSX/microclima-iot`). Branch atual: `feature/config-remota-mqtt`. Crie a branch de trabalho `feature/app-clima` a partir dela.
- Hoje, 2 vasos estão habilitados (1 = manjericão, limites 45/65; 2 = tomilho, limites 30/50). Os vasos 3 e 4 estão desabilitados.
- Servidor (VPS, SSH com o alias `microclima-vps`, arquivos em `/opt/microclima`):
  - stack Docker com Mosquitto 2.0, Telegraf 1.32, InfluxDB 2.7 e Grafana 11.4;
  - os arquivos de origem estão em `server/` no repositório, e o deploy é feito com `server/scripts/deploy.sh`, rodado no Mac;
  - o Caddy é **compartilhado** com outro projeto e fica em `/opt/gastos-app/Caddyfile`; os serviços publicam em `172.17.0.1:<porta>`;
  - Grafana em `https://grafana.ficalscan.online`; MQTT em `mqtt.ficalscan.online:8883`, com TLS.
  - Os segredos ficam em `/opt/microclima/.env`. **Nunca copie para o repositório nem para logs.**
- Leia antes de começar:
  - `docs/topicos-mqtt.md`, principalmente a seção "Comando remoto";
  - `server/mosquitto/acl`;
  - `firmware/esp32-irrigacao/src/mqtt/comando_remoto.cpp`;
  - `firmware/esp32-irrigacao/src/irrigation/controle.cpp`;
  - `firmware/esp32-irrigacao/include/config.h`;
  - `docs/arquitetura.md`.

## Decisões já tomadas pelo usuário

1. **Endereço:** `clima.ficalscan.online`. O registro de DNS ainda não existe: o usuário cria depois.
2. **Hospedagem própria,** no mesmo servidor, sem Netlify nem outro serviço de fora.
3. **App web instalável (PWA)** para Android e iPhone, sem loja.
4. **Botão "regar agora", com travas.** As travas ficam **no firmware**, e o app só pede. Detalhes na tarefa 1.
5. **Notificações pelo próprio app (Web Push),** substituindo o ntfy. Até o app funcionar, os alertas continuam indo para o ntfy.
6. **Comunicação com o ESP32 só por MQTT.** O navegador não se conecta direto ao broker, para a senha MQTT não ficar no celular: um backend pequeno no servidor faz a ponte (ver Arquitetura). Se achar necessário mudar isso, pergunte ao usuário antes.

## Arquitetura

```
ESP32 ──MQTT/TLS──> Mosquitto <──MQTT── backend "microclima-app" (Docker, /opt/microclima)
                                         │  lê o histórico: InfluxDB (token só de leitura)
celular (PWA) ──HTTPS──> Caddy ──> backend: API + tempo real (SSE) + arquivos do PWA
Grafana (alerta) ──webhook com token──> backend ──Web Push──> celular
```

- **Backend sugerido:** Node 20 com Fastify, `mqtt`, `@influxdata/influxdb-client` e `web-push`. O frontend é estático, em Vite com Preact ou JS puro, servido pelo próprio backend. Um único container, `microclima-app`, no `docker-compose.yml` existente.
- **Login:** um usuário só, com o hash bcrypt no `.env` e sessão por cookie `HttpOnly` + `Secure`.
- **MQTT do backend:** um usuário novo, `app-clima`. Na ACL ele **lê** `microclima/irrigacao/#` e **escreve só** em `microclima/irrigacao/comando/config` e `microclima/irrigacao/comando/regar`. Crie o usuário seguindo o padrão de `server/scripts/criar-usuarios-mqtt.sh`.

## Tarefas, em ordem de prioridade

### 1. Firmware: comando "regar agora" com as travas (o mais importante)

- **Tópico novo:** `microclima/irrigacao/comando/regar`, com o payload `{"cmd_id": "...", "vaso_id": 1}`. A resposta vai em `comando/resposta`, como acontece hoje com a configuração remota, com `{cmd_id, ok, motivo}`.
- **O ESP32 recusa**, com o motivo na resposta, quando:
  - a mensagem é retida, o `cmd_id` é inválido ou o JSON passa de 900 bytes;
  - a **boia está baixa**;
  - o vaso está desabilitado, com sensor inválido ou em `falha`;
  - a **umidade já está no limite de recuperação ou acima** (`limite_retorno` do vaso);
  - outra bomba está ligada, ou o vaso está em `regando` ou `estabilizando`;
  - houve uma rega manual desse vaso há menos de **10 minutos**.
- **Se aceitar:** dispara **um pulso único** de `min(pulso_ms, tempo_maximo_bomba_ms)`, pela mesma fila da tarefa de controle já usada pelo teste de bomba (`g_fila_comandos`). Na hora de ligar, confere de novo a boia. O valor não pode vir no payload.
- **Evento novo:** `rega_manual` em `eventos`, com `vaso_id`, `duracao_ms`, `umidade` e `consumo_estimado_ml`, para entrar na conta da autonomia. Confira se o Telegraf já grava esse evento sem mudar a configuração.
- **Testes:** escreva a validação como função pura, testável no ambiente `native`, com testes para cada motivo de recusa. Rode `pio test -e native` antes do commit.
- **Assinatura do tópico:** só quando `MC_COMANDO_REMOTO` estiver ligado, igual ao `comando/config`.
- **Documentação:** atualize `docs/topicos-mqtt.md` (a frase "Não existe tópico que acione bomba" deixa de valer: explique as travas), `docs/arquitetura.md` e o README.
- **Atenção:** o usuário está fazendo um teste contínuo de três dias. **Não grave firmware na placa sem pedir.** Compile e teste no `native`, e combine com ele quando gravar.

### 2. Backend

- `POST /api/login` e `POST /api/logout`.
- `GET /api/estado`: o último valor de cada tópico, guardado em memória a partir do MQTT.
- `GET /api/stream` (SSE): repassa a telemetria e os eventos em tempo real.
- `GET /api/historico?vaso=1&horas=24`: consulta Flux no InfluxDB.
- `GET /api/eventos?limite=50`.
- `POST /api/vasos/:id/limites`: publica em `comando/config` e espera a resposta com o mesmo `cmd_id`, com timeout de 10 s.
- `POST /api/vasos/:id/regar`: **exige a senha de novo no corpo do pedido**, publica em `comando/regar` e devolve o motivo da recusa quando houver.
- `POST /api/push/inscrever` e `POST /api/alertas`. Este último é o webhook do Grafana, com token no cabeçalho, e envia Web Push às inscrições.

### 3. Telas do PWA

1. **Início:** um cartão por vaso habilitado, com a planta, a umidade, o estado e a hora da última leitura, mais a boia, a autonomia do balde e o "último contato" do ESP32.
2. **Vaso:** gráfico de 24 h com as linhas dos limites, regas do dia, edição dos limites e o botão **Regar agora**. O botão abre um diálogo com a senha e mostra o resultado, ou o motivo da recusa em português claro.
3. **Alertas:** eventos recentes de falha, boia baixa e offline.
4. **Link para o Grafana.**

Inclua também:

- o `manifest.json` com ícones e o service worker, para instalar e receber push. No iPhone, as notificações só funcionam com o app instalado na tela inicial (iOS 16.4 ou mais novo);
- interface em português, pensada para celular primeiro, e um estado claro de "dispositivo offline".

### 4. Servidor (tudo com confirmação do usuário)

- Serviço `microclima-app` no compose, publicando em `172.17.0.1:<porta livre>`.
- Bloco `clima.ficalscan.online { reverse_proxy 172.17.0.1:<porta> }` no Caddyfile compartilhado. Só funciona depois que o usuário criar o DNS.
- No `.env`:
  - `APP_LOGIN_USUARIO` e `APP_LOGIN_HASH`;
  - `APP_MQTT_SENHA`;
  - `INFLUX_TOKEN_APP`, só de leitura no bucket `microclima`;
  - `VAPID_PUBLIC`, `VAPID_PRIVATE` e `ALERTA_WEBHOOK_TOKEN`.
- Atualize `server/mosquitto/acl` e o `.env.example`.
- **Grafana:** um ponto de contato novo, do tipo webhook, para `https://clima.ficalscan.online/api/alertas`. Só troque o ntfy depois que o push funcionar no celular.

## Regras

- **Peça confirmação antes de qualquer mudança no servidor:** deploy, restart, Caddy, ACL, usuário MQTT ou cron.
- **Peça confirmação antes de gravar firmware na placa.**
- Commits pequenos, um por tarefa, na branch `feature/app-clima`, com o autor `Matheus <30532295+XMATHEUSX@users.noreply.github.com>`. Não faça push: o usuário faz pelo Terminal do Mac.
- Nenhum segredo no repositório, em logs ou em mensagens de commit.

## Critérios de pronto

- No Android, o app abre em `clima.ficalscan.online`, pede login, instala na tela inicial e mostra os 2 vasos atualizando sozinhos.
- O gráfico de 24 h aparece com os dados reais.
- Mudar um limite pelo app aparece na página local do ESP32 e no tópico `config`.
- "Regar agora":
  - **funciona** com o vaso abaixo do limite de recuperação;
  - **é recusado, com o motivo**, com a boia baixa, com o vaso úmido e na segunda tentativa antes de 10 minutos;
  - gera o evento `rega_manual` no Grafana.
- Abaixar a boia gera uma notificação no celular pelo app.

## Prazo e corte

O app é um bônus: o projeto funciona e é avaliado sem ele. Se faltar tempo antes de quarta, 09/12, entregue nesta ordem e pare onde chegar:

1. tarefa 1, já com os testes;
2. backend com o estado e as telas só de leitura;
3. limites e "regar agora";
4. Web Push.
