// Sessão por cookie assinado (HMAC-SHA256), sem estado no servidor.
//
// Valor do cookie: v1.<expira em ms>.<aleatório>.<assinatura>
// Como só há um usuário, o cookie não carrega nome nem permissão: ou a
// assinatura confere e não expirou, ou não vale.
import { createHmac, randomBytes, timingSafeEqual } from 'node:crypto';

export const NOME_COOKIE = 'mc_sessao';

export function criarSessoes({ segredo, duracaoMs = 30 * 24 * 3600 * 1000, seguro = true }) {
  if (typeof segredo !== 'string' || segredo.length < 32) throw new Error('APP_SESSAO_SEGREDO precisa de ao menos 32 caracteres');

  const assinar = (texto) => createHmac('sha256', segredo).update(texto).digest('base64url');

  function emitir(agora = Date.now()) {
    const corpo = `v1.${agora + duracaoMs}.${randomBytes(9).toString('base64url')}`;
    return `${corpo}.${assinar(corpo)}`;
  }

  function valido(token, agora = Date.now()) {
    if (typeof token !== 'string' || token.length > 200) return false;
    const partes = token.split('.');
    if (partes.length !== 4 || partes[0] !== 'v1') return false;
    const corpo = partes.slice(0, 3).join('.');
    const a = Buffer.from(partes[3]), b = Buffer.from(assinar(corpo));
    if (a.length !== b.length || !timingSafeEqual(a, b)) return false;
    const expira = Number(partes[1]);
    return Number.isFinite(expira) && expira > agora;
  }

  const atributos = `Path=/; HttpOnly; SameSite=Strict${seguro ? '; Secure' : ''}`;
  const cookieEntrar = (token) => `${NOME_COOKIE}=${token}; Max-Age=${Math.floor(duracaoMs / 1000)}; ${atributos}`;
  const cookieSair = () => `${NOME_COOKIE}=; Max-Age=0; ${atributos}`;

  return { emitir, valido, cookieEntrar, cookieSair };
}

export function lerCookie(cabecalho, nome = NOME_COOKIE) {
  if (typeof cabecalho !== 'string') return null;
  for (const parte of cabecalho.split(';')) {
    const i = parte.indexOf('=');
    if (i > 0 && parte.slice(0, i).trim() === nome) return parte.slice(i + 1).trim();
  }
  return null;
}

// Limita tentativas de senha por chave (IP). Depois de `max` erros na janela,
// bloqueia até a janela passar. Acertar zera a contagem.
export function criarLimitador({ max = 5, janelaMs = 10 * 60 * 1000 } = {}) {
  const erros = new Map();
  const limpar = (agora) => { for (const [k, v] of erros) if (agora - v.inicio > janelaMs) erros.delete(k); };
  return {
    bloqueado(chave, agora = Date.now()) {
      limpar(agora);
      const v = erros.get(chave);
      return !!v && v.n >= max;
    },
    registrarErro(chave, agora = Date.now()) {
      limpar(agora);
      const v = erros.get(chave) ?? { n: 0, inicio: agora };
      v.n += 1;
      erros.set(chave, v);
    },
    registrarAcerto(chave) { erros.delete(chave); },
  };
}
