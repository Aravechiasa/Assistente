#include "news.h"
#include <NetworkClientSecure.h>
#include <HTTPClient.h>
#include "config.h"

static String summary;
static uint32_t lastOk = 0;
static bool haveData = false;

// Troca as entidades mais comuns do XML/HTML
static void decodeEntities(String &s) {
  s.replace("<![CDATA[", "");
  s.replace("]]>", "");
  s.replace("&quot;", "\"");
  s.replace("&#039;", "'");
  s.replace("&#39;", "'");
  s.replace("&apos;", "'");
  s.replace("&lt;", "<");
  s.replace("&gt;", ">");
  s.replace("&amp;", "&");
  s.trim();
}

bool newsUpdate(bool force) {
  if (!force && haveData && millis() - lastOk < NEWS_REFRESH_MIN * 60000UL) return true;

  NetworkClientSecure client;
  client.useBuiltinCACertBundle();
  HTTPClient http;
  http.setConnectTimeout(5000);
  http.setTimeout(8000);
  http.useHTTP10(true);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setUserAgent("Mozilla/5.0 (assistente ESP32)");
  if (!http.begin(client, NEWS_RSS_URL)) return false;
  int code = http.GET();
  if (code != 200) {
    Serial.printf("Noticias:    falhou (HTTP %d)\n", code);
    http.end();
    return false;
  }

  // Lê aos poucos: guarda o texto de cada <title> e para quando tiver o suficiente.
  // O primeiro <title> é o nome do feed: é pulado.
  NetworkClient *s = http.getStreamPtr();
  const char *open = "<title>", *close = "</title>";
  size_t matchOpen = 0, matchClose = 0;
  bool inTitle = false;
  String cur, out;
  int count = -1;  // -1 = título do feed
  uint32_t t0 = millis();
  uint8_t buf[512];
  while (count < NEWS_COUNT && millis() - t0 < 10000) {
    int n = s->available();
    if (n <= 0) {
      if (!s->connected()) break;
      delay(5);
      continue;
    }
    n = s->read(buf, min(n, (int)sizeof(buf)));
    for (int i = 0; i < n && count < NEWS_COUNT; i++) {
      char c = buf[i];
      if (!inTitle) {
        matchOpen = (c == open[matchOpen]) ? matchOpen + 1 : (c == open[0] ? 1 : 0);
        if (matchOpen == strlen(open)) { inTitle = true; cur = ""; matchOpen = 0; }
      } else {
        cur += c;
        matchClose = (c == close[matchClose]) ? matchClose + 1 : (c == close[0] ? 1 : 0);
        if (matchClose == strlen(close)) {
          inTitle = false;
          matchClose = 0;
          cur.remove(cur.length() - strlen(close));
          decodeEntities(cur);
          if (count >= 0 && cur.length()) out += " " + String(count + 1) + ") " + cur + ".";
          count++;
        } else if (cur.length() > 300) {  // título estranho: descarta
          inTitle = false;
        }
      }
    }
  }
  http.end();
  if (count < 1) {
    Serial.println("Noticias:    nenhuma manchete encontrada");
    return false;
  }
  summary = String("Manchetes (") + NEWS_SOURCE + "):" + out;
  haveData = true;
  lastOk = millis();
  Serial.printf("Noticias:    OK - %d manchetes\n", count);
  return true;
}

const String &newsSummary() { return summary; }
