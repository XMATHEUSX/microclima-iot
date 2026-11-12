# Configuração remota por MQTT: ACL e script em broker local

- **Data:** 12/11/2026
- **O que foi testado:** a nova `server/mosquitto/acl` (usuário `operador` e leitura de `comando/config` pelo dispositivo) e o script `server/scripts/config-remota.sh`.
- **O que NÃO foi testado:** o firmware no ESP32 real e o broker do servidor. O "dispositivo" aqui é um `mosquitto_sub`/`mosquitto_pub` que responde aos comandos. Ver R1 a R5 em [docs/pendencias.md](../docs/pendencias.md#5-configuração-remota-por-mqtt-fora-do-mvp).

## Montagem

Mosquitto 2.0 em Docker no computador de desenvolvimento, sem TLS, porta 1883 só na rede interna do Docker, com a ACL do repositório e três usuários de teste (`esp32-irrigacao-01`, `operador`, `telegraf`). Cada caso assina um tópico com um usuário, publica com outro e observa se a mensagem chega em 3 s.

```mermaid
flowchart LR
    O["operador"] -- "comando/config ✅" --> B["Mosquitto local"]
    O -. "vaso/1/umidade, config, estado,<br/>eventos, comando/resposta ❌" .-> B
    B -- "comando/config ✅" --> D["dispositivo simulado"]
    D -- "comando/resposta, config, estado ✅" --> B --> O
    B -. "telemetria ❌" .-> O
```

## Resultado da ACL: 17 de 17 casos conforme o esperado

| Caso | Esperado | Obtido |
|---|---|---|
| dispositivo publica `vaso/1/umidade`, telegraf recebe (controle) | chega | chega |
| operador escreve `comando/config` | chega | chega |
| operador escreve `vaso/1/umidade` | bloqueado | bloqueado |
| operador escreve `config` | bloqueado | bloqueado |
| operador escreve `estado` | bloqueado | bloqueado |
| operador escreve `comando/resposta` | bloqueado | bloqueado |
| operador escreve `eventos` | bloqueado | bloqueado |
| telegraf escreve `comando/config` | bloqueado | bloqueado |
| dispositivo lê `comando/config` | chega | chega |
| dispositivo lê `eventos` | bloqueado | bloqueado |
| dispositivo lê `comando/resposta` | bloqueado | bloqueado |
| operador lê `comando/resposta` | chega | chega |
| operador lê `config` | chega | chega |
| operador lê `estado` | chega | chega |
| operador lê `vaso/1/umidade` | bloqueado | bloqueado |
| operador lê `comando/config` (comandos de outros) | bloqueado | bloqueado |
| operador publica `comando/config`, dispositivo recebe | chega | chega |

## Resultado do script: 9 de 9 casos conforme o esperado

| Caso | Código de saída esperado | Obtido |
|---|---|---|
| `ver` (lê o `config` retido) | 0 | 0 |
| `vaso 2 limite_seco=30 limite_retorno=50 habilitado=true`, dispositivo aceita | 0 | 0 |
| `vaso 2 limite_seco=99`, dispositivo recusa | 1 | 1 |
| `global pulso_ms=2500 max_pulsos_ciclo=4` | 0 | 0 |
| `vaso 1 cal_seco_mv=2000` (campo só-local, barrado no cliente) | 2 | 2 |
| `vaso 1 'limite_seco=30,"x":1'` (tentativa de injetar JSON) | 2 | 2 |
| `vaso 7 limite_seco=30` | 2 | 2 |
| senha do operador errada | 1, com "not authorised" | 1 |
| dispositivo offline (sem resposta em 3 s) | 1, com as causas prováveis | 1 |

## Erros encontrados e corrigidos durante o teste

1. O script esperava a linha `SUBACK` da saída de depuração do `mosquitto_sub`, que fica em buffer quando não vai para um terminal. Passou a aguardar um intervalo fixo e conferir se o assinante continua vivo.
2. A limpeza no `trap EXIT` usava uma variável `local` já fora de escopo, o que fazia um envio bem-sucedido sair com código 1. As variáveis da limpeza viraram globais.
3. No modo Docker, o contêiner assinante sobrevivia ao fim do script. Ele agora recebe um nome e é removido na limpeza.

## Firmware

`pio test -e native`: 40 de 40 casos aprovados (6 novos, do comando remoto). `pio run` compila `esp32-1canal` e `esp32-4canais` sem avisos; Flash em 84,6 % no ambiente de quatro canais.
