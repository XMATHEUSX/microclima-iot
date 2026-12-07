# Configuração

Como colocar o ESP32 na rede, o que cada parâmetro faz, como a validação funciona e como usar a API por scripts.

**Nesta página:** [Primeiro acesso](#primeiro-acesso) · [Parâmetros por vaso](#parâmetros-por-vaso) · [Parâmetros gerais](#parâmetros-gerais) · [Validação](#validação) · [Reservatório e autonomia](#reservatório-e-autonomia) · [API](#api-para-scripts) · [Configuração remota](#configuração-remota-mqtt) · [Atualização do firmware](#atualização-do-firmware-ota) · [Onde fica gravado](#onde-cada-coisa-fica-gravada)

## Primeiro acesso

```mermaid
flowchart TD
    A["gravar firmware + página<br/>pio run -t uploadfs / -t upload"] --> B{"secrets.ini<br/>preenchido?"}
    B -- sim --> C["ESP32 entra no seu Wi-Fi<br/>http://microclima.local"]
    B -- não --> D["ESP32 abre a rede<br/>microclima-XXXX"] --> E["conectar e abrir<br/>http://192.168.4.1"]
    C --> F["Rede e MQTT:<br/>senha do MQTT e nova senha da página"]
    E --> F2["Rede e MQTT:<br/>Wi-Fi, broker, usuário/senha MQTT,<br/>nova senha da página"] --> G["salvar reinicia o ESP32"] --> C
    F --> H["Vasos: limites, calibração, vazão<br/>Reservatório: informar volume"]
    C -. "Wi-Fi fora por 3 min" .-> D
```

1. Grave firmware e página (ver [firmware/esp32-irrigacao/README.md](../firmware/esp32-irrigacao/README.md)).
2. Sem Wi-Fi configurado, o ESP32 abre a rede **`microclima-XXXX`** (senha definida em `MC_AP_SENHA` no `platformio.ini`, padrão `microclima123`).
3. Conecte-se e abra `http://192.168.4.1`. A página abre e mostra o estado **sem senha**; ao salvar qualquer alteração a própria página pede a senha do usuário **`admin`** (inicial: `MC_ADMIN_SENHA_PADRAO`, padrão `microclima`) e a guarda enquanto a aba estiver aberta.
4. Em **Rede e MQTT**, preencha Wi-Fi, broker, usuário/senha MQTT e **troque a senha da página** (mínimo 8 caracteres). Salvar reinicia o ESP32.
5. Depois disso, acesse por `http://microclima.local` ou pelo IP mostrado no monitor serial.

Se o Wi-Fi ficar mais de 3 minutos fora, o ponto de acesso reabre automaticamente (a irrigação segue normal) para permitir corrigir a senha.

> A página usa HTTP com autenticação Basic dentro da rede local. Não exponha a porta 80 do ESP32 para a internet.

### Seções da página

| Seção | O que mostra e permite |
|---|---|
| Reservatório e autonomia | boia, água útil, dias restantes ou o motivo de "dados insuficientes"; informar volume e registrar reposição |
| Ambiente | temperatura, umidade do ar e luminosidade (quando os sensores I²C existem) |
| Vasos | umidade e estado de cada vaso; habilitar, limites, tempo máximo, calibração do sensor, teste de bomba e vazão |
| Parâmetros gerais | pulso, estabilização, pulsos por ciclo, pausa após falha, intervalos de telemetria, reserva da boia |
| Rede e MQTT | Wi-Fi, broker, porta, TLS, usuário, `device_id` |
| Senha da página | troca da senha do usuário `admin` |

## Parâmetros por vaso

| Campo | Padrão | Faixa aceita | Efeito |
|---|---|---|---|
| `habilitado` | `true` | — | vaso desabilitado nunca é regado |
| `limite_seco` | 35 % | 0–95 | abaixo disso inicia um ciclo de rega |
| `limite_retorno` | 55 % | ≥ `limite_seco` + 5, ≤ 100 | ciclo termina quando a umidade chega aqui |
| `tempo_maximo_bomba_ms` | 5000 | 500–30000 | teto de cada acionamento **deste** vaso |
| `vazao_ml_s` | 0 | 0–100 | vazão calibrada; 0 = não calibrada (autonomia indisponível) |
| `cal_seco_mv` | 2600 | ≤ 3300 | leitura do sensor no ponto seco |
| `cal_molhado_mv` | 1100 | ≤ `cal_seco_mv` − 200 | leitura no ponto molhado |

Os valores padrão são pontos de partida. A escala de umidade só tem significado **depois da calibração** ([calibracao.md](calibracao.md)), e os limites ideais dependem da planta e do substrato — ajuste observando o gráfico no Grafana por alguns dias.

```mermaid
---
config:
  xyChart:
    width: 700
    height: 260
---
xychart-beta
    title "Histerese: um ciclo de rega com limite_seco 35 e limite_retorno 55"
    x-axis "tempo (min)" [0, 5, 10, 15, 20, 25, 30, 35, 40]
    y-axis "umidade (%)" 20 --> 70
    line "umidade" [40, 37, 34, 44, 50, 57, 56, 55, 54]
    line "limite_seco" [35, 35, 35, 35, 35, 35, 35, 35, 35]
    line "limite_retorno" [55, 55, 55, 55, 55, 55, 55, 55, 55]
```

A umidade cruza `limite_seco` em 10 min (ciclo inicia), sobe em pulsos com espera de estabilização entre eles e o ciclo termina ao cruzar `limite_retorno`. A faixa entre os dois limites evita liga-desliga.

## Parâmetros gerais

| Campo | Padrão | Faixa | Efeito |
|---|---|---|---|
| `pulso_ms` | 3000 | 200–30000 | duração nominal de cada pulso (limitada por `tempo_maximo_bomba_ms` do vaso) |
| `estabilizacao_ms` | 60000 | 10 s – 1 h | espera após o pulso antes de medir de novo |
| `max_pulsos_ciclo` | 5 | 1–20 | pulsos sem recuperar a umidade até declarar falha |
| `pausa_falha_ms` | 6 h | 1 min – 7 dias | tempo de bloqueio do vaso após falha |
| `intervalo_telemetria_s` | 60 | 10–3600 | envio com MQTT conectado |
| `intervalo_offline_s` | 600 | 60–3600 | gravação de leituras na fila quando offline |
| `reserva_ml` | 300 | 0–50000 | água abaixo da boia, considerada inutilizável |

Volume máximo de um ciclo por vaso ≈ `max_pulsos_ciclo × min(pulso_ms, tempo_maximo_bomba_ms) × vazão`. Com os padrões e 8,5 mL/s: 5 × 3 s × 8,5 = **127,5 mL**. Confira se o vaso comporta isso sem vazar.

## Validação

```mermaid
flowchart LR
    P["página valida<br/>no navegador"] -- "erro ao lado do vaso" --> U["usuário corrige"]
    P -- ok --> F["POST /api/config"] --> V["firmware valida de novo<br/>storage/validacao.h"]
    V -- "qualquer campo inválido" --> R["400 com a lista de erros<br/>nada é gravado"]
    V -- ok --> N[("NVS")] --> E["evento config_alterada<br/>tópico config republicado"]
    N -. "boot: blob de versão diferente<br/>ou fora da faixa" .-> D["padrões"]
```

- A página valida cada campo no navegador e mostra o erro ao lado do vaso.
- O firmware valida **de novo** (`storage/validacao.h`). Se qualquer campo for inválido, **nada é gravado** e a resposta é `400` com a lista de erros.
- Na leitura da NVS, blobs de versão diferente ou com valores fora da faixa são substituídos pelos padrões.

## Reservatório e autonomia

1. Encha o reservatório, meça o volume (ou use a marcação do recipiente) e clique **Informar volume**.
2. Ao completar a água depois, informe só o que foi adicionado em **Registrar reposição** (o firmware soma ao restante estimado). Se encher até a marca conhecida, prefira **Informar volume** de novo — zera o erro acumulado.
3. A estimativa aparece após **2 dias completos** de histórico com as vazões calibradas.

Regras do histórico diário:

- o dia é contado em **UTC** (vira às 21h no horário de Brasília);
- o dia do boot e dias em que o aparelho foi reiniciado são **parciais** e não entram na média (o consumo deles ainda é descontado do volume);
- a média usa os últimos 7 dias completos.

## API (para scripts)

As rotas `GET` (página, `/api/status`, `/api/config`, `/api/rede`) são abertas na rede local e não devolvem senhas. As rotas `POST` exigem `admin` + senha (HTTP Basic). Para chamadas com o cabeçalho `X-Requested-With`, como as da própria página, o 401 vem em JSON sem `WWW-Authenticate`, para o navegador não abrir o popup nativo.

| Método | Rota | Função |
|---|---|---|
| GET | `/api/status` | estado completo: vasos, boia, autonomia, rede, fila, relógio, versão |
| GET | `/api/config` | parâmetros atuais (sem senhas) |
| GET | `/api/rede` | Wi-Fi e MQTT configurados (sem senhas) |
| POST | `/api/config` | altera parâmetros de vasos e gerais (campos omitidos mantêm o valor) |
| POST | `/api/rede` | Wi-Fi, broker, usuário, senha MQTT; reinicia |
| POST | `/api/reservatorio/volume` | informa o volume medido |
| POST | `/api/reservatorio/reposicao` | registra água adicionada |
| POST | `/api/bomba/teste` | liga uma bomba por `duracao_ms` para calibrar a vazão |

```bash
H=http://microclima.local; A='admin:SUA_SENHA'; J='Content-Type: application/json'
curl -u "$A" $H/api/status
curl -u "$A" $H/api/config
curl -u "$A" -H "$J" -X POST $H/api/config \
     -d '{"vasos":[{"vaso_id":1,"limite_seco":30,"limite_retorno":50}]}'
curl -u "$A" -H "$J" -X POST $H/api/reservatorio/volume    -d '{"volume_ml":5000}'
curl -u "$A" -H "$J" -X POST $H/api/reservatorio/reposicao -d '{"adicionado_ml":1500}'
curl -u "$A" -H "$J" -X POST $H/api/bomba/teste            -d '{"vaso_id":1,"duracao_ms":5000}'
```

O cabeçalho `Content-Type: application/json` é obrigatório (sem ele o servidor do ESP32 não entrega o corpo). Campos omitidos em `POST /api/config` mantêm o valor atual.

## Configuração remota (MQTT)

Para ajustar o sistema de fora de casa, sem acesso à página local. Passa pelo broker da VPS, então **depende de internet nos dois lados**; sem ela, use a página.

```mermaid
flowchart LR
    U["você, fora de casa<br/>config-remota.sh"] -- "MQTT/TLS 8883<br/>usuário operador" --> M["Mosquitto na VPS"]
    M -- "comando/config" --> E["ESP32"]
    E --> V{"campos permitidos<br/>e valores válidos?"}
    V -- sim --> N[("NVS")] --> R["resposta ok<br/>config republicado<br/>evento config_alterada_remota"]
    V -- não --> X["resposta com os erros<br/>nada é gravado"]
    style X fill:#fde8ea,stroke:#d7263d
    style N fill:#e9f7ef
```

| Pela página local | Por comando remoto |
|---|---|
| tudo | `limite_seco`, `limite_retorno`, `tempo_maximo_bomba_ms`, `habilitado` de cada vaso |
| | `pulso_ms`, `estabilizacao_ms`, `max_pulsos_ciclo`, `pausa_falha_ms`, `intervalo_telemetria_s`, `intervalo_offline_s` |
| calibração do sensor, vazão, `reserva_ml` | não |
| volume do reservatório e reposição | não |
| teste de bomba | não |
| Wi-Fi, broker e senhas | não |

```bash
cd server
export MQTT_DOMINIO=mqtt.ficalscan.online MQTT_OPERADOR_SENHA='...'   # ou no server/.env
./scripts/config-remota.sh estado                                   # o dispositivo está online?
./scripts/config-remota.sh ver                                      # valores atuais
./scripts/config-remota.sh vaso 2 limite_seco=30 limite_retorno=50  # altera e mostra a resposta
./scripts/config-remota.sh vaso 4 habilitado=false
./scripts/config-remota.sh global pulso_ms=2500 max_pulsos_ciclo=4
```

O script precisa dos clientes do Mosquitto (`brew install mosquitto` ou `apt install mosquitto-clients`) ou do Docker. Ele sai com código 0 quando o ESP32 confirma, 1 quando recusa ou não responde, e 2 em erro de uso.

Para funcionar, três coisas precisam estar no lugar: firmware gravado com `-DMC_COMANDO_REMOTO=1` (padrão do `platformio.ini`), ACL do broker com o usuário `operador` e a linha de leitura de `comando/config` para o dispositivo, e `MQTT_OPERADOR_SENHA` preenchida no `.env` do servidor antes de rodar `criar-usuarios-mqtt.sh`. Para desligar o recurso, basta uma delas: compile com `MC_COMANDO_REMOTO=0` ou deixe `MQTT_OPERADOR_SENHA` vazia.

Formato das mensagens e regras do firmware: [topicos-mqtt.md](topicos-mqtt.md#comando-remoto-comandoconfig-e-comandoresposta).

## Atualização do firmware (OTA)

A seção "Atualizar firmware" da página envia o `firmware.bin` para `POST /api/ota`, pela rede local, sem cabo. A configuração na NVS não é tocada. O sistema de arquivos (a própria página) não é atualizado por aqui: mudanças em `data/` ainda pedem `uploadfs` pelo USB.

Quem troca o firmware controla as bombas, então esta rota é a mais restrita da página. Ela recusa o envio quando:

| Condição | Resposta |
|---|---|
| Senha de admin errada ou ausente | 401 |
| A senha ainda é a de fábrica | 403 |
| O pedido não vem da página (sem `X-Requested-With`) | 403 |
| Há bomba ligada ou teste de bomba em andamento | 409 |
| A imagem chegou incompleta ou inválida | 500, e a placa segue no firmware atual |

Depois de gravado, o firmware novo fica **em prova**. Ele só é mantido se ficar 60 s sem reiniciar e der um sinal de vida pela rede (atender `/api/status` ou conectar no MQTT) em até 5 minutos. Se travar, reiniciar ou não aparecer na rede, o bootloader volta sozinho para o firmware anterior.

```mermaid
stateDiagram-v2
    [*] --> Atual
    Atual --> Gravando: POST /api/ota aceito
    Gravando --> Atual: envio cortado ou imagem inválida
    Gravando --> EmProva: imagem inteira, reinicia
    EmProva --> Confirmado: 60 s de pé e sinal de vida pela rede
    EmProva --> Atual: reiniciou antes de confirmar, ou 5 min sem rede
    Confirmado --> [*]
```

Limites conhecidos: a senha trafega em HTTP simples na rede local, e a imagem não é assinada. O retorno automático cobre firmware que trava ou perde a rede; não cobre um firmware que conecta normalmente mas rega errado. Gravação pelo USB não passa pela prova.

## Onde cada coisa fica gravada

| NVS (`microclima`) | LittleFS |
|---|---|
| `vaso0..3`, `global`, `autonomia`, `rede`, `boot` | `/index.html`, `/ca.pem`, `/fila/*.log`, `/fila/estado` |

Para voltar aos padrões de fábrica: `pio run -t erase` e grave firmware e página novamente.

**Veja também:** [calibracao.md](calibracao.md) · [funcionamento-offline.md](funcionamento-offline.md) · [../firmware/esp32-irrigacao/README.md](../firmware/esp32-irrigacao/README.md)
