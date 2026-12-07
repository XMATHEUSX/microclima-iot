# App do celular (`clima.ficalscan.online`)

App web instalável (PWA) para acompanhar os vasos, ajustar limites e pedir uma rega de fora de casa. É um complemento: a rega automática, a página local do ESP32 e o Grafana funcionam sem ele.

**Nesta página:** [Arquitetura](#arquitetura) · [Telas](#telas) · [Regar agora](#regar-agora) · [Segurança](#segurança) · [API](#api) · [Instalação no servidor](#instalação-no-servidor) · [Notificações](#notificações) · [Desenvolvimento e testes](#desenvolvimento-e-testes) · [Limitações](#limitações)

## Arquitetura

```mermaid
flowchart LR
    C(["celular<br/>PWA"]) -- "HTTPS" --> CD["Caddy compartilhado<br/>clima.ficalscan.online"]
    CD -- "172.17.0.1:3010" --> A["microclima-app<br/>Node · API + SSE + arquivos do PWA"]
    A -- "MQTT 1883 · rede interna<br/>usuário app-clima" --> M["Mosquitto"]
    A -- "Flux · token só de leitura" --> I[("InfluxDB")]
    G["Grafana<br/>regras de alerta"] -- "webhook com token" --> A
    A -- "Web Push" --> C
    E(["ESP32"]) -- "MQTT/TLS 8883" --> M
    style A fill:#e9f7ef,stroke:#24543b
    style C fill:#fff4e5,stroke:#f49d1a
```

O navegador **não** se conecta ao broker. Quem fala MQTT é o backend, dentro da rede do Docker, com um usuário próprio (`app-clima`). Assim a senha MQTT nunca chega ao celular, e a ACL limita esse usuário a ler `microclima/irrigacao/#` e escrever em `comando/config` e `comando/regar`.

| Peça | Onde | Função |
|---|---|---|
| Backend | [`server/app/src/`](../server/app/src) | login, último valor de cada tópico, tempo real (SSE), histórico, comandos, push |
| PWA | [`server/app/public/`](../server/app/public) | telas em JS puro, sem etapa de build; manifesto e service worker |
| Serviço | `app` em [`server/docker-compose.yml`](../server/docker-compose.yml) | um container, publicado só em `172.17.0.1:3010`; perfil `app` |
| Travas da rega | [firmware](../firmware/esp32-irrigacao/src/irrigation/rega_manual.h) | o app pede, o ESP32 decide ([tópico `comando/regar`](topicos-mqtt.md#rega-manual-comandoregar)) |

## Telas

| Tela | Mostra |
|---|---|
| **Vasos** (início) | um cartão por vaso habilitado: planta, umidade, estado, régua com os dois limites e a hora da leitura; balde (nível, autonomia, gasto do dia); dispositivo (último contato, Wi-Fi, firmware) |
| **Vaso** | gráfico de 24 h com as linhas dos limites e as regas, regas de hoje, edição dos limites, botão **Regar agora** |
| **Alertas** | o que está errado agora e os eventos de falha, boia e reinício dos últimos 7 dias |

No topo de toda tela há um indicador **Online / Offline**. O dispositivo é tratado como offline quando o broker publica o *Last Will* ou quando passam 4 minutos sem leitura; nesse caso aparece uma faixa com a hora da última leitura, e os cartões ficam esmaecidos para não parecerem atuais.

## Regar agora

```mermaid
sequenceDiagram
    autonumber
    participant U as Pessoa
    participant P as PWA
    participant A as Backend
    participant E as ESP32
    U->>P: toca em "Regar agora"
    P->>U: pede a senha de novo
    U->>P: senha
    P->>A: POST /api/vasos/1/regar {senha}
    A->>A: confere a senha
    A->>E: comando/regar {cmd_id, vaso_id} (via Mosquitto)
    E->>E: boia? sensor? umidade? bomba livre? 10 min?
    alt aceito
        E->>A: comando/resposta {ok: true, duracao_ms}
        A->>P: 200 · "Regando: 3 segundos de água"
    else recusado
        E->>A: comando/resposta {ok: false, motivo}
        A->>P: 409 · motivo
        P->>U: explica em português por que não regou
    end
```

O backend envia **só o número do vaso**. Mesmo que alguém altere o app ou chame a API direto, não há como escolher a duração nem pular uma trava: elas estão no firmware e valem para qualquer cliente MQTT. Se o ESP32 estiver offline, o pedido se perde e o app avisa depois de 10 s; não existe rega atrasada.

## Segurança

| Risco | Tratamento |
|---|---|
| Senha MQTT no celular | não existe: só o backend conecta ao broker |
| Roubo de sessão | cookie `HttpOnly`, `Secure`, `SameSite=Strict`, assinado (HMAC) e com validade de 30 dias |
| Adivinhar a senha | hash scrypt no `.env`; 5 erros por IP bloqueiam por 10 minutos, no login e no pedido de rega |
| Celular destravado esquecido | regar pede a senha de novo a cada vez |
| Pedido forjado por outro site | cookie `SameSite=Strict` e cabeçalho próprio obrigatório em toda alteração |
| Script injetado | toda saída é escapada; *Content-Security-Policy* só aceita arquivos do próprio app |
| Consulta ao banco manipulada | só inteiros conferidos entram no Flux; o token do InfluxDB é somente leitura |
| Alerta falso | o webhook exige um token (`ALERTA_WEBHOOK_TOKEN`) que só o Grafana conhece |
| Container comprometido | sistema de arquivos somente leitura, sem *capabilities*, usuário não-root, 256 MB |

O hash da senha é **scrypt**, e não bcrypt: o `$` do bcrypt seria interpretado como variável pelo Docker Compose e pelo `source .env` dos scripts.

## API

Todas as rotas, menos as três primeiras, exigem a sessão. As de alteração exigem também o cabeçalho `X-Microclima: app`.

| Rota | Função |
|---|---|
| `POST /api/login`, `POST /api/logout` | abre e encerra a sessão |
| `GET /api/saude` | usada pelo *healthcheck* do container |
| `POST /api/alertas` | webhook do Grafana (`Authorization: Bearer <token>`) → Web Push |
| `GET /api/estado` | último valor de cada tópico, guardado em memória |
| `GET /api/stream` | o mesmo, em tempo real (Server-Sent Events) |
| `GET /api/historico?vaso=1&horas=24` | umidade e limites agregados, mais as regas do período |
| `GET /api/eventos?limite=50&tipo=alerta` | eventos recentes |
| `POST /api/vasos/:id/limites` | publica em `comando/config` e espera a resposta (10 s) |
| `POST /api/vasos/:id/regar` | confere a senha, publica em `comando/regar` e devolve o motivo da recusa |
| `POST /api/push/inscrever`, `/cancelar`, `/testar` | inscrição do celular nas notificações |

## Instalação no servidor

Pré-requisito: o registro DNS `clima` (tipo A, modo "somente DNS") apontando para o servidor. Sem ele o Caddy não consegue emitir o certificado.

```mermaid
flowchart TD
    D["1 · deploy.sh<br/>envia app/, ACL e compose"] --> P["2 · preparar-app.sh<br/>gera segredos no .env"]
    P --> L["3 · usuário e hash da senha<br/>gerar-hash.js"]
    L --> U["4 · criar-usuarios-mqtt.sh<br/>+ SIGHUP no Mosquitto"]
    U --> S["5 · COMPOSE_PROFILES=app<br/>docker compose up -d --build"]
    S --> C["6 · bloco clima.* no<br/>Caddy compartilhado"]
    C --> T["7 · abrir no celular,<br/>instalar e testar"]
    style C fill:#fff3cd,stroke:#d39e00
```

```bash
# no seu computador
cd server && ./scripts/deploy.sh

# no servidor, em /opt/microclima
./scripts/preparar-app.sh                                   # não mostra segredos
echo 'APP_LOGIN_USUARIO=seu-usuario' >> .env
docker compose --profile app run --rm --no-deps app node scripts/gerar-hash.js   # cole a linha no .env
./scripts/criar-usuarios-mqtt.sh && docker compose kill -s SIGHUP mosquitto
echo 'COMPOSE_PROFILES=app' >> .env
docker compose up -d --build
# colar o bloco clima.ficalscan.online de ./Caddyfile em /opt/gastos-app/Caddyfile e:
docker exec -w /etc/caddy caddy caddy reload
```

O passo 4 regrava `mosquitto/passwd` com todos os usuários e o Mosquitto relê o arquivo sem derrubar conexões. O passo 6 mexe no Caddy que atende os outros projetos do servidor: confira o arquivo antes de recarregar.

O firmware também precisa estar na versão com `comando/regar`. Com um firmware anterior, o app funciona para leitura e limites, e o botão de regar responde "o dispositivo não respondeu".

## Notificações

O Grafana continua avaliando as regras de alerta. O ponto de contato `app-microclima` ([`contatos.yml`](../server/grafana/provisioning/alerting/contatos.yml)) envia o alerta ao backend, que repassa por Web Push aos celulares inscritos.

- **Ativar:** na tela inicial, **Ativar notificações de alerta**, e depois **Enviar teste**.
- **iPhone:** só funciona com o app instalado na tela inicial (Compartilhar → Adicionar à Tela de Início), no iOS 16.4 ou mais novo.
- **Troca do ntfy:** feita em 07/12/2026. A política de notificação aponta para `app-microclima`; o contato `ntfy-microclima` continua definido como reserva. Para voltar, troque `receiver` em `contatos.yml` e rode o deploy.

## Desenvolvimento e testes

```bash
cd server/app
npm install
npm test          # 29 testes, sem rede: rotas, sessão, senha, CSV do InfluxDB, push
```

Os testes usam um cliente MQTT falso e respondem como o ESP32 responderia. Cobrem, entre outros: API fechada sem sessão, bloqueio por tentativas, pedido de rega levando só `cmd_id` e `vaso_id` mesmo com campos a mais no corpo, motivo de recusa chegando ao app, comando sem resposta, e webhook sem token.

## Limitações

- **Um usuário só.** Não há cadastro nem perfis.
- **Estado em memória.** Ao reiniciar o backend, o estado volta pelas mensagens retidas (`estado`, `config`) e pela próxima telemetria, em até 1 minuto.
- **Intervalo de 10 minutos da rega manual fica no ESP32** e zera se ele reiniciar.
- **Alertas dependem do Grafana.** Com o Grafana parado, não há notificação.
