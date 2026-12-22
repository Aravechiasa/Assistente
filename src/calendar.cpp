#include "calendar.h"
#include <NetworkClientSecure.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <algorithm>
#include <mutex>
#include <time.h>
#include "config.h"

static Preferences prefs;
static String url;
static String status = "nao configurada";
static std::vector<CalEvent> events;
static std::mutex eventsLock;  // a tela 2 lê a lista em outra tarefa

static const char *DAY_NAMES[] = {"domingo", "segunda", "terca", "quarta", "quinta", "sexta", "sabado"};

// ---------------------------------------------------------------------
//  Datas: tudo em hora local, como (dia desde 1970, segundos do dia)
// ---------------------------------------------------------------------
static int32_t dayOf(int y, int m, int d) {  // algoritmo "days from civil"
  y -= m <= 2;
  int era = (y >= 0 ? y : y - 399) / 400;
  int yoe = y - era * 400;
  int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

static void civilOf(int32_t z, int &y, int &m, int &d) {
  z += 719468;
  int era = (z >= 0 ? z : z - 146096) / 146097;
  int doe = z - era * 146097;
  int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  int doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  int mp = (5 * doy + 2) / 153;
  d = doy - (153 * mp + 2) / 5 + 1;
  m = mp + (mp < 10 ? 3 : -9);
  y = yoe + era * 400 + (m <= 2);
}

static int weekdayOf(int32_t day) { return ((day % 7) + 11) % 7; }  // 0 = domingo (1970-01-01 foi quinta)
static int monthDays(int y, int m) { return dayOf(m == 12 ? y + 1 : y, m == 12 ? 1 : m + 1, 1) - dayOf(y, m, 1); }

static int32_t today() {
  time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  return dayOf(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
}

struct When {
  int32_t day = INT32_MIN, sec = 0;
  bool dateOnly = false;
  bool ok() const { return day != INT32_MIN; }
};

// "20261208", "20261208T140000" (hora local) ou "20261208T170000Z" (UTC).
// Outros fusos (TZID) são tratados como hora local.
static When parseWhen(const String &v) {
  When w;
  int y, mo, d, h = 0, mi = 0, s = 0;
  if (v.length() < 8 || sscanf(v.c_str(), "%4d%2d%2d", &y, &mo, &d) != 3) return w;
  w.dateOnly = v.indexOf('T') < 0;
  if (!w.dateOnly) sscanf(v.c_str() + 9, "%2d%2d%2d", &h, &mi, &s);
  w.day = dayOf(y, mo, d);
  w.sec = h * 3600 + mi * 60 + s;
  if (v.endsWith("Z")) {
    time_t t = (time_t)w.day * 86400 + w.sec;
    struct tm l;
    localtime_r(&t, &l);
    w.day = dayOf(l.tm_year + 1900, l.tm_mon + 1, l.tm_mday);
    w.sec = l.tm_hour * 3600 + l.tm_min * 60 + l.tm_sec;
  }
  return w;
}

// ---------------------------------------------------------------------
//  Repetição (RRULE): em vez de gerar todas as datas desde o começo,
//  pergunta para cada dia da janela "este dia faz parte da repetição?"
// ---------------------------------------------------------------------
struct Rule {
  char freq = 0;  // D, W, M, Y
  int interval = 1, count = 0, weekStart = 1;
  When until;
  std::vector<std::pair<int, int>> byDay;  // (ordem no mês ou 0, dia da semana)
  std::vector<int> byMonthDay;
};

static int dayCode(const String &s) {
  static const char *codes[] = {"SU", "MO", "TU", "WE", "TH", "FR", "SA"};
  for (int i = 0; i < 7; i++) if (s == codes[i]) return i;
  return -1;
}

template <typename F>
static void splitEach(const String &s, char sep, F f) {
  int start = 0;
  while (start <= (int)s.length()) {
    int c = s.indexOf(sep, start);
    if (c < 0) c = s.length();
    if (c > start) f(s.substring(start, c));
    start = c + 1;
  }
}

static Rule parseRule(const String &v) {
  Rule r;
  splitEach(v, ';', [&](const String &part) {
    int eq = part.indexOf('=');
    if (eq < 0) return;
    String k = part.substring(0, eq), val = part.substring(eq + 1);
    if (k == "FREQ") r.freq = val == "DAILY" ? 'D' : val == "WEEKLY" ? 'W' : val == "MONTHLY" ? 'M' : val == "YEARLY" ? 'Y' : 0;
    else if (k == "INTERVAL") r.interval = max(1, (int)val.toInt());
    else if (k == "COUNT") r.count = val.toInt();
    else if (k == "WKST") r.weekStart = max(0, dayCode(val));
    else if (k == "UNTIL") {
      r.until = parseWhen(val);
      if (r.until.dateOnly) r.until.sec = 86399;
    } else if (k == "BYDAY") {
      splitEach(val, ',', [&](const String &d) {
        int wd = d.length() >= 2 ? dayCode(d.substring(d.length() - 2)) : -1;
        if (wd >= 0) r.byDay.push_back({(int)d.substring(0, d.length() - 2).toInt(), wd});
      });
    } else if (k == "BYMONTHDAY") {
      splitEach(val, ',', [&](const String &d) { r.byMonthDay.push_back(d.toInt()); });
    }
  });
  return r;
}

static bool matchesDay(const Rule &r, int32_t start, int32_t day) {
  if (day < start) return false;
  if (day == start) return true;
  int sy, sm, sd, y, m, d;
  civilOf(start, sy, sm, sd);
  civilOf(day, y, m, d);
  int wd = weekdayOf(day);

  auto byDayOk = [&](bool ordinals) {
    for (auto &b : r.byDay) {
      if (b.second != wd) continue;
      if (!ordinals || b.first == 0) return true;
      if (b.first > 0 && (d - 1) / 7 + 1 == b.first) return true;
      if (b.first < 0 && (monthDays(y, m) - d) / 7 + 1 == -b.first) return true;
    }
    return false;
  };
  auto inMonth = [&]() {
    if (!r.byMonthDay.empty()) {
      for (int md : r.byMonthDay)
        if (md == d || (md < 0 && monthDays(y, m) + 1 + md == d)) return true;
      return false;
    }
    return r.byDay.empty() ? d == sd : byDayOk(true);
  };

  switch (r.freq) {
    case 'D': return (day - start) % r.interval == 0 && (r.byDay.empty() || byDayOk(false));
    case 'W': {
      auto weekOf = [&](int32_t x) { return x - (weekdayOf(x) - r.weekStart + 7) % 7; };
      if ((weekOf(day) - weekOf(start)) / 7 % r.interval) return false;
      return r.byDay.empty() ? wd == weekdayOf(start) : byDayOk(false);
    }
    case 'M': return ((y - sy) * 12 + m - sm) % r.interval == 0 && inMonth();
    case 'Y': return (y - sy) % r.interval == 0 && m == sm && inMonth();
  }
  return false;
}

// ---------------------------------------------------------------------
//  Leitura do .ics, linha a linha (a agenda inteira não cabe na memória)
// ---------------------------------------------------------------------
static struct {
  String raw, line;        // linha sendo recebida; linha completa (linhas longas vêm quebradas)
  std::vector<CalEvent> found;
  std::vector<std::pair<uint32_t, int32_t>> changed;  // ocorrências alteradas: (evento, dia original)
  bool finished, inEvent;
  int nested;              // dentro de um bloco interno (ex.: VALARM)
  int32_t from, to;
  // evento atual
  When start, end, original;
  String title, rule;
  std::vector<int32_t> except;
  uint32_t uid;
  bool cancelled;
} P;

static uint32_t hashOf(const String &s) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < s.length(); i++) h = (h ^ (uint8_t)s[i]) * 16777619u;
  return h;
}

static String unescapeText(const String &s) {
  String out;
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '\\' && i + 1 < s.length()) {
      c = s[++i];
      if (c == 'n' || c == 'N') c = ' ';
    }
    out += c;
  }
  out.trim();
  return out;
}

static void addOccurrence(int32_t day, int32_t dur, bool repeats) {
  CalEvent e;
  e.day = day;
  e.sec = P.start.sec;
  e.dur = dur;
  e.allDay = P.start.dateOnly;
  e.title = P.title.length() ? P.title : String("(sem titulo)");
  e.uid = P.uid;
  e.repeats = repeats;
  P.found.push_back(e);
}

static void finishEvent() {
  if (P.original.ok()) P.changed.push_back({P.uid, P.original.day});
  if (P.cancelled || !P.start.ok() || P.found.size() >= 200) return;
  int32_t dur = P.start.dateOnly ? 86400 : 0;
  if (P.end.ok()) dur = max((int32_t)0, (P.end.day - P.start.day) * 86400 + P.end.sec - P.start.sec);
  int32_t spanDays = max((int32_t)0, (P.start.sec + dur - 1) / 86400);  // quantas meia-noites atravessa

  if (P.rule.isEmpty()) {
    if (P.start.day < P.to && P.start.day + spanDays >= P.from) addOccurrence(P.start.day, dur, false);
    return;
  }
  Rule r = parseRule(P.rule);
  if (!r.freq || P.start.day >= P.to) return;
  if (r.until.ok() && r.until.day < P.from - spanDays) return;

  int32_t first = max(P.start.day, P.from - spanDays);
  int seen = 0;
  if (r.count > 0)  // "repete N vezes": conta quantas já aconteceram
    for (int32_t d = P.start.day; d < first && seen < r.count; d++) seen += matchesDay(r, P.start.day, d);
  for (int32_t d = first; d < P.to; d++) {
    if (!matchesDay(r, P.start.day, d)) continue;
    if (r.count > 0 && ++seen > r.count) break;
    if (r.until.ok() && (d > r.until.day || (d == r.until.day && P.start.sec > r.until.sec))) break;
    if (std::find(P.except.begin(), P.except.end(), d) != P.except.end()) continue;
    addOccurrence(d, dur, true);
  }
}

static void onLine(const String &l) {
  if (l == "END:VCALENDAR") { P.finished = true; return; }
  if (l == "BEGIN:VEVENT") {
    P.inEvent = true;
    P.nested = 0;
    P.start = P.end = P.original = When();
    P.title = P.rule = "";
    P.except.clear();
    P.uid = 0;
    P.cancelled = false;
    return;
  }
  if (!P.inEvent) return;
  if (l == "END:VEVENT") { P.inEvent = false; finishEvent(); return; }
  if (l.startsWith("BEGIN:")) { P.nested++; return; }
  if (l.startsWith("END:")) { P.nested--; return; }
  if (P.nested > 0) return;

  int colon = -1;  // o ":" que separa nome e valor (fora de aspas)
  bool quoted = false;
  for (size_t i = 0; i < l.length(); i++) {
    if (l[i] == '"') quoted = !quoted;
    if (l[i] == ':' && !quoted) { colon = i; break; }
  }
  if (colon < 0) return;
  int semi = l.indexOf(';');
  String name = l.substring(0, semi >= 0 && semi < colon ? semi : colon);
  if (name == "DTSTART") P.start = parseWhen(l.substring(colon + 1));
  else if (name == "DTEND") P.end = parseWhen(l.substring(colon + 1));
  else if (name == "SUMMARY") P.title = unescapeText(l.substring(colon + 1));
  else if (name == "RRULE") P.rule = l.substring(colon + 1);
  else if (name == "UID") P.uid = hashOf(l.substring(colon + 1));
  else if (name == "RECURRENCE-ID") P.original = parseWhen(l.substring(colon + 1));
  else if (name == "STATUS") P.cancelled = l.substring(colon + 1) == "CANCELLED";
  else if (name == "EXDATE")
    splitEach(l.substring(colon + 1), ',', [](const String &v) { P.except.push_back(parseWhen(v).day); });
}

static void onRawLine() {
  if (P.raw.endsWith("\r")) P.raw.remove(P.raw.length() - 1);
  if (P.raw.length() && (P.raw[0] == ' ' || P.raw[0] == '\t')) {  // continuação da linha anterior
    if (P.line.length() < 1000) P.line += P.raw.substring(1);
  } else {
    if (P.line.length()) onLine(P.line);
    P.line = P.raw;
  }
  P.raw = "";
}

void calendarParseBegin() {
  P.raw = P.line = "";
  P.found.clear();
  P.changed.clear();
  P.finished = P.inEvent = false;
  P.from = today();
  P.to = P.from + CALENDAR_DAYS;
}

void calendarParseFeed(const char *data, size_t n) {
  for (size_t i = 0; i < n; i++) {
    if (data[i] == '\n') onRawLine();
    else if (P.raw.length() < 1000) P.raw += data[i];
  }
}

bool calendarParseEnd() {
  if (P.raw.length()) onRawLine();
  if (P.line.length()) onLine(P.line);
  P.line = "";
  if (!P.finished) return false;
  // Ocorrências alteradas: tira a data original (a nova veio como um evento à parte)
  P.found.erase(std::remove_if(P.found.begin(), P.found.end(), [](const CalEvent &e) {
    return e.repeats && std::find(P.changed.begin(), P.changed.end(), std::make_pair(e.uid, e.day)) != P.changed.end();
  }), P.found.end());
  std::sort(P.found.begin(), P.found.end(), [](const CalEvent &a, const CalEvent &b) {
    return a.day != b.day ? a.day < b.day : a.sec < b.sec;
  });
  if (P.found.size() > CALENDAR_MAX_EVENTS) P.found.resize(CALENDAR_MAX_EVENTS);
  {
    std::lock_guard<std::mutex> guard(eventsLock);
    events = P.found;
  }
  P.found.clear();
  P.changed.clear();
  return true;
}

// ---------------------------------------------------------------------
//  Download
// ---------------------------------------------------------------------
void calendarBegin() {
  prefs.begin("gagenda", false);
  url = prefs.getString("url", "");
  if (url.length()) status = "ainda nao baixada";
}

bool calendarConfigured() { return url.length() > 0; }
const char *calendarStatus() { return status.c_str(); }
const std::vector<CalEvent> &calendarEvents() { return events; }

static uint32_t lastTry = 0;
static bool tried = false, lastOk = false;

bool calendarSetUrl(const String &text) {
  String u = text;
  u.trim();
  if (u.length() && (!u.startsWith("https://") || u.indexOf(".ics") < 0 || u.length() > 500 || u.indexOf(' ') >= 0))
    return false;
  url = u;
  prefs.putString("url", url);
  {
    std::lock_guard<std::mutex> guard(eventsLock);
    events.clear();
  }
  tried = false;  // baixa já na próxima volta do loop
  status = url.length() ? "ainda nao baixada" : "nao configurada";
  return true;
}

static bool fail(const String &why) {
  status = why;
  Serial.printf("Agenda G.:   falhou - %s\n", why.c_str());
  return false;
}

static bool download() {
  if (time(nullptr) < 1700000000) return fail("a placa ainda nao sabe a hora");
  NetworkClientSecure client;
  client.useBuiltinCACertBundle();
  HTTPClient http;
  http.setConnectTimeout(6000);
  http.setTimeout(10000);
  http.useHTTP10(true);  // corpo contínuo, lido direto do socket
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (!http.begin(client, url)) return fail("link invalido");
  uint32_t t0 = millis();
  int code = http.GET();
  if (code != 200) {
    http.end();
    if (code == 404 || code == 403) return fail("link recusado pelo Google (confira o endereco secreto)");
    return fail(code > 0 ? "HTTP " + String(code) : String("sem resposta"));
  }

  calendarParseBegin();
  NetworkClient *s = http.getStreamPtr();
  static char buf[2048];
  size_t total = 0;
  uint32_t lastData = millis();
  while (!P.finished && millis() - t0 < CALENDAR_MAX_S * 1000UL) {
    int n = s->available();
    if (n > 0) {
      n = s->read((uint8_t *)buf, min(n, (int)sizeof(buf)));
      if (n > 0) { calendarParseFeed(buf, n); total += n; lastData = millis(); }
    } else if (!s->connected() || millis() - lastData > 8000) {
      break;
    } else {
      delay(2);
    }
  }
  http.end();
  if (!calendarParseEnd()) return fail("download incompleto (" + String(total / 1024) + " KB)");
  status = "ok";
  Serial.printf("Agenda G.:   OK - %u compromisso(s) em %d dias (%u KB em %.1f s)\n", (unsigned)events.size(),
                CALENDAR_DAYS, (unsigned)(total / 1024), (millis() - t0) / 1000.0f);
  return true;
}

bool calendarUpdate(bool force) {
  if (url.isEmpty()) return false;
  uint32_t wait = (lastOk ? CALENDAR_REFRESH_MIN : 5) * 60000UL;  // falhou: tenta de novo em 5 min
  if (!force && tried && millis() - lastTry < wait) return false;
  tried = true;
  lastOk = download();
  lastTry = millis();
  return lastOk;
}

// ---------------------------------------------------------------------
String calendarWhen(const CalEvent &e) {
  int y, m, d;
  civilOf(e.day, y, m, d);
  char buf[64];
  int n = snprintf(buf, sizeof(buf), "%s %02d/%02d", DAY_NAMES[weekdayOf(e.day)], d, m);
  int32_t endDay = e.day + (e.sec + max(e.dur, (int32_t)1) - 1) / 86400;
  if (endDay > e.day) {
    civilOf(endDay, y, m, d);
    n += snprintf(buf + n, sizeof(buf) - n, " ate %02d/%02d", d, m);
  }
  if (e.allDay) {
    snprintf(buf + n, sizeof(buf) - n, " (dia inteiro)");
  } else {
    int32_t end = (e.sec + e.dur) % 86400;
    n += snprintf(buf + n, sizeof(buf) - n, " %02d:%02d", (int)(e.sec / 3600), (int)(e.sec / 60 % 60));
    if (e.dur > 0) snprintf(buf + n, sizeof(buf) - n, " as %02d:%02d", (int)(end / 3600), (int)(end / 60 % 60));
  }
  return buf;
}

bool calendarNext(time_t now, time_t &when, String &title) {
  std::lock_guard<std::mutex> guard(eventsLock);
  for (auto &e : events) {  // já estão em ordem de data e hora
    if (e.allDay) continue;
    int y, m, d;
    civilOf(e.day, y, m, d);
    struct tm at = {};
    at.tm_year = y - 1900;
    at.tm_mon = m - 1;
    at.tm_mday = d;
    at.tm_sec = e.sec;  // mktime acerta horas e minutos
    time_t t = mktime(&at);
    if (t <= now) continue;
    when = t;
    title = e.title;
    return true;
  }
  return false;
}

bool calendarFirstOn(int32_t dayOffset, String &title, int32_t &sec) {
  int32_t want = today() + dayOffset;
  bool found = false;
  for (auto &e : events) {
    if (e.day != want) continue;
    int32_t s = e.allDay ? -1 : e.sec;  // dia inteiro: -1 (sem hora)
    if (found && !(sec < 0 && s >= 0) && !(s >= 0 && s < sec)) continue;  // prefere o que tem hora, e o mais cedo
    title = e.title.substring(0, 60);
    sec = s;
    found = true;
  }
  return found;
}

String calendarDescribe() {
  if (url.isEmpty()) return "nao configurada";
  if (status != "ok" && events.empty()) return "indisponivel agora";
  int32_t now = today();
  String s;
  for (auto &e : events) {
    if (e.day + (e.sec + max(e.dur, (int32_t)1) - 1) / 86400 < now) continue;  // já passou
    if (s.length() > 2500) { s += "; (e outros)"; break; }
    if (s.length()) s += "; ";
    int32_t last = e.day + (e.sec + max(e.dur, (int32_t)1) - 1) / 86400;
    if (e.day <= now) s += last > now ? "HOJE e AMANHA, " : "HOJE, ";  // poupa o Gemini de contar dias
    else if (e.day == now + 1) s += "AMANHA, ";
    s += calendarWhen(e) + ": " + e.title.substring(0, 80);
  }
  return s.length() ? s : String("nenhum compromisso nos proximos " + String(CALENDAR_DAYS) + " dias");
}
