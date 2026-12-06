// Microclima — app do celular. JS puro, sem etapa de build.
//
// Regra da casa: todo texto que vem de fora (nome de planta, mensagem do
// firmware, alerta) passa por esc() antes de entrar em HTML.

const $ = (seletor, raiz = document) => raiz.querySelector(seletor);
const esc = (t) => String(t ?? '').replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' })[c]);

const tela = $('#tela');
const aviso = $('#aviso');
const abas = $('#abas');

// Sem leitura por mais que isto, o dispositivo é tratado como fora do ar
// (a telemetria normal chega a cada 60 s).
const SEM_CONTATO_MS = 4 * 60 * 1000;

const app = {
  dados: null,          // retrato de /api/estado, atualizado pelo SSE
  fluxo: null,          // EventSource
  servidorOk: true,     // conexão do celular com o backend
  historico: new Map(), // vaso -> {pontos, regas, lidoEm}
  alertas: null,
  mensagemLimites: null,
};

// ---------------------------------------------------------------- utilidades
async function api(caminho, corpo) {
  const opcoes = { credentials: 'same-origin', headers: { 'X-Microclima': 'app' } };
  if (corpo !== undefined) {
    opcoes.method = 'POST';
    opcoes.headers['Content-Type'] = 'application/json';
    opcoes.body = JSON.stringify(corpo);
  }
  let resposta;
  try {
    resposta = await fetch(caminho, opcoes);
  } catch {
    return { status: 0, dados: { erro: 'Sem conexão com o servidor.' } };
  }
  let dados = {};
  try { dados = await resposta.json(); } catch { /* resposta sem corpo */ }
  if (resposta.status === 401 && caminho !== '/api/login' && !caminho.endsWith('/regar')) mostrarEntrada();
  return { status: resposta.status, dados };
}

function haQuanto(ms, agora = Date.now()) {
  if (!ms) return 'nunca';
  const s = Math.max(0, Math.round((agora - ms) / 1000));
  if (s < 10) return 'agora';
  if (s < 90) return `há ${s} s`;
  const min = Math.round(s / 60);
  if (min < 90) return `há ${min} min`;
  const h = Math.round(min / 60);
  if (h < 36) return `há ${h} h`;
  return `há ${Math.round(h / 24)} dias`;
}

const hora = (ms) => new Date(ms).toLocaleTimeString('pt-BR', { hour: '2-digit', minute: '2-digit' });
const diaHora = (ms) => {
  const d = new Date(ms);
  const hoje = new Date().toDateString() === d.toDateString();
  return hoje ? hora(ms) : `${d.toLocaleDateString('pt-BR', { day: '2-digit', month: '2-digit' })} ${hora(ms)}`;
};
const pct = (v) => (typeof v === 'number' && Number.isFinite(v) ? `${Math.round(v)}%` : '—');
const num = (v, casas = 0) => (typeof v === 'number' && Number.isFinite(v) ? v.toLocaleString('pt-BR', { maximumFractionDigits: casas }) : '—');

// ------------------------------------------------------- leitura do retrato
function idsDosVasos() {
  const d = app.dados;
  if (!d) return [];
  // A configuração diz quais vasos estão habilitados. Vaso desabilitado não
  // publica leitura, então o cache dele pode ser antigo: não é mostrado.
  if (Array.isArray(d.config?.vasos)) return d.config.vasos.filter((v) => v.habilitado).map((v) => v.vaso_id).sort();
  return Object.values(d.vasos ?? {}).filter((v) => v.habilitado !== false).map((v) => v.vaso_id).sort();
}

const nomeDaPlanta = (id) => app.dados?.plantas?.[id] || `Vaso ${id}`;

function limitesDo(id) {
  const c = app.dados?.config?.vasos?.find((v) => v.vaso_id === id);
  const l = app.dados?.vasos?.[id];
  return { seco: c?.limite_seco ?? l?.limite_seco ?? null, retorno: c?.limite_retorno ?? l?.limite_retorno ?? null };
}

function situacao() {
  const d = app.dados;
  if (!app.servidorOk) return { ok: false, curto: 'Sem conexão', longo: 'Sem conexão com o servidor. Os valores abaixo podem estar desatualizados.' };
  if (!d) return { ok: false, curto: 'Carregando', longo: '' };
  if (!d.broker_conectado) return { ok: false, curto: 'Servidor fora', longo: 'O servidor perdeu a conexão com o MQTT. Os valores abaixo não estão sendo atualizados.' };
  const ultimo = d.ultimo_contato_ms;
  const desligou = d.dispositivo?.online === false;
  const calado = !ultimo || Date.now() - ultimo > SEM_CONTATO_MS;
  if (desligou || calado) {
    const quando = ultimo ? `Última leitura ${haQuanto(ultimo)}.` : 'Nenhuma leitura desde que o servidor iniciou.';
    return { ok: false, curto: 'Offline', longo: `Dispositivo offline. ${quando} A rega automática continua funcionando sem internet.` };
  }
  return { ok: true, curto: 'Online', longo: '' };
}

function textoDoEstado(v, limites) {
  if (!v) return { texto: 'Sem leitura ainda', classe: '' };
  if (v.sensor_ok === false) return { texto: 'Sensor sem leitura', classe: 'falha' };
  switch (v.estado) {
    case 'regando': return { texto: 'Regando agora', classe: 'regando' };
    case 'estabilizando': return { texto: 'Água assentando', classe: 'regando' };
    case 'pendente': return { texto: 'Vai regar em instantes', classe: 'seco' };
    case 'falha': return { texto: 'Regou e a terra não umedeceu', classe: 'falha' };
    case 'desabilitado': return { texto: 'Desabilitado', classe: '' };
    default:
      if (limites.seco !== null && typeof v.umidade === 'number' && v.umidade < limites.seco) return { texto: 'Terra seca', classe: 'seco' };
      return { texto: 'Terra úmida', classe: '' };
  }
}

// --------------------------------------------------------------- componentes
function regua(umidade, limites) {
  const u = typeof umidade === 'number' ? Math.min(100, Math.max(0, umidade)) : 0;
  const seco = limites.seco !== null && typeof umidade === 'number' && umidade < limites.seco;
  const marca = (x) => (x === null ? '' : `<line class="marca" x1="${x}" x2="${x}" y1="0" y2="14"/>`);
  return `<svg class="regua" viewBox="0 0 100 14" preserveAspectRatio="none" aria-hidden="true">
    <rect class="trilho" x="0" y="4" width="100" height="6" rx="3"/>
    <rect class="nivel${seco ? ' seco' : ''}" x="0" y="4" width="${u}" height="6" rx="3"/>
    ${marca(limites.seco)}${marca(limites.retorno)}
  </svg>`;
}

function cartaoVaso(id, comoLink) {
  const v = app.dados.vasos?.[id];
  const limites = limitesDo(id);
  const est = textoDoEstado(v, limites);
  const fora = !situacao().ok;
  // Na tela do vaso o nome já está no título: o cartão começa pelo número.
  const corpo = `
    ${comoLink ? `<div class="vaso-cabeca">
      <span class="vaso-nome">${esc(nomeDaPlanta(id))}</span>
      <span class="vaso-num">Vaso ${id}</span>
    </div>` : ''}
    <div class="umidade">
      <strong>${typeof v?.umidade === 'number' ? `${Math.round(v.umidade)}<small>%</small>` : '—'}</strong>
      <span class="estado ${est.classe}">${esc(est.texto)}</span>
    </div>
    ${regua(v?.umidade, limites)}
    <div class="legenda">
      <span>Rega abaixo de ${pct(limites.seco)}, até ${pct(limites.retorno)}</span>
      <span>${v ? esc(haQuanto(v.recebido_ms)) : ''}</span>
    </div>`;
  const rotulo = `${nomeDaPlanta(id)}, umidade ${pct(v?.umidade)}, ${est.texto}`;
  return comoLink
    ? `<a class="cartao${fora ? ' fora' : ''}" href="#/vaso/${id}" aria-label="${esc(rotulo)}">${corpo}</a>`
    : `<section class="cartao${fora ? ' fora' : ''}">${corpo}</section>`;
}

function cabecalho(titulo, sub) {
  const s = situacao();
  return `<header class="topo">
    <div><h1>${esc(titulo)}</h1>${sub ? `<p class="sub">${esc(sub)}</p>` : ''}</div>
    <span class="situacao${s.ok ? '' : ' fora'}">${esc(s.curto)}</span>
  </header>`;
}

function textoAutonomia(a) {
  if (!a) return '—';
  if (a.disponivel && typeof a.dias_restantes === 'number') {
    if (a.dias_restantes <= 0) return 'Balde vazio';
    return `${num(a.dias_restantes, 1)} ${a.dias_restantes === 1 ? 'dia' : 'dias'}`;
  }
  return 'Ainda sem estimativa';
}

// --------------------------------------------------------------------- telas
function telaInicio() {
  const d = app.dados;
  const ids = idsDosVasos();
  const boiaBaixa = d.reservatorio?.nivel_baixo === true || d.dispositivo?.boia === 'baixo';
  const a = d.autonomia;
  const disp = d.dispositivo;
  const motivoAutonomia = a && !a.disponivel && a.motivo ? `<p class="dica">${esc(a.motivo.replace(/^dados insuficientes:\s*/, 'Falta: '))}.</p>` : '';

  tela.innerHTML = `
    ${cabecalho('Microclima', `${ids.length} ${ids.length === 1 ? 'vaso' : 'vasos'} na varanda`)}
    ${ids.length ? ids.map((id) => cartaoVaso(id, true)).join('') : '<p class="cartao vazio">Nenhum vaso habilitado. Habilite um vaso na página local do ESP32.</p>'}

    <h2 class="secao">Balde</h2>
    <section class="cartao">
      <dl class="pares">
        <div><dt>Nível</dt><dd class="${boiaBaixa ? 'ruim' : ''}">${d.reservatorio || disp ? (boiaBaixa ? 'Baixo: encha o balde' : 'Normal') : '—'}</dd></div>
        <div><dt>Água para</dt><dd>${esc(textoAutonomia(a))}</dd></div>
        <div><dt>Gasto hoje</dt><dd>${typeof a?.consumo_hoje_ml === 'number' ? `${num(a.consumo_hoje_ml)} mL` : '—'}</dd></div>
        <div><dt>Média por dia</dt><dd>${typeof a?.consumo_medio_diario_ml === 'number' ? `${num(a.consumo_medio_diario_ml)} mL` : '—'}</dd></div>
      </dl>
      ${motivoAutonomia}
    </section>

    <h2 class="secao">Dispositivo</h2>
    <section class="cartao">
      <dl class="pares">
        <div><dt>Último contato</dt><dd>${esc(haQuanto(d.ultimo_contato_ms))}</dd></div>
        <div><dt>Sinal Wi-Fi</dt><dd>${typeof disp?.rssi === 'number' ? `${disp.rssi} dBm` : '—'}</dd></div>
        <div><dt>Firmware</dt><dd>${esc(disp?.firmware ?? '—')}</dd></div>
        <div><dt>Fila offline</dt><dd>${typeof disp?.fila_bytes === 'number' ? (disp.fila_bytes ? `${num(disp.fila_bytes / 1024, 1)} kB` : 'Vazia') : '—'}</dd></div>
      </dl>
    </section>

    <div class="rodape">
      <div id="bloco-push"></div>
      ${d.grafana ? `<a class="cartao" href="${esc(d.grafana)}" target="_blank" rel="noopener">Abrir o painel completo no Grafana</a>` : ''}
      <button type="button" class="secundario largo" id="sair">Sair</button>
    </div>`;
  $('#sair').addEventListener('click', sair);
  desenharBlocoPush();
}

function grafico(pontos, regas, horas) {
  const L = 340, A = 170, esq = 28, dir = 6, topo = 8, base = 22;
  const fim = Date.now(), ini = fim - horas * 3600 * 1000;
  const x = (t) => esq + ((t - ini) / (fim - ini)) * (L - esq - dir);
  const y = (v) => topo + (1 - Math.min(100, Math.max(0, v)) / 100) * (A - topo - base);

  // Uma linha por trecho contínuo: um buraco nos dados (ESP32 offline) aparece como buraco.
  const intervalos = pontos.slice(1).map((p, i) => p.t - pontos[i].t).sort((a, b) => a - b);
  const passo = intervalos.length ? intervalos[Math.floor(intervalos.length / 2)] : 0;  // mediana
  const caminho = (campo) => {
    let d = '', anterior = null;
    for (const p of pontos) {
      if (typeof p[campo] !== 'number') continue;
      const novoTrecho = anterior === null || (passo && p.t - anterior > passo * 3);
      d += `${novoTrecho ? 'M' : 'L'}${x(p.t).toFixed(1)} ${y(p[campo]).toFixed(1)}`;
      anterior = p.t;
    }
    return d;
  };
  const grade = [0, 25, 50, 75, 100].map((v) => `<line class="grade" x1="${esq}" x2="${L - dir}" y1="${y(v)}" y2="${y(v)}"/><text class="eixo" x="${esq - 5}" y="${y(v) + 3}" text-anchor="end">${v}</text>`).join('');
  const marcasHora = [];
  const cada = horas <= 24 ? 6 : 24;
  const t0 = new Date(ini); t0.setMinutes(0, 0, 0);
  for (let t = t0.getTime(); t <= fim; t += 3600 * 1000) {
    const h = new Date(t).getHours();
    if (t >= ini && h % cada === 0) marcasHora.push(`<text class="eixo" x="${x(t).toFixed(1)}" y="${A - 6}" text-anchor="middle">${String(h).padStart(2, '0')}h</text>`);
  }
  const gotas = regas.map((r) => `<circle class="rega" cx="${x(r.t).toFixed(1)}" cy="${A - base - 4}" r="3.2"/>`).join('');
  const resumo = pontos.length ? `Umidade nas últimas ${horas} horas, de ${pct(Math.min(...pontos.map((p) => p.umidade ?? 101)))} a ${pct(Math.max(...pontos.map((p) => p.umidade ?? -1)))}, com ${regas.length} regas.` : 'Sem dados no período.';
  return `<svg class="grafico" viewBox="0 0 ${L} ${A}" role="img" aria-label="${esc(resumo)}">
    ${grade}${marcasHora.join('')}
    <path class="lim seco" d="${caminho('limite_seco')}"/>
    <path class="lim retorno" d="${caminho('limite_retorno')}"/>
    <path class="umid" d="${caminho('umidade')}"/>
    ${gotas}
  </svg>
  <div class="chaves"><span>Umidade</span><span class="c-seco">Começa a regar</span><span class="c-retorno">Para de regar</span><span class="c-rega">Rega</span></div>`;
}

const NOMES_REGA = { bomba_acionada: 'Rega automática', rega_manual: 'Rega pelo app', bomba_interrompida: 'Rega interrompida' };

function telaVaso(id) {
  if (!idsDosVasos().includes(id)) { location.hash = '#/'; return; }
  const limites = limitesDo(id);
  const h = app.historico.get(id);
  const hoje = new Date(); hoje.setHours(0, 0, 0, 0);
  const regasHoje = (h?.regas ?? []).filter((r) => r.t >= hoje.getTime());
  const mlHoje = regasHoje.reduce((s, r) => s + (r.consumo_estimado_ml ?? 0), 0);

  tela.innerHTML = `
    <a class="voltar" href="#/">‹ Vasos</a>
    <div id="vivo">${cabecalho(nomeDaPlanta(id), `Vaso ${id}`)}${cartaoVaso(id, false)}</div>

    <button type="button" class="agua" id="abrir-rega">Regar agora</button>

    <h2 class="secao">Últimas 24 horas</h2>
    <section class="cartao" id="bloco-grafico">${h ? grafico(h.pontos, h.regas, 24) : '<p class="vazio">Carregando o histórico…</p>'}</section>

    <h2 class="secao">Regas de hoje</h2>
    <section class="cartao" id="bloco-regas">
      ${!h ? '<p class="vazio">Carregando…</p>' : regasHoje.length ? `<ul class="lista">${regasHoje.map((r) => `<li>
          <span>${esc(NOMES_REGA[r.evento] ?? r.evento)}<span class="detalhe">${r.duracao_ms ? `${num(r.duracao_ms / 1000, 1)} s` : ''}${r.consumo_estimado_ml ? ` · ${num(r.consumo_estimado_ml)} mL` : ''}${typeof r.umidade === 'number' ? ` · estava em ${pct(r.umidade)}` : ''}</span></span>
          <span class="quando">${hora(r.t)}</span></li>`).join('')}</ul>
          ${mlHoje ? `<p class="dica">Total de hoje: ${num(mlHoje)} mL.</p>` : ''}` : '<p class="vazio">Nenhuma rega hoje.</p>'}
    </section>

    <h2 class="secao">Limites</h2>
    <form class="cartao" id="form-limites" novalidate>
      <div class="campos">
        <div><label for="lim-seco">Regar abaixo de (%)</label><input id="lim-seco" inputmode="decimal" type="number" min="0" max="95" step="1" value="${esc(limites.seco ?? '')}" required></div>
        <div><label for="lim-retorno">Parar em (%)</label><input id="lim-retorno" inputmode="decimal" type="number" min="5" max="100" step="1" value="${esc(limites.retorno ?? '')}" required></div>
      </div>
      <p class="dica">O segundo valor precisa ficar ao menos 5 pontos acima do primeiro.</p>
      <p id="limites-resultado" class="resultado" role="status" aria-live="polite" hidden></p>
      <div class="acoes"><button type="submit" id="salvar-limites">Salvar limites</button></div>
    </form>`;

  $('#abrir-rega').addEventListener('click', () => abrirDialogoRega(id));
  $('#form-limites').addEventListener('submit', (e) => { e.preventDefault(); salvarLimites(id); });
  if (!h || Date.now() - h.lidoEm > 60000) carregarHistorico(id);
}

async function carregarHistorico(id) {
  const r = await api(`/api/historico?vaso=${id}&horas=24`);
  if (rotaAtual().vaso !== id) return;
  if (r.status === 200) {
    app.historico.set(id, { pontos: r.dados.pontos, regas: r.dados.regas, lidoEm: Date.now() });
    // Redesenha só gráfico e regas: o formulário de limites pode estar em uso.
    const foco = document.activeElement?.id;
    const valores = [$('#lim-seco')?.value, $('#lim-retorno')?.value];
    telaVaso(id);
    if (valores[0] !== undefined) { $('#lim-seco').value = valores[0]; $('#lim-retorno').value = valores[1]; }
    if (foco) document.getElementById(foco)?.focus();
  } else if (r.status !== 401) {
    $('#bloco-grafico').innerHTML = `<p class="vazio">${esc(r.dados.erro ?? 'Não foi possível ler o histórico.')}</p>`;
    $('#bloco-regas').innerHTML = '<p class="vazio">Sem dados.</p>';
  }
}

async function salvarLimites(id) {
  const saida = $('#limites-resultado'), botao = $('#salvar-limites');
  const seco = Number($('#lim-seco').value), retorno = Number($('#lim-retorno').value);
  const mostrar = (texto, erro) => { saida.hidden = false; saida.className = `resultado${erro ? ' erro' : ''}`; saida.textContent = texto; };
  if (!$('#lim-seco').value || !$('#lim-retorno').value || !Number.isFinite(seco) || !Number.isFinite(retorno)) return mostrar('Preencha os dois valores com números.', true);
  if (retorno < seco + 5) return mostrar('O valor de parar precisa ficar ao menos 5 pontos acima do valor de regar.', true);
  botao.disabled = true; botao.textContent = 'Enviando…';
  const r = await api(`/api/vasos/${id}/limites`, { limite_seco: seco, limite_retorno: retorno });
  botao.disabled = false; botao.textContent = 'Salvar limites';
  if (r.status === 200) mostrar(`Limites gravados no ESP32: rega abaixo de ${seco}% e para em ${retorno}%.`, false);
  else mostrar(explicarRecusa(r.dados, 'Os limites não foram alterados.'), true);
}

// O firmware responde com um código (motivo) e uma frase sem acentos (erros).
// Aqui o código vira português claro; sem código conhecido, vai a frase dele.
const MOTIVOS = {
  boia_baixa: 'O balde está com pouca água. Encha o balde e tente de novo.',
  vaso_desabilitado: 'Este vaso está desabilitado.',
  sensor_invalido: 'O sensor deste vaso está sem leitura. Sem medir a umidade, o sistema não rega.',
  vaso_em_falha: 'Este vaso foi regado várias vezes e a terra não umedeceu. Verifique a mangueira e o sensor; ele fica em pausa por algumas horas.',
  vaso_em_ciclo: 'Este vaso já está sendo regado pelo modo automático.',
  bomba_ocupada: 'Outra bomba está ligada agora. Tente de novo em alguns segundos.',
  umidade_suficiente: 'A terra já está úmida o bastante. Não precisa regar.',
  intervalo_minimo: 'Este vaso foi regado pelo app há menos de 10 minutos. Espere um pouco para a água assentar.',
  vaso_invalido: 'Este vaso não existe no dispositivo.',
  sem_resposta: 'O dispositivo recebeu o pedido, mas não respondeu a tempo. Nada foi regado.',
  comando_em_andamento: 'Há outro pedido de rega em andamento. Tente de novo em alguns segundos.',
  fila_cheia: 'O dispositivo está ocupado. Tente de novo em alguns segundos.',
  sem_resposta_dispositivo: 'O dispositivo não respondeu. Ele pode estar offline; nada foi regado.',
  broker_desconectado: 'O servidor está sem conexão com o dispositivo. Nada foi regado.',
  falha_publicacao: 'Não foi possível enviar o pedido. Nada foi regado.',
  senha_incorreta: 'Senha incorreta.',
};

function explicarRecusa(dados, padrao) {
  if (dados?.motivo && MOTIVOS[dados.motivo]) {
    const umid = dados.motivo === 'umidade_suficiente' && typeof dados.umidade === 'number' ? ` Está em ${pct(dados.umidade)}.` : '';
    return MOTIVOS[dados.motivo] + umid;
  }
  return dados?.erros?.[0] || dados?.erro || padrao;
}

// --------------------------------------------------------------- regar agora
const dialogo = $('#dialogo-rega');
let vasoDoDialogo = null;

function abrirDialogoRega(id) {
  vasoDoDialogo = id;
  const pulso = app.dados?.config?.global?.pulso_ms;
  const teto = app.dados?.config?.vasos?.find((v) => v.vaso_id === id)?.tempo_maximo_bomba_ms;
  const seg = pulso && teto ? Math.min(pulso, teto) / 1000 : null;
  $('#rega-titulo').textContent = `Regar ${nomeDaPlanta(id)}`;
  $('#rega-texto').textContent = `Liga a bomba do vaso ${id} uma vez${seg ? `, por ${num(seg, 1)} segundos` : ''}. O ESP32 só rega se o balde tiver água e a terra precisar.`;
  $('#rega-campos').hidden = false;
  $('#rega-senha').value = '';
  $('#rega-resultado').hidden = true;
  $('#rega-confirmar').hidden = false;
  $('#rega-confirmar').disabled = false;
  $('#rega-confirmar').textContent = 'Regar';
  $('#rega-cancelar').textContent = 'Cancelar';
  dialogo.showModal();
  $('#rega-senha').focus();
}

$('#rega-cancelar').addEventListener('click', () => dialogo.close());

$('#rega-form').addEventListener('submit', async (e) => {
  e.preventDefault();
  const botao = $('#rega-confirmar'), saida = $('#rega-resultado');
  const senha = $('#rega-senha').value;
  if (!senha) return;
  botao.disabled = true; botao.textContent = 'Enviando…';
  const r = await api(`/api/vasos/${vasoDoDialogo}/regar`, { senha });
  $('#rega-senha').value = '';
  saida.hidden = false;
  if (r.status === 200 && r.dados.ok) {
    saida.className = 'resultado';
    saida.textContent = `Regando: ${num((r.dados.duracao_ms ?? 0) / 1000, 1)} segundos de água${typeof r.dados.umidade === 'number' ? ` (a terra estava em ${pct(r.dados.umidade)})` : ''}.`;
    $('#rega-campos').hidden = true;
    botao.hidden = true;
    $('#rega-cancelar').textContent = 'Fechar';
    $('#rega-cancelar').focus();
    app.historico.delete(vasoDoDialogo);  // a rega nova entra no gráfico na próxima leitura
    return;
  }
  botao.disabled = false; botao.textContent = 'Regar';
  const senhaErrada = r.status === 401 && r.dados.motivo === 'senha_incorreta';
  saida.className = `resultado ${senhaErrada || r.status === 0 || r.status === 429 ? 'erro' : 'neutro'}`;
  saida.textContent = r.status === 401 && !senhaErrada ? 'Sua sessão expirou. Feche e entre de novo.' : explicarRecusa(r.dados, 'Não foi possível regar agora.');
  if (senhaErrada) $('#rega-senha').focus();
  else if (r.status !== 0 && r.status !== 429) {
    // Recusa do ESP32: não adianta insistir com a mesma senha.
    $('#rega-campos').hidden = true;
    botao.hidden = true;
    $('#rega-cancelar').textContent = 'Fechar';
  }
});

// ------------------------------------------------------------------- alertas
const NOMES_ALERTA = {
  boia_baixa: ['Balde com pouca água', true],
  boia_normal: ['Balde reabastecido', false],
  falha_sem_resposta: ['Regou e a terra não umedeceu', true],
  falha_liberada: ['Vaso liberado depois da pausa', false],
  sensor_falha: ['Sensor sem leitura', true],
  sensor_recuperado: ['Sensor voltou a ler', false],
  inicializacao: ['Dispositivo reiniciou', false],
};

function telaAlertas() {
  const d = app.dados, s = situacao();
  const agora = [];
  if (!s.ok) agora.push(s.longo);
  if (d.reservatorio?.nivel_baixo === true) agora.push('O balde está com pouca água: as bombas estão bloqueadas.');
  for (const id of idsDosVasos()) {
    const v = d.vasos?.[id];
    if (v?.estado === 'falha') agora.push(`${nomeDaPlanta(id)}: regou e a terra não umedeceu.`);
    if (v?.sensor_ok === false) agora.push(`${nomeDaPlanta(id)}: sensor sem leitura.`);
  }
  const a = app.alertas;
  tela.innerHTML = `
    ${cabecalho('Alertas', 'Falhas, balde e conexão')}
    <h2 class="secao">Agora</h2>
    <section class="cartao">${agora.length ? `<ul class="lista">${agora.map((t) => `<li><span class="ruim">${esc(t)}</span></li>`).join('')}</ul>` : '<p class="vazio">Tudo certo no momento.</p>'}</section>
    <h2 class="secao">Últimos 7 dias</h2>
    <section class="cartao">${!a ? '<p class="vazio">Carregando…</p>' : a.erro ? `<p class="vazio">${esc(a.erro)}</p>` : a.eventos.length ? `<ul class="lista">${a.eventos.map((e) => {
      const [nome, ruim] = NOMES_ALERTA[e.evento] ?? [e.evento, false];
      return `<li><span class="${ruim ? 'ruim' : ''}">${esc(nome)}${e.vaso_id ? `<span class="detalhe">${esc(nomeDaPlanta(e.vaso_id))}</span>` : ''}</span><span class="quando">${esc(diaHora(e.t))}</span></li>`;
    }).join('')}</ul>` : '<p class="vazio">Nenhum alerta nos últimos 7 dias.</p>'}</section>
    ${a?.notificacoes?.length ? `<h2 class="secao">Notificações enviadas</h2><section class="cartao"><ul class="lista">${a.notificacoes.map((n) => `<li><span>${esc(n.titulo)}<span class="detalhe">${esc(n.corpo)}</span></span><span class="quando">${esc(diaHora(n.recebido_ms))}</span></li>`).join('')}</ul></section>` : ''}`;
  if (!a || Date.now() - a.lidoEm > 30000) carregarAlertas();
}

async function carregarAlertas() {
  const r = await api('/api/eventos?tipo=alerta&limite=50');
  if (r.status === 401) return;
  app.alertas = r.status === 200 ? { ...r.dados, lidoEm: Date.now() } : { erro: r.dados.erro ?? 'Não foi possível ler os alertas.', eventos: [], lidoEm: Date.now() };
  if (rotaAtual().nome === 'alertas') telaAlertas();
}

// -------------------------------------------------------------- notificações
const ehIos = /iphone|ipad|ipod/i.test(navigator.userAgent);
const instalado = window.matchMedia('(display-mode: standalone)').matches || navigator.standalone === true;

function chaveParaBytes(base64url) {
  const b64 = (base64url + '='.repeat((4 - (base64url.length % 4)) % 4)).replace(/-/g, '+').replace(/_/g, '/');
  return Uint8Array.from(atob(b64), (c) => c.charCodeAt(0));
}

async function desenharBlocoPush(mensagem) {
  const bloco = $('#bloco-push');
  if (!bloco) return;
  const p = app.dados?.push;
  const suporta = 'serviceWorker' in navigator && 'PushManager' in window && 'Notification' in window;
  let html;
  if (!p?.ativo) html = '';
  else if (!suporta) {
    html = ehIos && !instalado
      ? '<p class="cartao dica">Para receber notificações no iPhone, instale o app: toque em Compartilhar e depois em “Adicionar à Tela de Início”. Depois abra o Microclima pelo ícone.</p>'
      : '<p class="cartao dica">Este navegador não recebe notificações.</p>';
  } else if (Notification.permission === 'denied') {
    html = '<p class="cartao dica">As notificações estão bloqueadas para este app. Libere nas configurações do celular para receber alertas.</p>';
  } else {
    const registro = await navigator.serviceWorker.ready;
    const inscricao = await registro.pushManager.getSubscription();
    html = inscricao
      ? '<div class="cartao"><p><strong>Notificações ligadas</strong> neste aparelho.</p><div class="acoes"><button type="button" class="secundario" id="push-desligar">Desligar</button><button type="button" class="secundario" id="push-testar">Enviar teste</button></div></div>'
      : '<button type="button" class="largo" id="push-ligar">Ativar notificações de alerta</button>';
  }
  if (!$('#bloco-push')) return;
  bloco.innerHTML = html + (mensagem ? `<p class="resultado ${mensagem.erro ? 'erro' : ''}" role="status">${esc(mensagem.texto)}</p>` : '');
  $('#push-ligar')?.addEventListener('click', ligarPush);
  $('#push-desligar')?.addEventListener('click', desligarPush);
  $('#push-testar')?.addEventListener('click', async () => {
    // Reenvia a inscrição antes: se o servidor a perdeu, o teste a recupera.
    const atual = await (await navigator.serviceWorker.ready).pushManager.getSubscription();
    if (atual) await api('/api/push/inscrever', atual.toJSON());
    const r = await api('/api/push/testar', {});
    desenharBlocoPush(r.status === 200 && r.dados.enviadas ? { texto: 'Teste enviado. A notificação deve chegar em instantes.' } : { texto: 'O serviço de notificações deste aparelho recusou o teste. Toque em Desligar e ative de novo.', erro: true });
  });
}

async function ligarPush() {
  try {
    if ((await Notification.requestPermission()) !== 'granted') return desenharBlocoPush({ texto: 'Sem a permissão, o app não consegue avisar.', erro: true });
    const registro = await navigator.serviceWorker.ready;
    const inscricao = await registro.pushManager.subscribe({ userVisibleOnly: true, applicationServerKey: chaveParaBytes(app.dados.push.chave) });
    const r = await api('/api/push/inscrever', inscricao.toJSON());
    if (r.status !== 200) { await inscricao.unsubscribe(); return desenharBlocoPush({ texto: r.dados.erro ?? 'O servidor recusou a inscrição.', erro: true }); }
    desenharBlocoPush({ texto: 'Pronto. Você será avisado de balde baixo, falhas e dispositivo offline.' });
  } catch {
    desenharBlocoPush({ texto: 'Não foi possível ativar as notificações neste aparelho.', erro: true });
  }
}

async function desligarPush() {
  const registro = await navigator.serviceWorker.ready;
  const inscricao = await registro.pushManager.getSubscription();
  if (inscricao) { await api('/api/push/cancelar', { endpoint: inscricao.endpoint }); await inscricao.unsubscribe(); }
  desenharBlocoPush({ texto: 'Notificações desligadas neste aparelho.' });
}

// ------------------------------------------------------------ entrada e rotas
function mostrarEntrada(mensagem) {
  app.fluxo?.close(); app.fluxo = null;
  app.dados = null;
  if (dialogo.open) dialogo.close();
  abas.hidden = true; aviso.hidden = true;
  tela.className = 'entrada';
  tela.innerHTML = `
    <img src="/icones/icone.svg" alt="" width="72" height="72">
    <h1>Microclima</h1>
    <p class="sub">Os vasos da varanda, no seu bolso.</p>
    <form id="form-entrar">
      <div class="campo"><label for="usuario">Usuário</label><input id="usuario" autocomplete="username" autocapitalize="none" spellcheck="false" required></div>
      <div class="campo"><label for="senha">Senha</label><input id="senha" type="password" autocomplete="current-password" required></div>
      <p id="entrar-resultado" class="resultado erro" role="alert" ${mensagem ? '' : 'hidden'}>${esc(mensagem ?? '')}</p>
      <div class="acoes"><button type="submit" class="largo" id="entrar">Entrar</button></div>
    </form>`;
  $('#form-entrar').addEventListener('submit', async (e) => {
    e.preventDefault();
    const botao = $('#entrar'), saida = $('#entrar-resultado');
    botao.disabled = true; botao.textContent = 'Entrando…';
    const r = await api('/api/login', { usuario: $('#usuario').value.trim(), senha: $('#senha').value });
    if (r.status === 200) return iniciar();
    botao.disabled = false; botao.textContent = 'Entrar';
    saida.hidden = false;
    saida.textContent = r.dados.erro ? r.dados.erro.charAt(0).toUpperCase() + r.dados.erro.slice(1) + '.' : 'Não foi possível entrar.';
    $('#senha').value = ''; $('#senha').focus();
  });
}

async function sair() {
  await api('/api/logout', {});
  mostrarEntrada();
}

function rotaAtual() {
  const h = location.hash.replace(/^#/, '') || '/';
  const vaso = /^\/vaso\/([1-4])$/.exec(h);
  if (vaso) return { nome: 'vaso', vaso: Number(vaso[1]) };
  if (h === '/alertas') return { nome: 'alertas' };
  return { nome: 'inicio' };
}

function desenhar() {
  if (!app.dados) return;
  const rota = rotaAtual();
  tela.className = '';
  abas.hidden = false;
  for (const a of abas.querySelectorAll('a')) {
    const ativa = a.dataset.aba === (rota.nome === 'alertas' ? 'alertas' : 'inicio');
    if (ativa) a.setAttribute('aria-current', 'page'); else a.removeAttribute('aria-current');
  }
  const s = situacao();
  aviso.hidden = s.ok || !s.longo;
  aviso.textContent = s.longo;
  if (rota.nome === 'vaso') telaVaso(rota.vaso);
  else if (rota.nome === 'alertas') telaAlertas();
  else telaInicio();
}

// Chega dado novo: na tela do vaso só o resumo muda, para não apagar o que a
// pessoa está digitando nos limites. Nas outras, redesenha tudo.
function atualizarAoVivo() {
  if (!app.dados) return;
  const rota = rotaAtual();
  if (rota.nome === 'vaso' && $('#vivo')) {
    $('#vivo').innerHTML = cabecalho(nomeDaPlanta(rota.vaso), `Vaso ${rota.vaso}`) + cartaoVaso(rota.vaso, false);
    const s = situacao();
    aviso.hidden = s.ok || !s.longo; aviso.textContent = s.longo;
  } else if (!dialogo.open) desenhar();
}

function abrirFluxo() {
  app.fluxo?.close();
  const f = new EventSource('/api/stream');
  app.fluxo = f;
  f.onopen = () => { app.servidorOk = true; atualizarAoVivo(); };
  f.onerror = async () => {
    // O navegador tenta de novo sozinho. Se a sessão acabou, volta para a entrada.
    app.servidorOk = false; atualizarAoVivo();
    const r = await api('/api/estado');
    if (r.status === 200) { app.servidorOk = true; app.dados = r.dados; atualizarAoVivo(); }
  };
  f.addEventListener('estado', (e) => { app.dados = JSON.parse(e.data); atualizarAoVivo(); });
  const parte = (tipo, aplicar) => f.addEventListener(tipo, (e) => { if (!app.dados) return; aplicar(JSON.parse(e.data)); atualizarAoVivo(); });
  parte('vaso', (v) => { app.dados.vasos = { ...app.dados.vasos, [v.vaso_id]: v }; app.dados.ultimo_contato_ms = v.recebido_ms; });
  parte('dispositivo', (v) => { app.dados.dispositivo = v; });
  parte('config', (v) => { app.dados.config = v; });
  parte('reservatorio', (v) => { app.dados.reservatorio = v; app.dados.ultimo_contato_ms = v.recebido_ms; });
  parte('autonomia', (v) => { app.dados.autonomia = v; });
  parte('ambiente', (v) => { app.dados.ambiente = v; });
  parte('broker', (v) => { app.dados.broker_conectado = v.conectado; });
  parte('evento', (v) => { app.alertas = null; if (v.vaso_id) app.historico.delete(v.vaso_id); });
}

async function iniciar() {
  const r = await api('/api/estado');
  if (r.status === 401) return;       // api() já mostrou a entrada
  if (r.status !== 200) {
    tela.className = 'entrada';
    tela.innerHTML = '<h1>Microclima</h1><p class="sub">Sem conexão com o servidor.</p><div class="acoes"><button type="button" class="largo" id="tentar">Tentar de novo</button></div>';
    $('#tentar').addEventListener('click', iniciar);
    return;
  }
  app.dados = r.dados;
  app.servidorOk = true;
  desenhar();
  abrirFluxo();
}

window.addEventListener('hashchange', () => { desenhar(); tela.focus({ preventScroll: true }); window.scrollTo(0, 0); });
// "há 30 s" envelhece sozinho, e é assim que o app percebe o dispositivo calado.
setInterval(atualizarAoVivo, 15000);
document.addEventListener('visibilitychange', () => { if (!document.hidden && app.dados && app.fluxo?.readyState === EventSource.CLOSED) abrirFluxo(); });

if ('serviceWorker' in navigator) navigator.serviceWorker.register('/sw.js').catch(() => {});
iniciar();
