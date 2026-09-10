# Handoff — Projeto Microclima IoT

## Objetivo

Criar um sistema de irrigação automática para quatro vasos, permitindo que o usuário mantenha as plantas regadas durante viagens, trabalho ou outros períodos de ausência.

O sistema deve:

* Medir a umidade individual de cada vaso.
* Acionar somente a bomba do vaso que precisar de água.
* Bloquear as bombas quando o reservatório estiver com nível baixo.
* Permitir configurar limites diferentes para cada vaso.
* Estimar quantos dias a água restante deve durar.
* Enviar dados para uma VPS na Hetzner.
* Exibir histórico e alertas no Grafana.
* Continuar irrigando mesmo quando a internet ou a VPS estiver indisponível.

A cortina automatizada, sensor de luminosidade, painel solar e reposição automática de água ficam como evoluções futuras, fora do MVP.

## Arquitetura

```text
Sensores de solo + boia
          ↓
       ESP32
          ↓ Wi-Fi / MQTT com TLS
VPS Hetzner
          ↓
Mosquitto → Telegraf → InfluxDB → Grafana
```

## Controle local no ESP32

O ESP32 será responsável por:

* Ler quatro sensores capacitivos de umidade do solo.
* Ler a boia do reservatório.
* Controlar quatro bombas por módulos de acionamento.
* Aplicar os limites individuais de cada vaso.
* Executar a rega em pulsos.
* Aguardar a distribuição da água antes de medir novamente.
* Impedir acionamento com nível baixo.
* Calcular a estimativa de autonomia da água.
* Armazenar configurações na NVS.
* Armazenar registros temporários no LittleFS.
* Usar RTC para registrar horários mesmo sem internet.
* Reenviar dados quando a conexão retornar.

## Configuração

Criar uma página web local no ESP32 para permitir:

* Configurar limite mínimo de umidade de cada vaso.
* Configurar limite de recuperação após a rega.
* Configurar tempo máximo de acionamento da bomba.
* Informar o volume inicial do reservatório.
* Registrar reposições de água.
* Visualizar o estado atual dos vasos.
* Consultar a autonomia estimada.

Os parâmetros devem ser validados e salvos na NVS.

## Estimativa de autonomia

Calibrar cada bomba medindo sua vazão real em mL/s.

A estimativa será:

```text
dias restantes =
água útil restante ÷ consumo médio diário
```

O consumo deve considerar:

* Tempo de acionamento de cada bomba.
* Vazão calibrada da bomba.
* Número de acionamentos.
* Volume inicial informado.
* Reposições registradas pelo usuário.

A boia indica apenas nível normal ou baixo. Ela não mede o volume exato em litros.

## MQTT

O ESP32 será um cliente MQTT e publicará:

```text
microclima/irrigacao/vaso1/umidade
microclima/irrigacao/vaso2/umidade
microclima/irrigacao/vaso3/umidade
microclima/irrigacao/vaso4/umidade
microclima/irrigacao/reservatorio
microclima/irrigacao/autonomia
microclima/irrigacao/eventos
microclima/irrigacao/estado
```

O Mosquitto ficará na VPS da Hetzner e funcionará como broker MQTT.

O ESP32 não deve depender de uma resposta do broker para decidir se deve regar.

## Stack da VPS

Executar em contêineres:

* Mosquitto: broker MQTT.
* Telegraf: coleta mensagens MQTT.
* InfluxDB: armazenamento das séries temporais.
* Grafana: gráficos, histórico e alertas.

O Grafana será somente para monitoramento. Ele não acionará diretamente as bombas.

## Funcionamento durante falhas

Se a internet cair:

* O ESP32 continua lendo os sensores.
* A irrigação continua funcionando.
* As configurações continuam disponíveis na NVS.
* Os eventos são armazenados localmente no LittleFS.
* Os dados são reenviados quando a conexão retornar.
* O Grafana fica temporariamente sem dados novos.

Se faltar energia, o sistema para no MVP. Alimentação solar com bateria é uma evolução futura.

## Primeiro MVP

1. Um sensor de solo e uma bomba funcionando.
2. Configuração do limite pela página web.
3. Salvamento da configuração na NVS.
4. Bloqueio da bomba pela boia.
5. Publicação de dados via MQTT.
6. Recepção no Telegraf.
7. Registro no InfluxDB.
8. Visualização no Grafana.
9. Teste de queda de internet.
10. Depois, replicação para os quatro vasos.

## Critérios de sucesso

* Somente a bomba correspondente ao vaso é acionada.
* Cada vaso usa limites próprios.
* A bomba não funciona com nível baixo.
* A configuração permanece após reiniciar o ESP32.
* O controle continua sem internet.
* Os dados armazenados localmente são reenviados.
* O Grafana mostra umidade, acionamentos, falhas e autonomia estimada.
* A previsão de consumo é comparada com o volume medido.

## Fora do escopo inicial

* Cortina automatizada.
* Sensor BH1750.
* Painel solar e bateria.
* Reposição automática de água.
* Aplicativo mobile.
* Controle remoto direto pelo Grafana.
* MicroSD.
* Uso obrigatório de Node-RED.

## Tecnologias sugeridas

* ESP32.
* Arduino framework ou PlatformIO.
* MQTT com TLS.
* Mosquitto.
* Telegraf.
* InfluxDB.
* Grafana.
* NVS.
* LittleFS.
* RTC DS3231.
* Docker Compose na VPS Hetzner.
