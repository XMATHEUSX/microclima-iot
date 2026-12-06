// Notificações Web Push: guarda as inscrições dos celulares e envia.
import { mkdir, readFile, rename, writeFile } from 'node:fs/promises';
import { dirname } from 'node:path';

const MAX_INSCRICOES = 20;

// Só aceita o formato que o navegador gera, com endpoint HTTPS.
export function inscricaoValida(i) {
  if (!i || typeof i !== 'object') return false;
  if (typeof i.endpoint !== 'string' || i.endpoint.length > 1000) return false;
  let url;
  try { url = new URL(i.endpoint); } catch { return false; }
  if (url.protocol !== 'https:') return false;
  const k = i.keys;
  return !!k && typeof k.p256dh === 'string' && typeof k.auth === 'string' && k.p256dh.length < 200 && k.auth.length < 100;
}

// Converte o JSON padrão de webhook do Grafana em notificações curtas.
export function notificacoesDoGrafana(corpo) {
  const alertas = Array.isArray(corpo?.alerts) ? corpo.alerts : [];
  return alertas.slice(0, 10).map((a) => {
    const resolvido = a.status === 'resolved';
    const nome = String(a.labels?.alertname ?? 'Alerta').slice(0, 80);
    const vaso = a.labels?.vaso_id ? ` · vaso ${String(a.labels.vaso_id).slice(0, 2)}` : '';
    const texto = String(a.annotations?.summary ?? a.annotations?.description ?? '').slice(0, 200);
    return {
      titulo: `${resolvido ? 'Resolvido: ' : ''}${nome}${vaso}`,
      corpo: texto || (resolvido ? 'A condição voltou ao normal.' : 'Abra o app para ver os detalhes.'),
      etiqueta: `${nome}${vaso}`,     // a notificação nova substitui a antiga do mesmo alerta
      resolvido,
      recebido_ms: Date.now(),
    };
  });
}

export function criarPush({ webpush, publica, privada, contato, arquivo, avisar = () => {} }) {
  const ativo = !!(publica && privada);
  if (ativo) webpush.setVapidDetails(contato, publica, privada);
  let inscricoes = [];
  const recentes = [];  // últimas notificações enviadas, para a tela de alertas

  async function carregar() {
    try {
      const lido = JSON.parse(await readFile(arquivo, 'utf8'));
      if (Array.isArray(lido)) inscricoes = lido.filter(inscricaoValida);
    } catch { inscricoes = []; }
  }

  async function salvar() {
    await mkdir(dirname(arquivo), { recursive: true });
    const tmp = `${arquivo}.tmp`;
    await writeFile(tmp, JSON.stringify(inscricoes), { mode: 0o600 });
    await rename(tmp, arquivo);  // troca atômica: queda de energia não corrompe o arquivo
  }

  async function inscrever(i) {
    if (!inscricaoValida(i)) return false;
    inscricoes = inscricoes.filter((x) => x.endpoint !== i.endpoint);
    inscricoes.push({ endpoint: i.endpoint, keys: { p256dh: i.keys.p256dh, auth: i.keys.auth } });
    if (inscricoes.length > MAX_INSCRICOES) inscricoes = inscricoes.slice(-MAX_INSCRICOES);
    await salvar();
    return true;
  }

  async function remover(endpoint) {
    const antes = inscricoes.length;
    inscricoes = inscricoes.filter((x) => x.endpoint !== endpoint);
    if (inscricoes.length !== antes) await salvar();
  }

  async function enviar(notificacao) {
    recentes.unshift(notificacao);
    recentes.length = Math.min(recentes.length, 30);
    if (!ativo) return { enviadas: 0, falhas: 0 };
    let enviadas = 0, falhas = 0;
    const mortas = [];
    await Promise.all(inscricoes.map(async (i) => {
      try {
        await webpush.sendNotification(i, JSON.stringify(notificacao), { TTL: 3600, urgency: 'high' });
        enviadas++;
      } catch (e) {
        falhas++;
        // Só o serviço e o código: o endereço completo identifica o aparelho.
        let servico = '?';
        try { servico = new URL(i.endpoint).host; } catch { /* fica '?' */ }
        avisar({ servico, codigo: e?.statusCode ?? null, resposta: String(e?.body ?? e?.message ?? '').slice(0, 300) }, 'falha ao enviar notificação');
        if (e?.statusCode === 404 || e?.statusCode === 410) mortas.push(i.endpoint);  // inscrição cancelada no celular
      }
    }));
    if (mortas.length) { inscricoes = inscricoes.filter((x) => !mortas.includes(x.endpoint)); await salvar(); }
    return { enviadas, falhas };
  }

  return { ativo, publica: ativo ? publica : '', carregar, inscrever, remover, enviar, recentes, total: () => inscricoes.length };
}
