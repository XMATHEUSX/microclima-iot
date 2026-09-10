# Plano de testes

Cada teste corresponde a um critério de sucesso do handoff.

## T1 — Acionamento seletivo

**Critério:** somente a bomba correspondente ao vaso é acionada.

1. Configure os quatro vasos com `limite_minimo = 30`.
2. Deixe o sensor do vaso 2 seco ao ar e os outros três em água.
3. Observe: apenas a bomba 2 deve ligar.
4. Verifique no tópico `eventos` que só há `rega` com `vaso: 2`.

## T2 — Limites individuais

**Critério:** cada vaso usa limites próprios.

1. Configure vaso 1 com `limite_minimo = 20` e vaso 2 com `limite_minimo = 60`.
2. Coloque ambos os sensores em condição de ~40% de umidade.
3. Observe: bomba 2 liga, bomba 1 não.

## T3 — Bloqueio pela boia

**Critério:** a bomba não funciona com nível baixo.

1. Com o vaso 1 seco (rega pendente), levante a boia manualmente para simular nível baixo.
2. Observe: bomba 1 não liga.
3. Verifique evento `reservatorio_baixo` e estado `bloqueado`.
4. Solte a boia. A rega deve retomar no próximo ciclo.

## T4 — Persistência na NVS

**Critério:** a configuração permanece após reiniciar o ESP32.

1. Altere `limite_minimo` do vaso 3 para 42 pela página web.
2. Desligue e ligue o ESP32.
3. Abra a página web: o valor deve ser 42.

## T5 — Controle sem internet

**Critério:** o controle continua sem internet.

1. Desligue o roteador Wi-Fi (ou bloqueie o ESP32 no roteador).
2. Deixe o vaso 1 seco.
3. Observe: a bomba 1 liga normalmente.
4. O monitor serial deve mostrar mensagens sendo gravadas na fila.

## T6 — Reenvio da fila offline

**Critério:** os dados armazenados localmente são reenviados.

1. Continue o T5 por pelo menos 10 minutos.
2. Religue o Wi-Fi.
3. Observe no Grafana: os pontos de umidade do período offline aparecem no horário correto (não agrupados no horário da reconexão).
4. Verifique evento `reenvio` com a contagem de mensagens.

## T7 — Painéis no Grafana

**Critério:** o Grafana mostra umidade, acionamentos, falhas e autonomia estimada.

Verifique que o dashboard contém:

- [ ] Umidade dos 4 vasos ao longo do tempo, com linhas de limite.
- [ ] Acionamentos de bomba (eventos `rega`) como anotações ou barras.
- [ ] Estado do reservatório e alertas de nível baixo.
- [ ] Dias restantes de autonomia.
- [ ] Alerta quando o dispositivo fica offline (LWT).

## T8 — Validação da autonomia

**Critério:** a previsão de consumo é comparada com o volume medido.

Siga a seção "Validação da autonomia" em `calibracao.md` e registre:

| Data | Volume inicial | Volume medido no final | Consumo real | Consumo estimado | Desvio |
|------|----------------|------------------------|--------------|------------------|--------|
| | | | | | |

## T9 — Proteção de tempo máximo

1. Configure `tempo_max_bomba_ms = 10000` no vaso 1.
2. Deixe o sensor 1 seco ao ar (nunca vai atingir a recuperação).
3. Observe: após 10 s acumulados de bomba, o ciclo encerra com evento `tempo_max_atingido`.

## T10 — Sensor desconectado

1. Desconecte o sensor do vaso 4.
2. Observe: estado `erro_sensor`, bomba 4 não aciona, evento publicado.
