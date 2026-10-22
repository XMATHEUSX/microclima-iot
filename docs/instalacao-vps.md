# Instalação no servidor pessoal

Os serviços rodam no servidor pessoal (Hetzner, Ubuntu, Docker + Compose v2),
**compartilhado com outros projetos**. Convenções do servidor que este projeto segue:

- cada projeto em `/opt/<nome>`, com `.env` (root, modo 600) fora do Git;
- um **único Caddy compartilhado**, do projeto `gastos-app`, cujo arquivo vivo é
  `/opt/gastos-app/Caddyfile`. Cada projeto publica sua porta HTTP só em
  `172.17.0.1` (gateway da bridge padrão do Docker) e o Caddy faz `reverse_proxy 172.17.0.1:<porta>`;
- backups em `/opt/backups/<nome>`, agendados no crontab do root com uma etiqueta `# <nome>-...`;
- firewall `ufw` liberando apenas o necessário. Portas publicadas pelo Docker em
  `0.0.0.0` **passam por fora do ufw**, por isso só a 8883 é publicada assim.

Os arquivos estão em [`server/`](../server). Nesta instalação:

| Nome | Uso |
|---|---|
| `grafana.ficalscan.online` | Grafana via HTTPS (Caddy compartilhado) |
| `mqtt.ficalscan.online` | broker MQTT, porta 8883 com TLS |

## 1. DNS (Cloudflare)

Dois registros **A** para o IP do servidor, em modo **somente DNS** (nuvem cinza).
Com o proxy da Cloudflare ligado, a porta 8883 não passa e o Mosquitto fica inacessível.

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

## 3. Caddy compartilhado e certificados

Acrescente o conteúdo de `server/Caddyfile` (os dois sites) ao final de
`/opt/gastos-app/Caddyfile` e recarregue sem derrubar os outros sites:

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

O Caddy renova o certificado sozinho (~60 dias); o cron das 04:17 copia a
renovação para o Mosquitto. O backup das 06:40 UTC fica entre os dos outros projetos.

## 5. Verificar

```bash
docker compose logs -f mosquitto telegraf
openssl s_client -connect mqtt.ficalscan.online:8883 -servername mqtt.ficalscan.online </dev/null | head -20
./scripts/simular-dispositivo.sh       # dados de teste, sem ESP32
```

Abra `https://grafana.ficalscan.online`, entre com `GRAFANA_USUARIO`/`GRAFANA_SENHA`
e abra **Microclima → Microclima — Irrigação**.

**Alertas:** quatro regras provisionadas (reservatório baixo, dispositivo offline, vaso seco por 2 h, rega sem resposta) notificam por ntfy. Instale o app ntfy no celular e assine o tópico `MICROCLIMA_NTFY_TOPIC` do `.env`. Enquanto nenhum ESP32 estiver conectado, o alerta de dispositivo offline fica disparado.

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

O arquivo `data/ca.pem` gravado no ESP32 (`firmware/esp32-irrigacao/scripts/baixar-ca.sh`)
contém as raízes ISRG X1 e X2 da Let's Encrypt, que validam o certificado do
broker e continuam válidas nas renovações.

## Operação

| Tarefa | Comando |
|---|---|
| Atualizar arquivos do projeto | no seu computador: `server/scripts/deploy.sh` |
| Atualizar imagens | `docker compose pull && docker compose up -d` |
| Trocar senha MQTT | editar `.env` → `./scripts/criar-usuarios-mqtt.sh` → `docker compose restart mosquitto` |
| Backup fora de hora | `./scripts/backup.sh manual` |
| Restaurar InfluxDB | `docker cp` do `.tar.gz` para o contêiner e `influx restore --full <pasta> -t $INFLUX_TOKEN` |
| Acessar o InfluxDB | `ssh -L 8086:127.0.0.1:8086 microclima-vps` e abrir `http://localhost:8086` |
| Retenção | `INFLUX_RETENCAO` no `.env` (vale na criação do bucket; depois altere pela UI) |

## Segurança — limitações conhecidas do MVP

- Telegraf e Grafana usam o **token de administrador** do InfluxDB. Melhoria: criar tokens com escopo (escrita no bucket para o Telegraf, leitura para o Grafana) pela UI do InfluxDB e trocar no `.env`.
- Um único usuário MQTT por dispositivo; para vários dispositivos, use `pattern write microclima/irrigacao/%u/#` na ACL e inclua o usuário no tópico.
- Grafana sem 2FA; mantenha senha forte e considere restringir o acesso por IP no Caddy.
- Os backups ficam no mesmo servidor; copie um de tempos em tempos para fora: `scp microclima-vps:/opt/backups/microclima/ARQUIVO .`
