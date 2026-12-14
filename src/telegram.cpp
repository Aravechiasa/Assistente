#include "telegram.h"
#include <NetworkClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include "config.h"

#if __has_include("secrets.h")
#include "secrets.h"
#endif
#ifndef TELEGRAM_BOT_TOKEN
#define TELEGRAM_BOT_TOKEN ""
#endif

static String lastError;
static String chatId;

bool telegramConfigured() { return strlen(TELEGRAM_BOT_TOKEN) > 0; }
const char *telegramLastError() { return lastError.c_str(); }

static String apiUrl(const char *method) {
  return String("https://api.telegram.org/bot") + TELEGRAM_BOT_TOKEN + "/" + method;
}

// Faz a chamada e devolve o JSON da resposta em `doc` (true se "ok": true)
static bool call(const char *method, const String &body, JsonDocument &doc) {
  NetworkClientSecure client;
  client.useBuiltinCACertBundle();
  HTTPClient http;
  http.setConnectTimeout(8000);
  http.setTimeout(10000);
  http.useHTTP10(true);
  if (!http.begin(client, apiUrl(method))) { lastError = "falha ao iniciar HTTPS"; return false; }
  http.addHeader("Content-Type", "application/json");
  int code = http.POST(body);
  if (code <= 0) {
    lastError = "sem resposta: " + HTTPClient::errorToString(code);
    http.end();
    return false;
  }
  DeserializationError err = deserializeJson(doc, http.getStream());
  http.end();
  if (err || !(doc["ok"] | false)) {
    lastError = "HTTP " + String(code);
    const char *d = doc["description"];
    if (d) lastError += ": " + String(d);
    if (code == 401) lastError += " (token invalido?)";
    return false;
  }
  return true;
}

// Descobre a conversa: a última mensagem que alguém mandou para o bot
static bool findChat() {
  JsonDocument doc;
  if (!call("getUpdates", "{\"limit\":10}", doc)) return false;
  for (JsonObject u : doc["result"].as<JsonArray>()) {
    JsonVariant id = u["message"]["chat"]["id"];
    if (!id.isNull()) chatId = id.as<String>();
  }
  if (chatId.isEmpty()) {
    lastError = "mande uma mensagem para o bot no Telegram primeiro";
    return false;
  }
  Preferences p;
  p.begin("telegram", false);
  p.putString("chat", chatId);
  p.end();
  Serial.printf("Telegram:    conversa encontrada (%s)\n", chatId.c_str());
  return true;
}

bool telegramSend(const String &text) {
  if (!telegramConfigured()) { lastError = "TELEGRAM_BOT_TOKEN nao configurado"; return false; }
#ifdef TELEGRAM_CHAT_ID
  chatId = TELEGRAM_CHAT_ID;
#endif
  if (chatId.isEmpty()) {
    Preferences p;
    p.begin("telegram", true);
    chatId = p.getString("chat", "");
    p.end();
  }
  if (chatId.isEmpty() && !findChat()) return false;

  JsonDocument req;
  req["chat_id"] = chatId;
  req["text"] = text;
  String body;
  serializeJson(req, body);
  JsonDocument doc;
  return call("sendMessage", body, doc);
}
