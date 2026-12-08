# Teste: app do celular com a placa real

- **Data:** 07/12/2026
- **Responsável:** Matheus
- **Issue:** sem issue
- **Commit testado:** `d2dfb3f` (firmware `0.9.0+d2dfb3f` na placa)
- **Firmware:** `firmware/esp32-irrigacao`, ambiente `esp32-4canais`
- **Servidor:** `microclima-app` em `clima.ficalscan.online`

## Objetivo

Demonstrar, com a placa e as bombas reais, que o app do celular rega quando pode, recusa quando não pode, muda os limites dos vasos, recebe o alerta da boia e funciona fora da rede de casa.

## Montagem e configuração

ESP32 DevKit alimentado pelo USB, boia, sensores 1 e 2 e bombas 1 e 2 ligados. Vaso 1 (manjericão) com limites 45/65, vaso 2 (tomilho) com 30/50, pulso de 2 s, estabilização de 300 s. App aberto em um tablet no Wi-Fi de casa e em um celular pelo 4G. Alertas do Grafana apontados para o app.

```mermaid
flowchart LR
    C[Celular ou tablet] -->|HTTPS| A[App no servidor]
    A <-->|MQTT com TLS| P[ESP32]
    P --> B[Bombas]
    S[Sensores e boia] --> P
    G[Grafana] -->|alerta| A
    A -->|notificação| C
```

## Passos

1. Pedir "regar agora" no vaso 1 enquanto a rega automática dele está em andamento.
2. Pedir "regar agora" no vaso 2, com a boia normal e a umidade abaixo do limite de recuperação.
3. Levantar a boia para fora da água, esperar a notificação e pedir "regar agora".
4. Mudar o limite de recuperação dos dois vasos pelo app e ler a configuração direto da placa.
5. Abrir o app no celular pelo 4G, sem o Wi-Fi de casa.
6. Tirar a energia da placa com o app aberto.

## Resultado esperado

Passo 1 recusado por vaso em ciclo. Passo 2 aceito, com a bomba 2 ligando. Passo 3 com notificação no aparelho e pedido recusado. Passo 4 com a placa mostrando os valores novos. Passo 5 com o app funcionando e a página da placa inacessível. Passo 6 com o aviso de offline no app.

## Resultado obtido

Passo 1, visto no Monitor Serial da placa:

```text
14:17:31 [evento] ciclo_iniciado vaso=1 dur=0
14:17:31 [evento] bomba_acionada vaso=1 dur=2000
14:17:34 [comando] app-rega-...: recusado vaso ja esta em ciclo de rega
```

Passos 1 a 3, respostas do servidor aos pedidos de rega (log do `microclima-app`):

| Hora | Pedido | Resposta |
|---|---|---|
| 14:17:34 | `POST /api/vasos/1/regar` | 409, recusado |
| 14:17:53 | `POST /api/vasos/2/regar` | 200, aceito |
| 14:18:03 | `POST /api/vasos/2/regar` | 409, recusado |
| 14:21:37 | `POST /api/vasos/2/regar` | 409, recusado (boia levantada) |

Depois do pedido aceito, a umidade do vaso 2 foi de 76 % para 97 % e o consumo estimado subiu de 132 mL para 616 mL no período (soma das regas automáticas e da manual).

Passo 3: a notificação de reservatório em nível baixo chegou no tablet e o app recusou a rega (relato de quem fez o teste).

Passo 4, configuração lida da placa às 14:39:18 em `GET /api/config`:

```text
vaso 1: limite_seco 45, limite_retorno 80   (era 65)
vaso 2: limite_seco 30, limite_retorno 100  (era 50)
```

Passo 5: `clima.ficalscan.online` abriu pelo 4G; `microclima.local` não abriu, como esperado, porque a página da placa só existe na rede local.

Passo 6: o aviso de dispositivo offline apareceu no app (relato de quem fez o teste).

## Erros encontrados e solução

Nenhum defeito no app nem no firmware. Os limites de recuperação ficaram com os valores de teste (80 e 100) e precisam voltar para 65 e 50 antes do teste de 72 horas.

## Limitações

- O log do servidor guarda só o código da resposta. O motivo das recusas das 14:18:03 e das 14:21:37 não foi lido pelo servidor nem pela serial; vale o texto mostrado no app.
- A recusa por intervalo de 10 minutos entre regas manuais não foi isolada: o pedido das 14:18:03 pode ter sido recusado por vaso em ciclo.
- A notificação de offline com o app fechado, que sai depois de 15 minutos sem a placa reportar, não foi observada.
- O teste foi feito com a placa no USB. Na fonte de 5 V pelo VIN a placa entrou em reinícios por queda de tensão no mesmo dia, e a alimentação passou a ser pelo USB.
- Horários do relógio do servidor e do computador que lia a serial, convertidos para o horário local.

## Capturas

- [capturas/2026-12-08-app-recusa-terra-umida.jpg](capturas/2026-12-08-app-recusa-terra-umida.jpg): pedido de rega no vaso 2 recusado com a terra em 89 %, feito em 08/12 no celular.
- [capturas/2026-12-08-iphone-notificacao-nivel-baixo.jpg](capturas/2026-12-08-iphone-notificacao-nivel-baixo.jpg): notificação de reservatório em nível baixo recebida no iPhone em 08/12, com o app instalado na tela inicial.
- Faltam as telas da rega aceita e das recusas por boia baixa e por intervalo de 10 minutos.
