import { test, beforeEach } from 'node:test';
import assert from 'node:assert/strict';
import { EventEmitter } from 'node:events';
import { criarApp } from '../src/app.js';
import { Ponte } from '../src/ponte-mqtt.js';
import { gerarHash } from '../src/senha.js';

const PREFIXO = 'microclima/irrigacao';
const SENHA = 'senha de teste 123';
const HASH = gerarHash(SENHA);

// Cliente MQTT falso: guarda o que foi publicado e deixa o teste responder.
function clienteFalso() {
  const c = new EventEmitter();
  c.publicados = [];
  c.subscribe = () => {};
  c.publish = (topico, carga, opcoes, cb) => { c.publicados.push({ topico, dados: JSON.parse(carga), opcoes }); cb?.(); };
  return c;
}

let app, ponte, cliente, enviados, consultas;

beforeEach(async () => {
  cliente = clienteFalso();
  ponte = new Ponte({ prefixo: PREFIXO }).ligar(cliente);
  cliente.emit('connect');
  enviados = []; consultas = [];
  const push = { ativo: true, publica: 'chave-publica', recentes: [], total: () => 1,
    inscrever: async (i) => !!i?.endpoint, remover: async () => {}, enviar: async (n) => { enviados.push(n); return { enviadas: 1, falhas: 0 }; } };
  const influx = {
    historico: async (vaso, horas) => { consultas.push(['historico', vaso, horas]); return [{ t: 1, umidade: 50, limite_seco: 45, limite_retorno: 65 }]; },
    eventos: async (o) => { consultas.push(['eventos', o]); return [{ t: 2, evento: 'rega_manual', vaso_id: 1 }]; },
  };
  const config = { cookieSeguro: true, login: { usuario: 'matheus', hash: HASH, segredoSessao: 's'.repeat(40) },
    tokenAlertas: 'token-do-webhook', plantas: { 1: 'Manjericão', 2: 'Tomilho' }, urlGrafana: 'https://grafana.exemplo' };
  app = await criarApp({ config, ponte, influx, push });
});

const mensagem = (sufixo, dados, retida = false) => ponte.receber(`${PREFIXO}/${sufixo}`, Buffer.from(JSON.stringify(dados)), retida);

async function entrar() {
  const r = await app.inject({ method: 'POST', url: '/api/login', payload: { usuario: 'matheus', senha: SENHA } });
  assert.equal(r.statusCode, 200);
  return r.headers['set-cookie'].split(';')[0];
}
const cabecalhos = (cookie) => ({ cookie, 'x-microclima': 'app' });

// Responde ao próximo comando publicado, como o ESP32 faria.
function responderComo(resposta) {
  const original = cliente.publish;
  cliente.publish = (topico, carga, opcoes, cb) => {
    original(topico, carga, opcoes, cb);
    setImmediate(() => mensagem('comando/resposta', { cmd_id: JSON.parse(carga).cmd_id, ...resposta }));
  };
}

test('sem sessão, a API recusa; a página e a saúde abrem', async () => {
  for (const url of ['/api/estado', '/api/historico?vaso=1', '/api/eventos', '/api/stream']) {
    assert.equal((await app.inject({ url })).statusCode, 401, url);
  }
  assert.equal((await app.inject({ method: 'POST', url: '/api/vasos/1/regar', payload: { senha: SENHA } })).statusCode, 401);
  assert.equal((await app.inject({ url: '/api/saude' })).statusCode, 200);
  const pagina = await app.inject({ url: '/' });
  assert.equal(pagina.statusCode, 200);
  assert.match(pagina.headers['content-security-policy'], /default-src 'self'/);
  assert.equal(pagina.headers['cache-control'], 'no-cache');
  assert.match((await app.inject({ url: '/icones/icone-192.png' })).headers['cache-control'], /max-age=86400/);
  assert.equal((await app.inject({ url: '/sw.js' })).headers['cache-control'], 'no-cache');
  assert.equal((await app.inject({ url: '/../src/config.js' })).statusCode === 200 && (await app.inject({ url: '/../src/config.js' })).body.includes('obrigatoria'), false, 'não serve arquivos fora de public');
});

test('login: senha errada, bloqueio por tentativas e cookie seguro', async () => {
  const errado = await app.inject({ method: 'POST', url: '/api/login', payload: { usuario: 'matheus', senha: 'errada' } });
  assert.equal(errado.statusCode, 401);
  assert.equal((await app.inject({ method: 'POST', url: '/api/login', payload: { usuario: 'outro', senha: SENHA } })).statusCode, 401);
  const ok = await app.inject({ method: 'POST', url: '/api/login', payload: { usuario: 'matheus', senha: SENHA } });
  assert.match(ok.headers['set-cookie'], /HttpOnly/);
  assert.match(ok.headers['set-cookie'], /Secure/);
  assert.match(ok.headers['set-cookie'], /SameSite=Strict/);
  for (let i = 0; i < 5; i++) await app.inject({ method: 'POST', url: '/api/login', payload: { usuario: 'matheus', senha: 'errada' } });
  const bloqueado = await app.inject({ method: 'POST', url: '/api/login', payload: { usuario: 'matheus', senha: SENHA } });
  assert.equal(bloqueado.statusCode, 429);
});

test('estado junta o último valor de cada tópico e não mostra segredos', async () => {
  const cookie = await entrar();
  mensagem('estado', { online: true, firmware: '0.1.0' }, true);
  mensagem('vaso/1/umidade', { vaso_id: 1, umidade: 52.3, estado: 'ocioso', habilitado: true });
  mensagem('vaso/2/umidade', { vaso_id: 2, umidade: 40, estado: 'ocioso', habilitado: true });
  mensagem('reservatorio/nivel', { boia: 'normal', nivel_baixo: false });
  mensagem('vaso/9/umidade', { vaso_id: 9 });   // fora da faixa: ignorado
  mensagem('vaso/1/umidade', 'não é json');
  const r = (await app.inject({ url: '/api/estado', headers: { cookie } })).json();
  assert.equal(r.vasos[1].umidade, 52.3);
  assert.equal(r.vasos[2].umidade, 40);
  assert.equal(r.vasos[9], undefined);
  assert.equal(r.dispositivo.online, true);
  assert.equal(r.plantas[1], 'Manjericão');
  assert.ok(r.ultimo_contato_ms > 0);
  const texto = JSON.stringify(r);
  for (const segredo of [HASH, 's'.repeat(40), 'token-do-webhook']) assert.ok(!texto.includes(segredo));
});

test('mensagem retida não conta como contato recente', async () => {
  mensagem('estado', { online: true }, true);
  assert.equal(ponte.retrato().ultimo_contato_ms, null);
  mensagem('autonomia', { disponivel: false });
  assert.ok(ponte.retrato().ultimo_contato_ms > 0);
});

test('evento repetido (reenvio da fila offline) entra uma vez só', () => {
  mensagem('eventos', { msg_id: '3-10', evento: 'boia_baixa' });
  mensagem('eventos', { msg_id: '3-10', evento: 'boia_baixa' });
  mensagem('eventos', { msg_id: '3-11', evento: 'boia_normal' });
  assert.equal(ponte.eventos.length, 2);
  assert.equal(ponte.eventos[0].evento, 'boia_normal');
});

test('histórico valida vaso e horas antes de consultar', async () => {
  const cookie = await entrar();
  for (const url of ['/api/historico', '/api/historico?vaso=5', '/api/historico?vaso=1&horas=999', '/api/historico?vaso=1%20or%201', '/api/historico?vaso=1&horas=2h']) {
    assert.equal((await app.inject({ url, headers: { cookie } })).statusCode, 400, url);
  }
  assert.equal(consultas.length, 0);
  const r = await app.inject({ url: '/api/historico?vaso=2&horas=24', headers: { cookie } });
  assert.equal(r.statusCode, 200);
  assert.deepEqual(consultas[0], ['historico', 2, 24]);
  assert.equal(r.json().pontos[0].umidade, 50);
});

test('eventos: filtro de tipo só aceita a lista conhecida', async () => {
  const cookie = await entrar();
  assert.equal((await app.inject({ url: '/api/eventos?tipo=x%22%20or%20true', headers: { cookie } })).statusCode, 400);
  assert.equal((await app.inject({ url: '/api/eventos?limite=5000', headers: { cookie } })).statusCode, 400);
  assert.equal((await app.inject({ url: '/api/eventos?tipo=alerta&limite=10', headers: { cookie } })).statusCode, 200);
  assert.ok(consultas.at(-1)[1].tipos.includes('boia_baixa'));
});

test('alteração sem o cabeçalho do app é recusada', async () => {
  const cookie = await entrar();
  const r = await app.inject({ method: 'POST', url: '/api/vasos/1/limites', headers: { cookie }, payload: { limite_seco: 30, limite_retorno: 50 } });
  assert.equal(r.statusCode, 403);
  assert.equal(cliente.publicados.length, 0);
});

test('limites: publica em comando/config e devolve a resposta do ESP32', async () => {
  const cookie = await entrar();
  responderComo({ ok: true, vasos_alterados: [2] });
  const r = await app.inject({ method: 'POST', url: '/api/vasos/2/limites', headers: cabecalhos(cookie), payload: { limite_seco: 30, limite_retorno: 50 } });
  assert.equal(r.statusCode, 200);
  const p = cliente.publicados[0];
  assert.equal(p.topico, `${PREFIXO}/comando/config`);
  assert.deepEqual(p.dados.vasos, [{ vaso_id: 2, limite_seco: 30, limite_retorno: 50 }]);
  assert.equal(p.opcoes.retain, false);
  assert.match(p.dados.cmd_id, /^[A-Za-z0-9_-]{1,40}$/);
  for (const ruim of [{ limite_seco: '30', limite_retorno: 50 }, { limite_seco: 30 }, { limite_seco: -1, limite_retorno: 50 }, { limite_seco: 30, limite_retorno: 101 }]) {
    assert.equal((await app.inject({ method: 'POST', url: '/api/vasos/2/limites', headers: cabecalhos(cookie), payload: ruim })).statusCode, 400);
  }
  assert.equal((await app.inject({ method: 'POST', url: '/api/vasos/7/limites', headers: cabecalhos(cookie), payload: { limite_seco: 30, limite_retorno: 50 } })).statusCode, 400);
  assert.equal(cliente.publicados.length, 1);
});

test('limites recusados pelo firmware voltam com o erro dele', async () => {
  const cookie = await entrar();
  responderComo({ ok: false, erros: ['vaso 2: limite_retorno deve ser ao menos 5 acima do limite_seco'] });
  const r = await app.inject({ method: 'POST', url: '/api/vasos/2/limites', headers: cabecalhos(cookie), payload: { limite_seco: 50, limite_retorno: 52 } });
  assert.equal(r.statusCode, 409);
  assert.match(r.json().erros[0], /ao menos 5 acima/);
});

test('regar exige a senha de novo e o pedido leva só o vaso', async () => {
  const cookie = await entrar();
  const semSenha = await app.inject({ method: 'POST', url: '/api/vasos/1/regar', headers: cabecalhos(cookie), payload: {} });
  assert.equal(semSenha.statusCode, 401);
  assert.equal((await app.inject({ method: 'POST', url: '/api/vasos/1/regar', headers: cabecalhos(cookie), payload: { senha: 'errada' } })).statusCode, 401);
  assert.equal(cliente.publicados.length, 0, 'sem senha certa, nada vai para o MQTT');

  responderComo({ ok: true, comando: 'regar', motivo: 'ok', duracao_ms: 3000, umidade: 41.2 });
  // Campos a mais no corpo (tentativa de escolher a duração) não chegam ao MQTT.
  const r = await app.inject({ method: 'POST', url: '/api/vasos/1/regar', headers: cabecalhos(cookie), payload: { senha: SENHA, duracao_ms: 60000, vaso_id: 3 } });
  assert.equal(r.statusCode, 200);
  assert.equal(r.json().duracao_ms, 3000);
  const p = cliente.publicados[0];
  assert.equal(p.topico, `${PREFIXO}/comando/regar`);
  assert.deepEqual(Object.keys(p.dados).sort(), ['cmd_id', 'vaso_id']);
  assert.equal(p.dados.vaso_id, 1);
  assert.equal(p.opcoes.retain, false);
});

test('regar recusado: o motivo do ESP32 chega ao app', async () => {
  const cookie = await entrar();
  responderComo({ ok: false, comando: 'regar', motivo: 'boia_baixa', erros: ['reservatorio em nivel baixo: bombas bloqueadas'] });
  const r = await app.inject({ method: 'POST', url: '/api/vasos/1/regar', headers: cabecalhos(cookie), payload: { senha: SENHA } });
  assert.equal(r.statusCode, 409);
  assert.equal(r.json().motivo, 'boia_baixa');
});

test('regar: muitas senhas erradas bloqueiam novas tentativas', async () => {
  const cookie = await entrar();
  for (let i = 0; i < 5; i++) await app.inject({ method: 'POST', url: '/api/vasos/1/regar', headers: cabecalhos(cookie), payload: { senha: 'errada' } });
  const r = await app.inject({ method: 'POST', url: '/api/vasos/1/regar', headers: cabecalhos(cookie), payload: { senha: SENHA } });
  assert.equal(r.statusCode, 429);
  assert.equal(cliente.publicados.length, 0);
});

test('comando sem resposta do dispositivo e sem broker', async () => {
  const lento = await ponte.comando('comando/regar', { vaso_id: 1 }, { timeoutMs: 20 });
  assert.equal(lento.ok, false);
  assert.equal(lento.motivo, 'sem_resposta_dispositivo');
  assert.equal(ponte.pendentes.size, 0);
  cliente.emit('close');
  const sem = await ponte.comando('comando/regar', { vaso_id: 1 });
  assert.equal(sem.motivo, 'broker_desconectado');
});

test('resposta de outro cmd_id não resolve o pedido errado', async () => {
  const pedido = ponte.comando('comando/config', { vasos: [] }, { timeoutMs: 50 });
  mensagem('comando/resposta', { cmd_id: 'de-outra-pessoa', ok: true });
  assert.equal((await pedido).motivo, 'sem_resposta_dispositivo');
});

test('webhook de alertas: token no cabeçalho, sem sessão', async () => {
  const corpo = { alerts: [{ status: 'firing', labels: { alertname: 'Reservatório em nível baixo' }, annotations: { summary: 'Boia baixa.' } }] };
  assert.equal((await app.inject({ method: 'POST', url: '/api/alertas', payload: corpo })).statusCode, 401);
  assert.equal((await app.inject({ method: 'POST', url: '/api/alertas', headers: { authorization: 'Bearer errado' }, payload: corpo })).statusCode, 401);
  assert.equal(enviados.length, 0);
  const r = await app.inject({ method: 'POST', url: '/api/alertas', headers: { authorization: 'Bearer token-do-webhook' }, payload: corpo });
  assert.equal(r.statusCode, 200);
  assert.equal(enviados[0].titulo, 'Reservatório em nível baixo');
});

test('push: inscrição pede sessão e formato válido', async () => {
  assert.equal((await app.inject({ method: 'POST', url: '/api/push/inscrever', payload: { endpoint: 'https://x' } })).statusCode, 401);
  const cookie = await entrar();
  assert.equal((await app.inject({ method: 'POST', url: '/api/push/inscrever', headers: cabecalhos(cookie), payload: {} })).statusCode, 400);
  assert.equal((await app.inject({ method: 'POST', url: '/api/push/inscrever', headers: cabecalhos(cookie), payload: { endpoint: 'https://x' } })).statusCode, 200);
});

test('logout apaga o cookie', async () => {
  const cookie = await entrar();
  const r = await app.inject({ method: 'POST', url: '/api/logout', headers: cabecalhos(cookie) });
  assert.match(r.headers['set-cookie'], /Max-Age=0/);
});
