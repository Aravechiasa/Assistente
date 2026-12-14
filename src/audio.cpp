#include "audio.h"
#include <ESP_I2S.h>
#include <math.h>
#include "config.h"

static I2SClass mic;  // I2S de entrada (INMP441)
static I2SClass spk;  // I2S de saída  (MAX98357A)
static float volume = VOLUME_DEFAULT / 10.0f;

void audioSetVolume(float v) { volume = constrain(v, 0.0f, 1.0f); }

// ---------------------------------------------------------------------
//  Voz em streaming
// ---------------------------------------------------------------------
static int16_t *sBuf = nullptr;
static size_t sCap = 0;
static volatile size_t sWritten = 0, sRead = 0;
static volatile bool sDone = false, sStop = false, sActive = false;
static volatile uint32_t sRate = 0;
static TaskHandle_t player = nullptr;
static void (*cbStart)() = nullptr;
static void (*cbLevel)(float) = nullptr;

void audioStreamCallbacks(void (*onStart)(), void (*onLevel)(float)) {
  cbStart = onStart;
  cbLevel = onLevel;
}

static void playerTask(void *) {
  static int16_t tmp[AUDIO_CHUNK];
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);  // espera audioStreamFormat()
    audioSetSpeakerRate(sRate);
    size_t pre = (size_t)sRate * STREAM_PREBUFFER_MS / 1000;
    while (!sStop && !sDone && sWritten < pre) vTaskDelay(pdMS_TO_TICKS(5));

    bool started = false;
    while (!sStop) {
      size_t avail = sWritten - sRead;
      if (avail == 0) {
        if (sDone) break;
        // Faltou áudio (download lento): toca 10 ms de silêncio em vez de repetir o último trecho
        memset(tmp, 0, sizeof(tmp));
        spk.write((const uint8_t *)tmp, (sRate / 100) * sizeof(int16_t));
        continue;
      }
      if (!started) {
        started = true;
        if (cbStart) cbStart();
      }
      size_t n = min(avail, AUDIO_CHUNK);
      float sum = 0;
      for (size_t i = 0; i < n; i++) {
        float v = sBuf[sRead + i] * volume;
        tmp[i] = (int16_t)v;
        sum += v * v;
      }
      spk.write((const uint8_t *)tmp, n * sizeof(int16_t));
      sRead += n;
      if (cbLevel) {
        float db = 20.0f * log10f(max(sqrtf(sum / n), 1.0f));
        cbLevel(constrain((db - 45.0f) / 30.0f, 0.0f, 1.0f));
      }
    }
    // Empurra o fim do áudio para fora do DMA antes de trocar a taxa
    memset(tmp, 0, sizeof(tmp));
    for (int i = 0; i < 4; i++) spk.write((const uint8_t *)tmp, sizeof(tmp));
    audioSetSpeakerRate(SAMPLE_RATE);
    sActive = false;
  }
}

void audioStreamBegin() {
  if (!sBuf) {
    sCap = (size_t)24000 * STREAM_MAX_S;
    sBuf = (int16_t *)ps_malloc(sCap * sizeof(int16_t));
    if (!sBuf) sCap = 0;
  }
  if (!player) xTaskCreatePinnedToCore(playerTask, "voz", 4096, nullptr, 3, &player, 0);
  while (sActive) { sStop = true; delay(5); }  // ainda tocando a anterior: para
  sWritten = sRead = 0;
  sDone = sStop = false;
  sRate = 0;
}

void audioStreamFormat(uint32_t rate) {
  if (!sBuf || !player) return;
  sRate = rate;
  sActive = true;
  xTaskNotifyGive(player);
}

size_t audioStreamWrite(const int16_t *s, size_t n) {
  if (!sActive) return 0;
  n = min(n, sCap - sWritten);
  memcpy(sBuf + sWritten, s, n * sizeof(int16_t));
  sWritten = sWritten + n;  // só depois de copiar: a tarefa de reprodução lê até aqui
  return n;
}

void audioStreamFinish() { sDone = true; }
void audioStreamStop() { sStop = true; }
bool audioStreamBusy() { return sActive; }

bool audioBeginMic() {
  mic.setPins(PIN_MIC_SCK, PIN_MIC_WS, -1, PIN_MIC_SD);
  // INMP441 envia 24 bits dentro de slots de 32 bits, só no canal esquerdo
  return mic.begin(I2S_MODE_STD, SAMPLE_RATE, I2S_DATA_BIT_WIDTH_32BIT,
                   I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT);
}

bool audioBeginSpeaker() {
  spk.setPins(PIN_AMP_BCLK, PIN_AMP_LRC, PIN_AMP_DIN);
  // Mono replicado nos dois canais: o MAX98357A (SD_MODE padrão) toca (L+R)/2
  return spk.begin(I2S_MODE_STD, SAMPLE_RATE, I2S_DATA_BIT_WIDTH_16BIT,
                   I2S_SLOT_MODE_MONO, I2S_STD_SLOT_BOTH);
}

size_t audioReadMic(int16_t *out, size_t n) {
  static int32_t raw[AUDIO_CHUNK];
  size_t total = 0;
  while (total < n) {
    size_t want = min(n - total, AUDIO_CHUNK);
    size_t got = mic.readBytes((char *)raw, want * sizeof(int32_t)) / sizeof(int32_t);
    if (got == 0) break;
    for (size_t i = 0; i < got; i++) {
      int32_t s = raw[i] >> MIC_SHIFT;
      out[total + i] = (int16_t)constrain(s, -32768, 32767);
    }
    total += got;
  }
  return total;
}

void audioPlay(const int16_t *buf, size_t n) {
  spk.write((const uint8_t *)buf, n * sizeof(int16_t));
}

bool audioSetSpeakerRate(uint32_t rate) {
  if (spk.txSampleRate() == rate) return true;
  return spk.configureTX(rate, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_BOTH);
}

void audioPlayTone(float freq, int ms) {
  static int16_t buf[AUDIO_CHUNK];
  audioSetSpeakerRate(SAMPLE_RATE);
  size_t total = (size_t)SAMPLE_RATE * ms / 1000;
  size_t done = 0;
  const float amp = 32767.0f * volume * TONE_RATIO;
  while (done < total) {
    size_t n = min(total - done, AUDIO_CHUNK);
    for (size_t i = 0; i < n; i++) {
      size_t k = done + i;
      // envelope curto nas pontas para evitar "estalo"
      float env = min(1.0f, min(k, total - k) / 160.0f);
      buf[i] = (int16_t)(amp * env * sinf(2.0f * PI * freq * k / SAMPLE_RATE));
    }
    audioPlay(buf, n);
    done += n;
  }
}

float audioRms(const int16_t *buf, size_t n) {
  if (n == 0) return 0;
  int64_t sum = 0;
  for (size_t i = 0; i < n; i++) sum += buf[i];
  float mean = (float)sum / n;
  double acc = 0;
  for (size_t i = 0; i < n; i++) {
    float d = buf[i] - mean;
    acc += d * d;
  }
  return sqrt(acc / n);
}

void audioWavHeader(uint8_t *h, size_t pcmBytes, uint32_t rate) {
  auto u32 = [&](int o, uint32_t v) { memcpy(h + o, &v, 4); };
  auto u16 = [&](int o, uint16_t v) { memcpy(h + o, &v, 2); };
  memcpy(h, "RIFF", 4);  u32(4, 36 + pcmBytes);  memcpy(h + 8, "WAVE", 4);
  memcpy(h + 12, "fmt ", 4); u32(16, 16); u16(20, 1); u16(22, 1);  // PCM, mono
  u32(24, rate); u32(28, rate * 2); u16(32, 2); u16(34, 16);        // 16 bits
  memcpy(h + 36, "data", 4); u32(40, pcmBytes);
}

AudioStats audioPrepareVoice(int16_t *buf, size_t n) {
  AudioStats st;
  if (n == 0) return st;
  int64_t sum = 0;
  for (size_t i = 0; i < n; i++) {
    sum += buf[i];
    if (buf[i] >= 32767 || buf[i] <= -32767) st.clipped++;
  }
  float mean = (float)sum / n;

  // Filtro passa-altas de 1ª ordem (corta ~13 Hz): remove o DC sem criar degraus
  float xPrev = 0, yPrev = 0;
  int peak = 0;
  for (size_t i = 0; i < n; i++) {
    float x = buf[i] - mean;
    float y = x - xPrev + 0.995f * yPrev;
    xPrev = x;
    yPrev = y;
    int v = (int)constrain(y, -32768.0f, 32767.0f);
    buf[i] = v;
    peak = max(peak, abs(v));
  }
  st.peakBefore = peak;

  // Ganho automático: leva o pico a ~70% da escala (no máximo 8x)
  if (peak > 0) st.gain = min(8.0f, 0.7f * 32767.0f / peak);
  if (st.gain > 1.05f) {
    for (size_t i = 0; i < n; i++) buf[i] = (int16_t)constrain(buf[i] * st.gain, -32768.0f, 32767.0f);
  } else {
    st.gain = 1.0f;
  }
  return st;
}

float audioRemoveDcAndRms(int16_t *buf, size_t n) {
  if (n == 0) return 0;
  int64_t sum = 0;
  for (size_t i = 0; i < n; i++) sum += buf[i];
  int16_t mean = sum / (int64_t)n;
  double acc = 0;
  for (size_t i = 0; i < n; i++) {
    buf[i] -= mean;
    acc += (double)buf[i] * buf[i];
  }
  return sqrt(acc / n);
}
