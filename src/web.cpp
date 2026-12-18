#include "web.h"
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <time.h>
#include "config.h"
#include "lists.h"
#include "timers.h"
#include "calendar.h"
#include "web_page.h"
#include "web_icons.h"

static WebServer server(80);
static WebHooks hooks;
static bool running = false;
static char code[8] = "";   // código mostrado no OLED
static String token;        // fica no navegador depois do login (continua valendo se a placa reiniciar)
static int wrong = 0;
static uint32_t lockedAt = 0;

const char *webCode() { return code; }

static WebEvent event = WEB_NOTHING;
WebEvent webTakeEvent() {
  WebEvent e = event;
  event = WEB_NOTHING;
  return e;
}

// ---------------------------------------------------------------------
//  Acesso
// ---------------------------------------------------------------------
static bool sameText(const String &a, const String &b) {  // tempo igual, acertando ou errando
  if (a.length() != b.length()) return false;
  uint8_t diff = 0;
  for (size_t i = 0; i < a.length(); i++) diff |= a[i] ^ b[i];
  return diff == 0;
}

static void sendJson(int status, const JsonDocument &doc) {
  String out;
  serializeJson(doc, out);
  server.sendHeader("Cache-Control", "no-store");
  server.send(status, "application/json", out);
}

static void sendError(int status, const char *msg) {
  JsonDocument d;
  d["erro"] = msg;
  sendJson(status, d);
}

static bool allowed() {
  String c = server.header("Cookie");
  int i = c.indexOf("sessao=");
  if (i >= 0) {
    int end = c.indexOf(';', i);
    if (sameText(c.substring(i + 7, end < 0 ? c.length() : end), token)) return true;
  }
  sendError(401, "Digite o código que aparece na placa.");
  return false;
}

// Pedidos que mudam algo: exigem o cabeçalho que só a nossa página envia
// (impede que outro site aberto no celular mexa na placa)
static bool readBody(JsonDocument &doc) {
  if (server.header("X-Assistente") != "1") { sendError(403, "Pedido recusado."); return false; }
  String body = server.arg("plain");
  if (body.length() > 2000 || deserializeJson(doc, body)) { sendError(400, "Pedido inválido."); return false; }
  return true;
}

static void handleLogin() {
  JsonDocument doc;
  if (!readBody(doc)) return;
  if (wrong >= 5) {
    if (millis() - lockedAt < 60000) { sendError(429, "Muitas tentativas. Espere um minuto."); return; }
    wrong = 0;
  }
  String typed = doc["codigo"] | "";
  typed.trim();
  if (!sameText(typed, code)) {
    if (++wrong >= 5) lockedAt = millis();
    sendError(401, "Código errado.");
    return;
  }
  wrong = 0;
  event = WEB_LOGGED_IN;
  server.sendHeader("Set-Cookie", "sessao=" + token + "; Path=/; Max-Age=7776000; HttpOnly; SameSite=Strict");
  doc.clear();
  doc["ok"] = true;
  sendJson(200, doc);
}

// ---------------------------------------------------------------------
//  Dados
// ---------------------------------------------------------------------
static void handleState() {
  if (!allowed()) { event = WEB_NEEDS_CODE; return; }
  JsonDocument d;
  d["volume"] = hooks.getVolume();
  JsonArray ls = d["listas"].to<JsonArray>();
  for (auto &name : listsNames()) {
    JsonObject o = ls.add<JsonObject>();
    o["nome"] = name;
    JsonArray it = o["itens"].to<JsonArray>();
    for (auto &i : listsItems(name)) it.add(i);
  }
  JsonArray as = d["avisos"].to<JsonArray>();
  for (int i = 0; i < TIMER_MAX; i++) {
    TimerInfo t;
    if (!timersGet(i, t)) continue;
    JsonObject o = as.add<JsonObject>();
    o["id"] = i;
    o["tipo"] = t.kind == KIND_TIMER ? "timer" : t.kind == KIND_ALARM ? "alarme" : "lembrete";
    o["nome"] = t.label;
    o["dias"] = t.days;
    time_t when = t.when;
    struct tm tm;
    localtime_r(&when, &tm);
    char b[24];
    strftime(b, sizeof(b), "%Y-%m-%d", &tm);
    o["data"] = b;
    strftime(b, sizeof(b), "%H:%M", &tm);
    o["hora"] = b;
    o["quando"] = (int64_t)when;
  }
  JsonObject g = d["google"].to<JsonObject>();
  g["configurada"] = calendarConfigured();  // o link em si nunca volta para a página
  g["estado"] = calendarStatus();
  JsonArray ev = g["eventos"].to<JsonArray>();
  for (auto &e : calendarEvents()) {
    JsonObject o = ev.add<JsonObject>();
    o["quando"] = calendarWhen(e);
    o["titulo"] = e.title;
  }
  sendJson(200, d);
}

static void handleList() {
  if (!allowed()) return;
  JsonDocument d;
  if (!readBody(d)) return;
  String op = d["op"] | "", list = d["lista"] | "", item = d["item"] | "";
  list.trim();
  item.trim();
  if (list.isEmpty() || list.length() > 40 || item.length() > 100 || list.indexOf('\n') >= 0) {
    sendError(400, "Nome vazio ou comprido demais.");
    return;
  }
  bool ok = false;
  if (op == "adicionar")    ok = item.length() && listsAdd(list, {item}) > 0;
  else if (op == "remover") ok = listsRemoveExact(list, item);
  else if (op == "apagar")  ok = listsClear(list);
  if (!ok) { sendError(409, op == "adicionar" ? "Já está na lista, ou não cabe mais." : "Não encontrei."); return; }
  handleState();
}

static void handleAlert() {
  if (!allowed()) return;
  JsonDocument d;
  if (!readBody(d)) return;
  String op = d["op"] | "";
  int id = d["id"] | -1;
  String old = d["antigo"] | "";  // nome que a página mostrava: confere se ainda é o mesmo aviso
  if (op == "salvar") {
    String name = d["nome"] | "", date = d["data"] | "", hour = d["hora"] | "";
    name.trim();
    if (name.isEmpty()) { sendError(400, "Escreva o que é para lembrar."); return; }
    TimerKind kind = d["tipo"] == "alarme" ? KIND_ALARM : KIND_REMINDER;
    switch (timersAddAt(kind, date.c_str(), hour.c_str(), d["dias"] | 0, name.c_str())) {
      case TIMER_OK:       break;
      case TIMER_FULL:     sendError(409, "A agenda da placa está cheia."); return;
      case TIMER_PAST:     sendError(400, "Essa data e hora já passaram."); return;
      case TIMER_NO_CLOCK: sendError(409, "A placa ainda não sabe a hora certa."); return;
      default:             sendError(400, "Confira a data e a hora."); return;
    }
    if (id >= 0) timersRemove(id, old.c_str());  // editando: só apaga o antigo depois de criar o novo
  } else if (op == "apagar") {
    if (!timersRemove(id, old.c_str())) { sendError(409, "Esse aviso não existe mais."); return; }
  } else {
    sendError(400, "Pedido inválido.");
    return;
  }
  handleState();
}

static void handleConfig() {
  if (!allowed()) return;
  JsonDocument d;
  if (!readBody(d)) return;
  if (d["volume"].is<int>()) hooks.setVolume(constrain(d["volume"].as<int>(), 1, 10));
  if (d["link"].is<const char *>() && !calendarSetUrl(d["link"].as<String>())) {
    sendError(400, "Cole o endereço secreto no formato iCal (começa com https:// e termina em .ics).");
    return;
  }
  handleState();
}

// ---------------------------------------------------------------------
static String randomHex(int bytes) {
  String s;
  char b[3];
  for (int i = 0; i < bytes; i++) {
    snprintf(b, sizeof(b), "%02x", (unsigned)(esp_random() & 0xFF));
    s += b;
  }
  return s;
}

void webBegin(const WebHooks &h) {
  hooks = h;
  Preferences p;
  p.begin("web", false);
  String c = p.getString("codigo", "");
  token = p.getString("sessao", "");
  if (c.length() != 6 || token.length() != 32) {
    char b[8];
    snprintf(b, sizeof(b), "%06u", (unsigned)(esp_random() % 1000000));
    c = b;
    token = randomHex(16);
    p.putString("codigo", c);
    p.putString("sessao", token);
  }
  p.end();
  strlcpy(code, c.c_str(), sizeof(code));

  static const char *headers[] = {"Cookie", "X-Assistente"};
  server.collectHeaders(headers, 2);
  server.on("/", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "no-cache");
    server.sendHeader("X-Frame-Options", "DENY");
    server.send_P(200, "text/html; charset=utf-8", WEB_PAGE);
  });
  // App na tela inicial: ícones e manifest (sem login; não têm nada pessoal)
  server.on("/manifest.json", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "max-age=86400");
    server.send_P(200, "application/manifest+json", WEB_MANIFEST);
  });
  server.on("/icone-180.png", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "max-age=604800");
    server.send_P(200, "image/png", (const char *)ICON_180, sizeof(ICON_180));
  });
  server.on("/icone-512.png", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "max-age=604800");
    server.send_P(200, "image/png", (const char *)ICON_512, sizeof(ICON_512));
  });
  server.on("/api/entrar", HTTP_POST, handleLogin);
  server.on("/api/estado", HTTP_GET, handleState);
  server.on("/api/lista", HTTP_POST, handleList);
  server.on("/api/aviso", HTTP_POST, handleAlert);
  server.on("/api/ajustes", HTTP_POST, handleConfig);
  server.onNotFound([]() { server.send(404, "text/plain", "Nao encontrado"); });
  server.enableDelay(false);  // o loop já espera pelo microfone
}

void webStart() {
  if (running) return;
  server.begin();
  if (MDNS.begin(DEVICE_HOSTNAME)) MDNS.addService("http", "tcp", 80);
  running = true;
  Serial.printf("Pagina:      http://%s ou http://%s.local (o codigo aparece no OLED)\n",
                WiFi.localIP().toString().c_str(), DEVICE_HOSTNAME);
}

void webStop() {
  if (!running) return;
  server.stop();
  MDNS.end();
  running = false;
}

void webLoop() {
  if (running) server.handleClient();
}
