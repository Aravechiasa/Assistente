#include "weather.h"
#include <NetworkClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "config.h"

#define STR_(x) #x
#define STR(x) STR_(x)
static const char *URL =
    "https://api.open-meteo.com/v1/forecast?latitude=" STR(WEATHER_LAT) "&longitude=" STR(WEATHER_LON)
    "&current=temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m"
    "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max,precipitation_sum"
    "&hourly=precipitation_probability&forecast_days=3&forecast_hours=12&timezone=America%2FSao_Paulo";

static String summary;
static uint32_t lastOk = 0;
static bool haveData = false;
static volatile int nowDegrees = 0, rainToday = 0, rainTomorrow = -1;  // lidos pela tarefa da tela 2

// Códigos WMO -> descrição curta
static const char *describe(int c) {
  if (c == 0) return "ceu limpo";
  if (c <= 2) return "parcialmente nublado";
  if (c == 3) return "nublado";
  if (c <= 48) return "neblina";
  if (c <= 57) return "garoa";
  if (c <= 67) return "chuva";
  if (c <= 77) return "neve";
  if (c <= 82) return "pancadas de chuva";
  if (c <= 86) return "neve";
  return "tempestade com trovoadas";
}

static const char *weekday(const char *isoDate) {  // "2026-12-06" -> "domingo"
  static const char *names[] = {"domingo", "segunda", "terca", "quarta", "quinta", "sexta", "sabado"};
  struct tm t = {};
  t.tm_year = atoi(isoDate) - 1900;
  t.tm_mon = atoi(isoDate + 5) - 1;
  t.tm_mday = atoi(isoDate + 8);
  t.tm_hour = 12;
  mktime(&t);
  return names[t.tm_wday % 7];
}

bool weatherUpdate(bool force) {
  if (!force && haveData && millis() - lastOk < WEATHER_REFRESH_MIN * 60000UL) return true;

  NetworkClientSecure client;
  client.useBuiltinCACertBundle();
  HTTPClient http;
  http.setConnectTimeout(5000);
  http.setTimeout(8000);
  http.useHTTP10(true);  // resposta inteira, sem "chunked", para ler direto com o ArduinoJson
  if (!http.begin(client, URL)) return false;
  int code = http.GET();
  if (code != 200) {
    Serial.printf("Tempo:       falhou (HTTP %d)\n", code);
    http.end();
    return false;
  }
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, http.getStream());
  http.end();
  if (err) {
    Serial.printf("Tempo:       JSON invalido (%s)\n", err.c_str());
    return false;
  }

  char buf[160];
  JsonObject cur = doc["current"];
  snprintf(buf, sizeof(buf), "Tempo em %s (Open-Meteo, %s): agora %.0f graus, %s, umidade %d%%, vento %.0f km/h. ",
           WEATHER_CITY, (const char *)(cur["time"] | "?") + 11, cur["temperature_2m"].as<float>(),
           describe(cur["weather_code"] | 0), cur["relative_humidity_2m"].as<int>(),
           cur["wind_speed_10m"].as<float>());
  String s = buf;

  JsonObject d = doc["daily"];
  static const char *labels[] = {"Hoje", "Amanha", "Depois de amanha"};
  for (int i = 0; i < 3 && i < (int)d["time"].size(); i++) {
    snprintf(buf, sizeof(buf), "%s (%s): %s, min %.0f e max %.0f graus, chance de chuva %d%% (%.1f mm). ",
             labels[i], weekday(d["time"][i] | "2000-01-01"), describe(d["weather_code"][i] | 0),
             d["temperature_2m_min"][i].as<float>(), d["temperature_2m_max"][i].as<float>(),
             d["precipitation_probability_max"][i].as<int>(), d["precipitation_sum"][i].as<float>());
    s += buf;
  }

  JsonObject h = doc["hourly"];
  s += "Chance de chuva nas proximas horas:";
  for (int i = 0; i < (int)h["time"].size(); i += 3) {
    snprintf(buf, sizeof(buf), " %sh %d%%", String((const char *)(h["time"][i] | "0000-00-00T00")).substring(11, 13).c_str(),
             h["precipitation_probability"][i].as<int>());
    s += buf;
  }
  s += ".";

  nowDegrees = lroundf(cur["temperature_2m"].as<float>());
  rainToday = d["precipitation_probability_max"][0].as<int>();
  rainTomorrow = d["time"].size() > 1 ? d["precipitation_probability_max"][1].as<int>() : -1;
  summary = s;
  haveData = true;
  lastOk = millis();
  Serial.printf("Tempo:       OK - %s\n", summary.c_str());
  return true;
}

const String &weatherSummary() { return summary; }

bool weatherNow(int &degrees, int &rain) {
  if (!haveData || millis() - lastOk > 3 * 3600000UL) return false;
  degrees = nowDegrees;
  rain = rainToday;
  return true;
}

bool weatherRainTomorrow(int &rain) {
  if (!haveData || millis() - lastOk > 6 * 3600000UL || rainTomorrow < 0) return false;
  rain = rainTomorrow;
  return true;
}
