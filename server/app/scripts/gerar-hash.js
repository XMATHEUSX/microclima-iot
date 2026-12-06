#!/usr/bin/env node
// Gera o valor de APP_LOGIN_HASH. A senha é lida do terminal sem aparecer na
// tela e não vai para o histórico do shell:
//
//   node scripts/gerar-hash.js
import { gerarHash } from '../src/senha.js';

function perguntar(texto) {
  return new Promise((resolver) => {
    process.stderr.write(texto);
    const entrada = process.stdin;
    let valor = '';
    if (entrada.isTTY) entrada.setRawMode(true);
    entrada.resume();
    entrada.setEncoding('utf8');
    entrada.on('data', function aoDigitar(c) {
      for (const ch of c) {
        if (ch === '\n' || ch === '\r' || ch === '\u0004') {
          if (entrada.isTTY) entrada.setRawMode(false);
          entrada.pause(); entrada.off('data', aoDigitar);
          process.stderr.write('\n');
          return resolver(valor);
        }
        if (ch === '\u0003') process.exit(130);
        if (ch === '\u007f') valor = valor.slice(0, -1); else valor += ch;
      }
    });
  });
}

const senha = await perguntar('Senha do app (mínimo 8 caracteres): ');
const repete = process.stdin.isTTY ? await perguntar('Repita a senha: ') : senha;
if (senha !== repete) { console.error('As senhas não conferem.'); process.exit(1); }
try {
  console.log(`APP_LOGIN_HASH=${gerarHash(senha)}`);
} catch (e) { console.error(e.message); process.exit(1); }
