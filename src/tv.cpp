#include "tv.h"
#include <WiFi.h>
#include <WiFiUdp.h>
#include <NetworkClientSecure.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include "esp_netif.h"
#include "lwip/etharp.h"
#include "config.h"
#include "display.h"
#include "net.h"
#include "mbedtls/base64.h"

// ---------------------------------------------------------------------
//  O que fica guardado: chave da permissão, último endereço e endereço físico (para ligar)
// ---------------------------------------------------------------------
static Preferences prefs;
static String key, mac;
static IPAddress ip;
static void (*pairingCb)() = nullptr;

void tvBegin(void (*onPairing)()) {
  pairingCb = onPairing;
  prefs.begin("tv", false);
  key = prefs.getString("chave", "");
  mac = prefs.getString("mac", "");
  ip.fromString(prefs.getString("ip", ""));
}

bool tvPaired() { return key.length() > 0; }

// ---------------------------------------------------------------------
//  Procura a TV na rede (SSDP): ela responde com "WebOS" no cabeçalho SERVER
// ---------------------------------------------------------------------
static bool discover() {
  WiFiUDP udp;
  if (!udp.begin(41900)) return false;
  static const char *msg =
      "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 2\r\n"
      "ST: urn:schemas-upnp-org:device:MediaRenderer:1\r\n\r\n";
  bool found = false;
  for (int round = 0; round < 2 && !found; round++) {
    udp.beginPacket(IPAddress(239, 255, 255, 250), 1900);
    udp.write((const uint8_t *)msg, strlen(msg));
    udp.endPacket();
    uint32_t t0 = millis();
    while (!found && millis() - t0 < 2500) {
      int n = udp.parsePacket();
      if (n <= 0) { delay(10); continue; }
      static char buf[700];
      n = udp.read(buf, sizeof(buf) - 1);
      buf[max(n, 0)] = 0;
      String r = buf;
      r.toLowerCase();
      if (r.indexOf("webos") >= 0) {
        ip = udp.remoteIP();
        found = true;
      }
    }
  }
  udp.stop();
  if (found) {
    prefs.putString("ip", ip.toString());
    Serial.printf("TV:          encontrada em %s\n", ip.toString().c_str());
  }
  return found;
}

// Endereço físico da TV, lido da tabela da rede da placa (depois de uma conexão com ela)
static esp_err_t arpLookup(void *ctx) {
  ip4_addr_t want;
  want.addr = (uint32_t)ip;
  struct eth_addr *eth = nullptr;
  const ip4_addr_t *found = nullptr;
  if (etharp_find_addr(nullptr, &want, &eth, &found) >= 0 && eth) memcpy(ctx, eth->addr, 6);
  return ESP_OK;
}

static void learnMac() {
  uint8_t m[6] = {0};
  esp_netif_tcpip_exec(arpLookup, m);
  if (!(m[0] | m[1] | m[2] | m[3] | m[4] | m[5])) return;
  char s[18];
  snprintf(s, sizeof(s), "%02x:%02x:%02x:%02x:%02x:%02x", m[0], m[1], m[2], m[3], m[4], m[5]);
  if (mac != s) {
    mac = s;
    prefs.putString("mac", mac);
    Serial.printf("TV:          endereco fisico guardado (%s)\n", s);
  }
}

// "Wake-on-LAN": acorda a TV desligada (ela precisa ter sido vista ligada uma vez)
static bool wake() {
  uint8_t m[6];
  if (sscanf(mac.c_str(), "%hhx:%hhx:%hhx:%hhx:%hhx:%hhx", &m[0], &m[1], &m[2], &m[3], &m[4], &m[5]) != 6) return false;
  uint8_t pkt[102];
  memset(pkt, 0xFF, 6);
  for (int i = 0; i < 16; i++) memcpy(pkt + 6 + i * 6, m, 6);
  WiFiUDP udp;
  udp.begin(41909);
  for (int i = 0; i < 3; i++) {
    for (IPAddress to : {WiFi.broadcastIP(), IPAddress(255, 255, 255, 255)}) {
      udp.beginPacket(to, 9);
      udp.write(pkt, sizeof(pkt));
      udp.endPacket();
    }
    delay(100);
  }
  udp.stop();
  return true;
}

// ---------------------------------------------------------------------
//  WebSocket seguro (porta 3001) com o mínimo necessário
// ---------------------------------------------------------------------
static NetworkClientSecure sock;

static bool wsOpen() {
  sock.stop();
  sock.setInsecure();  // a TV usa um certificado próprio, sem autoridade conhecida (só dentro de casa)
  if (!sock.connect(ip, 3001, 4000)) return false;
  uint8_t k[16];
  for (auto &b : k) b = esp_random();
  char key64[32];
  size_t n = 0;
  mbedtls_base64_encode((unsigned char *)key64, sizeof(key64), &n, k, sizeof(k));
  key64[n] = 0;
  sock.printf("GET / HTTP/1.1\r\nHost: %s:3001\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
              "Sec-WebSocket-Key: %s\r\nSec-WebSocket-Version: 13\r\n\r\n", ip.toString().c_str(), key64);
  String status = sock.readStringUntil('\n');
  if (status.indexOf(" 101") < 0) { sock.stop(); return false; }
  uint32_t t0 = millis();
  while (millis() - t0 < 3000) {  // pula o resto do cabeçalho
    String l = sock.readStringUntil('\n');
    if (l.length() <= 1) return true;
  }
  sock.stop();
  return false;
}

static bool wsSend(const String &txt) {
  uint8_t hdr[8];
  size_t h = 0, n = txt.length();
  hdr[h++] = 0x81;  // texto, último pedaço
  if (n < 126) hdr[h++] = 0x80 | n;
  else { hdr[h++] = 0x80 | 126; hdr[h++] = n >> 8; hdr[h++] = n & 0xFF; }
  uint8_t mask[4];
  for (auto &b : mask) b = esp_random();
  memcpy(hdr + h, mask, 4);
  h += 4;
  uint8_t *out = (uint8_t *)malloc(h + n);
  if (!out) return false;
  memcpy(out, hdr, h);
  for (size_t i = 0; i < n; i++) out[h + i] = txt[i] ^ mask[i % 4];
  bool ok = sock.write(out, h + n) == h + n;
  free(out);
  return ok;
}

static bool readExact(uint8_t *p, size_t n, uint32_t until) {
  size_t got = 0;
  while (got < n) {
    if ((int32_t)(millis() - until) > 0 || !sock.connected()) return false;
    int a = sock.available();
    if (a <= 0) { delay(2); continue; }
    int r = sock.read(p + got, min((size_t)a, n - got));
    if (r > 0) got += r;
  }
  return true;
}

// Recebe a próxima mensagem de texto e a lê em `doc`. Mensagens grandes (lista de apps) passam pelo filtro.
static bool wsRecv(JsonDocument &doc, uint32_t timeoutMs, const JsonDocument *filter = nullptr) {
  uint32_t until = millis() + timeoutMs;
  for (;;) {
    uint8_t h[2];
    if (!readExact(h, 2, until)) return false;
    uint64_t n = h[1] & 127;
    if (n == 126) { uint8_t e[2]; if (!readExact(e, 2, until)) return false; n = (e[0] << 8) | e[1]; }
    else if (n == 127) { uint8_t e[8]; if (!readExact(e, 8, until)) return false; n = 0; for (int i = 0; i < 8; i++) n = n << 8 | e[i]; }
    if (n > 512 * 1024) return false;
    char *p = (char *)ps_malloc(n + 1);
    if (!p) return false;
    if (!readExact((uint8_t *)p, n, until)) { free(p); return false; }
    p[n] = 0;
    int op = h[0] & 15;
    if (op == 1) {
      DeserializationError e = filter ? deserializeJson(doc, p, n, DeserializationOption::Filter(*filter))
                                      : deserializeJson(doc, p, n);
      free(p);
      return !e;
    }
    free(p);
    if (op == 8) return false;  // a TV fechou
    // outros (ping etc.): ignora e continua esperando
  }
}

static int reqId = 0;

// Envia um pedido e espera a resposta dele. ok = "returnValue" verdadeiro.
static bool request(const char *uri, const String &payload, JsonDocument &out, uint32_t timeoutMs = 5000,
                    const JsonDocument *filter = nullptr) {
  String id = "r" + String(++reqId);
  if (!wsSend("{\"type\":\"request\",\"id\":\"" + id + "\",\"uri\":\"" + uri + "\",\"payload\":" + payload + "}")) return false;
  uint32_t until = millis() + timeoutMs;
  while ((int32_t)(until - millis()) > 0) {
    if (!wsRecv(out, until - millis(), filter)) return false;
    if (filter || out["id"] == id) return out["type"] != "error" && (out["payload"]["returnValue"] | true);
  }
  return false;
}

// Conecta e se identifica. Sem chave, a TV mostra o aviso e espera a pessoa aceitar.
static bool connect(String &why, bool search = true) {
  if (!netConnected()) { why = "Estou sem Wi-Fi."; return false; }
  bool open = ip != IPAddress() && wsOpen();
  if (!open && search && discover()) open = wsOpen();
  if (!open) { why = "Não encontrei a TV na rede."; return false; }
  learnMac();

  JsonDocument reg;
  reg["type"] = "register";
  reg["id"] = "reg";
  JsonObject p = reg["payload"].to<JsonObject>();
  p["pairingType"] = "PROMPT";
  if (key.length()) p["client-key"] = key;
  JsonObject m = p["manifest"].to<JsonObject>();
  m["manifestVersion"] = 1;
  JsonArray perms = m["permissions"].to<JsonArray>();
  for (const char *x : {"LAUNCH", "CONTROL_AUDIO", "CONTROL_DISPLAY", "CONTROL_INPUT_MEDIA_PLAYBACK", "CONTROL_INPUT_TV",
                        "CONTROL_POWER", "READ_INSTALLED_APPS", "READ_INPUT_DEVICE_LIST", "READ_POWER_STATE",
                        "READ_RUNNING_APPS", "READ_CURRENT_CHANNEL", "WRITE_NOTIFICATION_TOAST"})
    perms.add(x);
  String body;
  serializeJson(reg, body);
  if (!wsSend(body)) { why = "A TV não respondeu."; return false; }

  uint32_t until = millis() + 5000;
  bool asked = false;
  JsonDocument r;
  while ((int32_t)(until - millis()) > 0 && wsRecv(r, until - millis())) {
    if (r["type"] == "registered") {
      String k = r["payload"]["client-key"] | "";
      if (k.length() && k != key) {
        key = k;
        prefs.putString("chave", key);
        Serial.println("TV:          permissao recebida e guardada");
      }
      return true;
    }
    if (r["type"] == "error") break;
    if (!asked && r["payload"]["pairingType"] == "PROMPT") {  // aviso na tela da TV
      asked = true;
      Serial.println("TV:          aceite o aviso na tela da TV");
      if (pairingCb) pairingCb();
      until = millis() + 60000;
    }
  }
  sock.stop();
  why = asked ? "A TV não deu permissão. Aceite o aviso na tela dela e peça de novo." : "A TV não aceitou a conexão.";
  return false;
}

static String powerState() {
  JsonDocument r;
  if (!request("ssap://com.webos.service.tvpower/power/getPowerState", "{}", r)) return "";
  return r["payload"]["state"] | "";
}

// Nome falado -> app instalado ("netflix" -> "netflix"; "globo play" -> "globoplaywebos")
static String findApp(const String &name, String &title) {
  JsonDocument filter, r;
  filter["id"] = true;
  filter["payload"]["launchPoints"][0]["title"] = true;
  filter["payload"]["launchPoints"][0]["id"] = true;
  if (!request("ssap://com.webos.applicationManager/listLaunchPoints", "{}", r, 8000, &filter)) return "";
  auto plain = [](String s) {
    s = toAscii(s.c_str());
    s.toLowerCase();
    String o;
    for (char c : s) if (isalnum((uint8_t)c)) o += c;
    return o;
  };
  String want = plain(name);
  if (want.isEmpty()) return "";
  String best;
  for (JsonObject a : r["payload"]["launchPoints"].as<JsonArray>()) {
    String t = plain(a["title"] | "");
    if (t == want || (best.isEmpty() && (t.indexOf(want) >= 0 || want.indexOf(t) >= 0) && t.length())) {
      best = a["id"] | "";
      title = a["title"] | "";
      if (t == want) break;
    }
  }
  return best;
}

static bool volumeChange(int delta, int setTo, String &why) {
  JsonDocument r;
  int v = setTo;
  if (setTo < 0) {
    if (!request("ssap://audio/getVolume", "{}", r)) { why = "A TV não respondeu."; return false; }
    v = (r["payload"]["volumeStatus"]["volume"] | r["payload"]["volume"] | 0) + delta;
  }
  v = constrain(v, 0, 100);
  return request("ssap://audio/setVolume", "{\"volume\":" + String(v) + "}", r) || (why = "A TV não mudou o volume.", false);
}

// Liga: se a TV está em espera, basta conferir; se está desligada de vez, manda o sinal de acordar
static bool turnOn(String &why) {
  if (connect(why, false) || (ip == IPAddress() && connect(why))) {
    String st = powerState();
    if (st == "Active") { why = "A TV já estava ligada."; return true; }
  } else if (!tvPaired() && why.indexOf("permiss") >= 0) {
    return false;
  }
  sock.stop();
  if (!tvPaired()) { why = "Ainda não tenho permissão da TV. Peça outro comando com ela ligada e aceite o aviso."; return false; }
  if (!wake()) { why = "Ainda não sei ligar esta TV. Ligue pelo controle uma vez e peça outro comando."; return false; }
  for (uint32_t t = millis(); millis() - t < 12000;) {  // espera ela acordar
    delay(500);
    String w;
    bool up = connect(w, millis() - t > 4000) && powerState() == "Active";  // depois de 4 s, procura na rede
    sock.stop();
    if (up) { why = ""; return true; }
  }
  String w;  // não apareceu no endereço antigo: talvez tenha mudado (o sinal de acordar não depende dele)
  bool up = connect(w) && powerState() == "Active";
  sock.stop();
  if (up) { why = ""; return true; }
  why = "Mandei ligar, mas a TV não respondeu.";
  return false;
}

static bool command(const String &cmd, int level, const String &arg, String &why) {
  if (!connect(why)) return false;
  JsonDocument r;
  String st = powerState();
  bool on = st == "" || st == "Active";
  if (cmd == "desligar") {
    if (!on) { why = "A TV já estava desligada."; return true; }
    return request("ssap://system/turnOff", "{}", r);
  }
  if (!on) { why = "A TV está desligada."; return false; }
  if (cmd == "volume") return volumeChange(0, level, why);
  if (cmd == "volume_mais" || cmd == "volume_menos")
    return volumeChange((cmd == "volume_mais" ? 1 : -1) * (level > 0 ? level : 3), -1, why);
  if (cmd == "mudo" || cmd == "som")
    return request("ssap://audio/setMute", cmd == "mudo" ? "{\"mute\":true}" : "{\"mute\":false}", r);
  if (cmd == "pausar" || cmd == "continuar")
    return request(cmd == "pausar" ? "ssap://media.controls/pause" : "ssap://media.controls/play", "{}", r);
  if (cmd == "canal_mais" || cmd == "canal_menos")
    return request(cmd == "canal_mais" ? "ssap://tv/channelUp" : "ssap://tv/channelDown", "{}", r);
  if (cmd == "entrada") {
    String a = toAscii(arg.c_str());
    a.toUpperCase();
    int num = 1;
    for (char c : a) if (isdigit((uint8_t)c)) { num = c - '0'; break; }
    String id = a.indexOf("AV") >= 0 ? "AV_1" : "HDMI_" + String(num);
    if (request("ssap://tv/switchInput", "{\"inputId\":\"" + id + "\"}", r)) return true;
    why = "Não achei essa entrada na TV.";
    return false;
  }
  if (cmd == "app") {
    String title, id = findApp(arg, title);
    if (id.isEmpty()) { why = "Não encontrei esse app na TV."; return false; }
    return request("ssap://system.launcher/launch", "{\"id\":\"" + id + "\"}", r, 8000);
  }
  why = "Não sei fazer isso na TV.";
  return false;
}

bool tvDo(const String &cmdIn, int level, const String &arg, String &why) {
  why = "";
  String cmd = cmdIn;
  cmd.toLowerCase();
  cmd.trim();
  uint32_t t0 = millis();
  bool ok = cmd == "ligar" ? turnOn(why) : command(cmd, level, arg, why);
  if (!ok && why.isEmpty()) why = "A TV não respondeu.";
  sock.stop();
  Serial.printf("TV:          %s (%s) em %.1f s%s%s\n", cmd.c_str(), ok ? "ok" : "falhou", (millis() - t0) / 1000.0f,
                why.length() ? " - " : "", why.c_str());
  return ok;
}
