// Ponto de entrada: liga a ponte MQTT, o InfluxDB e o push, e sobe o HTTP.
import mqtt from 'mqtt';
import webpush from 'web-push';
import { carregarConfig } from './config.js';
import { criarApp } from './app.js';
import { criarInflux } from './influx.js';
import { criarPush } from './push.js';
import { Ponte } from './ponte-mqtt.js';

const config = carregarConfig();

const ponte = new Ponte({ prefixo: config.mqtt.prefixo });
ponte.on('erro', (e) => console.error('[mqtt]', e.message));
ponte.ligar(mqtt.connect(config.mqtt.url, {
  username: config.mqtt.usuario,
  password: config.mqtt.senha,
  clientId: `app-clima-${process.pid}-${Date.now().toString(36)}`,
  clean: true,              // sem sessão guardada: o estado atual vem das mensagens retidas
  reconnectPeriod: 5000,
  connectTimeout: 10000,
}));

let avisarPush = () => {};
const push = criarPush({ webpush, ...config.push, avisar: (dados, msg) => avisarPush(dados, msg) });
await push.carregar();

const app = await criarApp({ config, ponte, influx: criarInflux(config.influx), push, registrar: true });
await app.listen({ host: '0.0.0.0', port: config.porta });
avisarPush = (dados, msg) => app.log.warn(dados, msg);
if (!push.ativo) app.log.warn('VAPID_PUBLIC/VAPID_PRIVATE ausentes: notificações desligadas');
if (!config.tokenAlertas) app.log.warn('ALERTA_WEBHOOK_TOKEN ausente: o webhook de alertas recusa tudo');

for (const sinal of ['SIGTERM', 'SIGINT']) process.on(sinal, async () => { await app.close(); process.exit(0); });
