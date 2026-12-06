// Rotas HTTP do Microclima. Recebe as dependências prontas (ponte MQTT,
// InfluxDB, push), o que permite testar tudo sem rede.
import Fastify from 'fastify';
import fastifyStatic from '@fastify/static';
import { fileURLToPath } from 'node:url';
import { conferirSenha, textoIgual } from './senha.js';
import { criarLimitador, criarSessoes, lerCookie } from './sessao.js';
import { inteiroNaFaixa, TIPOS_ALERTA, TIPOS_EVENTO, TIPOS_REGA } from './influx.js';
import { notificacoesDoGrafana } from './push.js';

const PUBLICO = fileURLToPath(new URL('../public', import.meta.url));

// Rotas que não exigem sessão. /api/alertas tem autenticação própria (token).
const ROTAS_ABERTAS = new Set(['/api/login', '/api/saude', '/api/alertas']);

const SEGURANCA = {
  'Content-Security-Policy': "default-src 'self'; img-src 'self' data:; style-src 'self'; script-src 'self'; connect-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'self'",
  'X-Content-Type-Options': 'nosniff',
  'Referrer-Policy': 'no-referrer',
  'X-Frame-Options': 'DENY',
  'Permissions-Policy': 'geolocation=(), camera=(), microphone=()',
};

export async function criarApp({ config, ponte, influx, push, registrar = false }) {
  const app = Fastify({ logger: registrar ? { level: 'info', redact: ['req.headers.cookie', 'req.headers.authorization'] } : false, trustProxy: true, bodyLimit: 16 * 1024 });
  const sessoes = criarSessoes({ segredo: config.login.segredoSessao, seguro: config.cookieSeguro });
  const limiteLogin = criarLimitador({ max: 5, janelaMs: 10 * 60 * 1000 });
  const limiteRega = criarLimitador({ max: 5, janelaMs: 10 * 60 * 1000 });
  const fluxos = new Set();  // conexões SSE abertas

  app.addHook('onRequest', async (req, resposta) => {
    for (const [nome, valor] of Object.entries(SEGURANCA)) resposta.header(nome, valor);
    const caminho = req.url.split('?')[0];
    if (!caminho.startsWith('/api/')) return;
    resposta.header('Cache-Control', 'no-store');
    if (ROTAS_ABERTAS.has(caminho)) return;
    if (!sessoes.valido(lerCookie(req.headers.cookie))) {
      return resposta.code(401).send({ erro: 'sessão expirada: entre de novo' });
    }
    // Toda alteração vem do próprio app, em JSON. Um formulário de outro site
    // não consegue mandar este cabeçalho (e o cookie é SameSite=Strict).
    if (req.method !== 'GET' && req.headers['x-microclima'] !== 'app') {
      return resposta.code(403).send({ erro: 'pedido recusado' });
    }
  });

  await app.register(fastifyStatic, { root: PUBLICO, cacheControl: false, setHeaders(resposta, caminho) {
    // O service worker e a página nunca ficam presos em cache velho.
    resposta.header('Cache-Control', /\.(png|svg|ico)$/.test(caminho) ? 'public, max-age=86400' : 'no-cache');
  } });

  app.get('/api/saude', async () => ({ ok: true, broker: ponte.brokerConectado }));

  // ---- Sessão ---------------------------------------------------------------
  app.post('/api/login', async (req, resposta) => {
    const ip = req.ip;
    if (limiteLogin.bloqueado(ip)) return resposta.code(429).send({ erro: 'muitas tentativas: aguarde 10 minutos' });
    const { usuario, senha } = req.body ?? {};
    // As duas conferências sempre rodam, para o tempo de resposta não dizer qual falhou.
    // O teclado do celular põe maiúscula e espaço por conta própria; a senha continua exata.
    const usuarioOk = textoIgual(String(usuario ?? '').trim().toLowerCase(), config.login.usuario.trim().toLowerCase());
    const senhaOk = conferirSenha(String(senha ?? ''), config.login.hash);
    if (!usuarioOk || !senhaOk) {
      limiteLogin.registrarErro(ip);
      return resposta.code(401).send({ erro: 'usuário ou senha incorretos' });
    }
    limiteLogin.registrarAcerto(ip);
    resposta.header('Set-Cookie', sessoes.cookieEntrar(sessoes.emitir()));
    return { ok: true };
  });

  app.post('/api/logout', async (_req, resposta) => {
    resposta.header('Set-Cookie', sessoes.cookieSair());
    return { ok: true };
  });

  // ---- Leitura --------------------------------------------------------------
  const retrato = () => ({ ...ponte.retrato(), plantas: config.plantas, grafana: config.urlGrafana, push: { ativo: push.ativo, chave: push.publica } });

  app.get('/api/estado', async () => retrato());

  // Tempo real por Server-Sent Events: o navegador reconecta sozinho se cair.
  app.get('/api/stream', (req, resposta) => {
    resposta.hijack();
    const saida = resposta.raw;
    saida.writeHead(200, { ...SEGURANCA, 'Content-Type': 'text/event-stream; charset=utf-8', 'Cache-Control': 'no-store', Connection: 'keep-alive', 'X-Accel-Buffering': 'no' });
    const escrever = (tipo, dados) => saida.write(`event: ${tipo}\ndata: ${JSON.stringify(dados)}\n\n`);
    escrever('estado', retrato());
    const fluxo = { escrever };
    fluxos.add(fluxo);
    const pulso = setInterval(() => saida.write(': pulso\n\n'), 25000);  // mantém a conexão viva nos proxies
    req.raw.on('close', () => { clearInterval(pulso); fluxos.delete(fluxo); });
  });
  ponte.on('mudou', ({ tipo, dados }) => { for (const f of fluxos) f.escrever(tipo, dados); });

  app.get('/api/historico', async (req, resposta) => {
    const vaso = inteiroNaFaixa(req.query.vaso, 1, 4, null);
    const horas = inteiroNaFaixa(req.query.horas, 1, 168, 24);
    if (vaso === null || horas === null) return resposta.code(400).send({ erro: 'informe vaso (1 a 4) e horas (1 a 168)' });
    try {
      const [pontos, regas] = await Promise.all([influx.historico(vaso, horas), influx.eventos({ limite: 100, horas, vaso, tipos: TIPOS_REGA })]);
      return { vaso, horas, pontos, regas };
    } catch (e) {
      req.log?.error?.(e);
      return resposta.code(502).send({ erro: 'não foi possível ler o histórico agora' });
    }
  });

  app.get('/api/eventos', async (req, resposta) => {
    const limite = inteiroNaFaixa(req.query.limite, 1, 200, 50);
    if (limite === null) return resposta.code(400).send({ erro: 'limite deve estar entre 1 e 200' });
    let tipos = null;
    if (req.query.tipo === 'alerta') tipos = TIPOS_ALERTA;
    else if (req.query.tipo !== undefined) {
      if (!TIPOS_EVENTO.includes(req.query.tipo)) return resposta.code(400).send({ erro: 'tipo de evento desconhecido' });
      tipos = [req.query.tipo];
    }
    try {
      return { eventos: await influx.eventos({ limite, tipos }), notificacoes: push.recentes };
    } catch (e) {
      req.log?.error?.(e);
      // Sem o banco, ainda há os eventos que chegaram desde que o backend subiu.
      const daMemoria = ponte.eventos.filter((e2) => !tipos || tipos.includes(e2.evento)).slice(0, limite)
        .map((e2) => ({ ...e2, t: e2.ts_ms ?? Date.parse(e2.timestamp) }));
      return { eventos: daMemoria, notificacoes: push.recentes, parcial: true };
    }
  });

  // ---- Comandos -------------------------------------------------------------
  const idVaso = (req) => inteiroNaFaixa(req.params.id, 1, 4, null);

  app.post('/api/vasos/:id/limites', async (req, resposta) => {
    const vaso = idVaso(req);
    const { limite_seco: seco, limite_retorno: retorno } = req.body ?? {};
    if (vaso === null) return resposta.code(400).send({ erro: 'vaso inválido' });
    if (![seco, retorno].every((v) => typeof v === 'number' && Number.isFinite(v) && v >= 0 && v <= 100)) {
      return resposta.code(400).send({ erro: 'informe limite_seco e limite_retorno entre 0 e 100' });
    }
    // A validação de verdade (faixas, distância mínima) é do firmware; aqui só o formato.
    const r = await ponte.comando('comando/config', { vasos: [{ vaso_id: vaso, limite_seco: seco, limite_retorno: retorno }] }, { prefixoId: 'app-cfg' });
    return resposta.code(r.ok ? 200 : 409).send({ ok: !!r.ok, motivo: r.motivo ?? null, erros: r.erros ?? [] });
  });

  app.post('/api/vasos/:id/regar', async (req, resposta) => {
    const vaso = idVaso(req);
    if (vaso === null) return resposta.code(400).send({ erro: 'vaso inválido' });
    // Regar pede a senha de novo: um celular destravado e esquecido não basta.
    if (limiteRega.bloqueado(req.ip)) return resposta.code(429).send({ erro: 'muitas tentativas: aguarde 10 minutos' });
    if (!conferirSenha(String(req.body?.senha ?? ''), config.login.hash)) {
      limiteRega.registrarErro(req.ip);
      return resposta.code(401).send({ erro: 'senha incorreta', motivo: 'senha_incorreta' });
    }
    limiteRega.registrarAcerto(req.ip);
    // O pedido leva só o vaso. Duração e travas são do ESP32.
    const r = await ponte.comando('comando/regar', { vaso_id: vaso }, { prefixoId: 'app-rega' });
    return resposta.code(r.ok ? 200 : 409).send({ ok: !!r.ok, motivo: r.motivo ?? null, erros: r.erros ?? [], duracao_ms: r.duracao_ms ?? null, umidade: r.umidade ?? null });
  });

  // ---- Notificações ---------------------------------------------------------
  app.post('/api/push/inscrever', async (req, resposta) => {
    if (!push.ativo) return resposta.code(503).send({ erro: 'notificações não configuradas no servidor' });
    if (!(await push.inscrever(req.body))) return resposta.code(400).send({ erro: 'inscrição inválida' });
    return { ok: true };
  });

  app.post('/api/push/cancelar', async (req) => {
    if (typeof req.body?.endpoint === 'string') await push.remover(req.body.endpoint);
    return { ok: true };
  });

  app.post('/api/push/testar', async () => {
    const r = await push.enviar({ titulo: 'Microclima', corpo: 'As notificações estão funcionando.', etiqueta: 'teste', recebido_ms: Date.now() });
    return { ok: true, ...r, inscricoes: push.total() };
  });

  // Webhook do Grafana. Sem sessão: autentica pelo token no cabeçalho.
  app.post('/api/alertas', async (req, resposta) => {
    const cabecalho = String(req.headers.authorization ?? '');
    const token = cabecalho.startsWith('Bearer ') ? cabecalho.slice(7) : '';
    if (!config.tokenAlertas || !textoIgual(token, config.tokenAlertas)) return resposta.code(401).send({ erro: 'token inválido' });
    const notificacoes = notificacoesDoGrafana(req.body);
    for (const n of notificacoes) await push.enviar(n);
    return { ok: true, recebidos: notificacoes.length };
  });

  app.setNotFoundHandler((req, resposta) => {
    if (req.url.startsWith('/api/')) return resposta.code(404).send({ erro: 'rota inexistente' });
    return resposta.sendFile('index.html');  // o app trata as próprias telas
  });

  return app;
}
