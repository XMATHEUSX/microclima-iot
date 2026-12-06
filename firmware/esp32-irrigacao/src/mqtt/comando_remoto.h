#pragma once
// Comandos remotos por MQTT (só compilam com -DMC_COMANDO_REMOTO=1).
//
//   <prefixo>/comando/config    quem opera -> ESP32   QoS 1, NÃO retido
//   <prefixo>/comando/regar     quem opera -> ESP32   QoS 1, NÃO retido
//   <prefixo>/comando/resposta  ESP32 -> quem opera   QoS 1, não retido
//
// comando/config altera limites de umidade, tempos e a habilitação de cada
// vaso, com a mesma validação da página local, e grava na NVS.
//
// comando/regar pede UM pulso de rega em um vaso. O pedido só leva o vaso: a
// duração é a de um pulso normal, e quem aceita ou recusa é a tarefa de
// controle, pelas travas de irrigation/rega_manual.h (boia, sensor, umidade,
// bomba ocupada, intervalo de 10 minutos por vaso).
//
// O que nenhum dos dois faz, por construção: escolher o tempo da bomba, testar
// bomba, alterar calibração, vazão, reserva, volume do reservatório, Wi-Fi,
// broker ou senhas. A rega automática continua sendo decidida localmente.
//
// Executa na tarefa de rede (loop do Arduino), como a página web.

namespace mc {
namespace comando_remoto {

// Monta os tópicos e registra as assinaturas. Chamar antes de mqtt::iniciar().
void iniciar(const char* prefixo, const char* device_id);
// Processa os comandos pendentes, se houver, e publica as respostas.
void manter();

}  // namespace comando_remoto
}  // namespace mc
