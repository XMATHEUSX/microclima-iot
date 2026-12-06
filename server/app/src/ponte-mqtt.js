// Ponte MQTT: guarda o último valor de cada tópico e envia comandos.
//
// O backend é o único cliente MQTT do app. O celular nunca fala com o broker,
// então a senha MQTT não sai do servidor.
import { EventEmitter } from 'node:events';
import { randomBytes } from 'node:crypto';

const MAX_EVENTOS = 100;

// cmd_id aceito pelo firmware: 1 a 40 caracteres de [A-Za-z0-9_-].
export function novoCmdId(prefixo = 'app') {
  return `${prefixo}-${Date.now().toString(36)}-${randomBytes(4).toString('hex')}`;
}

export class Ponte extends EventEmitter {
  constructor({ prefixo }) {
    super();
    this.prefixo = prefixo;
    this.brokerConectado = false;
    this.ultimoContatoMs = 0;   // última mensagem NÃO retida do dispositivo
    this.vasos = {};            // {1: {..., recebido_ms}}
    this.estadoDispositivo = null;
    this.config = null;
    this.reservatorio = null;
    this.autonomia = null;
    this.ambiente = null;
    this.eventos = [];          // mais recente primeiro
    this.pendentes = new Map(); // cmd_id -> {resolver, temporizador}
    this.cliente = null;
  }

  // `cliente` é um cliente do pacote mqtt (ou um falso, nos testes).
  ligar(cliente) {
    this.cliente = cliente;
    cliente.on('connect', () => {
      this.brokerConectado = true;
      cliente.subscribe(`${this.prefixo}/#`, { qos: 1 });
      this.emit('mudou', { tipo: 'broker', dados: { conectado: true } });
    });
    cliente.on('close', () => {
      if (!this.brokerConectado) return;
      this.brokerConectado = false;
      this.emit('mudou', { tipo: 'broker', dados: { conectado: false } });
    });
    cliente.on('error', (e) => this.emit('erro', e));
    cliente.on('message', (topico, carga, pacote) => this.receber(topico, carga, pacote?.retain === true));
    return this;
  }

  receber(topico, carga, retida, agora = Date.now()) {
    if (!topico.startsWith(`${this.prefixo}/`)) return;
    const sufixo = topico.slice(this.prefixo.length + 1);
    if (sufixo.startsWith('comando/') && sufixo !== 'comando/resposta') return;  // os nossos próprios pedidos
    let dados;
    try { dados = JSON.parse(carga.toString('utf8')); } catch { return; }
    if (dados === null || typeof dados !== 'object' || Array.isArray(dados)) return;

    if (sufixo === 'comando/resposta') {
      const p = this.pendentes.get(dados.cmd_id);
      if (p) { clearTimeout(p.temporizador); this.pendentes.delete(dados.cmd_id); p.resolver(dados); }
      return;
    }
    if (!retida) this.ultimoContatoMs = agora;

    const umidade = /^vaso\/([1-4])\/umidade$/.exec(sufixo);
    if (umidade) {
      const id = Number(umidade[1]);
      this.vasos[id] = { ...dados, recebido_ms: agora };
      this.emit('mudou', { tipo: 'vaso', dados: this.vasos[id] });
    } else if (sufixo === 'estado') {
      this.estadoDispositivo = { ...dados, recebido_ms: agora };
      this.emit('mudou', { tipo: 'dispositivo', dados: this.estadoDispositivo });
    } else if (sufixo === 'config') {
      this.config = dados;
      this.emit('mudou', { tipo: 'config', dados });
    } else if (sufixo === 'reservatorio/nivel') {
      this.reservatorio = { ...dados, recebido_ms: agora };
      this.emit('mudou', { tipo: 'reservatorio', dados: this.reservatorio });
    } else if (sufixo === 'autonomia') {
      this.autonomia = { ...dados, recebido_ms: agora };
      this.emit('mudou', { tipo: 'autonomia', dados: this.autonomia });
    } else if (sufixo === 'ambiente') {
      this.ambiente = { ...dados, recebido_ms: agora };
      this.emit('mudou', { tipo: 'ambiente', dados: this.ambiente });
    } else if (sufixo === 'eventos') {
      // A fila offline do ESP32 pode reenviar: o msg_id identifica a repetição.
      if (dados.msg_id && this.eventos.some((e) => e.msg_id === dados.msg_id)) return;
      this.eventos.unshift(dados);
      this.eventos.length = Math.min(this.eventos.length, MAX_EVENTOS);
      this.emit('mudou', { tipo: 'evento', dados });
    }
  }

  // Retrato para GET /api/estado.
  retrato(agora = Date.now()) {
    return {
      agora_ms: agora,
      broker_conectado: this.brokerConectado,
      ultimo_contato_ms: this.ultimoContatoMs || null,
      dispositivo: this.estadoDispositivo,
      config: this.config,
      vasos: this.vasos,
      reservatorio: this.reservatorio,
      autonomia: this.autonomia,
      ambiente: this.ambiente,
    };
  }

  // Publica um comando e espera a resposta com o mesmo cmd_id.
  // Nunca rejeita: devolve {ok:false, motivo, erros} também em falha de transporte.
  comando(sufixo, corpo, { timeoutMs = 10000, prefixoId = 'app' } = {}) {
    const cmdId = novoCmdId(prefixoId);
    return new Promise((resolver) => {
      if (!this.cliente || !this.brokerConectado) {
        resolver({ ok: false, cmd_id: cmdId, motivo: 'broker_desconectado', erros: ['sem conexão com o servidor MQTT'] });
        return;
      }
      const temporizador = setTimeout(() => {
        this.pendentes.delete(cmdId);
        resolver({ ok: false, cmd_id: cmdId, motivo: 'sem_resposta_dispositivo', erros: ['o dispositivo não respondeu'] });
      }, timeoutMs);
      this.pendentes.set(cmdId, { resolver, temporizador });
      // QoS 1 e NUNCA retido: comando só vale no momento do envio.
      this.cliente.publish(`${this.prefixo}/${sufixo}`, JSON.stringify({ cmd_id: cmdId, ...corpo }), { qos: 1, retain: false }, (erro) => {
        if (!erro) return;
        clearTimeout(temporizador);
        this.pendentes.delete(cmdId);
        resolver({ ok: false, cmd_id: cmdId, motivo: 'falha_publicacao', erros: ['não foi possível enviar o comando'] });
      });
    });
  }
}
