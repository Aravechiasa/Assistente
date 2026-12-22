#include "eyes.h"
#include <Adafruit_SSD1306.h>
#include "display.h"
#include "config.h"

// Forma dos dois olhos: tamanho, deslocamento e "pálpebras" que cortam o olho
struct Pose {
  float w, h, dx, dy;
  float top;  // corte reto em cima (olhar pensativo)
  float bot;  // corte curvo embaixo (olho sorrindo)
  float sad;  // corte inclinado nos cantos de fora (triste)
};
static const Pose BASE = {30, 30, 0, 0, 0, 0, 0};

static SemaphoreHandle_t mux;  // protege o estado abaixo (main x tarefa dos olhos)
static EyesMood mood = EYES_IDLE, before = EYES_IDLE;  // agora e antes
static volatile EyesStyle style = EYES_STYLE_DEFAULT ? EYES_RINGS : EYES_BLOCKS;
static uint32_t moodSince = 0;
static volatile float level = 0;
static char note[16] = "";

void eyesSet(EyesMood m) {
  xSemaphoreTake(mux, portMAX_DELAY);
  if (m != mood) { before = mood; mood = m; moodSince = millis(); }
  level = 0;
  xSemaphoreGive(mux);
  displayEyesActive(true);
}

void eyesSleepNow() {
  eyesSet(EYES_IDLE);
  xSemaphoreTake(mux, portMAX_DELAY);
  moodSince = millis() - (EYES_SLEEP_MIN * 60000UL + 3000);  // como se estivesse parado há tempo
  xSemaphoreGive(mux);
}

void eyesSetStyle(EyesStyle s) { style = s; }
EyesStyle eyesStyle() { return style; }

void eyesLevel(float l) { level = constrain(l, 0.0f, 1.0f); }

void eyesNote(const char *txt) {
  xSemaphoreTake(mux, portMAX_DELAY);
  strlcpy(note, txt, sizeof(note));
  xSemaphoreGive(mux);
}

static void drawEye(Adafruit_SSD1306 *o, int cx, bool left, const Pose &p) {
  int w = lroundf(p.w), h = max(2L, lroundf(p.h));
  int x = cx - w / 2 + lroundf(p.dx), y = 32 - h / 2 + lroundf(p.dy);
  o->fillRoundRect(x, y, w, h, min(8, min(w, h) / 2), SSD1306_WHITE);
  if (p.top > 0.5f) o->fillRect(x - 1, y - 1, w + 2, lroundf(p.top) + 1, SSD1306_BLACK);
  if (p.bot > 0.5f) {
    int r = w * 3 / 4;
    o->fillCircle(x + w / 2, y + h - lroundf(p.bot) + r, r, SSD1306_BLACK);
  }
  if (p.sad > 0.5f) {
    int s = lroundf(p.sad);
    if (left) o->fillTriangle(x - 1, y - 1, x + w + 1, y - 1, x - 1, y + s, SSD1306_BLACK);
    else      o->fillTriangle(x - 1, y - 1, x + w + 1, y - 1, x + w + 1, y + s, SSD1306_BLACK);
  }
}

// ---------------------------------------------------------------------
//  Olhos em anel
// ---------------------------------------------------------------------
struct Ring {
  float rx, ry;    // raios de fora
  float thick;     // espessura
  float dx, dy;
  float sad;       // corte inclinado em cima, nos cantos de fora
};
static const Ring RING = {16, 16, 5, 0, 0, 0};

// gap: ângulo do meio da falha (radianos; < 0 = anel inteiro). smile: só o arco de cima (^ ^)
static void drawRing(Adafruit_SSD1306 *o, int cx, bool left, const Ring &r, float gap, bool smile) {
  cx += lroundf(r.dx);
  int cy = 32 + lroundf(r.dy);
  if (r.ry < 3) {  // fechado: um traço
    o->fillRoundRect(cx - lroundf(r.rx), cy - 1, 2 * lroundf(r.rx) + 1, 3, 1, SSD1306_WHITE);
    return;
  }
  float ix = r.rx - r.thick, iy = r.ry - r.thick;  // raios de dentro
  bool hollow = ix > 0.5f && iy > 0.5f;
  int w = ceilf(r.rx), h = ceilf(r.ry);
  for (int y = -h; y <= (smile ? 0 : h); y++) {
    for (int x = -w; x <= w; x++) {
      float a = x / (r.rx + 0.3f), b = y / (r.ry + 0.3f);
      if (a * a + b * b > 1) continue;
      if (hollow) {
        a = x / ix;
        b = y / iy;
        if (a * a + b * b < 1) continue;
      }
      if (r.sad > 0.5f && y + r.ry < r.sad * (left ? r.rx - x : r.rx + x) / (2 * r.rx)) continue;
      if (gap >= 0) {
        float d = fabsf(atan2f(y, x) - gap);  // distância até o meio da falha, de 0 a pi
        if (d > 2 * PI) d -= 2 * PI;
        if (d > PI) d = 2 * PI - d;
        if (d < 0.75f) continue;
      }
      o->drawPixel(cx + x, cy + y, SSD1306_WHITE);
    }
  }
}

struct Look {  // o que os dois estilos têm em comum: olhar e piscar
  float x = 0, y = 0;
  bool blinking = false;
  int wink = 0;  // 0 = pisca com os dois; 1 = só o esquerdo; 2 = só o direito
};

static void drawRings(Adafruit_SSD1306 *o, EyesMood m, EyesMood prev, uint32_t now, uint32_t since, float lv,
                      const Look &look, bool sleeping) {
  static Ring cur = RING;
  Ring t = RING;
  float gap = -1;
  bool smile = false;
  switch (m) {
    case EYES_IDLE:
      // Fim de conversa: sorri um instante
      smile = since < 1500 && (prev == EYES_THINK || prev == EYES_TALK || prev == EYES_LISTEN);
      if (smile) { t.dy = 5; break; }
      t.dx = look.x;
      t.dy = look.y;
      if (sleeping) { t.ry = 1; t.dx = 0; t.dy = 4; }
      break;
    case EYES_WAKE:   t.rx = t.ry = since < 200 ? 24 : 20; break;  // "pula" e assenta
    case EYES_LISTEN: t.rx = t.ry = 17; t.thick = 3 + lv * 11; break;
    case EYES_THINK:  gap = fmodf(now / 1200.0f, 1.0f) * 2 * PI; break;
    case EYES_TALK:   t.rx = t.ry = 14 + lv * 8; t.thick = 5 + lv * 2; break;
    case EYES_SAD:    t.dy = 5; t.sad = 18; break;
    case EYES_ALARM:
      t.rx = t.ry = 20;
      t.thick = (now / 250) % 2 ? 10 : 4;
      t.dx = (now / 80) % 2 ? 4 : -4;
      break;
  }
  const float k = m == EYES_WAKE || m == EYES_TALK || m == EYES_LISTEN ? 0.6f : 0.4f;
  cur.rx += (t.rx - cur.rx) * k;
  cur.ry += (t.ry - cur.ry) * k;
  cur.thick += (t.thick - cur.thick) * k;
  cur.dx += (t.dx - cur.dx) * k;
  cur.dy += (t.dy - cur.dy) * k;
  cur.sad += (t.sad - cur.sad) * k;

  for (int i = 0; i < 2; i++) {
    Ring r = cur;
    bool left = i == 0;
    if (m == EYES_IDLE && !smile) {
      float grow = cur.dx / 8 * 2.5f * (left ? -1 : 1);  // o olho do lado para onde ele olha cresce um pouco
      r.rx += grow;
      if (!sleeping) r.ry += grow;
      if (look.blinking && look.wink != (left ? 2 : 1)) r.ry = 1;
    }
    drawRing(o, left ? 40 : 88, left, r, gap, smile);
  }
}

// ---------------------------------------------------------------------
//  Dormindo: chuva de números e símbolos, de cima para baixo (Matrix)
// ---------------------------------------------------------------------
static const int RAIN_COLS = 21, RAIN_ROWS = 8;  // cada letra ocupa 6 x 8 pontos
static const int DIGITS = 10;
static const uint8_t GLYPHS[][7] = {  // 7 linhas de 5 pontos: os números e depois os símbolos
  {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E},
  {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}, {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E},
  {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E},
  {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},
  {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C},
  {0x1F, 0x01, 0x05, 0x06, 0x04, 0x04, 0x08}, {0x01, 0x02, 0x04, 0x0C, 0x14, 0x04, 0x04},
  {0x04, 0x1F, 0x11, 0x01, 0x01, 0x02, 0x04}, {0x00, 0x1F, 0x04, 0x04, 0x04, 0x04, 0x1F},
  {0x08, 0x1F, 0x09, 0x09, 0x09, 0x09, 0x12}, {0x08, 0x0F, 0x12, 0x02, 0x02, 0x02, 0x04},
  {0x0A, 0x1F, 0x0A, 0x02, 0x02, 0x04, 0x08}, {0x00, 0x18, 0x01, 0x19, 0x01, 0x02, 0x1C},
  {0x00, 0x15, 0x15, 0x15, 0x01, 0x02, 0x04}, {0x00, 0x04, 0x02, 0x11, 0x11, 0x11, 0x11},
  {0x10, 0x10, 0x1F, 0x10, 0x10, 0x10, 0x0F}, {0x04, 0x1F, 0x04, 0x04, 0x15, 0x15, 0x04},
  {0x01, 0x01, 0x02, 0x0A, 0x04, 0x0A, 0x10}, {0x1F, 0x08, 0x1F, 0x08, 0x08, 0x07, 0x00},
  {0x0E, 0x00, 0x1F, 0x01, 0x01, 0x02, 0x04}, {0x1F, 0x11, 0x11, 0x01, 0x01, 0x02, 0x04},
};
static const int GLYPH_COUNT = sizeof(GLYPHS) / sizeof(GLYPHS[0]);

struct Drop {
  float head;      // linha da ponta (< 0 = ainda não entrou)
  float speed;     // linhas por segundo
  int len;         // tamanho do rastro
  uint32_t start;  // só começa a cair nesta hora
};

static uint8_t randomGlyph() {  // metade números, metade símbolos
  return random(2) ? random(DIGITS) : random(DIGITS, GLYPH_COUNT);
}

static void newDrop(Drop &d, uint32_t now, bool first) {
  d.head = 0;
  d.speed = MATRIX_SPEED * random(60, 141) / 100.0f;
  d.len = random(4, 9);
  float fallMs = (RAIN_ROWS + d.len) / d.speed * 1000;
  float restMs = fallMs * (100 - MATRIX_DENSITY) / MATRIX_DENSITY;
  d.start = now + (first ? random(0, 2500) : (uint32_t)(restMs * random(40, 161) / 100));
}

static void drawRain(Adafruit_SSD1306 *o, uint32_t now, bool restart) {
  static Drop drops[RAIN_COLS];
  static uint8_t cells[RAIN_COLS][RAIN_ROWS];
  static uint32_t last = 0;
  if (restart) {
    for (auto &d : drops) newDrop(d, now, true);
    for (auto &col : cells) for (auto &g : col) g = randomGlyph();
    last = now;
  }
  float dt = min(now - last, (uint32_t)200) / 1000.0f;
  last = now;

  for (int c = 0; c < RAIN_COLS; c++) {
    Drop &d = drops[c];
    if ((int32_t)(now - d.start) < 0) continue;
    int before = (int)d.head;
    d.head += d.speed * dt;
    int head = (int)d.head;
    if (head - d.len >= RAIN_ROWS) { newDrop(d, now, false); continue; }
    for (int r = before + 1; r <= head && r < RAIN_ROWS; r++) cells[c][r] = randomGlyph();
    if (random(12) == 0) cells[c][random(RAIN_ROWS)] = randomGlyph();  // um ou outro muda no caminho

    for (int r = max(0, head - d.len + 1); r <= head && r < RAIN_ROWS; r++) {
      int age = head - r;  // 0 = ponta
      const uint8_t *g = GLYPHS[cells[c][r]];
      int x0 = 1 + c * 6, y0 = r * 8;
      bool tip = age == 0;
      int fade = age >= d.len - 1 ? 2 : age >= d.len - 3 ? 1 : 0;  // o fim do rastro vai falhando
      if (tip) o->fillRect(x0 - 1, y0, 7, 8, SSD1306_WHITE);  // ponta em destaque: fundo aceso
      for (int y = 0; y < 7; y++) {
        for (int x = 0; x < 5; x++) {
          if (!(g[y] & (0x10 >> x))) continue;
          if (fade == 1 && (x + y) % 2) continue;
          if (fade == 2 && ((x + y) % 2 || y % 2)) continue;
          o->drawPixel(x0 + x, y0 + y, tip ? SSD1306_BLACK : SSD1306_WHITE);
        }
      }
    }
  }
}

static void drawSleep(Adafruit_SSD1306 *o, uint32_t now) {
  o->setTextSize(1);
  o->setCursor(110, 0); o->print("z");
  if ((now / 700) % 2) { o->setCursor(118, 0); o->print("Z"); }
}

static void eyesTask(void *) {
  Pose cur = BASE;
  uint32_t nextBlink = millis() + 3000, blinkEnd = 0, nextLook = millis() + 2500;
  Look look;
  bool raining = false;

  for (;;) {
    uint32_t now = millis();
    xSemaphoreTake(mux, portMAX_DELAY);
    EyesMood m = mood, prev = before;
    uint32_t since = now - moodSince;
    float lv = level;
    char txt[16];
    strlcpy(txt, note, sizeof(txt));
    xSemaphoreGive(mux);

    bool sleeping = m == EYES_IDLE && EYES_SLEEP_MIN > 0 && since > EYES_SLEEP_MIN * 60000UL;
    bool blinking = false;
    Pose t = BASE;
    switch (m) {
      case EYES_IDLE:
        if (now >= nextLook) {  // olha para um lado de vez em quando
          bool center = random(10) < 4;
          look.x = center ? 0 : random(-8, 9);
          look.y = center ? 0 : random(-3, 4);
          nextLook = now + random(1500, 4500);
        }
        if (now >= nextBlink) {  // pisca (às vezes duas vezes seguidas)
          blinkEnd = now + 120;
          look.wink = random(8) == 0 ? random(1, 3) : 0;  // (só nos anéis)
          nextBlink = now + (random(5) == 0 ? 300 : random(2500, 6000));
        }
        t.dx = look.x;
        t.dy = look.y;
        blinking = now < blinkEnd;
        if (blinking) t.h = 3;
        if (sleeping) { t.h = 3; t.dx = 0; t.dy = 4; }
        break;
      case EYES_WAKE:   t.w = 36; t.h = 40; break;
      case EYES_LISTEN: t.w = 26; t.h = 32 + lv * 4; break;
      case EYES_THINK:  t.w = 26; t.h = 24; t.dx = 10; t.dy = -10; t.top = 6; break;
      case EYES_TALK:   t.bot = 12; t.h = 30 + lv * 4; t.dy = -lv * 4; break;
      case EYES_SAD:    t.h = 26; t.dy = 6; t.sad = 10; break;
      case EYES_ALARM:  t.w = 36; t.h = 40; t.dx = ((now / 80) % 2) ? 4 : -4; break;
    }

    look.blinking = blinking;

    // Movimento suave até a pose desejada (piscar é instantâneo)
    const float k = 0.35f;
    cur.w += (t.w - cur.w) * k;
    cur.h = blinking ? t.h : cur.h + (t.h - cur.h) * 0.6f;
    cur.dx += (t.dx - cur.dx) * k;
    cur.dy += (t.dy - cur.dy) * k;
    cur.top += (t.top - cur.top) * k;
    cur.bot += (t.bot - cur.bot) * k;
    cur.sad += (t.sad - cur.sad) * k;

    const bool rings = style == EYES_RINGS;
    Adafruit_SSD1306 *o = displayEyesBeginFrame();
    if (o) {
      if (rings) {
        drawRings(o, m, prev, now, since, lv, look, sleeping);
      } else {
        drawEye(o, 40, true, cur);
        drawEye(o, 88, false, cur);
      }
      if (m == EYES_LISTEN && !rings) {  // ondas de som dos dois lados
        for (int i = 0; i < 4; i++) {
          int a = 3 + (int)(lv * 16 * (0.4f + 0.6f * fabsf(sinf(now / 120.0f + i * 1.7f))));
          o->fillRect(6 + i * 4, 32 - a / 2, 2, a, SSD1306_WHITE);
          o->fillRect(120 - i * 4, 32 - a / 2, 2, a, SSD1306_WHITE);
        }
      }
      if (m == EYES_THINK && !rings) {  // três pontinhos, um maior por vez
        int on = (now / 300) % 3;
        for (int i = 0; i < 3; i++) o->fillCircle(102 + i * 7, 54, i == on ? 2 : 1, SSD1306_WHITE);
      }
      // Fecha os olhos por uns segundos e depois começa a chuva (por trás, eles seguem fechados)
      bool rain = SLEEP_MATRIX && sleeping && since > EYES_SLEEP_MIN * 60000UL + 3000;
      if (rain) {
        o->clearDisplay();
        drawRain(o, now, !raining);
      } else if (sleeping) {
        drawSleep(o, now);
      }
      raining = rain;
      if (txt[0]) {
        o->setTextSize(1);
        if (rain) o->fillRect(0, 54, 6 * strlen(txt) + 2, 10, SSD1306_BLACK);
        o->setCursor(0, 56);
        o->print(txt);
      }
      displayEyesEndFrame();
    }
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

void eyesBegin() {
  mux = xSemaphoreCreateMutex();
  moodSince = millis();
  // Núcleo 0, prioridade baixa: o Wi-Fi tem prioridade maior; o "Hi ESP" roda no núcleo 1
  xTaskCreatePinnedToCore(eyesTask, "eyes", 4096, nullptr, 1, nullptr, 0);
}
