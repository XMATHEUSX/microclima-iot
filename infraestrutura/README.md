# Infraestrutura — VPS Hetzner

Stack em Docker Compose: **Mosquitto → Telegraf → InfluxDB → Grafana**.

## Subir pela primeira vez

```bash
# 1. Variáveis de ambiente
cp .env.example .env
nano .env                     # troque todas as senhas e o token

# 2. Usuários e certificados do Mosquitto
cd mosquitto && cat README.md  # siga os passos e volte
cd ..

# 3. Subir
docker compose up -d
docker compose logs -f telegraf   # deve conectar no broker e no InfluxDB
```

## Portas

| Serviço | Porta | Exposição |
|---------|-------|-----------|
| Mosquitto | 8883 | Pública (TLS). Libere no firewall da Hetzner. |
| Grafana | 3000 | Só localhost. Coloque um reverse proxy com HTTPS na frente. |
| InfluxDB | 8086 | Só rede interna. Acesse por túnel SSH se precisar. |

## Reverse proxy para o Grafana (Caddy)

```caddyfile
grafana.seu-dominio.com {
    reverse_proxy 127.0.0.1:3000
}
```

## Alertas sugeridos no Grafana

- Dispositivo offline: sem dados em `estado` há mais de 5 min.
- Reservatório baixo: `nivel == "baixo"`.
- Autonomia crítica: `dias_restantes < 2`.
- Sensor com erro: evento `erro_sensor`.

## Verificar o fluxo

```bash
# Publicar uma mensagem de teste como o ESP32
mosquitto_pub -h SEU_DOMINIO -p 8883 --cafile mosquitto/certs/ca.crt \
  -u esp32 -P 'senha' -t microclima/irrigacao/vaso1/umidade \
  -m "{\"ts\": $(date +%s), \"vaso\": 1, \"umidade\": 42.0, \"adc\": 2200, \"estado\": \"medindo\"}"
```

O ponto deve aparecer no painel "Umidade do solo" em até 20 s.
