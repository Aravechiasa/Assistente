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

// Dormindo: relógio grande no lugar dos olhos (false se a hora ainda não foi sincronizada)
static bool drawClock(Adafruit_SSD1306 *o) {
  time_t t = time(nullptr);
  struct tm tm;
  localtime_r(&t, &tm);
  if (tm.tm_year < 120) return false;
  static const char *days[] = {"domingo", "segunda", "terca", "quarta", "quinta", "sexta", "sabado"};
  char buf[24];
  snprintf(buf, sizeof(buf), "%02d:%02d", tm.tm_hour, tm.tm_min);
  o->setTextSize(3);  // 18 x 24 px por letra
  o->setCursor((128 - 5 * 18) / 2, 10);
  o->print(buf);
  snprintf(buf, sizeof(buf), "%s %02d/%02d", days[tm.tm_wday], tm.tm_mday, tm.tm_mon + 1);
  o->setTextSize(1);
  o->setCursor((128 - 6 * strlen(buf)) / 2, 40);
  o->print(buf);
  return true;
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
      if (sleeping && drawClock(o)) {
        // o relógio fica no lugar dos olhos
      } else if (rings) {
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
      if (sleeping) drawSleep(o, now);
      if (txt[0]) {
        o->setTextSize(1);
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
