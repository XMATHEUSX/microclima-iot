# Teste: primeira conexão do ESP32 real com a VPS (MQTT/TLS, fila offline, Grafana)

- **Data:** 2026-10-22
- **Responsável:** Xavier
- **Issue:** critérios de aceite "publicação via MQTT", "recepção no Telegraf", "registro no InfluxDB" e "dados locais reenviados" (handoff, Primeiro MVP itens 5–8)
- **Commit testado:** `aebe90a` + alterações desta sessão (semente de rede via `secrets.ini`, sondagem do BH1750)
- **Ambiente:** ESP32 DevKit (ESP32-D0WD-V3, conversor CH343) ligado só por USB, **sem sensores, sem RTC, sem bombas**; VPS `/opt/microclima` com Mosquitto 2.0, Telegraf 1.32, InfluxDB 2.7, Grafana 11.4

## Objetivo

Validar, antes da chegada dos periféricos, tudo o que não depende deles: boot seguro com periféricos ausentes, Wi-Fi, TLS contra o broker da VPS com o `ca.pem` gravado no LittleFS, autenticação, chegada dos tópicos ao InfluxDB pelo Telegraf, fila offline entre boots e o alerta de dispositivo offline do Grafana.

## Montagem

Placa no USB do computador. `secrets.ini` com Wi-Fi, `MC_MQTT_HOST=mqtt.ficalscan.online` e `MC_MQTT_USUARIO=esp32-irrigacao-01`. `data/ca.pem` gerado por `scripts/baixar-ca.sh`. Gravação a 115200 bit/s (921600 falhou na verificação do flash com este conversor).

## Passos

1. `pio run -e esp32-1canal -t uploadfs` e `-t upload`.
2. Monitor serial a 115200 durante o boot.
3. `POST /api/rede` em `http://microclima.local` com a senha do MQTT (usuário `admin`).
4. Observar no servidor: log do Mosquitto, contagem por medição no InfluxDB, estado da regra "Dispositivo offline" no Grafana.

## Resultado esperado

Wi-Fi conecta; sem senha MQTT o broker recusa com código 5 (prova que o TLS passou); com a senha, `[mqtt] conectado`; os tópicos `umidade`, `reservatorio`, `autonomia`, `ambiente`, `eventos` e `estado` aparecem no InfluxDB com `device_id=esp32-irrigacao-01`; o que foi gerado antes da conexão chega pela fila offline; o alerta de offline volta a Normal.

## Resultado obtido

Aprovado em todos os pontos.

```text
[microclima] firmware 0.1.0, 1 vaso(s)
[rede] configuracao inicial gravada a partir do secrets.ini
[relogio] RTC DS3231 nao encontrado; aguardando NTP
[wifi] conectando a 'XAVIER'
[fila] cabeca=1 cauda=1 desloc=0 pendente=0 B descartes=0
[microclima] boot #1 pronto
[wifi] conectado, IP 192.168.2.107 (http://microclima.local)
[mqtt] iniciando conexao com mqtts://mqtt.ficalscan.online:8883
[mqtt] conexao recusada (codigo 5): verifique usuario/senha/ACL     <- TLS ok, falta a senha
...
[fila] cabeca=1 cauda=1 desloc=0 pendente=1143 B descartes=0        <- boot #2: fila guardou o boot #1
...
[mqtt] conectado                                                     <- após gravar a senha pela API
```

Servidor:

```text
New client connected from 177.137.62.221:8464 as esp32-irrigacao-01 (p2, c1, k30, u'esp32-irrigacao-01')
InfluxDB (10 min): ambiente 6, autonomia 6, estado 5, eventos 4, reservatorio 6, umidade 6
Grafana: "Dispositivo offline ou sem reportar há 15 minutos" => Normal
```

## Limitações, erros e soluções

- Sem sensores, `umidade` chega com `sensor_ok=false` e sem o campo `umidade`; `ambiente` chega com `sht31_ok=false` e `bh1750_ok=false`. Correto por projeto.
- O core do ESP32 registrava `i2cRead returned Error 263` a cada leitura do BH1750 ausente. Corrigido sondando o endereço antes do `requestFrom`.
- O core registrava `/littlefs/fila/... does not exist` em cada consulta da fila a arquivos ainda inexistentes. Corrigido testando `LittleFS.exists` antes de abrir.
- Fica para a bancada com periféricos: leitura válida de sensor, boia, bombas, RTC e o teste de queda de internet com a fila reenviando dados com horário do RTC.
