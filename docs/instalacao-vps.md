# Instalação na VPS (Hetzner)

Testado com Docker Engine + Compose v2. Uma VPS pequena (2 vCPU, 2–4 GB de RAM, ex.: CX22) é suficiente.

## 1. DNS e firewall

Crie dois registros **A** apontando para o IP da VPS:

| Nome | Uso |
|---|---|
| `grafana.seudominio.com.br` | Grafana via HTTPS |
| `mqtt.seudominio.com.br` | broker MQTT (porta 8883) |

Libere no firewall da Hetzner (Cloud Console → Firewalls) e/ou `ufw`:

| Porta | Motivo |
|---|---|
| 22/tcp | SSH (de preferência só do seu IP) |
| 80/tcp | emissão/renovação dos certificados (Let's Encrypt) |
| 443/tcp | Grafana |
| 8883/tcp | MQTT com TLS |

**Não** libere 1883, 3000 ou 8086: estão presas à rede interna do Docker ou a `127.0.0.1`.

> Atenção: o Docker insere regras próprias no iptables e pode ignorar o `ufw` em portas publicadas. Por isso o compose só publica em `0.0.0.0` as portas 80, 443 e 8883; as demais usam `127.0.0.1:`. Prefira o firewall da Hetzner, que fica fora da VPS.

## 2. Configuração

```bash
git clone <repo> /opt/microclima-iot
cd /opt/microclima-iot/infraestrutura
cp .env.example .env
nano .env        # domínios, e-mail, senhas e token (openssl rand -base64 32)
```

Se mudar o nome de usuário do dispositivo (`MQTT_DISPOSITIVO_USUARIO`), altere também `mosquitto/acl`.

## 3. Subir os serviços

```bash
./scripts/criar-usuarios-mqtt.sh      # gera mosquitto/passwd com hash
docker compose up -d caddy            # emite os certificados dos dois domínios
./scripts/copiar-certificados.sh      # copia o certificado do MQTT para o Mosquitto
docker compose up -d                  # mosquitto, influxdb, telegraf, grafana
docker compose ps
```

Agende a cópia do certificado (o Caddy renova sozinho; o Mosquitto precisa receber a cópia):

```bash
sudo crontab -e
# 17 4 * * * /opt/microclima-iot/infraestrutura/scripts/copiar-certificados.sh >> /var/log/microclima-certs.log 2>&1
```

## 4. Verificar

```bash
# logs
docker compose logs -f mosquitto telegraf

# TLS do broker visto de fora
openssl s_client -connect mqtt.seudominio.com.br:8883 -servername mqtt.seudominio.com.br </dev/null | head -20

# dados de teste (sem ESP32)
./scripts/simular-dispositivo.sh
```

Abra `https://grafana.seudominio.com.br`, entre com `GRAFANA_USUARIO`/`GRAFANA_SENHA` e abra **Microclima → Microclima — Irrigação**.

## 5. Configurar o ESP32

Na página local do ESP32 → **Rede e MQTT**:

| Campo | Valor |
|---|---|
| Broker | `mqtt.seudominio.com.br` |
| Porta | `8883` |
| TLS | marcado |
| Usuário / senha | `MQTT_DISPOSITIVO_USUARIO` / `MQTT_DISPOSITIVO_SENHA` |
| device_id | igual ao usuário (recomendado) |

O arquivo `data/ca.pem` gravado no ESP32 (`scripts/baixar-ca.sh`) contém as raízes ISRG X1 e X2 da Let's Encrypt, que validam o certificado do broker e continuam válidas nas renovações.

## Operação

| Tarefa | Comando |
|---|---|
| Atualizar imagens | `docker compose pull && docker compose up -d` |
| Trocar senha MQTT | editar `.env` → `./scripts/criar-usuarios-mqtt.sh` → `docker compose restart mosquitto` |
| Backup do InfluxDB | `docker compose exec influxdb influx backup /var/lib/influxdb2/backup -t $INFLUX_TOKEN` e copiar o volume |
| Acessar o InfluxDB | `ssh -L 8086:127.0.0.1:8086 usuario@vps` e abrir `http://localhost:8086` |
| Retenção | `INFLUX_RETENCAO` no `.env` (vale na criação do bucket; depois altere pela UI) |

## Segurança — limitações conhecidas do MVP

- Telegraf e Grafana usam o **token de administrador** do InfluxDB. Melhoria: criar tokens com escopo (escrita no bucket para o Telegraf, leitura para o Grafana) pela UI do InfluxDB e trocar no `.env`.
- Um único usuário MQTT por dispositivo; para vários dispositivos, use `pattern write microclima/irrigacao/%u/#` na ACL e inclua o usuário no tópico.
- Grafana sem 2FA; mantenha senha forte e considere restringir o acesso por IP no Caddy.
