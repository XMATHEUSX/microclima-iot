#pragma once
// Configuração remota por MQTT (só compila com -DMC_COMANDO_REMOTO=1).
//
//   <prefixo>/comando/config    quem opera -> ESP32   QoS 1, NÃO retido
//   <prefixo>/comando/resposta  ESP32 -> quem opera   QoS 1, não retido
//
// O que este canal faz: altera limites de umidade, tempos e a habilitação de
// cada vaso, com a mesma validação da página local, e grava na NVS.
// O que ele não faz, por construção: acionar bomba, testar bomba, alterar
// calibração, vazão, reserva, volume do reservatório, Wi-Fi, broker ou senhas.
// A decisão de regar continua local; o comando só muda os parâmetros dela.
//
// Executa na tarefa de rede (loop do Arduino), como a página web.

namespace mc {
namespace comando_remoto {

// Monta os tópicos e registra a assinatura. Chamar antes de mqtt::iniciar().
void iniciar(const char* prefixo, const char* device_id);
// Processa o comando pendente, se houver, e publica a resposta.
void manter();

}  // namespace comando_remoto
}  // namespace mc
