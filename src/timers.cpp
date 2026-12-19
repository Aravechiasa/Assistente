#include "timers.h"
#include <Preferences.h>
#include <time.h>
#include "config.h"
#include "display.h"

// O que vai para a memória permanente (mudou o formato? troque STORE_KEY)
struct Item {
  int64_t when;       // hora em que toca (0 = criado sem hora certa; usa untilMs)
  uint8_t used, kind, days, hour, minute;
  char label[64];
};
static const char *STORE_KEY = "v1";
static Item list[TIMER_MAX];
static uint32_t untilMs[TIMER_MAX];  // só para timers criados antes de a placa saber a hora
static Preferences prefs;

static const char *DAY_NAMES[] = {"domingo", "segunda", "terca", "quarta", "quinta", "sexta", "sabado"};
static const time_t LATE_S = 5 * 60;  // passou disso, é porque a placa estava desligada

static bool clockOk(time_t now) { return now > 1700000000; }  // antes do NTP a placa acha que é 1970

static void save() { prefs.putBytes(STORE_KEY, list, sizeof(list)); }

void timersBegin() {
  prefs.begin("agenda", false);
  if (prefs.getBytesLength(STORE_KEY) != sizeof(list) ||
      prefs.getBytes(STORE_KEY, list, sizeof(list)) != sizeof(list))
    memset(list, 0, sizeof(list));
  for (auto &t : list) {
    t.label[sizeof(t.label) - 1] = 0;
    if (t.used && t.when == 0) t.used = 0;  // sem hora certa não dá para saber quanto faltava
  }
}

static int freeSlot() {
  for (int i = 0; i < TIMER_MAX; i++) if (!list[i].used) return i;
  return -1;
}

static void fill(int i, TimerKind kind, time_t when, const char *label) {
  Item &t = list[i];
  memset(&t, 0, sizeof(t));
  t.used = 1;
  t.kind = kind;
  t.when = when;
  if (!label || !*label) label = kind == KIND_TIMER ? "timer" : kind == KIND_ALARM ? "despertador" : "lembrete";
  strlcpy(t.label, label, sizeof(t.label));
  // não deixa um acento cortado pela metade no fim
  size_t n = strlen(t.label);
  if (n == sizeof(t.label) - 1 && (t.label[n - 1] & 0x80)) {
    while (n && (t.label[n - 1] & 0xC0) == 0x80) t.label[--n] = 0;
    if (n) t.label[--n] = 0;
  }
}

TimerResult timersAddIn(TimerKind kind, uint32_t seconds, const char *label) {
  if (seconds == 0 || seconds > 366UL * 86400) return TIMER_BAD_TIME;
  time_t now = time(nullptr);
  if (!clockOk(now) && (kind != KIND_TIMER || seconds > 86400)) return TIMER_NO_CLOCK;
  int i = freeSlot();
  if (i < 0) return TIMER_FULL;
  fill(i, kind, clockOk(now) ? now + seconds : 0, label);
  untilMs[i] = millis() + seconds * 1000UL;
  save();
  return TIMER_OK;
}

// Próxima vez que dá hour:minute (num dos dias pedidos, se houver), depois de `after`
static time_t nextTime(time_t after, int hour, int minute, uint8_t days) {
  struct tm base;
  localtime_r(&after, &base);
  for (int d = 0; d <= 7; d++) {
    struct tm at = base;
    at.tm_mday += d;
    at.tm_hour = hour;
    at.tm_min = minute;
    at.tm_sec = 0;
    time_t t = mktime(&at);  // também acerta at.tm_wday
    if (t > after && (days == 0 || (days & (1 << at.tm_wday)))) return t;
  }
  return 0;
}

TimerResult timersAddAt(TimerKind kind, const char *date, const char *hhmm, uint8_t days, const char *label) {
  time_t now = time(nullptr);
  if (!clockOk(now)) return TIMER_NO_CLOCK;
  int h, m;
  if (sscanf(hhmm, "%d:%d", &h, &m) != 2 || h < 0 || h > 23 || m < 0 || m > 59) return TIMER_BAD_TIME;
  days &= 0x7F;

  time_t when;
  if (days == 0 && date && *date) {
    int y, mo, d;
    if (sscanf(date, "%d-%d-%d", &y, &mo, &d) != 3) return TIMER_BAD_TIME;
    struct tm at = {};
    at.tm_year = y - 1900;
    at.tm_mon = mo - 1;
    at.tm_mday = d;
    at.tm_hour = h;
    at.tm_min = m;
    when = mktime(&at);
    if (at.tm_mon != mo - 1 || at.tm_mday != d) return TIMER_BAD_TIME;  // ex.: 31 de fevereiro
    if (when <= now) return TIMER_PAST;
  } else {
    when = nextTime(now, h, m, days);
  }
  int i = freeSlot();
  if (i < 0) return TIMER_FULL;
  fill(i, kind, when, label);
  list[i].days = days;
  list[i].hour = h;
  list[i].minute = m;
  save();
  return TIMER_OK;
}

static String norm(const char *s) {  // compara sem acentos nem maiúsculas
  String a = toAscii(s ? s : "");
  a.toLowerCase();
  a.trim();
  return a;
}

int timersCancel(const char *label) {
  String want = norm(label);
  int total = 0;
  for (auto &t : list) total += t.used;
  if (total == 0) return 0;
  if (want.isEmpty() && total > 1) return -1;

  int kind = want == "timers" ? KIND_TIMER : want == "alarmes" ? KIND_ALARM : want == "lembretes" ? KIND_REMINDER : -1;
  bool all = want.isEmpty() || want == "todos";
  int n = 0;
  for (auto &t : list)
    if (t.used && (all || (kind >= 0 ? t.kind == kind : norm(t.label) == want))) { t.used = 0; n++; }
  if (n == 0 && !all && kind < 0) {  // nenhum nome igual: aceita parecido, se for um só
    Item *hit = nullptr;
    int hits = 0;
    for (auto &t : list) {
      if (!t.used) continue;
      String l = norm(t.label);
      if (l.indexOf(want) >= 0 || want.indexOf(l) >= 0) { hit = &t; hits++; }
    }
    if (hits > 1) return -1;
    if (hits == 1) { hit->used = 0; n = 1; }
  }
  if (n) save();
  return n;
}

bool timersGet(int i, TimerInfo &info) {
  if (i < 0 || i >= TIMER_MAX || !list[i].used || list[i].when == 0) return false;
  info.kind = (TimerKind)list[i].kind;
  strlcpy(info.label, list[i].label, sizeof(info.label));
  info.when = list[i].when;
  info.days = list[i].days;
  return true;
}

bool timersRemove(int i, const char *label) {
  if (i < 0 || i >= TIMER_MAX || !list[i].used || strcmp(list[i].label, label)) return false;
  list[i].used = 0;
  save();
  return true;
}

static int32_t remainingS(int i, time_t now) {
  if (list[i].when) return (int32_t)constrain((int64_t)(list[i].when - now), (int64_t)-2000000000, (int64_t)2000000000);
  return (int32_t)(untilMs[i] - millis()) / 1000;
}

static String daysText(uint8_t days) {
  if (days == 0x7F) return "todo dia";
  if (days == 0x3E) return "de segunda a sexta";
  String s = "toda semana: ";
  bool first = true;
  for (int d = 0; d < 7; d++) {
    if (!(days & (1 << d))) continue;
    if (!first) s += ", ";
    s += DAY_NAMES[d];
    first = false;
  }
  return s;
}

String timersDescribe() {
  time_t now = time(nullptr);
  String s;
  for (int i = 0; i < TIMER_MAX; i++) {
    Item &t = list[i];
    if (!t.used) continue;
    if (t.when && !clockOk(now)) continue;
    int32_t left = max(remainingS(i, now), (int32_t)0);
    char buf[140];
    if (t.kind == KIND_TIMER) {
      snprintf(buf, sizeof(buf), "\"%s\" (timer, faltam %ld min %ld s)", t.label, (long)(left / 60), (long)(left % 60));
    } else {
      time_t when = t.when;
      struct tm tm;
      localtime_r(&when, &tm);
      struct tm today, next;
      time_t tomorrow = now + 86400;  // sem horário de verão, um dia tem sempre 24 h
      localtime_r(&now, &today);
      localtime_r(&tomorrow, &next);
      const char *rel = tm.tm_year == today.tm_year && tm.tm_yday == today.tm_yday ? "HOJE, "
                        : tm.tm_year == next.tm_year && tm.tm_yday == next.tm_yday ? "AMANHA, " : "";
      snprintf(buf, sizeof(buf), "\"%s\" (%s, %s%s %02d/%02d as %02d:%02d", t.label,
               t.kind == KIND_ALARM ? "alarme" : "lembrete", rel, DAY_NAMES[tm.tm_wday], tm.tm_mday, tm.tm_mon + 1,
               tm.tm_hour, tm.tm_min);
    }
    if (s.length()) s += "; ";
    s += buf;
    if (t.kind != KIND_TIMER) s += t.days ? ", repete " + daysText(t.days) + ")" : String(")");
  }
  return s;
}

bool timersNext(TimerKind kind, char *label, size_t len, int32_t &left) {
  time_t now = time(nullptr);
  bool found = false;
  for (int i = 0; i < TIMER_MAX; i++) {
    if (!list[i].used || list[i].kind != kind || (list[i].when && !clockOk(now))) continue;
    int32_t s = max(remainingS(i, now), (int32_t)0);
    if (found && s >= left) continue;
    found = true;
    left = s;
    strlcpy(label, list[i].label, len);
  }
  return found;
}

bool timersShort(char *buf, size_t len) {
  time_t now = time(nullptr);
  int next = -1;
  for (int i = 0; i < TIMER_MAX; i++) {
    if (!list[i].used || (list[i].when && !clockOk(now))) continue;
    int32_t showMin = list[i].kind == KIND_TIMER ? TIMER_SHOW_MIN : REMINDER_SHOW_MIN;
    if (remainingS(i, now) > showMin * 60) continue;  // ainda longe: não ocupa a tela
    if (next < 0 || remainingS(i, now) < remainingS(next, now)) next = i;
  }
  if (next < 0) return false;
  int32_t s = max(remainingS(next, now), (int32_t)0);
  char name[9];
  strlcpy(name, toAscii(list[next].label).c_str(), sizeof(name));  // nome curto para caber no OLED
  if (s >= 3600) snprintf(buf, len, "%s %ld:%02ldh", name, (long)(s / 3600), (long)(s / 60 % 60));
  else           snprintf(buf, len, "%s %ld:%02ld", name, (long)(s / 60), (long)(s % 60));
  return true;
}

bool timersTakeExpired(TimerEvent &ev) {
  time_t now = time(nullptr);
  bool ok = clockOk(now);
  for (int i = 0; i < TIMER_MAX; i++) {
    Item &t = list[i];
    if (!t.used) continue;
    if (t.when == 0 && ok) {  // a placa acabou de saber a hora: agora dá para salvar
      t.when = now + max(remainingS(i, now), (int32_t)0);
      save();
    }
    if (t.when && !ok) continue;
    if (remainingS(i, now) > 0) continue;

    ev.kind = (TimerKind)t.kind;
    strlcpy(ev.label, t.label, sizeof(ev.label));
    ev.when = t.when;
    ev.late = t.when && now - (time_t)t.when > LATE_S;
    if (t.days) t.when = nextTime(now, t.hour, t.minute, t.days);
    else        t.used = 0;
    save();
    if (t.days && ev.late) continue;  // repetição perdida: só espera a próxima
    return true;
  }
  return false;
}
