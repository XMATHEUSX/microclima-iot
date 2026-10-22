#include "fila_offline.h"

#include <LittleFS.h>
#include "config.h"

namespace mc {

namespace {
constexpr const char* DIR = "/fila";
constexpr const char* ARQ_ESTADO = "/fila/estado";
constexpr uint16_t SALVAR_A_CADA = 20;  // confirmações entre gravações do estado

// LittleFS.open() em arquivo inexistente faz o core registrar um erro no serial;
// como a fila consulta arquivos que podem não existir ainda, testa antes.
File abrir_leitura(const String& arq) {
    if (!LittleFS.exists(arq)) return File();
    return LittleFS.open(arq, "r");
}

struct EstadoArquivo {
    uint32_t magic;
    uint32_t cabeca;
    uint32_t deslocamento;
    uint32_t descartes;
};
constexpr uint32_t MAGIC = 0x4D434651;  // "MCFQ"

uint32_t indice_do_nome(const char* nome) {
    // aceita "00000012.log" ou "/fila/00000012.log"
    const char* base = strrchr(nome, '/');
    base = base ? base + 1 : nome;
    if (!strstr(base, ".log")) return 0;
    return (uint32_t)strtoul(base, nullptr, 10);
}
}  // namespace

String FilaOffline::caminho(uint32_t idx) const {
    char buf[32];
    snprintf(buf, sizeof buf, "%s/%08lu.log", DIR, (unsigned long)idx);
    return String(buf);
}

bool FilaOffline::iniciar() {
    if (!LittleFS.exists(DIR)) LittleFS.mkdir(DIR);

    uint32_t min_idx = UINT32_MAX, max_idx = 0;
    File dir = LittleFS.open(DIR);
    if (!dir || !dir.isDirectory()) return false;
    for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
        const uint32_t idx = indice_do_nome(f.name());
        if (idx == 0) continue;
        if (idx < min_idx) min_idx = idx;
        if (idx > max_idx) max_idx = idx;
    }

    EstadoArquivo est{};
    File fe = abrir_leitura(ARQ_ESTADO);
    if (fe && fe.read((uint8_t*)&est, sizeof est) == sizeof est && est.magic == MAGIC) {
        cabeca_ = est.cabeca;
        deslocamento_ = est.deslocamento;
        descartes_ = est.descartes;
    }
    if (fe) fe.close();

    if (max_idx == 0) {  // nenhum arquivo
        cauda_ = cabeca_ = (cabeca_ > 0 ? cabeca_ : 1);
        deslocamento_ = 0;
    } else {
        cauda_ = max_idx;
        if (cabeca_ < min_idx || cabeca_ > max_idx || !LittleFS.exists(caminho(cabeca_))) {
            cabeca_ = min_idx;
            deslocamento_ = 0;
        }
    }
    recalcular_total();
    pronto_ = true;
    Serial.printf("[fila] cabeca=%lu cauda=%lu desloc=%lu pendente=%lu B descartes=%lu\n",
                  (unsigned long)cabeca_, (unsigned long)cauda_, (unsigned long)deslocamento_,
                  (unsigned long)bytes_pendentes(), (unsigned long)descartes_);
    return true;
}

void FilaOffline::recalcular_total() {
    bytes_total_ = 0;
    for (uint32_t i = cabeca_; i <= cauda_; ++i) {
        File f = abrir_leitura(caminho(i));
        if (f) { bytes_total_ += f.size(); f.close(); }
    }
}

void FilaOffline::salvar_estado(bool forcar) {
    if (!forcar && ++confirmacoes_sem_salvar_ < SALVAR_A_CADA) return;
    confirmacoes_sem_salvar_ = 0;
    EstadoArquivo est{MAGIC, cabeca_, deslocamento_, descartes_};
    File f = LittleFS.open(ARQ_ESTADO, "w");
    if (!f) return;
    f.write((const uint8_t*)&est, sizeof est);
    f.close();
}

bool FilaOffline::enfileirar(const char* topico, const char* payload) {
    if (!pronto_) return false;
    const size_t len = strlen(topico) + 1 + strlen(payload) + 1;

    String arq = caminho(cauda_);
    size_t tam_atual = 0;
    {
        File f = abrir_leitura(arq);
        if (f) { tam_atual = f.size(); f.close(); }
    }
    if (tam_atual > 0 && tam_atual + len > FILA_TAM_ARQUIVO) {
        cauda_++;
        arq = caminho(cauda_);
    }

    // Monta a linha inteira e grava em uma única chamada (reduz linhas parciais).
    String linha;
    linha.reserve(len);
    linha += topico;
    linha += '\t';
    linha += payload;
    linha += '\n';
    File f = LittleFS.open(arq, "a");
    if (!f) return false;
    const size_t escritos = f.write((const uint8_t*)linha.c_str(), linha.length());
    f.close();
    if (escritos != linha.length()) return false;
    bytes_total_ += escritos;

    while (bytes_total_ > FILA_TAM_MAXIMO && cabeca_ < cauda_) descartar_mais_antigo();
    return true;
}

void FilaOffline::descartar_mais_antigo() {
    const String arq = caminho(cabeca_);
    File f = abrir_leitura(arq);
    if (f) {
        const uint32_t tam = f.size();
        f.seek(deslocamento_);
        uint32_t linhas = 0;
        while (f.available()) if (f.read() == '\n') linhas++;
        f.close();
        descartes_ += linhas;
        bytes_total_ = bytes_total_ > tam ? bytes_total_ - tam : 0;
        LittleFS.remove(arq);
        Serial.printf("[fila] limite atingido: %lu mensagens antigas descartadas\n", (unsigned long)linhas);
    }
    cabeca_++;
    deslocamento_ = 0;
    tam_linha_espiada_ = 0;
    salvar_estado(true);
}

bool FilaOffline::espiar(String& topico, String& payload) {
    if (!pronto_) return false;
    for (;;) {
        const String arq = caminho(cabeca_);
        File f = abrir_leitura(arq);
        if (!f) {
            if (cabeca_ < cauda_) { cabeca_++; deslocamento_ = 0; continue; }
            return false;
        }
        const uint32_t tam = f.size();
        if (deslocamento_ >= tam) {
            f.close();
            if (tam > 0 || cabeca_ < cauda_) {
                // arquivo totalmente enviado: remove
                LittleFS.remove(arq);
                bytes_total_ = bytes_total_ > tam ? bytes_total_ - tam : 0;
            }
            deslocamento_ = 0;
            if (cabeca_ < cauda_) {
                cabeca_++;
                salvar_estado(true);
                continue;
            }
            salvar_estado(true);
            return false;
        }
        f.seek(deslocamento_);
        String linha = f.readStringUntil('\n');
        const uint32_t pos = f.position();
        f.close();
        const uint32_t consumido = pos - deslocamento_;
        const int tab = linha.indexOf('\t');
        if (tab <= 0 || !linha.endsWith("}")) {
            // linha corrompida (ex.: queda de energia durante a escrita): pula
            deslocamento_ += consumido > 0 ? consumido : 1;
            continue;
        }
        topico = linha.substring(0, tab);
        payload = linha.substring(tab + 1);
        tam_linha_espiada_ = consumido;
        return true;
    }
}

void FilaOffline::confirmar() {
    if (tam_linha_espiada_ == 0) return;
    deslocamento_ += tam_linha_espiada_;
    tam_linha_espiada_ = 0;
    salvar_estado(false);
}

bool FilaOffline::vazia() { return bytes_pendentes() == 0; }

}  // namespace mc
