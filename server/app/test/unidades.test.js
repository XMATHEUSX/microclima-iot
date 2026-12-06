import { test } from 'node:test';
import assert from 'node:assert/strict';
import { conferirSenha, gerarHash, textoIgual } from '../src/senha.js';
import { criarLimitador, criarSessoes, lerCookie } from '../src/sessao.js';
import { inteiroNaFaixa, janelaPara, lerCsv } from '../src/influx.js';
import { inscricaoValida, notificacoesDoGrafana } from '../src/push.js';
import { lerPlantas } from '../src/config.js';
import { novoCmdId } from '../src/ponte-mqtt.js';

test('senha: hash confere, não tem "$" e recusa senha errada', () => {
  const h = gerarHash('uma senha boa');
  assert.ok(!h.includes('$'));
  assert.ok(conferirSenha('uma senha boa', h));
  assert.ok(!conferirSenha('uma senha ruim', h));
  assert.ok(!conferirSenha('', h));
  assert.notEqual(h, gerarHash('uma senha boa'));  // sal diferente a cada vez
  assert.throws(() => gerarHash('curta'));
});

test('senha: hash malformado nunca lança nem aceita', () => {
  for (const ruim of ['', 'texto', 'scrypt:1:1:1:a:b', 'scrypt:16384:8:1::', 'bcrypt:x', null, undefined, 42]) {
    assert.equal(conferirSenha('qualquer', ruim), false);
  }
  assert.equal(conferirSenha(undefined, gerarHash('uma senha boa')), false);
});

test('textoIgual compara sem depender do tamanho', () => {
  assert.ok(textoIgual('admin', 'admin'));
  assert.ok(!textoIgual('admin', 'admin2'));
  assert.ok(!textoIgual('', 'admin'));
  assert.ok(!textoIgual(null, 'admin'));
});

test('sessão: token válido, adulterado e expirado', () => {
  const s = criarSessoes({ segredo: 'x'.repeat(40), duracaoMs: 1000 });
  const t = s.emitir(1_000_000);
  assert.ok(s.valido(t, 1_000_500));
  assert.ok(!s.valido(t, 1_001_001), 'expirado');
  assert.ok(!s.valido(t.slice(0, -1) + (t.endsWith('A') ? 'B' : 'A'), 1_000_500), 'assinatura alterada');
  const partes = t.split('.');
  partes[1] = String(Number(partes[1]) + 999999);
  assert.ok(!s.valido(partes.join('.'), 1_000_500), 'validade alterada');
  assert.ok(!criarSessoes({ segredo: 'y'.repeat(40) }).valido(t, 1_000_500), 'outro segredo');
  for (const lixo of ['', 'a.b.c.d', null, undefined, 'v1...', 'x'.repeat(500)]) assert.ok(!s.valido(lixo));
  assert.throws(() => criarSessoes({ segredo: 'curto' }));
});

test('sessão: atributos do cookie', () => {
  const s = criarSessoes({ segredo: 'x'.repeat(40) });
  const c = s.cookieEntrar('abc');
  for (const pedaco of ['mc_sessao=abc', 'HttpOnly', 'Secure', 'SameSite=Strict', 'Path=/']) assert.ok(c.includes(pedaco), pedaco);
  assert.ok(s.cookieSair().includes('Max-Age=0'));
  assert.ok(!criarSessoes({ segredo: 'x'.repeat(40), seguro: false }).cookieEntrar('abc').includes('Secure'));
  assert.equal(lerCookie('outro=1; mc_sessao=abc; mais=2'), 'abc');
  assert.equal(lerCookie('outro=1'), null);
  assert.equal(lerCookie(undefined), null);
});

test('limitador bloqueia depois de N erros e libera com o tempo', () => {
  const l = criarLimitador({ max: 3, janelaMs: 1000 });
  for (let i = 0; i < 3; i++) { assert.ok(!l.bloqueado('ip', 0)); l.registrarErro('ip', 0); }
  assert.ok(l.bloqueado('ip', 500));
  assert.ok(!l.bloqueado('outro', 500));
  assert.ok(!l.bloqueado('ip', 1001));
  l.registrarErro('ip', 2000); l.registrarAcerto('ip');
  assert.ok(!l.bloqueado('ip', 2000));
});

test('CSV do InfluxDB: várias tabelas, aspas e anotações', () => {
  const csv = '#datatype,string\r\n,result,table,_time,umidade\r\n,_result,0,2026-12-06T10:00:00Z,41.5\r\n,_result,0,2026-12-06T10:05:00Z,"4,2"\r\n\r\n,result,table,_time,evento\r\n,_result,1,2026-12-06T11:00:00Z,"diz ""oi"""\r\n';
  const l = lerCsv(csv);
  assert.equal(l.length, 3);
  assert.equal(l[0].umidade, '41.5');
  assert.equal(l[1].umidade, '4,2');
  assert.equal(l[2].evento, 'diz "oi"');
  assert.equal(l[2].umidade, undefined);
  assert.deepEqual(lerCsv(''), []);
});

test('números de consulta: só inteiros dentro da faixa', () => {
  assert.equal(inteiroNaFaixa('2', 1, 4, null), 2);
  assert.equal(inteiroNaFaixa(undefined, 1, 168, 24), 24);
  for (const ruim of ['0', '5', '1.5', 'abc', '1 or 1', '1"', '-1', ' ']) assert.equal(inteiroNaFaixa(ruim, 1, 4, 9), ruim === ' ' ? null : null, ruim);
  assert.equal(janelaPara(6), '1m');
  assert.equal(janelaPara(24), '5m');
  assert.equal(janelaPara(72), '15m');
  assert.equal(janelaPara(168), '1h');
});

test('inscrição de push: só HTTPS e com as duas chaves', () => {
  const boa = { endpoint: 'https://fcm.googleapis.com/fcm/send/abc', keys: { p256dh: 'k', auth: 'a' } };
  assert.ok(inscricaoValida(boa));
  assert.ok(!inscricaoValida({ ...boa, endpoint: 'http://interno:8080/x' }));
  assert.ok(!inscricaoValida({ ...boa, endpoint: 'nao e url' }));
  assert.ok(!inscricaoValida({ endpoint: boa.endpoint }));
  assert.ok(!inscricaoValida({ ...boa, keys: { p256dh: 'k' } }));
  assert.ok(!inscricaoValida(null));
});

test('webhook do Grafana vira notificações curtas', () => {
  const n = notificacoesDoGrafana({ alerts: [
    { status: 'firing', labels: { alertname: 'Reservatório em nível baixo' }, annotations: { summary: 'A boia indica nível baixo.' } },
    { status: 'resolved', labels: { alertname: 'Vaso seco', vaso_id: '2' }, annotations: {} },
  ] });
  assert.equal(n.length, 2);
  assert.equal(n[0].titulo, 'Reservatório em nível baixo');
  assert.equal(n[0].corpo, 'A boia indica nível baixo.');
  assert.equal(n[1].titulo, 'Resolvido: Vaso seco · vaso 2');
  assert.ok(n[1].corpo.length > 0);
  assert.deepEqual(notificacoesDoGrafana({}), []);
  assert.deepEqual(notificacoesDoGrafana(null), []);
  assert.equal(notificacoesDoGrafana({ alerts: Array(50).fill({ status: 'firing' }) }).length, 10);
});

test('plantas e cmd_id', () => {
  assert.deepEqual(lerPlantas('1=Manjericão;2=Tomilho'), { 1: 'Manjericão', 2: 'Tomilho' });
  assert.deepEqual(lerPlantas('1=Manjericão, 2=Hortelã pimenta'), { 1: 'Manjericão', 2: 'Hortelã pimenta' });
  assert.deepEqual(lerPlantas('9=Fora;x=y;=z;3='), {});
  assert.deepEqual(lerPlantas(undefined), {});
  for (let i = 0; i < 20; i++) assert.match(novoCmdId('app-rega'), /^[A-Za-z0-9_-]{1,40}$/);  // regra do firmware
});
