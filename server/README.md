# server — serviços do Microclima no servidor pessoal

Mosquitto (MQTT/TLS), Telegraf, InfluxDB 2 e Grafana em Docker Compose, no servidor pessoal compartilhado com outros projetos (`/opt/<projeto>`). O servidor já tem um **Caddy compartilhado** que faz HTTPS para todos; por isso este compose não sobe Caddy nenhum.

```mermaid
flowchart LR
    E["ESP32"] -- "mqtts://mqtt.ficalscan.online:8883" --> M["Mosquitto"] --> T["Telegraf"] --> I[("InfluxDB")] --> G["Grafana"]
    C["Caddy compartilhado<br/>https://grafana.ficalscan.online"] --> G
    C -. certificado .-> M
    G -- alertas --> N["app do celular<br/>(Web Push)"]
    O(["operador<br/>config-remota.sh"]) -. "comando/config (só parâmetros)" .-> M
    M -. "comando/config" .-> E
```

| Arquivo | Função |
|---|---|
| `docker-compose.yml` | os quatro serviços e, com o perfil `app`, o app do celular; Grafana publicado em `172.17.0.1:3000` para o Caddy, InfluxDB em `127.0.0.1:8086`, Mosquitto em `0.0.0.0:8883` |
| `Caddyfile` | bloco a **colar em `/opt/gastos-app/Caddyfile`** (o Caddy compartilhado). É referência, não é montado em lugar nenhum |
| `.env.example` | domínios, senhas e token; copiar para `.env` no servidor |
| `mosquitto/` | `mosquitto.conf` (8883 TLS + 1883 interno), `acl`, `certs/` (preenchida pelo script). Montada como diretório, não arquivo a arquivo: o rsync grava inode novo e um bind mount de arquivo ficaria preso ao antigo |
| `telegraf/telegraf.conf` | cinco consumidores MQTT → medições do InfluxDB |
| `grafana/` | datasource, dashboard, regras de alerta (`provisioning/alerting/alertas.yml`) e pontos de contato (`contatos.yml`): o app do celular, em uso, e o ntfy, de reserva (tópico em `MICROCLIMA_NTFY_TOPIC` no `.env`) |
| `scripts/deploy.sh` | **roda no seu computador**: rsync para `/opt/microclima`, `docker compose up -d`, recria Telegraf e Grafana (só releem `telegraf.conf` e os alertas provisionados na partida) e manda SIGHUP ao Mosquitto (relê acl, passwd e certificados) |
| `scripts/criar-usuarios-mqtt.sh` | gera `mosquitto/passwd` com hash a partir do `.env`; o usuário `operador` só entra se `MQTT_OPERADOR_SENHA` estiver preenchida, e o `app-clima`, se `APP_MQTT_SENHA` estiver |
| `app/` | app do celular: backend Node e PWA, um container (`microclima-app`) publicado em `172.17.0.1:3010`. Só sobe com `COMPOSE_PROFILES=app` no `.env` ([docs/app-clima.md](../docs/app-clima.md)) |
| `scripts/preparar-app.sh` | **roda no servidor**: gera no `.env` os segredos do app (senha MQTT, sessão, VAPID, token do webhook, token de leitura do InfluxDB) sem mostrá-los |
| `scripts/config-remota.sh` | **roda no seu computador**, de qualquer lugar: lê a configuração atual e altera limites, tempos e habilitação dos vasos por MQTT/TLS ([como usar](../docs/configuracao.md#configuração-remota-mqtt)) |
| `scripts/copiar-certificados.sh` | copia o certificado do nome MQTT do volume do Caddy compartilhado para o Mosquitto e dá SIGHUP (cron diário) |
| `scripts/backup.sh` | InfluxDB + Grafana para `/opt/backups/microclima` (cron diário) |
| `scripts/simular-dispositivo.sh` | publica mensagens no formato do firmware para testar o pipeline sem ESP32 |

Passo a passo completo, incluindo DNS, Caddy, firewall e cron: [docs/instalacao-vps.md](../docs/instalacao-vps.md).

## Fluxo de deploy

```mermaid
sequenceDiagram
    participant PC as Seu computador
    participant S as /opt/microclima
    participant D as Docker
    PC->>S: rsync (deploy.sh)
    PC->>D: docker compose up -d
    PC->>D: recria telegraf e grafana (releem conf e alertas)
    PC->>D: SIGHUP no mosquitto (relê acl, passwd, certs)
    Note over S: .env, passwd e certs nunca saem do servidor
```

## Comandos do dia a dia (no servidor, em `/opt/microclima`)

```bash
docker compose ps                                  # estado
docker compose logs -f mosquitto telegraf          # chegada das mensagens
docker compose exec mosquitto mosquitto_sub -h localhost -p 1883 \
  -u telegraf -P "$TELEGRAF_MQTT_SENHA" -t 'microclima/irrigacao/#' -v   # ao vivo
./scripts/simular-dispositivo.sh                   # dados de teste
./scripts/backup.sh manual                         # backup fora de hora
```
