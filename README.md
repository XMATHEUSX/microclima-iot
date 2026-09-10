# Microclima IoT — Irrigação automática de vasos

Sistema de irrigação automática para quatro vasos, pensado para manter as plantas regadas durante viagens, trabalho e outras ausências.

Projeto da disciplina de Internet das Coisas — Engenharia de Computação, UTFPR Pato Branco.

## O que o sistema faz

- Mede a umidade individual de cada vaso com sensores capacitivos de solo.
- Aciona somente a bomba do vaso que precisa de água.
- Bloqueia todas as bombas quando a boia indica nível baixo no reservatório.
- Permite limites diferentes para cada vaso, configurados por uma página web local no ESP32.
- Estima quantos dias a água restante deve durar.
- Envia dados via MQTT com TLS para uma VPS na Hetzner.
- Exibe histórico e alertas no Grafana.
- Continua irrigando mesmo sem internet, guardando os eventos localmente e reenviando depois.

## Arquitetura

```text
Sensores de solo + boia
          ↓
       ESP32  (controle local, NVS, LittleFS, RTC)
          ↓ Wi-Fi / MQTT com TLS
     VPS Hetzner
          ↓
Mosquitto → Telegraf → InfluxDB → Grafana
```

O ESP32 decide sozinho quando regar. A VPS serve apenas para monitoramento e nunca aciona as bombas.

## Estrutura do repositório

```text
microclima-iot/
├── firmware/esp32-irrigacao/   # Código do ESP32 (PlatformIO, Arduino framework)
├── infraestrutura/             # docker-compose da VPS: Mosquitto, Telegraf, InfluxDB, Grafana
├── docs/                       # Arquitetura, tópicos MQTT, calibração, testes, handoff e slides
├── hardware/                   # Diagrama de ligação e lista de componentes
└── README.md
```

## Documentação

| Documento | Conteúdo |
|-----------|----------|
| [docs/handoff.md](docs/handoff.md) | Especificação original do projeto (objetivo, escopo, critérios de sucesso) |
| [docs/arquitetura.md](docs/arquitetura.md) | Arquitetura, fluxo de dados e comportamento em falhas |
| [docs/topicos-mqtt.md](docs/topicos-mqtt.md) | Tópicos MQTT e formato dos payloads |
| [docs/calibracao.md](docs/calibracao.md) | Calibração dos sensores de solo e da vazão das bombas |
| [docs/testes.md](docs/testes.md) | Plano de testes do MVP |
| [docs/apresentacao/](docs/apresentacao/) | Slides do pitch |
| [hardware/diagrama-ligacao.md](hardware/diagrama-ligacao.md) | Pinagem e ligação elétrica |
| [hardware/lista-componentes.md](hardware/lista-componentes.md) | Lista de materiais |

## Como começar

### Firmware

```bash
cd firmware/esp32-irrigacao
cp include/secrets.example.h include/secrets.h   # edite Wi-Fi e MQTT
pio run -t upload
pio device monitor
```

Veja [firmware/esp32-irrigacao/README.md](firmware/esp32-irrigacao/README.md).

### VPS

```bash
cd infraestrutura
cp .env.example .env    # defina senhas e tokens
docker compose up -d
```

Veja [infraestrutura/README.md](infraestrutura/README.md).

## Roteiro do MVP

1. Um sensor de solo e uma bomba funcionando.
2. Configuração do limite pela página web.
3. Salvamento da configuração na NVS.
4. Bloqueio da bomba pela boia.
5. Publicação de dados via MQTT.
6. Recepção no Telegraf.
7. Registro no InfluxDB.
8. Visualização no Grafana.
9. Teste de queda de internet.
10. Replicação para os quatro vasos.

## Fora do escopo inicial

Cortina automatizada, sensor de luminosidade BH1750, painel solar e bateria, reposição automática de água, aplicativo mobile, controle remoto pelo Grafana, MicroSD e Node-RED.
