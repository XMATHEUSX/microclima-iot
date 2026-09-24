# InfluxDB

O InfluxDB 2.7 é configurado inteiramente pelas variáveis `DOCKER_INFLUXDB_INIT_*` do `docker-compose.yml` (org, bucket, retenção e token vindos do `.env`). Os dados ficam no volume `influxdb_data`.

- Bucket padrão: `microclima` (retenção `INFLUX_RETENCAO`, padrão 400 dias).
- Medições e tags: ver [docs/arquitetura.md](../../docs/arquitetura.md#dados-na-nuvem).
- Acesso administrativo: `ssh -L 8086:127.0.0.1:8086 usuario@vps` e abra `http://localhost:8086`.

As variáveis de inicialização só têm efeito na **primeira** subida (volume vazio). Para recomeçar do zero: `docker compose down && docker volume rm microclima_influxdb_data microclima_influxdb_config`.
