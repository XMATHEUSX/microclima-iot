# Instalação no servidor pessoal

Como subir Mosquitto, Telegraf, InfluxDB e Grafana no servidor pessoal (Hetzner, Ubuntu, Docker + Compose), que é **compartilhado com outros projetos** e já tem um Caddy fazendo o HTTPS.

**Nesta página:** [Topologia](#topologia) · [1. DNS](#1-dns-cloudflare) · [2. Envio e .env](#2-primeiro-envio-e-env) · [3. Caddy e certificados](#3-caddy-compartilhado-e-certificados) · [4. Subir, firewall e cron](#4-subir-firewall-e-cron) · [5. Verificar](#5-verificar) · [6. ESP32](#6-configurar-o-esp32) · [Operação](#operação) · [Segurança](#segurança--limitações-conhecidas-do-mvp)

## Topologia

```mermaid
flowchart LR
    ESP["ESP32"] -- "mqtts :8883" --> MQ
    NAV["Navegador"] -- "https :443" --> CA
    subgraph srv["Servidor pessoal (Hetzner) · ufw 22/80/443/8883"]
        direction LR
        subgraph caddy["/opt/gastos-app (Caddy compartilhado)"]
            CA["Caddy<br/>certificados Let's Encrypt<br/>grafana.* e mqtt.*"]
        end
        subgraph mc["/opt/microclima (docker compose)"]
            MQ["Mosquitto<br/>0.0.0.0:8883 TLS<br/>1883 só interno"] --> TG["Telegraf"] --> IN["InfluxDB<br/>127.0.0.1:8086"] --> GF["Grafana<br/>172.17.0.1:3000"]
        end
        CA -- "reverse_proxy 172.17.0.1:3000" --> GF
        CA -. "copiar-certificados.sh (cron 04:17)" .-> MQ
        BK["backup.sh (cron 06:40)<br/>/opt/backups/microclima"] -.-> IN
        BK -.-> GF
    end
    GF -- alertas --> NT["ntfy → celular"]
    style CA fill:#fff4e5
```

Convenções do servidor que este projeto segue:

- cada projeto em `/opt/<nome>`, com `.env` (root, modo 600) fora do Git;
- um **único Caddy compartilhado**, do projeto `gastos-app`, cujo arquivo vivo é `/opt/gastos-app/Caddyfile`. Cada projeto publica sua porta HTTP só em `172.17.0.1` (gateway da bridge padrão do Docker) e o Caddy faz `reverse_proxy 172.17.0.1:<porta>`;
- backups em `/opt/backups/<nome>`, agendados no crontab do root com uma etiqueta `# <nome>-...`;
- firewall `ufw` liberando apenas o necessário. Portas publicadas pelo Docker em `0.0.0.0` **passam por fora do ufw**, por isso só a 8883 é publicada assim.

Os arquivos estão em [`server/`](../server). Nesta instalação:

| Nome | Uso |
|---|---|
| `grafana.ficalscan.online` | Grafana via HTTPS (Caddy compartilhado) |
| `mqtt.ficalscan.online` | broker MQTT, porta 8883 com TLS |

## 1. DNS (Cloudflare)

Dois registros **A** para o IP do servidor, em modo **somente DNS** (nuvem cinza). Com o proxy da Cloudflare ligado, a porta 8883 não passa e o Mosquitto fica inacessível.

| Tipo | Nome | Conteúdo | Proxy |
|---|---|---|---|
| A | `grafana` | IP do servidor | desligado |
| A | `mqtt` | IP do servidor | desligado |

## 2. Primeiro envio e `.env`

No seu computador, com um alias `microclima-vps` no `~/.ssh/config`:

```bash
cd server
./scripts/deploy.sh          # envia a pasta para /opt/microclima e para: ainda não há .env
```

No servidor:

```bash
cd /opt/microclima
cp .env.example .env && chmod 600 .env
nano .env                    # senhas e token: openssl rand -base64 32
./scripts/criar-usuarios-mqtt.sh      # gera mosquitto/passwd com hash
```

Se mudar `MQTT_DISPOSITIVO_USUARIO`, altere também `mosquitto/acl`.

O usuário `operador`, usado pela [configuração remota](configuracao.md#configuração-remota-mqtt), só é criado se `MQTT_OPERADOR_SENHA` estiver preenchida no `.env`. Com a senha vazia, ninguém consegue publicar no tópico de comando.

## 3. Caddy compartilhado e certificados

```mermaid
sequenceDiagram
    participant V as Você
    participant C as Caddy compartilhado
    participant L as Let's Encrypt
    participant M as Mosquitto
    V->>C: acrescenta os dois sites ao Caddyfile · caddy validate · caddy reload
    C->>L: emite grafana.* e mqtt.*
    L-->>C: certificados no volume gastos-app_caddy-data
    V->>M: ./scripts/copiar-certificados.sh
    Note over C,M: copia fullchain + chave do nome mqtt.* para mosquitto/certs e envia SIGHUP
    Note over C,M: cron diário 04:17 repete a cópia após cada renovação (~60 dias)
```

Acrescente o conteúdo de `server/Caddyfile` (os dois sites) ao final de `/opt/gastos-app/Caddyfile` e recarregue sem derrubar os outros sites:

```bash
docker exec -w /etc/caddy caddy caddy validate
docker exec -w /etc/caddy caddy caddy reload
```

O Caddy emite os dois certificados em instantes. Entregue o do nome MQTT ao Mosquitto:

```bash
cd /opt/microclima
./scripts/copiar-certificados.sh      # espera o certificado, copia e dá SIGHUP no Mosquitto
```

## 4. Subir, firewall e cron

```bash
docker compose up -d
docker compose ps
ufw allow 8883/tcp comment 'microclima mqtt tls'

crontab -e
# 17 4 * * * /opt/microclima/scripts/copiar-certificados.sh >> /var/log/microclima-certs.log 2>&1 # microclima-certs
# 40 6 * * * /bin/bash /opt/microclima/scripts/backup.sh >/dev/null 2>&1 # microclima-backup
```

O Caddy renova o certificado sozinho (~60 dias); o cron das 04:17 copia a renovação para o Mosquitto. O backup das 06:40 UTC fica entre os dos outros projetos.

## 5. Verificar

```bash
docker compose logs -f mosquitto telegraf
openssl s_client -connect mqtt.ficalscan.online:8883 -servername mqtt.ficalscan.online </dev/null | head -20
./scripts/simular-dispositivo.sh       # dados de teste, sem ESP32
```

Abra `https://grafana.ficalscan.online`, entre com `GRAFANA_USUARIO`/`GRAFANA_SENHA` e abra **Microclima → Microclima — Irrigação**.

### Dashboard provisionado

| Linha | Painéis |
|---|---|
| Resumo | Autonomia estimada · Situação da estimativa · Boia do reservatório · Dispositivo · Fila offline pendente · Falhas no período · Último contato |
| Vasos | Umidade do solo por vaso (relativa à calibração, com o limite de cada um) · Acionamentos por dia · Consumo estimado por dia |
| Reservatório e rede | Água útil estimada · Sinal Wi-Fi do ESP32 |
| Ambiente | Temperatura e umidade do ar · Luminosidade |
| Eventos | Tabela de eventos recentes (acionamentos, falhas, reconexões) |

### Alertas (ntfy)

| Regra | Dispara quando |
|---|---|
| Reservatório em nível baixo | `nivel_baixo = true` |
| Dispositivo offline ou sem reportar há 15 minutos | `online = false` (Last Will) ou sem `estado` por 15 min |
| Vaso seco por 2 horas sem recuperar | umidade abaixo de `limite_seco` por 2 h |
| Rega sem resposta (vaso bloqueado em falha) | evento `falha_sem_resposta` |

Instale o app ntfy no celular e assine o tópico `MICROCLIMA_NTFY_TOPIC` do `.env`. Enquanto nenhum ESP32 estiver conectado, o alerta de dispositivo offline fica disparado.

## 6. Configurar o ESP32

Atalho: `firmware/esp32-irrigacao/secrets.ini` (copiado de `secrets.ini.example`, fora do Git) grava Wi-Fi, broker e usuário na primeira gravação; aí só falta a senha do MQTT.

Na página local do ESP32 → **Rede e MQTT**:

| Campo | Valor |
|---|---|
| Broker | `mqtt.ficalscan.online` |
| Porta | `8883` |
| TLS | marcado |
| Usuário / senha | `MQTT_DISPOSITIVO_USUARIO` / `MQTT_DISPOSITIVO_SENHA` |
| device_id | igual ao usuário (recomendado) |

O arquivo `data/ca.pem` gravado no ESP32 (`firmware/esp32-irrigacao/scripts/baixar-ca.sh`) contém as raízes ISRG X1 e X2 da Let's Encrypt, que validam o certificado do broker e continuam válidas nas renovações.

## Operação

| Tarefa | Comando |
|---|---|
| Atualizar arquivos do projeto | no seu computador: `server/scripts/deploy.sh` |
| Atualizar imagens | `docker compose pull && docker compose up -d` |
| Trocar senha MQTT | editar `.env` → `./scripts/criar-usuarios-mqtt.sh` → `docker compose restart mosquitto` |
| Ligar a configuração remota | preencher `MQTT_OPERADOR_SENHA` no `.env` → `./scripts/criar-usuarios-mqtt.sh` → `docker compose kill -s HUP mosquitto` (relê `passwd` e `acl`) |
| Desligar a configuração remota | esvaziar `MQTT_OPERADOR_SENHA` e repetir os dois comandos acima |
| Alterar limites de fora de casa | no seu computador: `server/scripts/config-remota.sh vaso 2 limite_seco=30` |
| Backup fora de hora | `./scripts/backup.sh manual` |
| Restaurar InfluxDB | `docker cp` do `.tar.gz` para o contêiner e `influx restore --full <pasta> -t $INFLUX_TOKEN` |
| Acessar o InfluxDB | `ssh -L 8086:127.0.0.1:8086 microclima-vps` e abrir `http://localhost:8086` |
| Retenção | `INFLUX_RETENCAO` no `.env` (vale na criação do bucket; depois altere pela UI) |

## Segurança — limitações conhecidas do MVP

| Situação atual | Risco | Melhoria |
|---|---|---|
| Telegraf e Grafana usam o token de administrador do InfluxDB | um vazamento dá acesso total ao banco | tokens com escopo (escrita para o Telegraf, leitura para o Grafana) pela UI do InfluxDB |
| Um único usuário MQTT por dispositivo | não escala para vários ESP32 | `pattern write microclima/irrigacao/%u/#` na ACL e usuário no tópico |
| Senha do `operador` permite alterar limites e tempos de rega | quem a obtiver pode desabilitar vasos ou mudar limites, dentro das faixas da validação; não liga bomba nem altera calibração ou rede | senha longa e exclusiva; deixar `MQTT_OPERADOR_SENHA` vazia quando não estiver viajando; conferir o evento `config_alterada_remota` no Grafana |
| Grafana sem 2FA | força bruta na senha | senha forte; restringir por IP no Caddy |
| Backups no mesmo servidor | perda do servidor perde os backups | copiar de tempos em tempos: `scp microclima-vps:/opt/backups/microclima/ARQUIVO .` |

O que já está correto: TLS obrigatório no 8883, 1883 só na rede interna do Docker, ACL com menor privilégio validada em [../evidencias/2026-10-22-validacao-acl-mosquitto.md](../evidencias/2026-10-22-validacao-acl-mosquitto.md), InfluxDB só em `127.0.0.1`, segredos fora do Git.

**Veja também:** [../server/README.md](../server/README.md) · [topicos-mqtt.md](topicos-mqtt.md) · [testes.md](testes.md#2-integração-da-nuvem-sem-esp32)
