/*
 * ============================================================
 *  TANQUE LAGARTA  -  ESP32-C3 Super Mini
 * ============================================================
 *  Tanque movido por esteira:
 *    - 2 motores DC via modulo L298N (esteira esquerda/direita)
 *    - 1 servo SG180 (180 graus) para a pa (sobe/desce)
 *    - 1 LED como farol
 *
 *  Recursos:
 *    1) Configuracao via rede AP (Access Point) na primeira vez
 *    2) WebServer para configurar a rede WiFi
 *    3) mDNS para escolher o nome do dispositivo na rede
 *    4) Botao (BOOT/GPIO9) para resetar as informacoes de rede
 *    5) Pagina web de controle tematica
 *    6) Controle via Bluetooth Low Energy (BLE) -- em paralelo ao WiFi
 *       (o ESP32-C3 nao possui Bluetooth Classico/SPP, apenas BLE)
 *
 *  Bibliotecas necessarias (Gerenciador de Bibliotecas):
 *    - ESP32Servo  (by Kevin Harrington / John Bennett)
 *    - BLE (ESP32 BLE Arduino) -- ja vem junto com o core esp32, nao
 *      precisa instalar separado.
 *  Core: "esp32 by Espressif" >= 3.0  (usa nova API LEDC)
 *  Placa: "ESP32C3 Dev Module" (ou "ESP32-C3 Super Mini")
 * ============================================================
 */

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <ESP32Servo.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

#include "pagina_config.h"
#include "pagina_controle.h"

// ----------------------------------------------------------
//  MAPA DE PINOS  (ESP32-C3 Super Mini)
// ----------------------------------------------------------
//  Motor ESQUERDO (L298N canal A)
#define PIN_ENA   0    // PWM velocidade motor esquerdo
#define PIN_IN1   1    // direcao
#define PIN_IN2   2    // direcao
//  Motor DIREITO (L298N canal B)
#define PIN_ENB   3    // PWM velocidade motor direito
#define PIN_IN3   4    // direcao
#define PIN_IN4   5    // direcao
//  Perifericos
#define PIN_SERVO  10   // servo SG180 da pa
#define PIN_FAROL  6    // LED do farol
#define PIN_BUZZER 7    // buzzer PASSIVO (buzina)
#define PIN_RESET  9    // botao BOOT (pull-up interno) -> reset de rede

// ----------------------------------------------------------
//  PARAMETROS
// ----------------------------------------------------------
#define VEL_PADRAO     220     // velocidade PWM (0-255)
#define LEDC_FREQ      1000     // frequencia PWM dos motores
#define LEDC_RES       8        // resolucao PWM (8 bits = 0-255)

#define BUZZER_FREQ    2200     // frequencia da buzina em Hz (tom)
#define BUZZER_RES     10       // resolucao do canal do buzzer

#define SERVO_MIN      0        // angulo minimo da pa
#define SERVO_MAX      180      // angulo maximo da pa
#define SERVO_PASSO    3        // graus por ciclo enquanto segura o botao
#define SERVO_INTERVALO 20      // ms entre passos do servo

#define AP_SSID_BASE   "TanqueLagarta-Setup"  // AP do modo configuracao (sem rede salva)
#define AP_SSID_CTRL   "TanqueLagarta"         // AP de CONTROLE DIRETO (sempre ativo)
#define AP_SENHA       "12345678"      // senha dos APs (min 8 caracteres)
#define AP_SEMPRE_ATIVO true           // mantem o AP de controle ligado junto com a rede WiFi
#define RESET_SEGURAR  3000            // ms segurando o botao para resetar

// ----------------------------------------------------------
//  ESTADO GLOBAL
// ----------------------------------------------------------
WebServer server(80);
Preferences prefs;
Servo servoPa;

String  cfgSsid;
String  cfgSenha;
String  cfgHostname = "tanque";   // nome mDNS padrao -> http://tanque.local
bool    modoAP = false;          // true = sem conexao no roteador (so AP)
bool    staConectado = false;    // conectado a uma rede WiFi (roteador)
int     velocidade = VEL_PADRAO;

int     servoAngulo = 90;         // posicao atual da pa
int     servoDir = 0;             // -1 desce, 0 parado, +1 sobe
unsigned long servoUltimo = 0;

unsigned long resetPressionado = 0;

int     musicaAtual = 0;          // qual musica esta tocando: 0=nenhuma, 1=marcha, 2=tema, 3=007

// ==========================================================
//  CONTROLE DOS MOTORES (tracao diferencial / esteira)
// ==========================================================
// Cada motor pode ir para frente (+), tras (-) ou parar (0)
void motorEsquerdo(int sentido) {
  if (sentido > 0)      { digitalWrite(PIN_IN1, HIGH); digitalWrite(PIN_IN2, LOW); }
  else if (sentido < 0) { digitalWrite(PIN_IN1, LOW);  digitalWrite(PIN_IN2, HIGH); }
  else                  { digitalWrite(PIN_IN1, LOW);  digitalWrite(PIN_IN2, LOW); }
  ledcWrite(PIN_ENA, sentido == 0 ? 0 : velocidade);
}

void motorDireito(int sentido) {
  if (sentido > 0)      { digitalWrite(PIN_IN3, HIGH); digitalWrite(PIN_IN4, LOW); }
  else if (sentido < 0) { digitalWrite(PIN_IN3, LOW);  digitalWrite(PIN_IN4, HIGH); }
  else                  { digitalWrite(PIN_IN3, LOW);  digitalWrite(PIN_IN4, LOW); }
  ledcWrite(PIN_ENB, sentido == 0 ? 0 : velocidade);
}

void pararTudo() {
  motorEsquerdo(0);
  motorDireito(0);
}

// Movimentos do tanque
void irFrente()   { motorEsquerdo(+1); motorDireito(+1); }   // as duas esteiras para frente
void irTras()     { motorEsquerdo(-1); motorDireito(-1); }   // as duas esteiras para tras
void girarEsq()   { motorEsquerdo(0);  motorDireito(+1); }   // so a esteira direita anda -> gira para esquerda
void girarDir()   { motorEsquerdo(+1); motorDireito(0);  }   // so a esteira esquerda anda -> gira para direita

// ==========================================================
//  FAROL
// ==========================================================
bool farolLigado = false;
void setFarol(bool ligado) {
  farolLigado = ligado;
  digitalWrite(PIN_FAROL, ligado ? HIGH : LOW);
}

// ==========================================================
//  BUZINA (buzzer passivo) + MARCHA IMPERIAL (Star Wars)
// ==========================================================
void buzina(bool tocar) {
  // buzzer passivo precisa de uma frequencia para soar
  ledcWriteTone(PIN_BUZZER, tocar ? BUZZER_FREQ : 0);
}

// dois beeps curtos (ex.: feedback ao salvar/ligar)
void bip(int vezes) {
  for (int i = 0; i < vezes; i++) {
    buzina(true);  delay(90);
    buzina(false); delay(70);
  }
}

// --- Frequencias das notas (Hz) ---
#define NT_E4   330
#define NT_F4   349
#define NT_FS4  370
#define NT_G4   392
#define NT_GS4  415
#define NT_A4   440
#define NT_AS4  466
#define NT_B4   494
#define NT_C5   523
#define NT_D5   587
#define NT_DS5  622
#define NT_E5   659
#define NT_F5   698
#define NT_G5   784
#define NT_C6   1047
#define NT_D6   1175
#define NT_DS6  1245

// --- Musica 1: Marcha Imperial (tema do Darth Vader) ---
const int MARCHA_NOTAS[] = {
  NT_A4, NT_A4, NT_A4, NT_F4, NT_C5,
  NT_A4, NT_F4, NT_C5, NT_A4,
  NT_E5, NT_E5, NT_E5, NT_F5, NT_C5,
  NT_GS4, NT_F4, NT_C5, NT_A4,
  NT_A4, NT_A4, NT_A4, NT_F4, NT_C5,
  NT_A4, NT_F4, NT_C5, NT_A4
};
const int MARCHA_DUR[] = {
  500, 500, 500, 350, 150,
  500, 350, 150, 650,
  500, 500, 500, 350, 150,
  500, 350, 150, 650,
  500, 500, 500, 350, 150,
  500, 350, 150, 650
};
const int MARCHA_TOTAL = sizeof(MARCHA_NOTAS) / sizeof(MARCHA_NOTAS[0]);

// --- Musica 2: Tema Principal do Star Wars (fanfarra de abertura) ---
const int TEMA_NOTAS[] = {
  NT_G4, NT_G4, NT_G4, NT_C5, NT_G5,
  NT_F5, NT_E5, NT_D5, NT_C6, NT_G5,
  NT_F5, NT_E5, NT_D5, NT_C6, NT_G5,
  NT_F5, NT_E5, NT_F5, NT_D5
};
const int TEMA_DUR[] = {
  150, 150, 150, 650, 650,
  150, 150, 150, 650, 400,
  150, 150, 150, 650, 400,
  150, 150, 150, 650
};
const int TEMA_TOTAL = sizeof(TEMA_NOTAS) / sizeof(TEMA_NOTAS[0]);

// --- Musica 3: Tema do James Bond (007) ---
const int BOND_NOTAS[] = {
  // riff de suspense (ostinato)
  NT_E4, NT_FS4, NT_FS4, NT_FS4,
  NT_E4, NT_E4, NT_E4, NT_E4,
  NT_E4, NT_G4,  NT_G4,  NT_G4,
  NT_FS4, NT_FS4, NT_FS4, NT_FS4,
  // melodia caracteristica
  NT_DS5, NT_D5, NT_B4, NT_A4, NT_B4,
  NT_DS5, NT_D5, NT_B4, NT_A4, NT_B4,
  NT_DS5, NT_D5, NT_B4, NT_A4, NT_B4,
  // final "surf guitar"
  NT_E5, NT_G5, NT_DS6, NT_D6
};
const int BOND_DUR[] = {
  150, 150, 150, 150,
  150, 150, 150, 150,
  150, 150, 150, 150,
  150, 150, 150, 150,
  150, 150, 300, 150, 300,
  150, 150, 300, 150, 300,
  150, 150, 300, 150, 300,
  300, 300, 150, 650
};
const int BOND_TOTAL = sizeof(BOND_NOTAS) / sizeof(BOND_NOTAS[0]);

// --- Player de melodia nao-bloqueante (toca qualquer musica) ---
const int* melodiaNotas = nullptr;
const int* melodiaDur   = nullptr;
int  melodiaTotal = 0;
int  melodiaIdx = -1;          // -1 = parada
bool melodiaSilencio = false;
unsigned long melodiaProx = 0;

void iniciarMelodia(const int* notas, const int* dur, int total) {
  melodiaNotas = notas;
  melodiaDur   = dur;
  melodiaTotal = total;
  melodiaIdx = 0;
  melodiaSilencio = false;
  melodiaProx = 0;
}
void pararMelodia()  { melodiaIdx = -1; buzina(false); }
bool melodiaAtiva()  { return melodiaIdx >= 0; }

// chamada continuamente no loop(): toca uma nota de cada vez
void atualizarMelodia() {
  if (melodiaIdx < 0) return;
  if (millis() < melodiaProx) return;

  if (melodiaIdx >= melodiaTotal) { pararMelodia(); return; }

  if (!melodiaSilencio) {
    ledcWriteTone(PIN_BUZZER, melodiaNotas[melodiaIdx]);   // toca a nota
    melodiaProx = millis() + melodiaDur[melodiaIdx];
    melodiaSilencio = true;
  } else {
    ledcWriteTone(PIN_BUZZER, 0);                          // pausa entre notas
    melodiaProx = millis() + 50;
    melodiaSilencio = false;
    melodiaIdx++;
  }
}

// alterna uma musica: toca se estava parada/era outra, para se era a mesma
void alternarMusica(int qual, const int* notas, const int* dur, int total) {
  if (melodiaAtiva() && musicaAtual == qual) {
    pararMelodia();
    musicaAtual = 0;
  } else {
    iniciarMelodia(notas, dur, total);
    musicaAtual = qual;
  }
}

// ==========================================================
//  CONTROLE VIA BLUETOOTH (BLE)
// ==========================================================
// O ESP32-C3 nao tem Bluetooth Classico (SPP) -- somente BLE.
// Usa o servico Nordic UART (NUS), compativel com apps como o
// "Serial Bluetooth Terminal" (escolher o dispositivo na aba BLE/GATT).
//
// Comandos: uma linha de texto por comando, primeira letra manda.
//   F = frente     R = re/tras     E = esquerda   D = direita   P = parar
//   U = pa sobe    J = pa desce    K = pa para
//   L = farol (liga/desliga)
//   1 = marcha imperial   2 = tema star wars   3 = tema 007   0 = para musica
//   Vnnn = velocidade, ex.: V200  (0-255)
#define BLE_NOME         "TanqueLagarta-BLE"
#define BLE_SVC_UUID     "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define BLE_CHAR_RX_UUID "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"   // app -> tanque
#define BLE_CHAR_TX_UUID "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"   // tanque -> app

BLECharacteristic* bleTX = nullptr;
bool bleConectado = false;

void notificarBLE(const String& msg) {
  if (!bleConectado || !bleTX) return;
  bleTX->setValue(msg.c_str());
  bleTX->notify();
}

void processarComandoBLE(String cmd) {
  cmd.trim();
  if (cmd.length() == 0) return;
  char c = toupper(cmd.charAt(0));

  switch (c) {
    case 'F': irFrente();  break;
    case 'R': irTras();    break;
    case 'E': girarEsq();  break;
    case 'D': girarDir();  break;
    case 'P': pararTudo(); break;

    case 'U': servoDir = +1; break;   // pa sobe
    case 'J': servoDir = -1; break;   // pa desce
    case 'K': servoDir =  0; break;   // pa para

    case 'L': setFarol(!farolLigado); break;

    case '1': alternarMusica(1, MARCHA_NOTAS, MARCHA_DUR, MARCHA_TOTAL); break;
    case '2': alternarMusica(2, TEMA_NOTAS,   TEMA_DUR,   TEMA_TOTAL);   break;
    case '3': alternarMusica(3, BOND_NOTAS,   BOND_DUR,   BOND_TOTAL);   break;
    case '0': pararMelodia(); musicaAtual = 0; break;

    case 'V': velocidade = constrain(cmd.substring(1).toInt(), 0, 255); break;

    default: break;   // comando desconhecido: ignora
  }
  notificarBLE("OK:" + cmd);
}

// app conectou/desconectou do BLE
class TanqueBLEServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer* srv) override {
    bleConectado = true;
    bip(1);
  }
  void onDisconnect(BLEServer* srv) override {
    bleConectado = false;
    pararTudo();                     // seguranca: para o tanque se o BLE cair
    servoDir = 0;
    BLEDevice::startAdvertising();   // volta a aceitar novas conexoes
  }
};

// app escreveu um comando na characteristic RX
class TanqueBLERXCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c) override {
    processarComandoBLE(String(c->getValue().c_str()));
  }
};

void iniciarBLE() {
  BLEDevice::init(BLE_NOME);
  BLEServer* srv = BLEDevice::createServer();
  srv->setCallbacks(new TanqueBLEServerCallbacks());

  BLEService* svc = srv->createService(BLE_SVC_UUID);

  BLECharacteristic* rx = svc->createCharacteristic(
      BLE_CHAR_RX_UUID,
      BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  rx->setCallbacks(new TanqueBLERXCallbacks());

  bleTX = svc->createCharacteristic(BLE_CHAR_TX_UUID, BLECharacteristic::PROPERTY_NOTIFY);
  bleTX->addDescriptor(new BLE2902());

  svc->start();

  BLEAdvertising* adv = BLEDevice::getAdvertising();
  adv->addServiceUUID(BLE_SVC_UUID);
  adv->setScanResponse(true);
  BLEDevice::startAdvertising();

  Serial.printf("BLE ativo: %s\n", BLE_NOME);
}

// ==========================================================
//  HANDLERS DA PAGINA DE CONTROLE
// ==========================================================
void handleControle() {
  server.send_P(200, "text/html", PAGINA_CONTROLE);
}

void handleMover() {
  String dir = server.arg("dir");
  if      (dir == "frente")  irFrente();
  else if (dir == "tras")    irTras();
  else if (dir == "esq")     girarEsq();
  else if (dir == "dir")     girarDir();
  else                       pararTudo();   // "parar"
  server.send(200, "text/plain", "ok");
}

void handleServo() {
  String dir = server.arg("dir");
  if      (dir == "cima")  servoDir = +1;   // sobe a pa
  else if (dir == "baixo") servoDir = -1;   // desce a pa
  else                     servoDir = 0;    // parar
  server.send(200, "text/plain", String(servoAngulo));
}

void handleFarol() {
  setFarol(!farolLigado);
  server.send(200, "text/plain", farolLigado ? "on" : "off");
}

void handleBuzina() {
  alternarMusica(1, MARCHA_NOTAS, MARCHA_DUR, MARCHA_TOTAL);
  server.send(200, "text/plain", musicaAtual == 1 ? "on" : "off");
}

void handleTema() {
  alternarMusica(2, TEMA_NOTAS, TEMA_DUR, TEMA_TOTAL);
  server.send(200, "text/plain", musicaAtual == 2 ? "on" : "off");
}

void handleBond() {
  alternarMusica(3, BOND_NOTAS, BOND_DUR, BOND_TOTAL);
  server.send(200, "text/plain", musicaAtual == 3 ? "on" : "off");
}

void handleVelocidade() {
  if (server.hasArg("v")) {
    velocidade = constrain(server.arg("v").toInt(), 0, 255);
  }
  server.send(200, "text/plain", String(velocidade));
}

// estado geral (usado pela pagina para sincronizar)
void handleEstado() {
  String ip = staConectado ? WiFi.localIP().toString() : WiFi.softAPIP().toString();
  String j = "{";
  j += "\"farol\":" + String(farolLigado ? "true" : "false") + ",";
  j += "\"pa\":" + String(servoAngulo) + ",";
  j += "\"vel\":" + String(velocidade) + ",";
  j += "\"modo\":\"" + String(staConectado ? "rede" : "ap") + "\",";
  j += "\"ip\":\"" + ip + "\",";
  j += "\"ble\":" + String(bleConectado ? "true" : "false");
  j += "}";
  server.send(200, "application/json", j);
}

// ==========================================================
//  HANDLERS DO PORTAL DE CONFIGURACAO (modo AP)
// ==========================================================
void handlePortal() {
  server.send_P(200, "text/html", PAGINA_CONFIG);
}

// Lista as redes WiFi proximas em JSON
void handleScan() {
  int n = WiFi.scanNetworks();
  String j = "[";
  for (int i = 0; i < n; i++) {
    if (i) j += ",";
    j += "{\"ssid\":\"" + WiFi.SSID(i) + "\",\"rssi\":" + String(WiFi.RSSI(i)) +
         ",\"lock\":" + String(WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? 0 : 1) + "}";
  }
  j += "]";
  WiFi.scanDelete();
  server.send(200, "application/json", j);
}

// Salva credenciais e reinicia
void handleSalvar() {
  cfgSsid     = server.arg("ssid");
  cfgSenha    = server.arg("senha");
  cfgHostname = server.arg("host");
  cfgHostname.trim();
  if (cfgHostname == "") cfgHostname = "tanque";

  prefs.begin("rede", false);
  prefs.putString("ssid", cfgSsid);
  prefs.putString("senha", cfgSenha);
  prefs.putString("host", cfgHostname);
  prefs.end();

  server.send(200, "text/html",
    "<html><meta charset='utf-8'><body style='font-family:sans-serif;background:#173a68;color:#eef3df;text-align:center;padding-top:60px'>"
    "<h2 style='color:#f0b93d'>Configuracao salva!</h2>"
    "<p>O tanque vai reiniciar e conectar em <b>" + cfgSsid + "</b>.</p>"
    "<p>Acesse depois por: <b>http://" + cfgHostname + ".local</b></p>"
    "</body></html>");

  delay(1500);
  ESP.restart();
}

// ==========================================================
//  WIFI: tenta conectar (STA); se falhar, abre portal (AP)
// ==========================================================
void carregarConfig() {
  prefs.begin("rede", true);
  cfgSsid     = prefs.getString("ssid", "");
  cfgSenha    = prefs.getString("senha", "");
  cfgHostname = prefs.getString("host", "tanque");
  prefs.end();
}

// Conecta na rede do roteador (modo STA). O modo do radio ja deve estar
// definido pelo setup (WIFI_STA ou WIFI_AP_STA).
bool conectarSTA() {
  if (cfgSsid == "") return false;

  Serial.printf("Conectando em %s ...\n", cfgSsid.c_str());
  WiFi.setHostname(cfgHostname.c_str());
  WiFi.begin(cfgSsid.c_str(), cfgSenha.c_str());

  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) {
    delay(300);
    Serial.print(".");
  }
  Serial.println();
  return WiFi.status() == WL_CONNECTED;
}

// Sobe o ponto de acesso (softAP). Quando ja estamos conectados ao roteador
// (AP_STA), o AP deve usar o MESMO canal do STA para nao derrubar os clientes.
void subirSoftAP(const String& ssid) {
  // *** Correcao tipica do ESP32-C3 Super Mini: reduz a potencia de TX ***
  // Em potencia maxima a antena PCB de muitos clones faz o radio falhar
  // e o AP nao aparece. 8.5 dBm e estavel para uso proximo.
  WiFi.setTxPower(WIFI_POWER_8_5dBm);

  int canal = staConectado ? WiFi.channel() : 1;
  // softAP(ssid, senha, canal, oculto, max_conexoes)
  bool ok = WiFi.softAP(ssid.c_str(), AP_SENHA, canal, 0, 4);

  Serial.printf("AP: %s  (senha: %s)  canal: %d\n", ssid.c_str(), AP_SENHA, canal);
  Serial.printf("softAP iniciado: %s\n", ok ? "OK" : "FALHOU");
  Serial.print("IP do AP: ");
  Serial.println(WiFi.softAPIP());   // normalmente 192.168.4.1
}

void iniciarMDNS() {
  if (MDNS.begin(cfgHostname.c_str())) {
    MDNS.addService("http", "tcp", 80);
    Serial.printf("mDNS ativo: http://%s.local\n", cfgHostname.c_str());
  }
}

// ==========================================================
//  ROTAS
// ==========================================================
void configurarRotas() {
  // ROTAS UNIFICADAS: o controle e a configuracao ficam disponiveis tanto no
  // modo AP (rede propria do tanque) quanto no modo Rede (conectado ao roteador).
  server.on("/",        handleControle);   // pagina de controle (raiz)
  server.on("/config",  handlePortal);     // portal de configuracao de rede
  server.on("/scan",    handleScan);
  server.on("/salvar",  handleSalvar);
  // endpoints de controle
  server.on("/mover",   handleMover);
  server.on("/servo",   handleServo);
  server.on("/farol",   handleFarol);
  server.on("/buzina",  handleBuzina);
  server.on("/tema",    handleTema);
  server.on("/bond",    handleBond);
  server.on("/vel",     handleVelocidade);
  server.on("/estado",  handleEstado);
  server.onNotFound([]() { server.send(404, "text/plain", "404"); });
  server.begin();
}

// ==========================================================
//  BOTAO DE RESET DE REDE
// ==========================================================
void verificarBotaoReset() {
  // BOOT pressionado = LOW (pull-up)
  if (digitalRead(PIN_RESET) == LOW) {
    if (resetPressionado == 0) resetPressionado = millis();
    else if (millis() - resetPressionado > RESET_SEGURAR) {
      Serial.println("RESET DE REDE! Apagando credenciais...");
      // pisca o farol para avisar
      for (int i = 0; i < 6; i++) { setFarol(true); delay(120); setFarol(false); delay(120); }
      prefs.begin("rede", false);
      prefs.clear();
      prefs.end();
      ESP.restart();
    }
  } else {
    resetPressionado = 0;
  }
}

// ==========================================================
//  ATUALIZA O SERVO SUAVEMENTE ENQUANTO O BOTAO ESTA SEGURO
// ==========================================================
void atualizarServo() {
  if (servoDir == 0) return;
  if (millis() - servoUltimo < SERVO_INTERVALO) return;
  servoUltimo = millis();

  servoAngulo += servoDir * SERVO_PASSO;
  servoAngulo = constrain(servoAngulo, SERVO_MIN, SERVO_MAX);
  servoPa.write(servoAngulo);

  if (servoAngulo == SERVO_MIN || servoAngulo == SERVO_MAX) servoDir = 0;
}

// ==========================================================
//  SETUP
// ==========================================================
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n== TANQUE LAGARTA ==");

  // pinos dos motores
  pinMode(PIN_IN1, OUTPUT); pinMode(PIN_IN2, OUTPUT);
  pinMode(PIN_IN3, OUTPUT); pinMode(PIN_IN4, OUTPUT);
  pinMode(PIN_FAROL, OUTPUT);
  pinMode(PIN_RESET, INPUT_PULLUP);

  // PWM dos motores (nova API LEDC do core 3.x)
  ledcAttach(PIN_ENA, LEDC_FREQ, LEDC_RES);
  ledcAttach(PIN_ENB, LEDC_FREQ, LEDC_RES);

  // canal do buzzer passivo (tom variavel)
  ledcAttach(PIN_BUZZER, BUZZER_FREQ, BUZZER_RES);
  buzina(false);

  pararTudo();
  setFarol(false);

  // servo da pa
  servoPa.setPeriodHertz(50);
  servoPa.attach(PIN_SERVO, 500, 2400);
  servoPa.write(servoAngulo);

  carregarConfig();

  WiFi.persistent(false);
  bool temCreds = (cfgSsid != "");

  if (temCreds) {
    // Tem rede salva -> conecta no roteador.
    // Com AP_SEMPRE_ATIVO, sobe TAMBEM o AP de controle direto (AP+STA).
    WiFi.mode(AP_SEMPRE_ATIVO ? WIFI_AP_STA : WIFI_STA);
    delay(100);
    WiFi.setTxPower(WIFI_POWER_8_5dBm);

    staConectado = conectarSTA();
    if (staConectado) {
      Serial.print("Modo REDE (STA). IP no roteador: ");
      Serial.println(WiFi.localIP());
      iniciarMDNS();
    } else {
      Serial.println("Falha ao conectar no roteador. Use o AP de controle direto.");
    }

    if (AP_SEMPRE_ATIVO) subirSoftAP(AP_SSID_CTRL);   // controle direto sempre disponivel
  } else {
    // Sem rede salva -> apenas AP de configuracao (que tambem ja controla o tanque).
    WiFi.mode(WIFI_AP);
    delay(100);
    subirSoftAP(AP_SSID_BASE);
  }

  modoAP = !staConectado;   // informativo
  configurarRotas();

  iniciarBLE();   // controle via Bluetooth (BLE), independente do WiFi

  bip(2);   // dois beeps: tanque pronto
}

// ==========================================================
//  LOOP
// ==========================================================
void loop() {
  server.handleClient();
  verificarBotaoReset();
  atualizarServo();
  atualizarMelodia();
}
