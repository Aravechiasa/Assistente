#include "net.h"
#include <WiFi.h>
#include <WiFiManager.h>
#include <Preferences.h>
#include <NetworkClientSecure.h>
#include <HTTPClient.h>
#include <time.h>
#include <algorithm>
#include <vector>
#include "config.h"
#include "display.h"

// secrets.h é opcional para o Wi-Fi: se tiver WIFI_SSID, ela entra como
// mais uma rede conhecida.
#if __has_include("secrets.h")
#include "secrets.h"
#endif

// ---------------------------------------------------------------------
//  Lista de redes salvas na memória flash (NVS), mais recente primeiro
// ---------------------------------------------------------------------
static String ssids[WIFI_MAX_SAVED], passes[WIFI_MAX_SAVED];
static int savedCount = 0;
static String preferred;  // última rede escolhida por você no portal: é tentada primeiro

static void loadNets() {
  Preferences p;
  p.begin("wifi", false);
  savedCount = min((int)p.getUChar("n", 0), WIFI_MAX_SAVED);
  for (int i = 0; i < savedCount; i++) {
    ssids[i] = p.getString(("s" + String(i)).c_str(), "");
    passes[i] = p.getString(("p" + String(i)).c_str(), "");
  }
  preferred = p.getString("pref", "");
  if (preferred.isEmpty() && savedCount > 0) {  // ainda não há escolha gravada: fixa a mais recente
    preferred = ssids[0];
    p.putString("pref", preferred);
  }
  p.end();
}

static void setPreferred(const String &ssid) {
  preferred = ssid;
  Preferences p;
  p.begin("wifi", false);
  p.putString("pref", ssid);
  p.end();
}

static void saveNets() {
  Preferences p;
  p.begin("wifi", false);
  p.putUChar("n", savedCount);
  for (int i = 0; i < savedCount; i++) {
    p.putString(("s" + String(i)).c_str(), ssids[i]);
    p.putString(("p" + String(i)).c_str(), passes[i]);
  }
  p.end();
}

// Coloca a rede no topo da lista (atualiza a senha se já existia).
static void rememberNet(const String &ssid, const String &pass) {
  if (ssid.isEmpty()) return;
  if (savedCount > 0 && ssids[0] == ssid && passes[0] == pass) return;  // nada mudou
  int idx = -1;
  for (int i = 0; i < savedCount; i++)
    if (ssids[i] == ssid) idx = i;
  int last = (idx >= 0) ? idx : min(savedCount, WIFI_MAX_SAVED - 1);
  for (int i = last; i > 0; i--) {
    ssids[i] = ssids[i - 1];
    passes[i] = passes[i - 1];
  }
  ssids[0] = ssid;
  passes[0] = pass;
  if (idx < 0 && savedCount < WIFI_MAX_SAVED) savedCount++;
  saveNets();
  Serial.printf("Wi-Fi:       rede \"%s\" salva (%d na memoria)\n", ssid.c_str(), savedCount);
}

// ---------------------------------------------------------------------
// A rede conectada tem internet mesmo? (204 = resposta esperada; página de login não passa)
static bool hasInternet() {
  for (int i = 0; i < 2; i++) {  // duas chances: a primeira conexão às vezes falha
    if (netTestHttps(HTTPS_TEST_URL) == 204) return true;
    delay(500);
  }
  return false;
}

// Rede mais forte da última busca que conectou mas não tinha internet (vazio = nenhuma)
static struct {
  String ssid, pass;
  int channel;
  uint8_t bssid[6];
} noInternet;

// Tenta as redes salvas que estão visíveis: primeiro a preferida (a última escolhida
// no portal), depois do sinal mais forte ao mais fraco,
// e fica na primeira que tiver internet. onScreen: mostra o andamento no OLED.
static bool tryKnownNetworks(uint32_t timeoutMs, bool onScreen) {
  struct Candidate {
    String ssid, pass;
    int rssi = -999, channel = 0;
    uint8_t bssid[6];
  };
  std::vector<Candidate> list;
  auto add = [&](const String &ssid, const String &pass) {
    for (auto &c : list) if (c.ssid == ssid) return;
    Candidate c;
    c.ssid = ssid;
    c.pass = pass;
    list.push_back(c);
  };
  for (int i = 0; i < savedCount; i++) add(ssids[i], passes[i]);
#ifdef WIFI_SSID
  if (strcmp(WIFI_SSID, "COLOQUE_AQUI") != 0 && strlen(WIFI_SSID) > 0) add(WIFI_SSID, WIFI_PASSWORD);
#endif
  noInternet.ssid = "";
  if (list.empty()) return false;

  WiFi.disconnect();  // uma reconexão em andamento atrapalharia a busca
  delay(100);
  int found = WiFi.scanNetworks();
  auto sees = [&](const String &ssid) {
    for (int i = 0; i < found; i++) if (WiFi.SSID(i) == ssid) return true;
    return false;
  };
  if (!preferred.isEmpty() && !sees(preferred)) {  // uma busca às vezes não vê a rede: confere de novo
    WiFi.scanDelete();
    found = WiFi.scanNetworks();
  }
  Serial.printf("Wi-Fi:       %d redes por perto\n", found);
  for (int i = 0; i < found; i++) {
    for (auto &c : list) {
      if (WiFi.SSID(i) != c.ssid) continue;
      Serial.printf("             conhecida: \"%s\" canal %d sinal %d dBm\n", c.ssid.c_str(),
                    (int)WiFi.channel(i), (int)WiFi.RSSI(i));
      if (WiFi.RSSI(i) > c.rssi) {  // mesma rede com repetidor: usa o ponto mais forte
        c.rssi = WiFi.RSSI(i);
        c.channel = WiFi.channel(i);
        memcpy(c.bssid, WiFi.BSSID(i), 6);
      }
    }
  }
  WiFi.scanDelete();
  std::sort(list.begin(), list.end(), [](const Candidate &a, const Candidate &b) {
    bool pa = a.ssid == preferred && a.rssi >= WIFI_PREF_MIN_RSSI, pb = b.ssid == preferred && b.rssi >= WIFI_PREF_MIN_RSSI;
    return pa != pb ? pa : a.rssi > b.rssi;
  });

  for (auto &c : list) {
    if (c.channel == 0) continue;  // não está por perto
    if (onScreen) displayStatus("Wi-Fi", c.ssid.c_str());
    for (int tries = c.ssid == preferred ? 2 : 1; tries > 0; tries--) {  // a preferida tem duas chances
      WiFi.begin(c.ssid.c_str(), c.pass.length() ? c.pass.c_str() : nullptr, c.channel, c.bssid);
      uint32_t t0 = millis();
      while (WiFi.status() != WL_CONNECTED && millis() - t0 < timeoutMs) delay(50);
      if (WiFi.status() == WL_CONNECTED) break;
      if (tries > 1) { WiFi.disconnect(); delay(300); }
    }
    if (WiFi.status() != WL_CONNECTED) {
      Serial.printf("Wi-Fi:       nao conectou em \"%s\"\n", c.ssid.c_str());
    } else {
      WiFi.setTxPower(WIFI_TX_POWER);
      if (hasInternet()) {
        rememberNet(c.ssid, c.pass);
        return true;
      }
      if (noInternet.ssid.isEmpty()) {  // fica com a primeira da ordem (preferida ou mais forte)
        noInternet.ssid = c.ssid;
        noInternet.pass = c.pass;
        noInternet.channel = c.channel;
        memcpy(noInternet.bssid, c.bssid, 6);
      }
      Serial.printf("Wi-Fi:       \"%s\" esta sem internet, pulando\n", c.ssid.c_str());
      if (onScreen) {
        displayStatus("Sem net", c.ssid.c_str());
        delay(1500);
      }
    }
    WiFi.disconnect();
    delay(300);
  }
  return false;
}

// ---------------------------------------------------------------------
//  Redes com página de login (escola, hotel): a placa fica conectada nelas e
//  repassa a conexão para o celular. Para a rede, os acessos do celular vêm da
//  placa; ao fazer o login no celular, quem é liberada é a placa.
//  O login não passa pelo código nem fica salvo aqui.
// ---------------------------------------------------------------------
static volatile bool bootPressed = false;
static void IRAM_ATTR onBoot() { bootPressed = true; }

// Só para diagnóstico: o que a rede responde a uma página comum (http)?
static void logLoginPage() {
  NetworkClient client;
  HTTPClient http;
  const char *headers[] = {"Location"};
  if (!http.begin(client, LOGIN_PROBE_URL)) return;
  http.collectHeaders(headers, 1);
  http.setTimeout(5000);
  int code = http.GET();
  String where = http.header("Location");
  int q = where.indexOf('?');  // os parâmetros podem ter dados da sessão
  if (q >= 0) where.remove(q);
  Serial.printf("Login:       teste http = %d %s\n", code, where.c_str());
  http.end();
}

// Chame com a placa já conectada na rede. Bloqueia até a internet ser liberada (true),
// o BOOT ser apertado ou passar LOGIN_TIMEOUT_S (false; sai da rede).
static bool loginViaPhone() {
  String ssid = WiFi.SSID();
  Serial.printf("Login:       \"%s\" sem internet; talvez peca login numa pagina\n", ssid.c_str());
  logLoginPage();

  // Faixa de endereços diferente da usada pela rede, senão o repasse não funciona
  IPAddress apIp = WiFi.localIP()[0] == 172 ? IPAddress(192, 168, 77, 1) : IPAddress(172, 29, 77, 1);
  IPAddress lease = apIp;
  lease[3] = 2;
  IPAddress mask(255, 255, 255, 0);
  IPAddress dns = WiFi.dnsIP();  // o DNS da própria rede é o que leva à página de login
  if (dns.type() != IPv4 || (uint32_t)dns == 0) dns = WiFi.gatewayIP();

  bool up = WiFi.AP.begin() && WiFi.AP.config(apIp, apIp, mask, lease, dns) &&
            WiFi.AP.create(PORTAL_AP_NAME, PORTAL_AP_PASS, WiFi.channel(), 0, 2);
  if (up) {
    delay(500);  // create() reinicia a rede da placa; o repasse só liga com ela pronta
    up = WiFi.AP.waitStatusBits(ESP_NETIF_STARTED_BIT, 3000) && WiFi.AP.enableNAPT(true);
  }
  bool released = false;
  if (!up) {
    Serial.println("Login:       nao consegui repassar a rede para o celular");
  } else {
    Serial.printf("Login:       conecte o celular em \"%s\" (senha \"%s\") e faca o login da rede\n",
                  PORTAL_AP_NAME, PORTAL_AP_PASS);
    Serial.println("             se a pagina nao abrir sozinha, acesse http://" LOGIN_PAGE_HINT);
    Serial.println("             BOOT = desistir e escolher outra rede");
    bootPressed = false;
    attachInterrupt(digitalPinToInterrupt(PIN_BUTTON), onBoot, FALLING);
    uint32_t t0 = millis(), lastTest = t0;
    int shown = -1;
    while (!bootPressed && millis() - t0 < LOGIN_TIMEOUT_S * 1000UL) {
      int phone = WiFi.softAPgetStationNum() > 0;
      if (phone != shown) {
        shown = phone;
        Serial.printf("Login:       %s\n", phone ? "celular conectado" : "esperando o celular");
        displayStatus("Login", phone ? "Abra no navegador:\n" LOGIN_PAGE_HINT
                                     : "Rede: " PORTAL_AP_NAME "\nSenha: " PORTAL_AP_PASS);
      }
      if (millis() - lastTest >= LOGIN_TEST_S * 1000UL) {
        if (WiFi.status() == WL_CONNECTED && netTestHttps(HTTPS_TEST_URL) == 204) {
          released = true;
          break;
        }
        lastTest = millis();
      }
      delay(50);
    }
    detachInterrupt(digitalPinToInterrupt(PIN_BUTTON));
    Serial.printf("Login:       %s\n", released ? "internet liberada!" : bootPressed ? "cancelado pelo BOOT" : "tempo esgotado");
    if (released) {
      displayStatus("Liberado!", ssid.c_str());
      delay(3000);  // deixa o celular terminar de carregar a página
    }
    while (digitalRead(PIN_BUTTON) == LOW) delay(10);
    WiFi.AP.enableNAPT(false);
  }
  // Volta ao endereço padrão: o portal de configuração usa a mesma interface
  IPAddress stdIp(192, 168, 4, 1);
  WiFi.AP.config(stdIp, stdIp, mask, IPAddress(192, 168, 4, 2), stdIp);
  WiFi.mode(WIFI_STA);
  if (!released) WiFi.disconnect();
  return released;
}

// Motivo da última queda/falha (ex.: 15 = senha errada, 201 = rede não encontrada; 8 = nós mesmos saímos)
static volatile uint8_t failReason = 0;

static void onDisconnect(WiFiEvent_t, WiFiEventInfo_t info) {
  static uint32_t last = 0;
  static uint8_t lastReason = 0;
  uint8_t reason = info.wifi_sta_disconnected.reason;
  if (reason != WIFI_REASON_ASSOC_LEAVE) failReason = reason;
  if (reason != lastReason || millis() - last > 10000) {
    Serial.printf("Wi-Fi:       desconectado, motivo %u\n", reason);
    last = millis();
    lastReason = reason;
  }
}

static const char *failText(uint8_t reason) {
  switch (reason) {
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_MIC_FAILURE:   return "Confira a senha";
    case WIFI_REASON_NO_AP_FOUND:   return "Rede nao encontrada";
    default:                        return "Nao conectou";
  }
}

// Segunda chance para a rede digitada no portal, com a rede "Assistente" já desligada
// (as duas ao mesmo tempo dividem o rádio e o canal). Corrige maiúsculas/minúsculas do
// nome e espaços que o teclado do celular coloca no fim.
static bool connectPicked(String &ssid, String &pass) {
  WiFi.disconnect();
  delay(300);
  int found = WiFi.scanNetworks();
  bool exact = false;
  String similar, wanted = ssid;
  wanted.trim();
  for (int i = 0; i < found; i++) {
    if (WiFi.SSID(i) == ssid) exact = true;
    else if (similar.isEmpty() && WiFi.SSID(i).equalsIgnoreCase(wanted)) similar = WiFi.SSID(i);
  }
  WiFi.scanDelete();
  if (!exact && !similar.isEmpty()) ssid = similar;
  String trimmed = pass;
  trimmed.trim();
  Serial.printf("Wi-Fi:       tentando \"%s\" (%s, senha com %d caracteres%s)\n", ssid.c_str(),
                exact || !similar.isEmpty() ? "visivel" : "nao apareceu na busca", (int)pass.length(),
                trimmed != pass ? ", com espaco sobrando" : "");

  for (int i = 0; i < 2; i++) {
    const String &p = i == 0 ? pass : trimmed;
    displayStatus("Wi-Fi", ssid.c_str());
    failReason = 0;
    WiFi.begin(ssid.c_str(), p.length() ? p.c_str() : nullptr);
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < WIFI_TIMEOUT_MS) delay(50);
    if (WiFi.status() == WL_CONNECTED) {
      pass = String(p);
      return true;
    }
    WiFi.disconnect();
    delay(300);
  }
  return false;
}

bool netOpenPortal() {
  while (true) {
    Serial.printf("Wi-Fi:       portal aberto - conecte na rede \"%s\" (senha \"%s\")\n",
                  PORTAL_AP_NAME, PORTAL_AP_PASS);
    Serial.println("             se a pagina nao abrir sozinha, acesse http://192.168.4.1");
    displayStatus("Wi-Fi?", "Rede: " PORTAL_AP_NAME "\nSenha: " PORTAL_AP_PASS);
    WiFi.disconnect();  // sai da rede atual antes de escolher outra
    delay(300);

    String ssid, pass;
    bool ok;
    {
      WiFiManager wm;
      wm.setHostname(DEVICE_HOSTNAME);
      wm.setConfigPortalTimeout(PORTAL_TIMEOUT_S);
      wm.setConnectTimeout(20);
      wm.setDebugOutput(false);
      wm.setBreakAfterConfig(true);  // se não conectar, volta para cá em vez de esperar calado
      wm.setPreSaveConfigCallback([&]() {
        ssid = wm.server->arg("s");
        pass = wm.server->arg("p");
        displayStatus("Wi-Fi", "Conectando...");
      });
      ok = wm.startConfigPortal(PORTAL_AP_NAME, PORTAL_AP_PASS);
    }
    WiFi.mode(WIFI_STA);  // desliga a rede do portal
    WiFi.setTxPower(WIFI_TX_POWER);

    if (!ok && ssid.isEmpty()) {
      Serial.println("Wi-Fi:       portal fechado sem configurar");
      return false;
    }
    if (!ok) ok = connectPicked(ssid, pass);
    if (ok) {
      if (ssid.isEmpty()) { ssid = WiFi.SSID(); pass = WiFi.psk(); }
      rememberNet(ssid, pass);
      setPreferred(ssid);
      displayStatus("Wi-Fi", "Testando internet...");
      return hasInternet() || loginViaPhone();
    }
    Serial.printf("Wi-Fi:       \"%s\": %s (motivo %u)\n", ssid.c_str(), failText(failReason), failReason);
    displayStatus("Falhou", failText(failReason));
    delay(4000);  // e abre o portal de novo
  }
}

bool netBegin(uint32_t timeoutMs) {
  WiFi.onEvent(onDisconnect, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  WiFi.setHostname(DEVICE_HOSTNAME);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  loadNets();
  Serial.printf("Wi-Fi:       %d rede(s) salva(s), procurando...\n", savedCount);

  bool ok = tryKnownNetworks(timeoutMs, true);
  if (!ok && savedCount > 0 && noInternet.ssid.isEmpty()) {  // falhas momentâneas acontecem (ex.: rede com repetidor)
    Serial.println("Wi-Fi:       nova tentativa...");
    WiFi.disconnect();
    delay(500);
    ok = tryKnownNetworks(timeoutMs, true);
  }
  if (!ok && !noInternet.ssid.isEmpty()) {  // nenhuma serviu, mas uma conectou: pode ser só falta de login
    WiFi.begin(noInternet.ssid.c_str(), noInternet.pass.length() ? noInternet.pass.c_str() : nullptr,
               noInternet.channel, noInternet.bssid);
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < timeoutMs) delay(50);
    if (WiFi.status() == WL_CONNECTED) {
      ok = loginViaPhone();
      if (ok) rememberNet(noInternet.ssid, noInternet.pass);
    }
  }
  if (!ok) ok = netOpenPortal();

  // A hora sincroniza sozinha assim que houver conexão
  configTzTime(TIMEZONE, NTP_SERVER_1, NTP_SERVER_2);
  return ok;
}

// ---------------------------------------------------------------------
//  Troca automática: sem conexão por WIFI_ROAM_AFTER_S, procura de novo as
//  redes salvas (como um computador) e repete a cada WIFI_ROAM_RETRY_S.
// ---------------------------------------------------------------------
bool netMaintain() {
  static uint32_t lostSince = 0, lastTry = 0;
  if (WiFi.status() == WL_CONNECTED) {
    lostSince = 0;
    return false;
  }
  if (savedCount == 0) return false;
  uint32_t now = millis();
  if (lostSince == 0) lostSince = now;
  if (now - lostSince < WIFI_ROAM_AFTER_S * 1000UL) return false;  // dá tempo de voltar sozinha
  if (lastTry && now - lastTry < WIFI_ROAM_RETRY_S * 1000UL) return false;
  lastTry = now;

  Serial.println("Wi-Fi:       sem conexao, procurando redes salvas...");
  bool ok = tryKnownNetworks(WIFI_ROAM_TIMEOUT_MS, false);
  if (ok) {
    Serial.printf("Wi-Fi:       conectado em \"%s\", IP %s\n", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
    lostSince = 0;
    lastTry = 0;
  } else {
    Serial.printf("Wi-Fi:       nenhuma rede salva com internet; nova busca em %d s\n", WIFI_ROAM_RETRY_S);
  }
  return ok;
}

// ---------------------------------------------------------------------
bool netConnected() { return WiFi.status() == WL_CONNECTED; }
String netIp() { return WiFi.localIP().toString(); }
String netSsid() { return WiFi.SSID(); }
int netRssi() { return WiFi.RSSI(); }
int netSavedCount() { return savedCount; }

const char *netStatusText() {
  switch (WiFi.status()) {
    case WL_CONNECTED:       return "conectado";
    case WL_NO_SSID_AVAIL:   return "rede nao encontrada";
    case WL_CONNECT_FAILED:  return "falha (senha?)";
    case WL_CONNECTION_LOST: return "conexao perdida";
    default:                 return savedCount ? "desconectado" : "nenhuma rede salva";
  }
}

bool netTime(char *buf, size_t len) {
  struct tm t;
  if (!getLocalTime(&t, 0)) return false;
  strftime(buf, len, "%H:%M", &t);
  return true;
}

bool netDateTime(char *buf, size_t len) {
  static const char *dias[] = {"domingo", "segunda-feira", "terca-feira", "quarta-feira",
                               "quinta-feira", "sexta-feira", "sabado"};
  struct tm t;
  if (!getLocalTime(&t, 0)) return false;
  snprintf(buf, len, "%s, %02d/%02d/%04d, %02d:%02d", dias[t.tm_wday], t.tm_mday,
           t.tm_mon + 1, t.tm_year + 1900, t.tm_hour, t.tm_min);
  return true;
}

int netTestHttps(const char *url) {
  NetworkClientSecure client;
  client.useBuiltinCACertBundle();  // verifica o certificado do servidor
  HTTPClient http;
  if (!http.begin(client, url)) return -1;
  http.setTimeout(8000);
  int code = http.GET();
  http.end();
  return code;
}
