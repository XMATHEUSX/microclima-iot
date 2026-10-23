# Configuração

## Primeiro acesso

1. Grave firmware e página (ver [firmware/esp32-irrigacao/README.md](../firmware/esp32-irrigacao/README.md)).
2. Sem Wi-Fi configurado, o ESP32 abre a rede **`microclima-XXXX`** (senha definida em `MC_AP_SENHA` no `platformio.ini`, padrão `microclima123`).
3. Conecte-se e abra `http://192.168.4.1`. A página abre e mostra o estado **sem senha**; ao salvar qualquer alteração a própria página pede a senha do usuário **`admin`** (inicial: `MC_ADMIN_SENHA_PADRAO`, padrão `microclima`) e a guarda enquanto a aba estiver aberta.
4. Em **Rede e MQTT**, preencha Wi-Fi, broker, usuário/senha MQTT e **troque a senha da página** (mínimo 8 caracteres). Salvar reinicia o ESP32.
5. Depois disso, acesse por `http://microclima.local` ou pelo IP mostrado no monitor serial.

Se o Wi-Fi ficar mais de 3 minutos fora, o ponto de acesso reabre automaticamente (a irrigação segue normal) para permitir corrigir a senha.

> A página usa HTTP com autenticação Basic dentro da rede local. Não exponha a porta 80 do ESP32 para a internet.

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

## Onde cada coisa fica gravada

| NVS (`microclima`) | LittleFS |
|---|---|
| `vaso0..3`, `global`, `autonomia`, `rede`, `boot` | `/index.html`, `/ca.pem`, `/fila/*.log`, `/fila/estado` |

Para voltar aos padrões de fábrica: `pio run -t erase` e grave firmware e página novamente.
