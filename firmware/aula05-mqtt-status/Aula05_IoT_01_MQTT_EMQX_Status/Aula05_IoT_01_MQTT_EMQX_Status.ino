/**
 * @file Aula05_IoT_01_MQTT_EMQX_Status.ino
 * @brief Primeiro contato do ESP32 com MQTT: um tópico, retained e Last Will.
 *
 * Disciplina: Internet das Coisas: Arquiteturas e Desenvolvimento de Aplicações
 * Curso: Engenharia de Computação
 * Instituição: UTFPR - Campus Pato Branco
 * Docente: Prof. Dr. Fábio Favarim
 *
 * Objetivo didático:
 *   ESP32 -> Wi-Fi -> broker público EMQX -> MQTTX Web
 *
 * O programa não depende de sensores. Ele publica uma mensagem simples no
 * mesmo tópico usado pelo Last Will. Isso permite diagnosticar primeiro a
 * rede e o MQTT, antes de acrescentar o restante da estação experimental.
 *
 * Biblioteca adicional:
 *   PubSubClient, de Nick O'Leary.
 *
 * IMPORTANTE:
 * - Preencha somente o bloco de rede que será utilizado.
 * - Troque EQUIPE e DISPOSITIVO para evitar colisões no broker público.
 * - Não publique senhas, tokens ou dados pessoais no broker público.
 */

#include <WiFi.h>
#include <PubSubClient.h>
#include "esp_eap_client.h"
#include "esp_wifi.h"

// ==========================================================================
// 1. REDE WI-FI: ESCOLHA UM DOS DOIS MODOS
// ==========================================================================

enum TipoRedeWiFi {
  WIFI_PESSOAL,
  WIFI_ENTERPRISE
};

// Altere para WIFI_ENTERPRISE quando a rede exigir identidade/usuario/senha.
const TipoRedeWiFi TIPO_REDE = WIFI_PESSOAL;

// As credenciais ficam em secrets.h, que o .gitignore mantém fora do Git.
// Copie secrets.example.h para secrets.h nesta pasta e preencha somente o
// bloco da rede escolhida acima. Nunca versione o secrets.h preenchido.
#include "secrets.h"

// WPA/WPA2-Personal: SSID e chave da rede.
const char *WIFI_SSID = SECRET_WIFI_SSID;
const char *WIFI_CHAVE = SECRET_WIFI_CHAVE;

// WPA2-Enterprise: campos fornecidos pela instituicao.
// Em muitas redes, IDENTIDADE e USUARIO possuem o mesmo valor.
const char *WIFI_IDENTIDADE = SECRET_WIFI_IDENTIDADE;
const char *WIFI_USUARIO = SECRET_WIFI_USUARIO;
const char *WIFI_SENHA_ENTERPRISE = SECRET_WIFI_SENHA_ENTERPRISE;

// ==========================================================================
// 2. BROKER, IDENTIDADE E TOPICO DO LABORATORIO
// ==========================================================================

const char *MQTT_BROKER = "broker.emqx.io";
const uint16_t MQTT_PORTA = 1883;

// Cada equipe deve alterar os dois identificadores abaixo.
const char *EQUIPE = "equipe-03";
const char *DISPOSITIVO = "esp32-01";

char mqttTopico[120];
char mqttClientId[64];

// Teste primeiro com false. Depois altere para true, grave novamente e
// observe a diferenca ao abrir uma nova assinatura no MQTTX.
const bool PUBLICAR_COM_RETAINED = false;

const unsigned long INTERVALO_PUBLICACAO_MS = 5000;
const unsigned long INTERVALO_RECONEXAO_MS = 5000;
const uint16_t MQTT_KEEP_ALIVE_S = 15;

WiFiClient clienteTcp;
PubSubClient clienteMqtt(clienteTcp);

unsigned long ultimaPublicacaoMs = 0;
unsigned long ultimaTentativaMqttMs = 0;
unsigned long numeroMensagem = 0;

// ==========================================================================
// 3. IDENTIDADE
// ==========================================================================

void criarIdentidade() {
  uint64_t chipId = ESP.getEfuseMac();

  snprintf(mqttClientId, sizeof(mqttClientId),
           "utfpr-iot-%s-%04X%08X",
           EQUIPE,
           (uint16_t)(chipId >> 32),
           (uint32_t)chipId);

  snprintf(mqttTopico, sizeof(mqttTopico),
           "utfpr/iot/%s/%s/status", EQUIPE, DISPOSITIVO);

  Serial.printf("[MQTT] Client ID: %s\n", mqttClientId);
  Serial.printf("[MQTT] Topico:   %s\n", mqttTopico);
}

// ==========================================================================
// 4. WI-FI PESSOAL OU EMPRESARIAL
// ==========================================================================

bool configuracaoWiFiPreenchida() {
  if (strlen(WIFI_SSID) == 0) return false;

  if (TIPO_REDE == WIFI_PESSOAL) {
    return strlen(WIFI_CHAVE) > 0;
  }

  return strlen(WIFI_IDENTIDADE) > 0 &&
         strlen(WIFI_USUARIO) > 0 &&
         strlen(WIFI_SENHA_ENTERPRISE) > 0;
}

void iniciarConexaoWiFi() {
  Serial.println("\n========================================");
  Serial.println(" CONEXAO WI-FI");
  Serial.println("========================================");

  if (!configuracaoWiFiPreenchida()) {
    Serial.println("[ERRO] Preencha as constantes da rede antes de compilar.");
    Serial.println("[ERRO] Nenhuma credencial foi distribuida neste arquivo.");
    return;
  }

  WiFi.disconnect(true);
  delay(300);
  WiFi.mode(WIFI_STA);

  Serial.printf("[Wi-Fi] SSID: %s\n", WIFI_SSID);

  if (TIPO_REDE == WIFI_ENTERPRISE) {
    Serial.println("[Wi-Fi] Modo: WPA2-Enterprise");
    esp_eap_client_set_identity(
      (uint8_t *)WIFI_IDENTIDADE, strlen(WIFI_IDENTIDADE));
    esp_eap_client_set_username(
      (uint8_t *)WIFI_USUARIO, strlen(WIFI_USUARIO));
    esp_eap_client_set_password(
      (uint8_t *)WIFI_SENHA_ENTERPRISE, strlen(WIFI_SENHA_ENTERPRISE));
    esp_wifi_sta_enterprise_enable();
    WiFi.begin(WIFI_SSID);
  } else {
    Serial.println("[Wi-Fi] Modo: WPA/WPA2-Personal");
    esp_wifi_sta_enterprise_disable();
    WiFi.begin(WIFI_SSID, WIFI_CHAVE);
  }
}

void manterWiFi() {
  static unsigned long ultimaTentativaWiFiMs = 0;

  if (WiFi.status() == WL_CONNECTED) return;
  if (millis() - ultimaTentativaWiFiMs < INTERVALO_RECONEXAO_MS) return;

  ultimaTentativaWiFiMs = millis();
  Serial.println("[Wi-Fi] Sem conexao; iniciando nova tentativa.");
  iniciarConexaoWiFi();
}

void imprimirDiagnosticoWiFi() {
  Serial.println("[OK] Wi-Fi conectado.");
  Serial.printf("[Wi-Fi] IP: %s\n", WiFi.localIP().toString().c_str());
  Serial.printf("[Wi-Fi] Gateway: %s\n", WiFi.gatewayIP().toString().c_str());
  Serial.printf("[Wi-Fi] DNS: %s\n", WiFi.dnsIP().toString().c_str());
  Serial.printf("[Wi-Fi] Sinal: %d dBm\n", WiFi.RSSI());
}

// ==========================================================================
// 5. MQTT: ONLINE, RETAINED E LAST WILL
// ==========================================================================

String payloadOnline() {
  numeroMensagem++;

  String json = "{";
  json += "\"estado\":\"online\",";
  json += "\"origem\":\"" + String(DISPOSITIVO) + "\",";
  json += "\"numero\":" + String(numeroMensagem) + ",";
  json += "\"tempo_ligado_s\":" + String(millis() / 1000);
  json += "}";
  return json;
}

String payloadOffline() {
  return "{\"estado\":\"offline\",\"origem\":\"" +
         String(DISPOSITIVO) + "\"}";
}

bool conectarMqtt() {
  if (WiFi.status() != WL_CONNECTED) return false;
  if (clienteMqtt.connected()) return true;
  if (millis() - ultimaTentativaMqttMs < INTERVALO_RECONEXAO_MS) return false;

  ultimaTentativaMqttMs = millis();

  String will = payloadOffline();
  Serial.printf("[MQTT] Conectando a %s:%u...\n", MQTT_BROKER, MQTT_PORTA);
  Serial.printf("[MQTT] Last Will: %s\n", will.c_str());

  // O Last Will fica registrado no broker durante o CONNECT.
  // Se a conexao desaparecer sem encerramento normal, o broker publica o
  // payload offline no mesmo topico, com retained=true.
  bool conectado = clienteMqtt.connect(
    mqttClientId,
    nullptr,
    nullptr,
    mqttTopico,
    0,
    true,
    will.c_str(),
    true
  );

  if (!conectado) {
    Serial.printf("[ERRO] MQTT nao conectou. state=%d\n", clienteMqtt.state());
    return false;
  }

  Serial.println("[OK] MQTT conectado.");

  // Se o teste atual for sem retained, um payload vazio e retido remove do
  // broker o estado offline deixado por uma execução anterior. Em seguida, o
  // online é publicado segundo a opção didática escolhida acima.
  if (!PUBLICAR_COM_RETAINED) {
    clienteMqtt.publish(mqttTopico, "", true);
  }

  String online = payloadOnline();
  bool publicado = clienteMqtt.publish(
    mqttTopico, online.c_str(), PUBLICAR_COM_RETAINED);
  Serial.printf("[MQTT] Estado inicial: %s\n", online.c_str());
  Serial.printf("[MQTT] Retained: %s\n",
                PUBLICAR_COM_RETAINED ? "sim" : "nao");
  Serial.printf("[MQTT] Resultado: %s\n", publicado ? "publicado" : "falha");
  return publicado;
}

void publicarStatus() {
  String payload = payloadOnline();

  Serial.printf("[MQTT] Publicando em: %s\n", mqttTopico);
  Serial.printf("[MQTT] Payload: %s\n", payload.c_str());
  Serial.printf("[MQTT] Retained: %s\n",
                PUBLICAR_COM_RETAINED ? "sim" : "nao");

  bool ok = clienteMqtt.publish(
    mqttTopico,
    payload.c_str(),
    PUBLICAR_COM_RETAINED
  );

  Serial.println(ok ? "[OK] Publicacao aceita pelo cliente MQTT."
                    : "[ERRO] A publicacao nao foi enviada.");
}

// ==========================================================================
// 6. SETUP E LOOP
// ==========================================================================

void setup() {
  Serial.begin(115200);
  delay(800);

  Serial.println("\n========================================");
  Serial.println(" AULA 5 - ESP32, EMQX E MQTTX");
  Serial.println(" UM TOPICO, RETAINED E LAST WILL");
  Serial.println("========================================");

  criarIdentidade();
  iniciarConexaoWiFi();

  clienteMqtt.setServer(MQTT_BROKER, MQTT_PORTA);
  clienteMqtt.setBufferSize(512);
  clienteMqtt.setKeepAlive(MQTT_KEEP_ALIVE_S);
}

void loop() {
  static bool wifiEstavaConectado = false;

  manterWiFi();

  bool wifiConectado = WiFi.status() == WL_CONNECTED;
  if (wifiConectado && !wifiEstavaConectado) imprimirDiagnosticoWiFi();
  wifiEstavaConectado = wifiConectado;

  if (!wifiConectado) return;

  if (!clienteMqtt.connected()) conectarMqtt();
  if (!clienteMqtt.connected()) return;

  clienteMqtt.loop();

  if (millis() - ultimaPublicacaoMs >= INTERVALO_PUBLICACAO_MS) {
    ultimaPublicacaoMs = millis();
    publicarStatus();
  }
}
