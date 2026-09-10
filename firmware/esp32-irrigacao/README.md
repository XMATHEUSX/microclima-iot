# Firmware — ESP32 irrigação

PlatformIO + Arduino framework.

## Módulos

| Arquivo | Responsabilidade |
|---------|------------------|
| `src/main.cpp` | `setup()`/`loop()`, publicações periódicas, callback de eventos |
| `src/irrigacao.cpp` | Máquina de estados por vaso, leitura dos sensores, boia, bombas |
| `src/armazenamento.cpp` | Configuração na NVS (`Preferences`) e fila offline no LittleFS |
| `src/autonomia.cpp` | Volume estimado do reservatório e dias restantes |
| `src/rede.cpp` | Wi-Fi, MQTT com TLS, RTC DS3231, NTP, reenvio da fila |
| `src/web.cpp` | Página web local e API JSON |
| `include/config.h` | Pinos, intervalos e padrões de configuração |
| `include/secrets.example.h` | Modelo para `secrets.h` (Wi-Fi, MQTT, certificado CA) |

## Ordem no loop

```cpp
Irrigacao::atualizar();   // controle local — sempre roda, nunca espera rede
Rede::atualizar();        // reconexão não bloqueante + reenvio da fila
Web::atualizar();
```

A ordem importa: a irrigação vem primeiro e nenhuma chamada de rede é bloqueante. Se o Wi-Fi ou o broker caírem, `Rede::publicar()` grava a mensagem em `/fila.jsonl` no LittleFS e o loop segue.

## Compilar e gravar

```bash
cp include/secrets.example.h include/secrets.h
# edite include/secrets.h
pio run -t upload
pio device monitor
```

## Página web

Após conectar ao Wi-Fi: `http://microclima.local` (mDNS) ou o IP mostrado no monitor serial.

Endpoints:

| Método | Rota | Corpo |
|--------|------|-------|
| GET | `/api/estado` | — |
| POST | `/api/config` | `{"vaso":1,"limite_minimo":30,"limite_recuperacao":45,...}` |
| POST | `/api/volume` | `{"volume_ml":5000}` |
| POST | `/api/reposicao` | `{"volume_ml":2000}` |
| POST | `/api/calibrar` | `{"vaso":1,"ms":10000}` |

## MVP com um vaso

Para o passo 1 do roteiro, deixe apenas o vaso 1 habilitado pela página web (desmarque "habilitado" nos vasos 2 a 4). O firmware já suporta os quatro, então a replicação é só religar.

## Testar sem hardware completo

- Sem sensor ligado, o ADC flutua. Ligue o pino ao GND ou 3V3 para simular molhado/seco.
- Sem boia, o pull-up interno deixa o GPIO27 em HIGH. Com `BOIA_ATIVO_BAIXO = true` isso significa "nível baixo" e bloqueia as bombas. Para testar sem boia, ligue GPIO27 ao GND.
- Sem RTC, o firmware usa o relógio interno sincronizado por NTP. Sem NTP nem RTC, `ts` vira `millis()/1000` e o Telegraf vai colocar timestamps errados: instale o DS3231.
