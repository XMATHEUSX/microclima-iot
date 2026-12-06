// Configuração lida do ambiente. Os segredos vêm do .env do servidor, pelo
// docker-compose; nada aqui tem valor padrão que funcione em produção.
function obrigatoria(nome) {
  const v = process.env[nome];
  if (!v) throw new Error(`variável de ambiente obrigatória ausente: ${nome}`);
  return v;
}

// APP_PLANTAS="1=Manjericão,2=Tomilho" -> {1: 'Manjericão', 2: 'Tomilho'}
// Aceita vírgula ou ponto e vírgula entre os itens.
export function lerPlantas(texto) {
  const plantas = {};
  for (const item of String(texto ?? '').split(/[;,]/)) {
    const i = item.indexOf('=');
    if (i <= 0) continue;
    const id = Number(item.slice(0, i).trim());
    const nome = item.slice(i + 1).trim().slice(0, 40);
    if (Number.isInteger(id) && id >= 1 && id <= 4 && nome) plantas[id] = nome;
  }
  return plantas;
}

export function carregarConfig() {
  return {
    porta: Number(process.env.APP_PORTA ?? 8080),
    // Só para desenvolvimento local em HTTP. Em produção o cookie é sempre Secure.
    cookieSeguro: process.env.APP_COOKIE_INSEGURO !== '1',
    login: {
      usuario: obrigatoria('APP_LOGIN_USUARIO'),
      hash: obrigatoria('APP_LOGIN_HASH'),
      segredoSessao: obrigatoria('APP_SESSAO_SEGREDO'),
    },
    mqtt: {
      url: process.env.APP_MQTT_URL ?? 'mqtt://mosquitto:1883',
      usuario: process.env.APP_MQTT_USUARIO ?? 'app-clima',
      senha: obrigatoria('APP_MQTT_SENHA'),
      prefixo: process.env.APP_MQTT_PREFIXO ?? 'microclima/irrigacao',
    },
    influx: {
      url: process.env.INFLUX_URL ?? 'http://influxdb:8086',
      org: process.env.INFLUX_ORG ?? 'microclima',
      bucket: process.env.INFLUX_BUCKET ?? 'microclima',
      token: obrigatoria('INFLUX_TOKEN_APP'),
    },
    push: {
      // Sem as chaves o app funciona, só não envia notificações.
      publica: process.env.VAPID_PUBLIC ?? '',
      privada: process.env.VAPID_PRIVATE ?? '',
      contato: process.env.VAPID_CONTATO ?? 'https://clima.ficalscan.online',
      arquivo: process.env.APP_DADOS_DIR ? `${process.env.APP_DADOS_DIR}/inscricoes.json` : '/dados/inscricoes.json',
    },
    tokenAlertas: process.env.ALERTA_WEBHOOK_TOKEN ?? '',
    plantas: lerPlantas(process.env.APP_PLANTAS),
    urlGrafana: process.env.APP_GRAFANA_URL ?? '',
  };
}
