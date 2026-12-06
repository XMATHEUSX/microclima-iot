// Hash de senha com scrypt (nativo do Node).
//
// Formato: scrypt:<N>:<r>:<p>:<sal base64url>:<hash base64url>
// Sem o caractere "$" de propósito: o hash fica no .env, e tanto o Docker
// Compose quanto o "source .env" dos scripts tratariam "$" como variável.
import { randomBytes, scryptSync, timingSafeEqual } from 'node:crypto';

const N = 16384, R = 8, P = 1, TAMANHO = 32;

export function gerarHash(senha) {
  if (typeof senha !== 'string' || senha.length < 8) throw new Error('a senha precisa de ao menos 8 caracteres');
  const sal = randomBytes(16);
  const hash = scryptSync(senha, sal, TAMANHO, { N, r: R, p: P });
  return ['scrypt', N, R, P, sal.toString('base64url'), hash.toString('base64url')].join(':');
}

// Nunca lança: qualquer hash malformado é só "senha errada".
export function conferirSenha(senha, guardado) {
  try {
    if (typeof senha !== 'string' || typeof guardado !== 'string') return false;
    const [alg, n, r, p, salB64, hashB64] = guardado.split(':');
    if (alg !== 'scrypt' || !salB64 || !hashB64) return false;
    const custo = { N: Number(n), r: Number(r), p: Number(p) };
    // Recusa parâmetros absurdos vindos de um .env editado à mão.
    if (!(custo.N >= 1024 && custo.N <= 1 << 20) || !(custo.r >= 1 && custo.r <= 32) || !(custo.p >= 1 && custo.p <= 4)) return false;
    const esperado = Buffer.from(hashB64, 'base64url');
    if (esperado.length < 16) return false;
    const obtido = scryptSync(senha, Buffer.from(salB64, 'base64url'), esperado.length, custo);
    return timingSafeEqual(obtido, esperado);
  } catch {
    return false;
  }
}

// Comparação de textos (usuário, token) sem vazar o tamanho nem a posição do erro.
export function textoIgual(a, b) {
  if (typeof a !== 'string' || typeof b !== 'string') return false;
  const ha = scryptSync(a, 'comparacao', 32, { N: 1024, r: 8, p: 1 });
  const hb = scryptSync(b, 'comparacao', 32, { N: 1024, r: 8, p: 1 });
  return timingSafeEqual(ha, hb);
}
