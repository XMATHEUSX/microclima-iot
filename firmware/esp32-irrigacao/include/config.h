#pragma once
// Configuração de hardware e constantes de compilação.
// Valores ajustáveis em campo (limites, tempos, vazão) ficam na NVS e são
// alterados pela página web; aqui ficam apenas pinos e limites de segurança.

#include <stdint.h>

#ifndef MC_NUM_VASOS
#define MC_NUM_VASOS 1
#endif

#ifndef MC_FIRMWARE_VERSAO
#define MC_FIRMWARE_VERSAO "dev"
#endif
#ifndef MC_FIRMWARE_COMPILADO
#define MC_FIRMWARE_COMPILADO "?"
#endif

// Configuração remota por MQTT (tópico comando/config). 0 = o firmware não
// assina nenhum tópico e nada na nuvem altera parâmetros. Ligado por
// -DMC_COMANDO_REMOTO=1 no platformio.ini. Ver docs/topicos-mqtt.md.
#ifndef MC_COMANDO_REMOTO
#define MC_COMANDO_REMOTO 0
#endif

namespace mc {

constexpr uint8_t MAX_VASOS = 4;
constexpr uint8_t NUM_VASOS = MC_NUM_VASOS;
static_assert(NUM_VASOS >= 1 && NUM_VASOS <= MAX_VASOS, "MC_NUM_VASOS deve estar entre 1 e 4");

// ---------------------------------------------------------------------------
// Pinos (ESP32 DevKit v1 / ESP32-WROOM-32)
// ---------------------------------------------------------------------------
// Sensores: somente pinos do ADC1. O ADC2 não pode ser usado com o Wi-Fi ativo.
//   GPIO32 = ADC1_CH4, GPIO33 = ADC1_CH5, GPIO34 = ADC1_CH6, GPIO35 = ADC1_CH7
//   (34 e 35 são somente entrada, o que basta para leitura analógica.)
constexpr uint8_t PINOS_SENSOR[MAX_VASOS] = {32, 33, 34, 35};

// Bombas: saída digital para o GATE do MOSFET / entrada do módulo driver.
// NUNCA ligar a bomba diretamente no GPIO.
// Evitados: pinos de strapping (0, 2, 5, 12, 15), flash (6-11) e 1/3 (UART).
// 25 e 26 ficam vizinhos do 27 (VCC do relé): os três fios saem juntos, em fita.
// Vasos 3 e 4 (sem hardware hoje) ficam em 18 e 19, na outra fileira.
constexpr uint8_t PINOS_BOMBA[MAX_VASOS] = {25, 26, 18, 19};

// VCC do módulo relé (lado lógico) vem de um GPIO, e não do 3V3:
// - o fio fica ao lado de IN2 e IN1 (fita de 3 fios D27/D26/D25);
// - durante o boot o pino está desligado, então o relé não consegue
//   estalar nem ligar bomba antes do firmware assumir.
// Consumo: LED de força + optoacopladores, abaixo de 10 mA.
constexpr uint8_t PINO_RELE_VCC = 27;
// Nível lógico que liga a bomba.
// Módulo relé HW-316A: aciona com o IN em 0 V (ativo em nível baixo),
// confirmado em bancada em 2026-11-11 (IN1 no GND => clique + LED).
// Para driver ULN2003 ou MOSFET canal N low-side, use true.
constexpr bool BOMBA_ATIVA_EM_ALTO = false;

// Boia de nível baixo: contato entre o GPIO e o GND, pull-up interno.
// Ligação à prova de falha: contato FECHADO = água normal (GPIO em LOW).
// Fio rompido/desconectado lê HIGH => tratado como nível baixo => bombas bloqueadas.
// GPIO13 fica ao lado do GND da mesma fileira: o cabo da boia vira um
// conector de 2 pinos encaixado direto no ESP32 (GND + D13).
constexpr uint8_t PINO_BOIA = 13;
constexpr bool BOIA_NORMAL_EM_BAIXO = true;

// Barramento I2C (compartilhado: DS3231, SHT31, BH1750)
constexpr uint8_t PINO_I2C_SDA = 21;
constexpr uint8_t PINO_I2C_SCL = 22;
constexpr uint8_t I2C_ADDR_DS3231 = 0x68;
constexpr uint8_t I2C_ADDR_SHT31 = 0x44;
constexpr uint8_t I2C_ADDR_BH1750 = 0x23;

// LED de status (LED azul da DevKit)
constexpr uint8_t PINO_LED = 2;

// ---------------------------------------------------------------------------
// Limites de segurança (não configuráveis pela página)
// ---------------------------------------------------------------------------
constexpr uint32_t TEMPO_BOMBA_ABSOLUTO_MAX_MS = 30000;  // teto duro de qualquer acionamento
constexpr uint32_t MARGEM_FAILSAFE_MS = 500;             // timer de hardware desliga após max + margem
constexpr uint32_t BOIA_DEBOUNCE_MS = 2000;              // estado precisa ficar estável por 2 s

// Sensor capacitivo: leituras fora desta faixa indicam fio solto ou curto.
constexpr uint16_t SENSOR_MV_MIN_VALIDO = 150;
constexpr uint16_t SENSOR_MV_MAX_VALIDO = 3150;
constexpr uint8_t SENSOR_AMOSTRAS = 15;                  // mediana de N leituras
// Histerese da validade: fora da faixa cai na hora; para voltar, precisa ficar
// dentro da faixa com esta margem por N leituras seguidas (N x 2 s).
constexpr uint16_t SENSOR_MV_HISTERESE = 100;
constexpr uint8_t SENSOR_LEITURAS_RECUPERAR = 3;

// Período das tarefas
constexpr uint32_t PERIODO_CONTROLE_MS = 200;
constexpr uint32_t PERIODO_LEITURA_SENSOR_MS = 2000;
// Depois do boot, a rega automática espera o sensor estabilizar (evita um
// pulso a cada reinício, inclusive em sequência de quedas de tensão).
constexpr uint32_t AQUECIMENTO_SENSOR_MS = 20000;
// Sensores ambientais (I2C): lidos pela tarefa de REDE, nunca pela de controle,
// para que o barramento I2C (compartilhado com o RTC) fique em uma tarefa só.
constexpr uint32_t PERIODO_LEITURA_AMBIENTE_MS = 10000;

// Fila offline (LittleFS)
constexpr uint32_t FILA_TAM_ARQUIVO = 16 * 1024;         // rotação a cada 16 KiB
constexpr uint32_t FILA_TAM_MAXIMO = 900 * 1024;         // acima disso descarta o arquivo mais antigo

// Comando remoto (MQTT): tamanho máximo do JSON aceito e intervalo mínimo
// entre dois comandos aplicados (protege a NVS de gravações em rajada).
constexpr uint16_t COMANDO_TAM_MAX = 900;
constexpr uint32_t COMANDO_INTERVALO_MIN_MS = 5000;

// Rega manual por comando remoto (tópico comando/regar): intervalo mínimo entre
// duas regas manuais do MESMO vaso e prazo para a tarefa de controle responder.
constexpr uint32_t REGA_MANUAL_INTERVALO_MS = 10UL * 60UL * 1000UL;
constexpr uint32_t REGA_MANUAL_TIMEOUT_RESPOSTA_MS = 3000;
// O controle só atende um pedido de rega com menos que isto de idade. É metade
// do prazo acima de propósito: quem recebeu "sem resposta" nunca vê a bomba
// ligar depois por causa daquele pedido.
constexpr uint32_t REGA_MANUAL_VALIDADE_MS = REGA_MANUAL_TIMEOUT_RESPOSTA_MS / 2;

// Autonomia
constexpr uint8_t AUTONOMIA_DIAS_HISTORICO = 7;          // média móvel dos últimos 7 dias completos
constexpr uint8_t AUTONOMIA_DIAS_MINIMOS = 2;            // abaixo disso: "dados insuficientes"

// Relógio: qualquer horário anterior a 2025-01-01 é considerado inválido.
constexpr int64_t EPOCH_MINIMO_VALIDO = 1735689600LL;

}  // namespace mc
