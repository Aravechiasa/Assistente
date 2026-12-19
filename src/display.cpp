#include "display.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <math.h>
#include <time.h>
#include "config.h"

static Adafruit_SSD1306 oled(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);
static bool ok = false;
static char corner[16] = "";

// O OLED é usado por duas tarefas (main e olhos): um mutex evita que desenhem ao mesmo tempo
static SemaphoreHandle_t lock = nullptr;
static volatile bool eyesActive = false;
struct Guard {
  Guard() { xSemaphoreTake(lock, portMAX_DELAY); }
  ~Guard() { xSemaphoreGive(lock); }
};
// Tela de texto: desliga os olhos e trava o OLED
#define TEXT_SCREEN() eyesActive = false; Guard guard

void displayEyesActive(bool on) { eyesActive = on; }

Adafruit_SSD1306 *displayEyesBeginFrame() {
  if (!ok) return nullptr;
  xSemaphoreTake(lock, portMAX_DELAY);
  if (!eyesActive) { xSemaphoreGive(lock); return nullptr; }  // confere de novo já travado
  oled.clearDisplay();
  return &oled;
}

// ---------------------------------------------------------------------
//  Brilho menor à noite (usado pelas duas telas)
// ---------------------------------------------------------------------
bool nightNow() {
  time_t now = time(nullptr);
  if (now < 1700000000) return false;  // ainda não sabe a hora
  struct tm tm;
  localtime_r(&now, &tm);
  int h = tm.tm_hour;
  if (NIGHT_START_H <= NIGHT_END_H) return h >= NIGHT_START_H && h < NIGHT_END_H;
  return h >= NIGHT_START_H || h < NIGHT_END_H;  // passa da meia-noite
}

// Só o contraste muda pouco o brilho: ajusta também a pré-carga e a tensão dos pontos
void oledDim(Adafruit_SSD1306 &o, bool on) {
  const uint8_t cmds[] = {SSD1306_SETCONTRAST,   (uint8_t)(on ? NIGHT_BRIGHTNESS : 0xCF),
                          SSD1306_SETPRECHARGE,  (uint8_t)(on ? 0x11 : 0xF1),
                          SSD1306_SETVCOMDETECT, (uint8_t)(on ? 0x00 : 0x40)};
  for (uint8_t c : cmds) o.ssd1306_command(c);
}

void displayEyesEndFrame() {
  static bool dimmed = false;
  static uint32_t lastCheck = 0;
  if (millis() - lastCheck > 1000) {
    lastCheck = millis();
    if (nightNow() != dimmed) {
      dimmed = !dimmed;
      oledDim(oled, dimmed);
      Serial.printf("OLED:        brilho %s\n", dimmed ? "reduzido (noite)" : "normal");
    }
  }
  oled.display();
  xSemaphoreGive(lock);
}

bool displayBegin() {
  lock = xSemaphoreCreateMutex();
  Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);
  ok = oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR);
  if (ok) {
    oled.clearDisplay();
    oled.setTextColor(SSD1306_WHITE);
    oled.display();
  }
  return ok;
}

bool displayIsOk() { return ok; }

void displaySetCorner(const char *txt) { strlcpy(corner, txt, sizeof(corner)); }

static void drawHeader(const char *status) {
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setCursor(0, 0);
  oled.print("Assistente");
  int16_t x1, y1;
  uint16_t w, h;
  oled.getTextBounds(corner, 0, 0, &x1, &y1, &w, &h);
  oled.setCursor(OLED_WIDTH - w, 0);
  oled.print(corner);
  oled.drawFastHLine(0, 10, OLED_WIDTH, SSD1306_WHITE);
  oled.setTextSize(2);
  oled.setCursor(0, 16);
  oled.print(status);
}

static void drawBar(int y, float frac) {
  frac = constrain(frac, 0.0f, 1.0f);
  oled.drawRect(0, y, OLED_WIDTH, 10, SSD1306_WHITE);
  oled.fillRect(2, y + 2, (int)((OLED_WIDTH - 4) * frac), 6, SSD1306_WHITE);
}

void displayStatus(const char *status, const char *footer) {
  if (!ok) return;
  TEXT_SCREEN();
  drawHeader(status);
  if (footer) {
    oled.setTextSize(1);
    oled.setCursor(0, 46);
    oled.print(footer);  // até ~2 linhas de 21 caracteres
  }
  oled.display();
}

void displayProgress(const char *status, float frac) {
  if (!ok) return;
  TEXT_SCREEN();
  drawHeader(status);
  drawBar(44, frac);
  oled.display();
}

// --------------------------------------------------------------------
//  Texto em páginas
// --------------------------------------------------------------------
static const int TEXT_COLS = 21;  // 128 px / 6 px por letra
static const int TEXT_ROWS = 6;   // abaixo da linha de título

// Converte UTF-8 para ASCII simples (á -> a, ç -> c...); o resto vira '?'
String toAscii(const char *s) {
  static const char *from[] = {"á","à","â","ã","ä","é","ê","è","í","ó","ô","õ","ö","ú","ü","ç",
                               "Á","À","Â","Ã","É","Ê","Í","Ó","Ô","Õ","Ú","Ç","“","”","‘","’","–","—","…","º","ª","°"};
  static const char *to[]   = {"a","a","a","a","a","e","e","e","i","o","o","o","o","u","u","c",
                               "A","A","A","A","E","E","I","O","O","O","U","C","\"","\"","'","'","-","-","...","o","a","o"};
  String out;
  while (*s) {
    unsigned char c = *s;
    if (c < 0x80) { out += (char)(c == '\n' ? ' ' : c); s++; continue; }
    bool found = false;
    for (size_t i = 0; i < sizeof(from) / sizeof(from[0]); i++) {
      size_t n = strlen(from[i]);
      if (strncmp(s, from[i], n) == 0) { out += to[i]; s += n; found = true; break; }
    }
    if (found) continue;
    out += '?';  // caractere desconhecido: pula os bytes de continuação
    s++;
    while ((*s & 0xC0) == 0x80) s++;
  }
  return out;
}

// Quebra o texto em linhas de até TEXT_COLS letras; chama fn(linha, índice)
template <typename F> static int wrapLines(const String &txt, F fn) {
  int line = 0, i = 0, n = txt.length();
  while (i < n) {
    while (i < n && txt[i] == ' ') i++;
    if (i >= n) break;
    int end = min(i + TEXT_COLS, n);
    if (end < n && txt[end] != ' ') {  // não corta palavra no meio, se der
      int sp = txt.lastIndexOf(' ', end);
      if (sp > i) end = sp;
    }
    fn(txt.substring(i, end), line++);
    i = end;
  }
  return line;
}

int displayTextPages(const char *text) {
  int lines = wrapLines(toAscii(text), [](const String &, int) {});
  return max(1, (lines + TEXT_ROWS - 1) / TEXT_ROWS);
}

void displayText(const char *title, const char *text, int page) {
  if (!ok) return;
  TEXT_SCREEN();
  int pages = displayTextPages(text);
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setCursor(0, 0);
  oled.print(title);
  if (pages > 1) {
    char p[8];
    snprintf(p, sizeof(p), "%d/%d", page + 1, pages);
    oled.setCursor(OLED_WIDTH - 6 * strlen(p), 0);
    oled.print(p);
  }
  oled.drawFastHLine(0, 10, OLED_WIDTH, SSD1306_WHITE);
  wrapLines(toAscii(text), [page](const String &l, int idx) {
    int row = idx - page * TEXT_ROWS;
    if (row < 0 || row >= TEXT_ROWS) return;
    oled.setCursor(0, 14 + row * 8);
    oled.print(l);
  });
  oled.display();
}

float rmsToDb(float rms) { return 20.0f * log10f(max(rms, 1.0f)); }  // ~0 a ~90 dB

void displayVu(float rms) {
  if (!ok) return;
  TEXT_SCREEN();
  float db = rmsToDb(rms);
  drawHeader("Pronto");
  drawBar(40, (db - 30.0f) / 50.0f);           // escala 30..80 dB
  oled.setTextSize(1);
  oled.setCursor(0, 54);
  oled.printf("%2.0fdB Diga \"Hi ESP\"", db);
  oled.display();
}
