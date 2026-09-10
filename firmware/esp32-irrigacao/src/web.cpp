#include "web.h"
#include "config.h"
#include "irrigacao.h"
#include "armazenamento.h"
#include "autonomia.h"
#include "rede.h"
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoJson.h>

namespace {
    WebServer server(80);

    const char PAGINA[] PROGMEM = R"HTML(<!doctype html><html lang="pt-BR"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Microclima</title>
<style>body{font-family:system-ui,sans-serif;max-width:820px;margin:auto;padding:16px;background:#f4f6f3;color:#1d2a1f}
h1{font-size:1.4rem}.card{background:#fff;border-radius:10px;padding:14px;margin:12px 0;box-shadow:0 1px 3px #0002}
.vaso{display:grid;grid-template-columns:repeat(auto-fit,minmax(130px,1fr));gap:8px;align-items:end}
label{font-size:.8rem;display:block;color:#555}input{width:100%;box-sizing:border-box;padding:6px}
button{padding:8px 14px;border:0;border-radius:6px;background:#2e7d4f;color:#fff;cursor:pointer}
.estado{font-weight:600}.bar{height:8px;background:#e0e5df;border-radius:4px;overflow:hidden}
.bar i{display:block;height:100%;background:#2e7d4f}.baixo{color:#c62828}.ok{color:#2e7d4f}</style></head>
<body><h1>🌱 Microclima — irrigação</h1>
<div class="card" id="res"></div>
<div id="vasos"></div>
<div class="card"><h3>Reservatório</h3>
<label>Volume ao encher (mL)</label><input id="vol" type="number" min="0">
<button onclick="post('/api/volume',{volume_ml:+vol.value})">Definir volume</button>
<label style="margin-top:8px">Reposição (mL)</label><input id="rep" type="number" min="0">
<button onclick="post('/api/reposicao',{volume_ml:+rep.value})">Registrar reposição</button></div>
<script>
const f=(k,v,t='number')=>`<div><label>${k}</label><input name="${k}" type="${t}" value="${v}"></div>`;
async function carregar(){const s=await(await fetch('/api/estado')).json();
res.innerHTML=`<b>Reservatório:</b> <span class="${s.nivel=='baixo'?'baixo':'ok'}">${s.nivel}</span>
&nbsp; volume estimado ${s.volume_estimado_ml.toFixed(0)} mL &nbsp; autonomia ${s.dias_restantes<0?'—':s.dias_restantes.toFixed(1)+' dias'}
&nbsp; consumo ${s.consumo_diario_ml.toFixed(0)} mL/dia<br><small>MQTT ${s.mqtt?'online':'offline'} · fila ${s.fila_offline} · RSSI ${s.wifi_rssi}</small>`;
vasos.innerHTML=s.vasos.map(v=>`<form class="card" onsubmit="return salvar(event,${v.vaso})">
<h3>Vaso ${v.vaso} — <span class="estado">${v.estado}</span> · ${v.umidade.toFixed(1)}% (adc ${v.adc})</h3>
<div class="bar"><i style="width:${v.umidade}%"></i></div><div class="vaso">
${f('limite_minimo',v.limite_minimo)}${f('limite_recuperacao',v.limite_recuperacao)}${f('pulso_ms',v.pulso_ms)}
${f('espera_ms',v.espera_ms)}${f('tempo_max_bomba_ms',v.tempo_max_bomba_ms)}${f('vazao_ml_s',v.vazao_ml_s)}
${f('adc_seco',v.adc_seco)}${f('adc_molhado',v.adc_molhado)}
<div><label>habilitado</label><input name="habilitado" type="checkbox" ${v.habilitado?'checked':''}></div>
<button>Salvar</button><button type="button" onclick="post('/api/calibrar',{vaso:${v.vaso},ms:10000})">Bomba 10 s</button>
</div></form>`).join('')}
async function salvar(e,vaso){e.preventDefault();const d={vaso};for(const el of e.target.elements){if(!el.name)continue;
d[el.name]=el.type=='checkbox'?el.checked:+el.value}await post('/api/config',d);return false}
async function post(u,b){const r=await fetch(u,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(b)});
const j=await r.json();if(!r.ok)alert(j.erro||'erro');carregar()}
carregar();setInterval(carregar,10000);
</script></body></html>)HTML";

    void json(int codigo, const JsonDocument& doc) {
        String s; serializeJson(doc, s);
        server.send(codigo, "application/json", s);
    }
    void erro(const char* msg) { JsonDocument d; d["erro"] = msg; json(400, d); }

    void handleEstado() {
        JsonDocument d;
        d["nivel"] = Irrigacao::reservatorioBaixo() ? "baixo" : "normal";
        d["volume_estimado_ml"] = Autonomia::volumeRestanteMl();
        d["dias_restantes"] = Autonomia::diasRestantes();
        d["consumo_diario_ml"] = Autonomia::consumoDiarioMl();
        d["mqtt"] = Rede::conectado();
        d["fila_offline"] = Armazenamento::tamanhoFila();
        d["wifi_rssi"] = Rede::rssi();
        JsonArray arr = d["vasos"].to<JsonArray>();
        for (uint8_t i = 0; i < NUM_VASOS; i++) {
            Vaso& v = Irrigacao::vaso(i);
            JsonObject o = arr.add<JsonObject>();
            o["vaso"] = i + 1; o["estado"] = estadoParaTexto(v.estado);
            o["umidade"] = v.umidade; o["adc"] = v.adc;
            o["limite_minimo"] = v.cfg.limiteMinimo; o["limite_recuperacao"] = v.cfg.limiteRecuperacao;
            o["pulso_ms"] = v.cfg.pulsoMs; o["espera_ms"] = v.cfg.esperaMs;
            o["tempo_max_bomba_ms"] = v.cfg.tempoMaxBombaMs; o["vazao_ml_s"] = v.cfg.vazaoMlS;
            o["adc_seco"] = v.cfg.adcSeco; o["adc_molhado"] = v.cfg.adcMolhado;
            o["habilitado"] = v.cfg.habilitado;
        }
        json(200, d);
    }

    bool lerCorpo(JsonDocument& d) {
        if (!server.hasArg("plain")) { erro("corpo vazio"); return false; }
        if (deserializeJson(d, server.arg("plain"))) { erro("json inválido"); return false; }
        return true;
    }

    void handleConfig() {
        JsonDocument d; if (!lerCorpo(d)) return;
        int vaso = d["vaso"] | 0;
        if (vaso < 1 || vaso > NUM_VASOS) return erro("vaso inválido");
        ConfigVaso c = Irrigacao::vaso(vaso - 1).cfg;
        c.limiteMinimo      = d["limite_minimo"]      | c.limiteMinimo;
        c.limiteRecuperacao = d["limite_recuperacao"] | c.limiteRecuperacao;
        c.pulsoMs           = d["pulso_ms"]           | c.pulsoMs;
        c.esperaMs          = d["espera_ms"]          | c.esperaMs;
        c.tempoMaxBombaMs   = d["tempo_max_bomba_ms"] | c.tempoMaxBombaMs;
        c.vazaoMlS          = d["vazao_ml_s"]         | c.vazaoMlS;
        c.adcSeco           = d["adc_seco"]           | c.adcSeco;
        c.adcMolhado        = d["adc_molhado"]        | c.adcMolhado;
        c.habilitado        = d["habilitado"]         | c.habilitado;

        // Validação
        if (c.limiteMinimo > 100 || c.limiteRecuperacao > 100) return erro("limites devem estar entre 0 e 100");
        if (c.limiteRecuperacao <= c.limiteMinimo) return erro("limite_recuperacao deve ser maior que limite_minimo");
        if (c.pulsoMs < 500 || c.pulsoMs > 60000) return erro("pulso_ms entre 500 e 60000");
        if (c.esperaMs < 5000 || c.esperaMs > 3600000) return erro("espera_ms entre 5000 e 3600000");
        if (c.tempoMaxBombaMs < c.pulsoMs || c.tempoMaxBombaMs > 600000) return erro("tempo_max_bomba_ms entre pulso_ms e 600000");
        if (c.vazaoMlS <= 0 || c.vazaoMlS > 500) return erro("vazao_ml_s entre 0 e 500");
        if (c.adcSeco <= c.adcMolhado) return erro("adc_seco deve ser maior que adc_molhado");

        Armazenamento::salvarConfigVaso(vaso - 1, c);
        Irrigacao::aplicarConfig(vaso - 1, c);
        String ev = "{\"ts\":" + String(Rede::epoch()) + ",\"tipo\":\"config_alterada\",\"vaso\":" + String(vaso) + "}";
        Rede::publicar("eventos", ev);
        JsonDocument r; r["ok"] = true; json(200, r);
    }

    void handleVolume() {
        JsonDocument d; if (!lerCorpo(d)) return;
        float ml = d["volume_ml"] | -1.0f;
        if (ml < 0 || ml > 100000) return erro("volume_ml entre 0 e 100000");
        Autonomia::definirVolumeInicial(ml);
        JsonDocument r; r["ok"] = true; json(200, r);
    }

    void handleReposicao() {
        JsonDocument d; if (!lerCorpo(d)) return;
        float ml = d["volume_ml"] | -1.0f;
        if (ml <= 0 || ml > 100000) return erro("volume_ml entre 1 e 100000");
        Autonomia::registrarReposicao(ml);
        String ev = "{\"ts\":" + String(Rede::epoch()) + ",\"tipo\":\"reposicao\",\"volume_ml\":" + String(ml, 0) + "}";
        Rede::publicar("eventos", ev);
        JsonDocument r; r["ok"] = true; json(200, r);
    }

    void handleCalibrar() {
        JsonDocument d; if (!lerCorpo(d)) return;
        int vaso = d["vaso"] | 0; uint32_t ms = d["ms"] | 10000;
        if (vaso < 1 || vaso > NUM_VASOS) return erro("vaso inválido");
        if (ms < 1000 || ms > 30000) return erro("ms entre 1000 e 30000");
        if (!Irrigacao::calibrarBomba(vaso - 1, ms)) return erro("reservatório baixo: calibração bloqueada");
        JsonDocument r; r["ok"] = true; json(200, r);
    }
}

namespace Web {

void iniciar() {
    if (MDNS.begin(HOSTNAME)) Serial.printf("[Web] http://%s.local\n", HOSTNAME);
    server.on("/", HTTP_GET, []() { server.send_P(200, "text/html", PAGINA); });
    server.on("/api/estado", HTTP_GET, handleEstado);
    server.on("/api/config", HTTP_POST, handleConfig);
    server.on("/api/volume", HTTP_POST, handleVolume);
    server.on("/api/reposicao", HTTP_POST, handleReposicao);
    server.on("/api/calibrar", HTTP_POST, handleCalibrar);
    server.begin();
}

void atualizar() { server.handleClient(); }

}
