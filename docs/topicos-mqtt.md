# Tópicos MQTT

Contrato de dados entre o ESP32 e a nuvem: tópicos, QoS, retenção, formato JSON de cada mensagem e o catálogo de eventos.

**Nesta página:** [Tópicos](#tópicos) · [Campos comuns](#campos-comuns) · [umidade](#vasonumidade) · [reservatorio](#reservatorionivel) · [autonomia](#autonomia) · [ambiente](#ambiente) · [eventos](#eventos) · [estado](#estado-retido) · [config](#config-retido) · [Comando remoto](#comando-remoto-comandoconfig-e-comandoresposta) · [Rega manual](#rega-manual-comandoregar) · [Observar ao vivo](#como-observar-ao-vivo)

## Tópicos

Prefixo: `microclima/irrigacao`. O ESP32 publica telemetria e eventos e assina **dois tópicos**: `comando/config`, por onde chegam alterações de parâmetros ([comando remoto](#comando-remoto-comandoconfig-e-comandoresposta)), e `comando/regar`, que pede um pulso de rega em um vaso ([rega manual](#rega-manual-comandoregar)). O pedido de rega não liga a bomba por conta própria: ele só leva o número do vaso, e o firmware decide se aceita, pelas mesmas proteções da rega automática e mais algumas. Não existe tópico que ligue uma bomba por um tempo escolhido de fora, nem que a mantenha ligada. Com o firmware compilado com `MC_COMANDO_REMOTO=0`, ele não assina nada.

```mermaid
flowchart LR
    P["microclima/irrigacao/"] --> V1["vaso/1/umidade"]
    P --> V2["vaso/2/umidade"]
    P --> V3["vaso/3/umidade"]
    P --> V4["vaso/4/umidade"]
    P --> R["reservatorio/nivel"]
    P --> A["autonomia"]
    P --> AM["ambiente"]
    P --> EV["eventos"]
    P --> ES["estado 📌 retido · LWT"]
    P --> CF["config 📌 retido"]
    OP(["operador / app"]) -- "comando/config<br/>comando/regar" --> P
    P --> RS["comando/resposta"]
    V1 & V2 & V3 & V4 & R & A & AM & EV --> F["passam pela fila offline<br/>→ InfluxDB"]
    ES & CF --> D["publicação direta<br/>estado → InfluxDB · config só consulta"]
    style F fill:#e9f7ef
    RS --> OP
    style D fill:#e8f0fe
    style OP fill:#fff4e5,stroke:#f49d1a
```

| Tópico | QoS | Retido | Via fila offline | Quando |
|---|---|---|---|---|
| `vaso/<1..4>/umidade` | 1 | não | sim | a cada `intervalo_telemetria_s` (online) ou `intervalo_offline_s` (offline) |
| `reservatorio/nivel` | 1 | não | sim | idem |
| `autonomia` | 1 | não | sim | idem |
| `ambiente` | 1 | não | sim | idem |
| `eventos` | 1 | não | sim | a cada evento |
| `estado` | 1 | **sim** | não | a cada `intervalo_telemetria_s` com MQTT conectado; LWT na queda |
| `config` | 1 | **sim** | não | na conexão e a cada alteração |
| `comando/config` | 1 | **não** | não | publicado pelo operador ou pelo app; assinado pelo ESP32 |
| `comando/regar` | 1 | **não** | não | publicado pelo app; assinado pelo ESP32 |
| `comando/resposta` | 1 | não | não | uma resposta por comando recebido |

## Campos comuns

Presentes em todos os tópicos que passam pela fila:

| Campo | Tipo | Descrição |
|---|---|---|
| `device_id` | texto | identificador do ESP32 (configurável na página) |
| `msg_id` | texto | `<boot>-<sequência>`, único por dispositivo |
| `timestamp` | texto | ISO 8601 UTC com milissegundos |
| `ts_ms` | inteiro | mesmo instante em ms desde 1970 — usado pelo Telegraf como horário do ponto |

## `vaso/<n>/umidade`

```json
{
  "device_id": "esp32-irrigacao-01",
  "msg_id": "12-3456",
  "timestamp": "2026-09-23T15:30:00.000Z",
  "ts_ms": 1790177400000,
  "vaso_id": 1,
  "umidade": 42.7,
  "leitura_mv": 1893,
  "sensor_ok": true,
  "limite_seco": 35,
  "limite_retorno": 55,
  "habilitado": true,
  "bomba_ligada": false,
  "boia": "normal",
  "estado": "ocioso"
}
```

`umidade` é omitido quando `sensor_ok` é `false`. `estado`: `ocioso`, `pendente`, `regando`, `estabilizando`, `falha`, `desabilitado` (ver [arquitetura.md](arquitetura.md#estados-de-cada-vaso)).

## `reservatorio/nivel`

```json
{"device_id":"esp32-irrigacao-01","msg_id":"12-3457","timestamp":"...","ts_ms":1790177400000,"boia":"normal","nivel_baixo":false}
```

## `autonomia`

```json
{
  "device_id": "esp32-irrigacao-01", "msg_id": "12-3458", "timestamp": "...", "ts_ms": 1790177400000,
  "disponivel": true,
  "dias_restantes": 10.5,
  "agua_util_ml": 3725,
  "consumo_medio_diario_ml": 310.2,
  "consumo_hoje_ml": 75.5,
  "dias_historico": 3,
  "acionamentos_sem_vazao": 0,
  "motivo": "estimativa"
}
```

| Situação | `disponivel` | `dias_restantes` | `motivo` |
|---|---|---|---|
| Estimativa válida | `true` | número | `"estimativa"` |
| Vazão não calibrada, volume não informado, histórico curto ou nenhum consumo | `false` | ausente | `"dados insuficientes: ..."` |
| Boia baixa | `true` | `0` | `"reservatorio em nivel baixo"` |

## `ambiente`

```json
{
  "device_id": "esp32-irrigacao-01",
  "msg_id": "12-3459",
  "timestamp": "2026-09-23T15:30:00.000Z",
  "ts_ms": 1790177400000,
  "temperatura": 24.3,
  "umidade_ar": 58.2,
  "luminosidade": 450.0,
  "sht31_ok": true,
  "bh1750_ok": true
}
```

Se o SHT31 estiver ausente ou falhar (sem ACK ou CRC errado), `temperatura` e `umidade_ar` são **omitidos** e `sht31_ok` é `false`. Se o BH1750 estiver ausente ou falhar, `luminosidade` é omitido e `bh1750_ok` é `false`. É a mesma convenção de `umidade` em `vaso/<n>/umidade`. Os sensores ambientais são lidos pela tarefa de rede a cada 10 s, nunca pela tarefa de controle: o barramento I²C é compartilhado com o RTC e uma falha nele não pode atrasar o desligamento de uma bomba. A rega não depende desses valores.

## `eventos`

```json
{
  "device_id": "esp32-irrigacao-01",
  "msg_id": "12-3460",
  "vaso_id": 1,
  "timestamp": "2026-09-23T15:31:00.000Z",
  "ts_ms": 1790177460000,
  "evento": "bomba_acionada",
  "duracao_ms": 3000,
  "vazao_ml_s": 8.5,
  "consumo_estimado_ml": 25.5,
  "umidade": 33.1
}
```

| `evento` | `vaso_id` | Campos extras | Significado |
|---|---|---|---|
| `bomba_acionada` | sim | `duracao_ms`, `vazao_ml_s`, `consumo_estimado_ml`, `umidade` (no início) | pulso concluído |
| `bomba_interrompida` | sim | idem | pulso cortado (boia, sensor, vaso desabilitado) |
| `ciclo_iniciado` | sim | `umidade` | umidade caiu abaixo do limite seco |
| `ciclo_concluido` | sim | `umidade`, `pulsos` | voltou ao limite de recuperação |
| `falha_sem_resposta` | sim | `umidade`, `pulsos` | pulsos máximos sem recuperar; vaso bloqueado |
| `falha_liberada` | sim | `umidade` | fim da pausa após falha |
| `sensor_falha` / `sensor_recuperado` | sim | `umidade` | leitura fora da faixa elétrica válida |
| `boia_baixa` / `boia_normal` | — | — | mudança confirmada da boia |
| `teste_bomba` | sim | `duracao_ms`, `vazao_ml_s`, `consumo_estimado_ml` | acionamento manual (calibração) |
| `rega_manual` | sim | `duracao_ms`, `vazao_ml_s`, `consumo_estimado_ml`, `umidade` (no início) | pulso único pedido por `comando/regar`; entra na conta da autonomia |
| `volume_informado` / `reposicao_agua` | — | `volume_ml` | informado pela página |
| `config_alterada` | — | — | parâmetros gravados na NVS pela página local |
| `config_alterada_remota` | — | — | parâmetros gravados na NVS por comando MQTT (`comando/config`) |
| `inicializacao` | — | — | boot |
| `mqtt_reconectado` | — | — | nova conexão após queda |

`consumo_estimado_ml` é omitido se a vazão da bomba ainda não foi calibrada.

## `estado` (retido)

```json
{
  "device_id": "esp32-irrigacao-01", "timestamp": "...", "online": true, "firmware": "0.1.0",
  "boot": 12, "uptime_s": 3600, "rssi": -61, "ip": "192.168.0.50",
  "fila_bytes": 0, "fila_descartes": 0, "rtc_presente": true, "ntp_sincronizado": true,
  "boia": "normal", "bomba_ativa": 0, "num_vasos": 4, "comando_remoto": true, "rega_manual": true, "heap_livre": 181000
}
```

*Last Will* (publicada pelo broker quando a conexão cai sem aviso): `{"device_id":"esp32-irrigacao-01","online":false}`. Por ser retida, um assinante novo sabe na hora se o dispositivo está online; o alerta "Dispositivo offline" do Grafana usa esse campo.

```mermaid
sequenceDiagram
    participant E as ESP32
    participant B as Broker
    participant G as Grafana
    E->>B: CONNECT com Last Will (estado: online=false, retido)
    E->>B: PUBLISH estado online=true (retido)
    B-->>G: online
    Note over E,B: cabo de energia puxado: sem DISCONNECT
    B->>B: keep alive expira
    B-->>G: publica o Last Will: online=false
    G->>G: alerta "Dispositivo offline" após 15 min sem reportar
```

## `config` (retido)

Espelho da configuração atual (sem senhas), para consulta com `mosquitto_sub`. Não é gravado no InfluxDB e **não** é lido pelo ESP32. É republicado depois de cada alteração, local ou remota, e é por ele que se confere o resultado de um comando.

## Comando remoto (`comando/config` e `comando/resposta`)

Permite ajustar parâmetros de fora de casa. Existe só quando o firmware é compilado com `-DMC_COMANDO_REMOTO=1` (padrão do `platformio.ini`); o campo `comando_remoto` do tópico `estado` informa se está ativo.

```mermaid
sequenceDiagram
    autonumber
    participant O as Operador (config-remota.sh)
    participant B as Mosquitto
    participant E as ESP32
    O->>B: SUBSCRIBE comando/resposta
    O->>B: PUBLISH comando/config {cmd_id, vasos, global}
    B->>E: entrega (o ESP32 só recebe se estiver conectado)
    E->>E: campos permitidos? valores válidos?
    alt tudo certo
        E->>E: grava na NVS e aplica
        E->>B: comando/resposta {cmd_id, ok: true}
        E->>B: config (retido) com os novos valores
        E->>B: eventos: config_alterada_remota
    else qualquer erro
        E->>B: comando/resposta {cmd_id, ok: false, erros}
        Note over E: nada é gravado
    end
    B->>O: resposta com o mesmo cmd_id
```

Pedido, com o mesmo formato de `POST /api/config` mais o `cmd_id`:

```json
{
  "cmd_id": "cfg-1794503058-17",
  "vasos": [{"vaso_id": 2, "limite_seco": 30, "limite_retorno": 50}],
  "global": {"pulso_ms": 2500}
}
```

Resposta:

```json
{"device_id": "esp32-irrigacao-01", "cmd_id": "cfg-1794503058-17", "ok": true,
 "erros": [], "vasos_alterados": [2], "global_alterado": true, "timestamp": "2026-11-12T22:10:00.000Z"}
```

| O que pode ser alterado | Campos |
|---|---|
| Por vaso (`vaso_id` obrigatório) | `limite_seco`, `limite_retorno`, `tempo_maximo_bomba_ms`, `habilitado` |
| Gerais | `pulso_ms`, `estabilizacao_ms`, `max_pulsos_ciclo`, `pausa_falha_ms`, `intervalo_telemetria_s`, `intervalo_offline_s` |

| O que **não** existe neste canal | Motivo |
|---|---|
| Ligar, desligar ou testar bomba | `comando/config` só muda parâmetros; o pedido de rega tem tópico e regras próprios ([rega manual](#rega-manual-comandoregar)) |
| `cal_seco_mv`, `cal_molhado_mv`, `vazao_ml_s`, `reserva_ml` | dependem de medição feita ao lado do equipamento |
| Volume do reservatório e reposição de água | só quem encheu o reservatório sabe o valor |
| Wi-Fi, broker, usuário e senhas | um erro deixaria o dispositivo inalcançável |

Regras do firmware ([`comando_remoto.cpp`](../firmware/esp32-irrigacao/src/mqtt/comando_remoto.cpp)):

- **Tudo ou nada.** Qualquer campo fora da lista, tipo errado ou valor fora da faixa recusa o comando inteiro. Campo desconhecido é recusado, e não ignorado, para que ninguém ache que alterou o que não alterou.
- **Mesma validação da página local** (`validar_vaso` e `validar_global`): nenhum valor remoto passa do teto absoluto de 30 s por acionamento.
- **Segunda barreira:** depois de montar a nova configuração, o firmware compara antes e depois e recusa se calibração, vazão ou reserva mudaram.
- **`cmd_id` obrigatório**, de 1 a 40 caracteres (letras, dígitos, `-` e `_`); volta na resposta.
- **Comando não fica guardado.** A sessão MQTT é limpa e o comando não deve ser retido: enviado com o ESP32 offline, ele se perde. Mensagem com a marca de retida é ignorada, para não ser reaplicada a cada reconexão.
- **Limites:** JSON de até 900 bytes e no mínimo 5 s entre dois comandos aplicados, para não desgastar a NVS.

Na ACL, só o usuário `operador` escreve em `comando/config`; ele lê `comando/resposta`, `config` e `estado`, e mais nada. Envio pelo script, de qualquer computador com internet:

```bash
cd server
export MQTT_DOMINIO=mqtt.ficalscan.online MQTT_OPERADOR_SENHA='...'
./scripts/config-remota.sh estado                               # está online?
./scripts/config-remota.sh ver                                  # configuração atual
./scripts/config-remota.sh vaso 2 limite_seco=30 limite_retorno=50
./scripts/config-remota.sh global pulso_ms=2500
```

## Rega manual (`comando/regar`)

Pede **um pulso** de rega em um vaso, de fora de casa. É o único caminho pela rede até uma bomba, e por isso o pedido carrega o mínimo possível e quem decide é o firmware.

```json
{"cmd_id": "rega-1796830000-4", "vaso_id": 1}
```

Só existem três campos: `cmd_id`, `vaso_id` e, opcionalmente, `device_id`. Qualquer outro, inclusive `duracao_ms`, recusa o pedido. A duração é sempre a de um pulso normal, `min(pulso_ms, tempo_maximo_bomba_ms do vaso, 30 s)`.

```mermaid
sequenceDiagram
    autonumber
    participant A as App (backend)
    participant B as Mosquitto
    participant R as ESP32 · tarefa de rede
    participant C as ESP32 · tarefa de controle
    A->>B: PUBLISH comando/regar {cmd_id, vaso_id}
    B->>R: entrega (só com o ESP32 conectado)
    R->>R: JSON, cmd_id, campos e vaso_id válidos?
    R->>C: fila de comandos: rega manual do vaso N
    C->>C: confere boia, sensor, umidade, bomba e intervalo AGORA
    alt todas as travas liberam
        C->>C: liga a bomba por um pulso (timer de hardware desliga)
        C->>R: aceito, duração
        R->>B: comando/resposta {cmd_id, ok: true, motivo: "ok", duracao_ms}
        C->>B: eventos: rega_manual (ao fim do pulso)
    else alguma trava recusa
        C->>R: motivo
        R->>B: comando/resposta {cmd_id, ok: false, motivo, erros}
    end
```

Resposta, no mesmo tópico `comando/resposta` da configuração remota:

```json
{"device_id": "esp32-irrigacao-01", "cmd_id": "rega-1796830000-4", "ok": false, "comando": "regar",
 "vaso_id": 1, "motivo": "umidade_suficiente", "umidade": 71.4,
 "erros": ["umidade ja esta no limite de retorno ou acima"], "timestamp": "2026-12-06T18:00:00.000Z"}
```

O campo `motivo` é um código fixo, para programas; `erros` traz a frase para pessoas. `ok: true` significa que a bomba **ligou**; o evento `rega_manual` sai quando o pulso termina.

| `motivo` | Recusa quando |
|---|---|
| `mensagem_retida` | a mensagem chegou com a marca de retida (seria repetida a cada reconexão) |
| `mensagem_grande` | o pedido passa de 900 bytes |
| `json_invalido`, `cmd_id_invalido`, `device_id_invalido` | o pedido não tem o formato esperado |
| `campo_nao_permitido` | há qualquer campo além de `cmd_id`, `device_id` e `vaso_id` |
| `vaso_invalido` | `vaso_id` fora de 1 a `num_vasos` |
| `boia_baixa` | o reservatório está em nível baixo |
| `vaso_desabilitado` | o vaso está desabilitado |
| `sensor_invalido` | o sensor do vaso não tem leitura válida |
| `vaso_em_falha` | o vaso está na pausa após rega sem resposta |
| `vaso_em_ciclo` | o vaso está pendente, regando ou estabilizando |
| `bomba_ocupada` | outra bomba está ligada, por rega automática ou teste |
| `umidade_suficiente` | a umidade já está no `limite_retorno` do vaso ou acima |
| `intervalo_minimo` | houve rega manual desse vaso há menos de 10 minutos |
| `comando_em_andamento`, `fila_cheia`, `sem_resposta` | o firmware ainda tratava outro pedido ou não respondeu em 3 s |

Regras do firmware ([`rega_manual.h`](../firmware/esp32-irrigacao/src/irrigation/rega_manual.h), [`controle.cpp`](../firmware/esp32-irrigacao/src/irrigation/controle.cpp) e [`comando_remoto.cpp`](../firmware/esp32-irrigacao/src/mqtt/comando_remoto.cpp)):

- **Quem decide é a tarefa de controle**, no instante em que a bomba ligaria, com a boia e a leitura daquele momento. A tarefa de rede só confere o formato e repassa pela mesma fila do teste de bomba.
- **As travas são uma função pura**, `avaliar_rega_manual`, com um teste unitário para cada motivo de recusa (`pio test -e native`).
- **A duração nunca vem de fora.** Não há campo para ela, e um campo a mais recusa o pedido.
- **Durante o pulso valem as proteções de sempre:** uma bomba por vez, corte imediato se a boia baixar e desligamento do GPIO por temporizador de hardware.
- **O intervalo de 10 minutos é por vaso** e conta a partir de uma rega manual aceita. Ele fica na memória: um reinício do ESP32 zera a contagem.
- **O pedido não fica guardado.** Enviado com o ESP32 offline, ele se perde; não há rega atrasada.
- **A rega automática não muda.** Depois do pulso manual, o vaso segue as regras normais de limite seco e de retorno.

Na ACL, o usuário `app-clima` (backend do app) é quem escreve em `comando/regar`. O `operador` não tem essa permissão.

## Como observar ao vivo

```bash
# na VPS, dentro da rede do Docker, com o usuário somente-leitura
docker compose exec mosquitto mosquitto_sub -h localhost -p 1883 \
  -u telegraf -P '<TELEGRAF_MQTT_SENHA>' -t 'microclima/irrigacao/#' -v
```

**Veja também:** [arquitetura.md](arquitetura.md#dados-na-nuvem) · [funcionamento-offline.md](funcionamento-offline.md) · [../server/telegraf/telegraf.conf](../server/telegraf/telegraf.conf)
