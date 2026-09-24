#pragma once
// Fila persistente de mensagens MQTT no LittleFS ("write-ahead").
//
// Toda mensagem de telemetria/evento é gravada aqui antes de ser publicada e
// só é removida depois do PUBACK (QoS 1) do broker. Assim nada se perde se a
// internet, a VPS ou a energia caírem no meio do envio.
//
// Formato: arquivos /fila/NNNNNNNN.log com uma mensagem por linha:
//     <tópico>\t<payload JSON>\n
// Um arquivo de estado guarda (arquivo_cabeca, deslocamento) — a posição da
// próxima mensagem a enviar. A escrita sempre acontece no arquivo da cauda,
// que é rotacionado a cada FILA_TAM_ARQUIVO bytes. Se o total passar de
// FILA_TAM_MAXIMO, o arquivo mais antigo é descartado (e contado).
//
// Entrega "pelo menos uma vez": após um reboot a última mensagem pode ser
// reenviada. A duplicação é evitada no InfluxDB porque a mensagem reenviada tem
// exatamente o mesmo timestamp e tags (o Influx sobrescreve o ponto idêntico) e
// carrega o mesmo msg_id.

#include <Arduino.h>

namespace mc {

class FilaOffline {
public:
    bool iniciar();
    bool enfileirar(const char* topico, const char* payload);

    // Lê a próxima mensagem sem removê-la. false = fila vazia.
    bool espiar(String& topico, String& payload);
    // Remove a mensagem lida por espiar() (chamar após o PUBACK).
    void confirmar();

    bool vazia();
    uint32_t bytes_pendentes() const { return bytes_total_ > deslocamento_ ? bytes_total_ - deslocamento_ : 0; }
    uint32_t descartes() const { return descartes_; }

private:
    String caminho(uint32_t idx) const;
    void salvar_estado(bool forcar);
    void recalcular_total();
    void descartar_mais_antigo();

    uint32_t cabeca_ = 1;          // arquivo com a próxima mensagem a enviar
    uint32_t cauda_ = 1;           // arquivo onde novas mensagens são gravadas
    uint32_t deslocamento_ = 0;    // posição dentro do arquivo cabeça
    uint32_t tam_linha_espiada_ = 0;
    uint32_t bytes_total_ = 0;     // soma dos tamanhos dos arquivos (aprox. pendente)
    uint32_t descartes_ = 0;
    uint16_t confirmacoes_sem_salvar_ = 0;
    bool pronto_ = false;
};

}  // namespace mc
