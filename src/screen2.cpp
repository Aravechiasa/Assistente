#include "screen2.h"
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <time.h>
#include <mutex>
#include <vector>
#include "config.h"
#include "display.h"
#include "weather.h"
#include "calendar.h"
#include "timers.h"

static Adafruit_SSD1306 oled(OLED_WIDTH, OLED_HEIGHT, &Wire1, -1);
static uint8_t address = 0;  // 0 = tela não encontrada
static bool dimmed = false;  // brilho reduzido (noite)
static volatile bool redraw = false;  // desenha já, sem esperar o próximo segundo

static bool answers(uint8_t addr) {
  Wire1.beginTransmission(addr);
  return Wire1.endTransmission() == 0;
}

static bool connectScreen() {
  address = answers(0x3C) ? 0x3C : answers(0x3D) ? 0x3D : 0;
  if (!address) return false;
  if (!oled.begin(SSD1306_SWITCHCAPVCC, address, true, false)) { address = 0; return false; }
  dimmed = false;  // ao iniciar, a tela volta ao brilho normal
  oled.cp437(true);  // tabela de letras com acentos
  oled.setTextColor(SSD1306_WHITE);
  oled.clearDisplay();
  oled.display();
  return true;
}

static void setDim(bool on) {
  if (on == dimmed) return;
  dimmed = on;
  oledDim(oled, on);
  Serial.printf("Tela 2:      brilho %s\n", on ? "reduzido (noite)" : "normal");
}

static void printCentered(const char *txt, int size, int y, int shift) {
  int w = strlen(txt) * 6 * size - size;
  oled.setTextSize(size);
  oled.setCursor((OLED_WIDTH - w) / 2 + shift, y);
  oled.print(txt);
}

static void printRight(const char *txt, int y) {
  oled.setTextSize(1);
  oled.setCursor(OLED_WIDTH - 6 * strlen(txt), y);
  oled.print(txt);
}

// Temperatura e chance de chuva, com uma gotinha antes da porcentagem
static void drawWeather(int degrees, int rain, int y, int shift) {
  char t[12], r[12];
  snprintf(t, sizeof(t), "%d C", degrees);  // no espaço vai o símbolo de grau
  snprintf(r, sizeof(r), "%d%%", rain);
  int tw = strlen(t) * 12 - 2, rw = strlen(r) * 12 - 2;
  int x = (OLED_WIDTH - (tw + 12 + 9 + 4 + rw)) / 2 + shift;
  oled.setTextSize(2);
  oled.setCursor(x, y);
  oled.print(t);
  int cx = x + (strlen(t) - 2) * 12 + 5;
  oled.drawCircle(cx, y + 3, 3, SSD1306_WHITE);
  oled.drawCircle(cx, y + 3, 2, SSD1306_WHITE);
  x += tw + 12;
  oled.fillCircle(x + 4, y + 9, 4, SSD1306_WHITE);
  oled.fillTriangle(x + 4, y, x + 1, y + 6, x + 7, y + 6, SSD1306_WHITE);
  oled.setCursor(x + 9 + 4, y);
  oled.print(r);
}

static void drawClock(const struct tm &tm, const String &reminder, bool haveWeather, int degrees, int rain) {
  static const char *shortDays[] = {"dom", "seg", "ter", "qua", "qui", "sex", "s\xA0" "b"};  // \xA0 = á, \x87 = ç
  static const char *days[] = {"domingo", "segunda", "ter\x87" "a", "quarta", "quinta", "sexta", "s\xA0" "bado"};
  int shift = tm.tm_min % 5 - 2;  // anda uns pontos por minuto, para não marcar a tela
  char txt[24];
  snprintf(txt, sizeof(txt), "%02d%c%02d", tm.tm_hour, tm.tm_sec % 2 ? ' ' : ':', tm.tm_min);
  printCentered(txt, 4, haveWeather ? 0 : 6, shift);
  bool showReminder = reminder.length() && tm.tm_sec / 4 % 2;  // reveza com a data a cada 4 s
  if (showReminder) snprintf(txt, sizeof(txt), "%.21s", ("Lembrete: " + reminder).c_str());
  else snprintf(txt, sizeof(txt), haveWeather ? "%s, %02d/%02d" : "%s %02d/%02d",
           (haveWeather ? days : shortDays)[tm.tm_wday], tm.tm_mday, tm.tm_mon + 1);
  if (haveWeather) {
    printCentered(txt, 1, 35, shift);
    drawWeather(degrees, rain, 49, shift);
  } else {
    printCentered(txt, showReminder ? 1 : 2, showReminder ? 50 : 46, shift);
  }
}

// Timer: contagem grande, nome e hora em cima
static void drawTimer(const char *label, int32_t left, const char *clock) {
  char txt[24];
  oled.setTextSize(1);
  oled.setCursor(0, 0);
  oled.print(toAscii(label).substring(0, 14));
  printRight(clock, 0);
  if (left < 3600) {
    snprintf(txt, sizeof(txt), "%02ld:%02ld", (long)(left / 60), (long)(left % 60));
    printCentered(txt, 4, 24, 0);
  } else {
    snprintf(txt, sizeof(txt), "%ld:%02ld:%02ld", (long)(left / 3600), (long)(left / 60 % 60), (long)(left % 60));
    printCentered(txt, left < 36000 ? 3 : 2, 28, 0);
  }
}

// Escreve o texto sem cortar palavras; devolve quantas linhas usou. draw = false só conta.
static int printWrapped(const String &txt, int size, int y, int maxLines, bool draw) {
  int cols = (OLED_WIDTH + size) / (6 * size), n = txt.length(), i = 0, line = 0;
  while (true) {
    while (i < n && txt[i] == ' ') i++;
    if (i >= n) return line;
    int end = min(i + cols, n);
    if (end < n && txt[end] != ' ') {
      int space = txt.lastIndexOf(' ', end);
      if (space > i) end = space;
    }
    if (draw && line < maxLines) printCentered(txt.substring(i, end).c_str(), size, y + line * (8 * size + 2), 0);
    line++;
    i = end;
  }
}

// Compromisso ou lembrete chegando, ou timer tocando
static void drawEvent(const char *kind, const String &title, const char *foot, const char *clock) {
  oled.setTextSize(1);
  oled.setCursor(0, 0);
  oled.print(kind);
  printRight(clock, 0);
  oled.drawFastHLine(0, 10, OLED_WIDTH, SSD1306_WHITE);
  String txt = toAscii(title.c_str());
  if (printWrapped(txt, 2, 0, 2, false) <= 2) printWrapped(txt, 2, 15, 2, true);
  else                                        printWrapped(txt, 1, 14, 3, true);
  printCentered(foot, 1, 55, 0);
}

// ---------------------------------------------------------------------
//  Conversa em texto
// ---------------------------------------------------------------------
static std::mutex talkLock;  // escrita pelo programa principal, lida pela tarefa da tela
static String talkQuestion, talkAnswer, talkTitle;
static String ringTitle, ringText, reminderText;
static uint32_t talkAt = 0, talkEndAt = 0;
static bool talkOn = false, talkEnded = false;

void screen2Talk(const String &question, const String &answer, const char *title) {
  std::lock_guard<std::mutex> guard(talkLock);
  talkQuestion = toAscii(question.c_str());
  talkAnswer = toAscii(answer.c_str());
  talkQuestion.trim();
  talkAnswer.trim();
  talkTitle = title;
  talkAt = millis();
  talkOn = true;
  talkEnded = false;
  redraw = true;
}

void screen2TalkEnd(bool now) {
  std::lock_guard<std::mutex> guard(talkLock);
  if (!talkOn) return;
  talkEnded = true;
  talkEndAt = millis();
  if (now) talkOn = false;
  redraw = true;
}

static const int TALK_COLS = 21, TALK_ROWS = 5;  // mesma letra para a pergunta e a resposta

// Separa em linhas sem cortar palavras (só corta a que for maior que a linha)
static std::vector<String> splitLines(const String &txt) {
  std::vector<String> out;
  int n = txt.length(), i = 0;
  while (true) {
    while (i < n && txt[i] == ' ') i++;
    if (i >= n) return out;
    int end = min(i + TALK_COLS, n);
    if (end < n && txt[end] != ' ') {
      int space = txt.lastIndexOf(' ', end);
      if (space > i) end = space;
    }
    out.push_back(txt.substring(i, end));
    i = end;
  }
}

static void drawTalkPage(const char *title, const std::vector<String> &lines, int page, const char *clock) {
  oled.setTextSize(1);
  oled.setCursor(0, 0);
  oled.print(title);
  printRight(clock, 0);
  oled.drawFastHLine(0, 10, OLED_WIDTH, SSD1306_WHITE);
  for (int i = 0; i < TALK_ROWS && page * TALK_ROWS + i < (int)lines.size(); i++) {
    oled.setCursor(0, 14 + i * 10);
    oled.print(lines[page * TALK_ROWS + i]);
  }
}

// Em que ponto do texto estamos
struct TalkPos {
  int page;        // -1 = pergunta
  int pages;
  uint32_t here;   // quanto falta nesta página (ms)
  uint32_t total;  // quanto falta até o fim da última (ms)
};

static TalkPos locate(const String &question, const std::vector<String> &lines, uint32_t elapsed) {
  TalkPos p = {-2, max(1, ((int)lines.size() + TALK_ROWS - 1) / TALK_ROWS), 0, 0};
  for (int page = question.length() ? -1 : 0; page < p.pages; page++) {
    uint32_t ms;
    if (page < 0) {
      ms = constrain(question.length() * 45, 1500u, 3000u);
    } else {  // o tempo aproximado de a página ser falada
      uint32_t chars = 0;
      for (int i = page * TALK_ROWS; i < (page + 1) * TALK_ROWS && i < (int)lines.size(); i++) chars += lines[i].length() + 1;
      ms = max(chars * 65, (uint32_t)2500);
    }
    uint32_t left = elapsed < ms ? ms - elapsed : 0;
    elapsed -= ms - left;
    if (p.page == -2 && (left || page == p.pages - 1)) {  // a última espera a conversa acabar
      p.page = page;
      p.here = left;
    }
    p.total += left;
  }
  return p;
}

bool screen2Available() { return address != 0; }

uint32_t screen2TalkLeft() {
  std::lock_guard<std::mutex> guard(talkLock);
  return talkOn ? locate(talkQuestion, splitLines(talkAnswer), millis() - talkAt).total : 0;
}

void screen2TalkSkip() {
  std::lock_guard<std::mutex> guard(talkLock);
  if (talkOn) talkAt -= locate(talkQuestion, splitLines(talkAnswer), millis() - talkAt).here;
  redraw = true;
}

void screen2Ringing(const char *title, const char *label) {
  std::lock_guard<std::mutex> guard(talkLock);
  ringTitle = title;
  ringText = label;
  redraw = true;
}

void screen2Reminder(const char *label) {
  std::lock_guard<std::mutex> guard(talkLock);
  reminderText = toAscii(label);
  redraw = true;
}

static bool drawRinging(const char *clock) {
  String title, text;
  {
    std::lock_guard<std::mutex> guard(talkLock);
    title = ringTitle;
    text = ringText;
  }
  if (title.isEmpty()) return false;
  drawEvent(title.c_str(), text, "Hi ESP = parar", clock);
  return true;
}

// Desenha a pergunta ou a página da resposta que está na vez. false = não há conversa
static bool drawTalk(const char *clock) {
  String question, title;
  std::vector<String> lines;
  TalkPos pos;
  {
    std::lock_guard<std::mutex> guard(talkLock);
    if (!talkOn) return false;
    question = talkQuestion;
    title = talkTitle;
    lines = splitLines(talkAnswer);
    pos = locate(question, lines, millis() - talkAt);
    if (talkEnded && pos.total == 0 && millis() - talkEndAt >= 2000) {
      talkOn = false;
      return false;
    }
  }
  if (pos.page < 0) {
    lines = splitLines(question);
    if ((int)lines.size() > TALK_ROWS) lines[TALK_ROWS - 1] = lines[TALK_ROWS - 1].substring(0, 18) + "...";
    drawTalkPage("Voce disse", lines, 0, clock);
    return true;
  }
  if (pos.pages > 1) title += " " + String(pos.page + 1) + "/" + pos.pages;
  drawTalkPage(title.c_str(), lines, pos.page, clock);
  return true;
}

// ---------------------------------------------------------------------
//  Barra de volume
// ---------------------------------------------------------------------
static const uint32_t VOLUME_SHOW_MS = 3000;
static volatile int volumeShown = 0;  // 0 = não está aparecendo
static volatile uint32_t volumeAt = 0;

void screen2Volume(int level) {
  volumeAt = millis();
  volumeShown = level;
  redraw = true;
}

static bool drawVolume() {
  if (!volumeShown) return false;
  if (millis() - volumeAt >= VOLUME_SHOW_MS) { volumeShown = 0; return false; }
  int level = volumeShown;
  char txt[8];
  printCentered("Volume", 1, 0, 0);
  snprintf(txt, sizeof(txt), "%d", level);
  printCentered(txt, 3, 14, 0);
  for (int i = 0; i < 10; i++) {
    int x = 4 + i * 12;
    if (i < level) oled.fillRect(x, 46, 11, 16, SSD1306_WHITE);
    else           oled.drawRect(x, 46, 11, 16, SSD1306_WHITE);
  }
  return true;
}

static void draw() {
  time_t now = time(nullptr);
  bool clockOk = now > 1700000000;  // antes disso a hora ainda não chegou da internet
  struct tm tm;
  localtime_r(&now, &tm);
  char clock[8] = "--:--";
  if (clockOk) snprintf(clock, sizeof(clock), "%02d:%02d", tm.tm_hour, tm.tm_min);

  setDim(nightNow());

  char label[64], reminder[64];
  int32_t left;
  oled.clearDisplay();

  // 1) timer tocando; 2) compromisso ou lembrete nos últimos segundos; 3) volume; 4) conversa;
  // 5) timer contando; 6) relógio
  if (drawRinging(clock)) { oled.display(); return; }
  if (clockOk) {
    time_t when;
    String title;
    int32_t best = EVENT_SHOW_S + 1;
    const char *kind = "Compromisso";
    if (calendarNext(now, when, title) && when - now < best) best = when - now;
    if (timersNext(KIND_REMINDER, reminder, sizeof(reminder), left) && left > 0 && left < best) {
      best = left;
      title = reminder;
      kind = "Lembrete";
    }
    if (best <= EVENT_SHOW_S) {
      char foot[16];
      snprintf(foot, sizeof(foot), "em %ld s", (long)best);
      drawEvent(kind, title, foot, clock);
      oled.display();
      return;
    }
  }
  if (drawVolume() || drawTalk(clock)) {
    // já desenhou
  } else if (timersNext(KIND_TIMER, label, sizeof(label), left)) {
    drawTimer(label, left, clock);
  } else if (!clockOk) {
    printCentered("--:--", 4, 6, 0);
    printCentered("acertando a hora", 1, 50, 0);
  } else {
    int degrees = 0, rain = 0;
    bool haveWeather = weatherNow(degrees, rain);
    String note;
    {
      std::lock_guard<std::mutex> guard(talkLock);
      note = reminderText;
    }
    drawClock(tm, note, haveWeather, degrees, rain);
  }
  oled.display();
}

static void screenTask(void *) {
  time_t last = -1;
  for (;;) {
    if (!address) {
      delay(2000);
      if (!connectScreen()) continue;
      Serial.printf("Tela 2:      encontrada (0x%02X)\n", address);
      last = -1;
    }
    time_t now = time(nullptr);
    if (now != last || redraw) {
      redraw = false;
      last = now;
      if (!answers(address)) {
        Serial.println("Tela 2:      parou de responder (confira os fios)");
        address = 0;
        continue;
      }
      draw();
    }
    delay(50);
  }
}

bool screen2Begin() {
  Wire1.begin(PIN_OLED2_SDA, PIN_OLED2_SCL);
  bool found = false;  // logo ao ligar, a tela pode demorar um pouco para responder
  for (int i = 0; i < 10 && !found; i++) {
    if (i) delay(50);
    found = connectScreen();
    if (found && i) Serial.printf("Tela 2:      respondeu na tentativa %d\n", i + 1);
  }
  if (found) draw();
  xTaskCreatePinnedToCore(screenTask, "tela2", 5120, nullptr, 1, nullptr, 0);
  return found;
}
