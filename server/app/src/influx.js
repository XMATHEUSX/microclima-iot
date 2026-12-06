// Consultas de histórico no InfluxDB 2 (Flux), pela API HTTP, com um token
// somente de leitura. Sem biblioteca: é um POST e um CSV.

// Lê o CSV do InfluxDB (uma ou mais tabelas, cada uma com cabeçalho próprio,
// separadas por linha em branco) e devolve uma lista de objetos.
export function lerCsv(texto) {
  const linhas = [];
  let campo = '', linha = [], aspas = false;
  for (let i = 0; i < texto.length; i++) {
    const c = texto[i];
    if (aspas) {
      if (c === '"' && texto[i + 1] === '"') { campo += '"'; i++; }
      else if (c === '"') aspas = false;
      else campo += c;
    } else if (c === '"') aspas = true;
    else if (c === ',') { linha.push(campo); campo = ''; }
    else if (c === '\n' || c === '\r') {
      if (c === '\r' && texto[i + 1] === '\n') i++;
      linha.push(campo); campo = '';
      linhas.push(linha); linha = [];
    } else campo += c;
  }
  if (campo !== '' || linha.length) { linha.push(campo); linhas.push(linha); }

  const objetos = [];
  let cabecalho = null;
  for (const l of linhas) {
    if (l.length === 1 && l[0] === '') { cabecalho = null; continue; }  // fim de uma tabela
    if (l[0]?.startsWith('#')) continue;                                // anotações
    if (!cabecalho) { cabecalho = l; continue; }
    const o = {};
    cabecalho.forEach((nome, i) => { if (nome) o[nome] = l[i] ?? ''; });
    objetos.push(o);
  }
  return objetos;
}

const numero = (v) => (v === undefined || v === '' ? null : Math.round(Number(v) * 10) / 10);

// Janela de agregação para o gráfico: cerca de 300 pontos, qualquer que seja o período.
export function janelaPara(horas) {
  if (horas <= 6) return '1m';
  if (horas <= 24) return '5m';
  if (horas <= 72) return '15m';
  return '1h';
}

// Os números entram nas consultas por interpolação, então passam por aqui:
// só inteiros dentro da faixa. Nada vindo do pedido vira texto de consulta.
export function inteiroNaFaixa(valor, min, max, padrao) {
  const n = Number(valor);
  if (valor === undefined || valor === null || valor === '') return padrao;
  if (!Number.isInteger(n) || n < min || n > max) return null;
  return n;
}

export function criarInflux({ url, org, bucket, token, buscar = fetch }) {
  if (!/^[A-Za-z0-9_-]+$/.test(bucket)) throw new Error('INFLUX_BUCKET inválido');

  async function consultar(flux) {
    const resposta = await buscar(`${url}/api/v2/query?org=${encodeURIComponent(org)}`, {
      method: 'POST',
      headers: { Authorization: `Token ${token}`, 'Content-Type': 'application/vnd.flux', Accept: 'application/csv' },
      body: flux,
      signal: AbortSignal.timeout(15000),
    });
    if (!resposta.ok) throw new Error(`InfluxDB respondeu ${resposta.status}`);
    return lerCsv(await resposta.text());
  }

  // Umidade e limites de um vaso, agregados em janelas.
  async function historico(vaso, horas) {
    const linhas = await consultar(`
from(bucket: "${bucket}")
  |> range(start: -${horas}h)
  |> filter(fn: (r) => r._measurement == "umidade" and r.vaso_id == "${vaso}")
  |> filter(fn: (r) => r._field == "umidade" or r._field == "limite_seco" or r._field == "limite_retorno")
  |> group(columns: ["_field"])
  |> aggregateWindow(every: ${janelaPara(horas)}, fn: mean, createEmpty: false)
  |> group()
  |> pivot(rowKey: ["_time"], columnKey: ["_field"], valueColumn: "_value")
  |> sort(columns: ["_time"])`);
    return linhas.map((l) => ({
      t: Date.parse(l._time),
      umidade: numero(l.umidade),
      limite_seco: numero(l.limite_seco),
      limite_retorno: numero(l.limite_retorno),
    })).filter((p) => Number.isFinite(p.t));
  }

  // Eventos mais recentes. `vaso` e `tipos` são filtros opcionais; `tipos` é
  // conferido contra uma lista fixa antes de entrar na consulta. Eventos gerais
  // (boia, boot) não têm a tag vaso_id: o map cria a coluna vazia para o pivot.
  async function eventos({ limite = 50, horas = 168, vaso = null, tipos = null } = {}) {
    const filtroVaso = vaso ? ` and r.vaso_id == "${vaso}"` : '';
    const filtroTipos = tipos?.length ? `\n  |> filter(fn: (r) => ${tipos.map((t) => `r.evento == "${t}"`).join(' or ')})` : '';
    const linhas = await consultar(`
from(bucket: "${bucket}")
  |> range(start: -${horas}h)
  |> filter(fn: (r) => r._measurement == "eventos"${filtroVaso})${filtroTipos}
  |> map(fn: (r) => ({r with _value: string(v: r._value), vaso_id: if exists r.vaso_id then r.vaso_id else ""}))
  |> group(columns: ["evento", "vaso_id"])
  |> pivot(rowKey: ["_time", "evento", "vaso_id"], columnKey: ["_field"], valueColumn: "_value")
  |> group()
  |> sort(columns: ["_time"], desc: true)
  |> limit(n: ${limite})`);
    return linhas.map((l) => ({
      t: Date.parse(l._time),
      evento: l.evento,
      vaso_id: numero(l.vaso_id),
      msg_id: l.msg_id || null,
      duracao_ms: numero(l.duracao_ms),
      consumo_estimado_ml: numero(l.consumo_estimado_ml),
      umidade: numero(l.umidade),
      pulsos: numero(l.pulsos),
      volume_ml: numero(l.volume_ml),
    })).filter((e) => Number.isFinite(e.t) && e.evento);
  }

  return { consultar, historico, eventos };
}

// Tipos de evento conhecidos (docs/topicos-mqtt.md). Filtro por tipo só aceita estes.
export const TIPOS_EVENTO = [
  'bomba_acionada', 'bomba_interrompida', 'ciclo_iniciado', 'ciclo_concluido', 'falha_sem_resposta',
  'falha_liberada', 'sensor_falha', 'sensor_recuperado', 'boia_baixa', 'boia_normal', 'teste_bomba',
  'rega_manual', 'reposicao_agua', 'volume_informado', 'config_alterada', 'config_alterada_remota',
  'inicializacao', 'mqtt_reconectado',
];
export const TIPOS_ALERTA = ['falha_sem_resposta', 'falha_liberada', 'sensor_falha', 'sensor_recuperado', 'boia_baixa', 'boia_normal', 'inicializacao'];
export const TIPOS_REGA = ['bomba_acionada', 'bomba_interrompida', 'rega_manual'];
