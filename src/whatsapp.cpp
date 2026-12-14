#include "whatsapp.h"
#include <NetworkClientSecure.h>
#include <HTTPClient.h>
#include "config.h"

#if __has_include("secrets.h")
#include "secrets.h"
#endif
#ifndef CALLMEBOT_PHONE
#define CALLMEBOT_PHONE ""
#endif
#ifndef CALLMEBOT_APIKEY
#define CALLMEBOT_APIKEY ""
#endif

static String lastError;

bool whatsappConfigured() { return strlen(CALLMEBOT_PHONE) > 0 && strlen(CALLMEBOT_APIKEY) > 0; }
const char *whatsappLastError() { return lastError.c_str(); }

// Codifica o texto para ir na URL (UTF-8 byte a byte; "+" e acentos viram %XX)
static String urlEncode(const String &s) {
  static const char *hex = "0123456789ABCDEF";
  String out;
  for (size_t i = 0; i < s.length(); i++) {
    uint8_t c = s[i];
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out += (char)c;
    else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
  }
  return out;
}

bool whatsappSend(const String &text) {
  if (!whatsappConfigured()) { lastError = "CALLMEBOT_PHONE/CALLMEBOT_APIKEY nao configurados"; return false; }

  String phone = CALLMEBOT_PHONE;
  phone.replace(" ", "");
  String url = String("https://api.callmebot.com/whatsapp.php?phone=") + urlEncode(phone) +
               "&text=" + urlEncode(text.substring(0, WHATSAPP_MAX_CHARS)) + "&apikey=" + urlEncode(CALLMEBOT_APIKEY);

  NetworkClientSecure client;
  client.useBuiltinCACertBundle();
  HTTPClient http;
  http.setConnectTimeout(8000);
  http.setTimeout(15000);
  if (!http.begin(client, url)) { lastError = "falha ao iniciar HTTPS"; return false; }
  int code = http.GET();
  String body = code > 0 ? http.getString() : String();
  http.end();
  if (code != 200) {
    lastError = code > 0 ? "HTTP " + String(code) : "sem resposta: " + HTTPClient::errorToString(code);
    return false;
  }
  // O serviço pode responder 200 mesmo recusando; procura o aviso de chave/telefone inválido
  String low = body;
  low.toLowerCase();
  if (low.indexOf("invalid") >= 0) {
    lastError = "CallMeBot recusou (apikey ou telefone errados?)";
    Serial.printf("WhatsApp:    resposta: %s\n", body.substring(0, 200).c_str());
    return false;
  }
  return true;
}
