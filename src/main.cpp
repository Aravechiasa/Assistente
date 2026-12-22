// =====================================================================
//  Assistente ESP32-S3 — assistente de voz com Google Gemini e olhos animados
//
//  Ao ligar:
//   1. Inicia OLED, microfone e alto-falante
//   2. Conecta a uma rede salva (ou abre o portal "Assistente" no celular)
//   3. Sincroniza a hora (NTP) e testa a internet
//  Uso:
//   - Diga "Hi ESP" ou toque no BOOT: faça uma pergunta. A gravação para sozinha
//     quando você fica em silêncio; o Gemini responde em voz.
//   - BOOT (segurar 3 s): abre o portal para trocar/adicionar rede
// =====================================================================
#include <Arduino.h>
#include <Preferences.h>
#include "config.h"
#include "audio.h"
#include "display.h"
#include "screen2.h"
#include "net.h"
#include "gemini.h"
#include "wake.h"
#include "eyes.h"
#include "timers.h"
#include "weather.h"
#include "lists.h"
#include "telegram.h"
#include "whatsapp.h"
#include "news.h"
#include "calendar.h"
#include "web.h"
#include "tv.h"
#include "mbedtls/base64.h"

static const size_t ASK_MAX_SAMPLES = (size_t)SAMPLE_RATE * ASK_MAX_SECONDS;
static int16_t *recBuf = nullptr;

// ---------------------------------------------------------------------
void updateCorner() {  // (a hora fica só na tela 2)
  displaySetCorner(netConnected() ? "" : "sem WiFi");
}

void sadTone()  { audioPlayTone(440, 150); audioPlayTone(330, 220); }
void showError(const char *title, const char *detail) {
  Serial.printf("ERRO:        %s - %s\n", title, detail);
  eyesSet(EYES_SAD);
  sadTone();
  delay(1200);
  displayStatus(title, detail);  // depois dos olhos tristes, mostra o motivo
  delay(3000);
}

// Grava a pergunta. Para quando há ASK_SILENCE_MS de silêncio depois da fala.
// Retorna o número de amostras (0 = ninguém falou em noSpeechMs).
static uint32_t speechEndAt = 0;  // quando a pessoa parou de falar (para medir a demora)

// Nível da voz de quem chamou o assistente (trecho mais forte da pergunta feita com "Hi ESP" ou BOOT).
// Na continuação, uma fala que não chega perto dele é tratada como voz ao fundo.
static float callerDb = 0;

size_t recordQuestion(uint32_t noSpeechMs, bool followUp) {
  float level = 0, peak = 0;  // nível suavizado (~100 ms) e o maior valor dele na fala
  const float nearDb = followUp && FOLLOWUP_NEAR_DB > 0 && callerDb > 0 ? callerDb - FOLLOWUP_NEAR_DB : 0;
  const float smooth = min(1.0f, (float)AUDIO_CHUNK / (SAMPLE_RATE / 10));
  size_t firstVoice = 0, voiceEnd = 0;  // trecho com voz, em amostras
  size_t done = 0;
  float noiseSum = 0;
  int noiseN = 0;
  bool speech = false;
  uint32_t t0 = millis(), lastVoice = 0;
  eyesSet(EYES_LISTEN);

  while (done + AUDIO_CHUNK <= ASK_MAX_SAMPLES) {
    size_t n = audioReadMic(recBuf + done, AUDIO_CHUNK);
    float db = rmsToDb(audioRms(recBuf + done, n));  // mede sem alterar a gravação
    done += n;
    uint32_t elapsed = millis() - t0;
    level = level > 0 ? level + (db - level) * smooth : db;

    if (elapsed < 300) {  // primeiros 300 ms: mede o ruído do ambiente
      noiseSum += db;
      noiseN++;
      continue;
    }
    float threshold = max(VAD_MIN_DB, noiseSum / max(noiseN, 1) + VAD_MARGIN_DB);
    if (db > threshold) {
      if (!speech) firstVoice = done - n;
      speech = true;
      lastVoice = millis();
      voiceEnd = done;
    }
    if (speech) peak = max(peak, level);

    eyesLevel((db - 40.0f) / 35.0f);  // as ondas ao lado dos olhos seguem a voz
    bool far = speech && peak < nearDb;  // até agora, só voz fraca (ao fundo)
    if (speech && millis() - lastVoice > ASK_SILENCE_MS) {
      if (!far) break;
      Serial.printf("Assistente:  voz ao fundo ignorada (%.0f dB; a sua: %.0f dB)\n", peak, callerDb);
      speech = far = false;  // descarta o trecho e continua ouvindo até acabar o tempo
      peak = 0;
    }
    if (!speech && elapsed > noSpeechMs) return 0;
    if (far && elapsed > noSpeechMs + 1000) break;  // voz ao fundo não prolonga a espera
  }
  if (!speech) return 0;
  if (peak < nearDb) {
    Serial.printf("Assistente:  voz ao fundo ignorada (%.0f dB; a sua: %.0f dB)\n", peak, callerDb);
    return 0;
  }
  if (!followUp) callerDb = peak;
  Serial.printf("Assistente:  nivel da voz %.0f dB%s\n", peak, followUp ? " (continuacao)" : "");
  speechEndAt = lastVoice;
  // Envia só a fala, com uma folga antes e depois: menos áudio para mandar e para o Gemini ouvir
  size_t from = firstVoice > SAMPLE_RATE / 2 ? firstVoice - SAMPLE_RATE / 2 : 0;
  size_t to = min(done, voiceEnd + SAMPLE_RATE * 3 / 10);
  if (from) memmove(recBuf, recBuf + from, (to - from) * sizeof(int16_t));
  return to - from;
}

#if DEBUG_DUMP_AUDIO
// Envia a gravação pelo serial como WAV em base64 (entre marcadores), para análise no PC
void dumpAudio(size_t samples) {
  size_t pcmBytes = samples * sizeof(int16_t), wavBytes = 44 + pcmBytes;
  uint8_t *wav = (uint8_t *)ps_malloc(wavBytes);
  if (!wav) return;
  audioWavHeader(wav, pcmBytes, SAMPLE_RATE);
  memcpy(wav + 44, recBuf, pcmBytes);
  displayStatus("Diagnostico", "enviando audio\npelo serial...");
  Serial.println("\n=== WAV BEGIN ===");
  unsigned char line[80];
  for (size_t i = 0; i < wavBytes; i += 57) {  // 57 bytes -> 76 caracteres por linha
    size_t olen = 0;
    mbedtls_base64_encode(line, sizeof(line), &olen, wav + i, min((size_t)57, wavBytes - i));
    Serial.write(line, olen);
    Serial.write('\n');
  }
  Serial.println("=== WAV END ===");
  free(wav);
}
struct DumpAtEnd {  // envia ao sair de askAssistant (depois da resposta, para não atrasá-la)
  size_t samples = 0;
  ~DumpAtEnd() { if (samples) dumpAudio(samples); }
};
#endif

static bool buttonDown() { return digitalRead(PIN_BUTTON) == LOW; }

// Mostra a resposta em texto (quando a voz não está disponível ou para confirmar uma ação).
// Vai para a tela 2, e os olhos continuam na tela 1; sem a tela 2, usa a tela 1, página por página.
// Cada página fica o tempo de leitura; tocar no BOOT passa para a próxima.
static void showTextReply(const String &reply, const char *title = "Resposta (sem voz)", bool quick = false) {
  if (SCREEN2_TALK && screen2Available()) {  // (o texto já foi enviado por screen2Talk)
    uint32_t t0 = millis();
    while (buttonDown()) delay(10);
    while (screen2TalkLeft() > 0 && !(quick && millis() - t0 > 2000)) {
      if (buttonDown()) {
        delay(30);
        while (buttonDown()) delay(10);
        if (quick) return;
        screen2TalkSkip();
      }
      delay(20);
    }
    return;
  }
  int pages = displayTextPages(reply.c_str());
  for (int p = 0; p < pages; p++) {
    displayText(title, reply.c_str(), p);
    uint32_t ms = constrain(reply.length() / pages * 70, 3000u, 10000u);
    if (p == pages - 1) ms += 2000;  // última página fica um pouco mais
    if (quick) ms = constrain(reply.length() / pages * 50, 2000u, 5000u);  // confirmação curta
    uint32_t t0 = millis();
    while (digitalRead(PIN_BUTTON) == LOW) delay(10);  // espera soltar
    while (millis() - t0 < ms) {
      if (digitalRead(PIN_BUTTON) == LOW) { delay(30); break; }
      delay(20);
    }
  }
  while (digitalRead(PIN_BUTTON) == LOW) delay(10);
}

// Quando a cota diária da voz acaba (HTTP 429), deixa de pedir voz por um tempo
// e responde só em texto; depois tenta de novo.
static const uint32_t VOICE_RETRY_MS = 30UL * 60 * 1000;  // 30 min
static bool voiceOff = false;
static uint32_t voiceOffSince = 0;

// ---------------------------------------------------------------------
//  Volume (1 a 10), salvo na memória permanente
// ---------------------------------------------------------------------
static Preferences cfg;
static int volumeLevel = VOLUME_DEFAULT;

static void setVolume(int level, bool save) {
  volumeLevel = constrain(level, 1, 10);
  audioSetVolume(volumeLevel / 10.0f);
  if (save) {
    cfg.putUChar("vol", volumeLevel);
    screen2Volume(volumeLevel);
  }
}

// ---------------------------------------------------------------------
//  Fala: a voz toca enquanto ainda está chegando. Durante a fala,
//  "Hi ESP" interrompe e faz uma nova pergunta; BOOT interrompe e encerra.
// ---------------------------------------------------------------------
enum SpeakEnd { SPEAK_DONE, SPEAK_CUT_WAKE, SPEAK_CUT_BUTTON };

static volatile uint32_t voiceStartedAt = 0;
static void onVoiceStart() {  // chamada pela tarefa de reprodução no primeiro som
  voiceStartedAt = millis();
  eyesSet(EYES_TALK);
}

static bool buttonUp() { return !buttonDown(); }

static SpeakEnd speak(const String &text) {
  if (voiceOff && millis() - voiceOffSince > VOICE_RETRY_MS) voiceOff = false;
  if (voiceOff) {
    Serial.println("Assistente:  cota da voz esgotada, resposta so em texto");
    audioPlayTone(1400, 60); delay(60); audioPlayTone(1400, 60);
    eyesSet(EYES_IDLE);
    showTextReply(text);
    return SPEAK_DONE;
  }

  uint32_t t = millis();
  voiceStartedAt = 0;
  bool ok = geminiSpeakStream(text, buttonUp);  // BOOT durante o download interrompe
  if (buttonDown()) {
    audioStreamStop();
    while (audioStreamBusy()) delay(5);
    while (buttonDown()) delay(10);
    Serial.println("Assistente:  fala interrompida (BOOT)");
    eyesSet(EYES_IDLE);
    return SPEAK_CUT_BUTTON;
  }
  if (!ok) {
    Serial.printf("Assistente:  voz falhou (%s), mostrando em texto\n", geminiLastError());
    if (strncmp(geminiLastError(), "HTTP 429", 8) == 0) {
      voiceOff = true;
      voiceOffSince = millis();
    }
    audioPlayTone(1400, 60); delay(60); audioPlayTone(1400, 60);
    eyesSet(EYES_IDLE);
    showTextReply(text);
    return SPEAK_DONE;
  }
  uint32_t first = voiceStartedAt;
  Serial.printf("Assistente:  voz baixada em %.1f s (primeiro som em %.1f s)\n", (millis() - t) / 1000.0f,
                first ? (first - t) / 1000.0f : (millis() - t) / 1000.0f);
  if (first && speechEndAt) {
    Serial.printf("Assistente:  voz comecou %.1f s depois de voce parar de falar\n", (first - speechEndAt) / 1000.0f);
    speechEndAt = 0;
  }

  // Enquanto toca: escuta "Hi ESP" (para interromper) e o BOOT
  SpeakEnd end = SPEAK_DONE;
  static int16_t mic[1024];
  wakeReset();
  while (audioStreamBusy()) {
    if (buttonDown()) { end = SPEAK_CUT_BUTTON; break; }
    size_t want = wakeReady() ? min(wakeChunkSize(), sizeof(mic) / sizeof(mic[0])) : AUDIO_CHUNK;
    size_t n = audioReadMic(mic, want);
    if (wakeReady() && n == want) wakeFeed(mic);
    if (wakeDetected()) { end = SPEAK_CUT_WAKE; break; }
  }
  if (end != SPEAK_DONE) {
    audioStreamStop();
    Serial.printf("Assistente:  fala interrompida (%s)\n", end == SPEAK_CUT_WAKE ? "Hi ESP" : "BOOT");
  }
  while (audioStreamBusy()) delay(5);
  while (buttonDown()) delay(10);
  eyesSet(end == SPEAK_CUT_WAKE ? EYES_WAKE : EYES_IDLE);
  return end;
}

// ---------------------------------------------------------------------
//  Conversa: histórico das últimas trocas (para "e em que ano?", "e amanhã?")
// ---------------------------------------------------------------------
static GeminiTurn history[HISTORY_TURNS];
static size_t historyCount = 0;
static uint32_t lastTalk = 0;

static void rememberTurn(const String &question, const String &answer) {
  if (historyCount == HISTORY_TURNS) {  // cheio: descarta a mais antiga
    for (size_t i = 1; i < HISTORY_TURNS; i++) history[i - 1] = history[i];
    historyCount--;
  }
  history[historyCount].question = question;
  history[historyCount].answer = answer;
  historyCount++;
}

// "leite, café e pão" -> {"leite", "café", "pão"}
static std::vector<String> splitItems(String s) {
  s.replace(" e ", ",");
  std::vector<String> out;
  int start = 0;
  while (start <= (int)s.length()) {
    int c = s.indexOf(',', start);
    if (c < 0) c = s.length();
    String it = s.substring(start, c);
    it.trim();
    if (it.length()) out.push_back(it);
    start = c + 1;
  }
  return out;
}

// Envio para o celular: WhatsApp (CallMeBot) se configurado; senão, Telegram
static bool phoneConfigured() { return whatsappConfigured() || telegramConfigured(); }
static const char *phoneService() { return whatsappConfigured() ? "WhatsApp" : "Telegram"; }
static bool phoneSend(const String &msg) {
  return whatsappConfigured() ? whatsappSend(msg) : telegramSend(msg);
}
static const char *phoneLastError() {
  return whatsappConfigured() ? whatsappLastError() : telegramLastError();
}

static String telegramHint() {
  return !whatsappConfigured() && strstr(telegramLastError(), "mande uma mensagem")
             ? String(" Mande uma mensagem para o bot no Telegram e tente de novo.")
             : String("");
}

static bool pageWanted = false;  // pediu o endereço da página: mostra quando a fala acabar

// Por que o timer/alarme/lembrete não foi criado
static String timerProblem(TimerResult e) {
  switch (e) {
    case TIMER_FULL:     return "Não consegui marcar: já existem " + String(TIMER_MAX) + " avisos na agenda.";
    case TIMER_NO_CLOCK: return "Ainda não sei a hora certa. Tente de novo daqui a pouco.";
    case TIMER_PAST:     return "Essa data e hora já passaram.";
    default:             return "Não entendi para quando é.";
  }
}

// "Trocar visual" ou "trocar olhos". "Olhos" costuma ser entendido como "trocar óleos": reconhece o pedido curto, sem depender do Gemini
static bool asksNewEyes(const String &question) {
  String q = toAscii(question.c_str());
  q.toLowerCase();
  for (size_t i = 0; i < q.length(); i++) if (!isalpha((uint8_t)q[i])) q[i] = ' ';
  int words = 0;
  bool verb = false, eyes = false;
  for (int i = 0, n = q.length(); i < n;) {
    if (q[i] == ' ') { i++; continue; }
    int end = q.indexOf(' ', i);
    if (end < 0) end = n;
    String w = q.substring(i, end);
    i = end;
    words++;
    if (w.startsWith("anot") || w.startsWith("lembr") || w == "lista" || w == "nao") return false;
    if (w.startsWith("troc") || w.startsWith("troqu") || w == "muda" || w == "mude" || w == "mudar") verb = true;
    else if (w == "olho" || w == "olhos" || w == "oleo" || w == "oleos" || w == "visual") eyes = verb;
    else if (eyes) return false;  // "trocar óleo do carro" é outro assunto
  }
  return eyes && words <= 6;
}

// Deu certo, mas a resposta virou um aviso (ex.: "A TV já estava ligada."): não é erro
static bool actionNote = false;

// TV pedindo permissão: avisa na tela 2 para aceitar pelo controle
static void onTvPairing() {
  screen2Talk("", "Aceite o aviso na tela da TV, pelo controle.", "TV");
  audioPlayTone(988, 80); audioPlayTone(1319, 140);
}

// "às 6 e meia", "às 14 horas", "à 1 hora"
static String spokenTime(int h, int m) {
  if (h == 0 && m == 0) return "à meia-noite";
  String s = h == 1 ? "à 1" : "às " + String(h);
  if (m == 0) return s + (h == 1 ? " hora" : " horas");
  return s + (m == 30 ? String(" e meia") : " e " + String(m));
}

// Modo dormir: a própria placa monta o resumo de amanhã com os dados reais (o Gemini inventava horários)
static String sleepText() {
  time_t now = time(nullptr);
  struct tm tn;
  localtime_r(&now, &tn);
  int offset = tn.tm_hour < 5 ? 0 : 1;  // depois da meia-noite, "amanhã" é o dia que está começando
  struct tm want;
  time_t w = now + offset * 86400;
  localtime_r(&w, &want);
  const char *day = offset ? "amanhã" : "hoje";

  time_t alarm = 0, reminder = 0;
  String remLabel;
  for (int i = 0; i < TIMER_MAX; i++) {
    TimerInfo info;
    if (!timersGet(i, info) || !info.when || info.kind == KIND_TIMER) continue;
    struct tm tm;
    localtime_r(&info.when, &tm);
    if (tm.tm_year != want.tm_year || tm.tm_yday != want.tm_yday) continue;
    if (info.kind == KIND_ALARM && (!alarm || info.when < alarm)) alarm = info.when;
    if (info.kind == KIND_REMINDER && (!reminder || info.when < reminder)) reminder = info.when, remLabel = info.label;
  }
  String s = "Boa noite. ";
  if (alarm) {
    struct tm tm;
    localtime_r(&alarm, &tm);
    s += String("Seu primeiro alarme ") + day + " é " + spokenTime(tm.tm_hour, tm.tm_min) + ". ";
  } else {
    s += String("Não tem alarme para ") + day + ". ";
  }
  String calTitle;
  int32_t calSec = -1;
  bool cal = calendarFirstOn(offset, calTitle, calSec);
  struct tm rt;
  if (reminder) localtime_r(&reminder, &rt);
  if (reminder && (!cal || calSec < 0 || rt.tm_hour * 3600 + rt.tm_min * 60 <= calSec)) {
    s += "Primeiro compromisso: " + remLabel + ", " + spokenTime(rt.tm_hour, rt.tm_min) + ". ";
  } else if (cal) {
    s += "Primeiro compromisso: " + calTitle +
         (calSec >= 0 ? ", " + spokenTime(calSec / 3600, calSec / 60 % 60) : String("")) + ". ";
  }
  int rain;
  if (weatherRainTomorrow(rain) && offset)
    s += rain >= 40 ? "Amanhã pode chover, " + String(rain) + " por cento de chance." : String("Amanhã não deve chover.");
  s.trim();
  return s;
}

// Executa a ação pedida pelo Gemini. Se não der certo, troca a resposta pelo motivo.
static void applyAction(GeminiReply &r) {
  actionNote = false;
  if (r.label.isEmpty() && (r.action == "timer" || r.action == "alarme" || r.action == "lembrete"))
    r.label = r.message;  // às vezes o nome vem em "texto"
  if (r.action == "timer") {
    TimerResult e = timersAddIn(KIND_TIMER, max(r.seconds, 0), r.label.c_str());
    if (e != TIMER_OK) r.text = timerProblem(e);
    Serial.printf("Agenda:      %s\n", timersDescribe().c_str());
  } else if (r.action == "alarme" || r.action == "lembrete") {
    TimerKind kind = r.action == "alarme" ? KIND_ALARM : KIND_REMINDER;
    TimerResult e = r.time.isEmpty() && r.seconds > 0
                        ? timersAddIn(kind, r.seconds, r.label.c_str())
                        : timersAddAt(kind, r.date.c_str(), r.time.c_str(), r.days, r.label.c_str());
    if (e != TIMER_OK) r.text = timerProblem(e);
    Serial.printf("Agenda:      %s\n", timersDescribe().c_str());
  } else if (r.action == "cancelar") {
    int n = timersCancel(r.label.c_str());
    Serial.printf("Timer:       %d cancelado(s) (\"%s\")\n", n, r.label.c_str());
    if (n == 0) r.text = "Não encontrei esse aviso na agenda.";
    if (n < 0) {
      r.text = "Tem mais de um na agenda. Qual deles devo cancelar?";
      r.followUp = true;
    }
  } else if (r.action.startsWith("lista_")) {
    std::vector<String> items = r.items;
    if (items.empty() && r.message.length() && r.action != "lista_trocar") items = splitItems(r.message);  // veio em "texto"
    if (items.empty() && r.action != "lista_limpar") { r.text = "Não entendi quais são os itens."; return; }
    if (r.action == "lista_adicionar") {
      int n = listsAdd(r.list, items);
      Serial.printf("Lista:       +%d em \"%s\"\n", n, r.list.c_str());
      if (n == 0 && !items.empty()) r.text = "Esses itens já estavam na lista, ou ela está cheia.";
    } else if (r.action == "lista_remover") {
      int n = listsRemove(r.list, items);
      Serial.printf("Lista:       -%d de \"%s\"\n", n, r.list.c_str());
      if (n == 0) r.text = "Não encontrei esse item na lista " + r.list + ".";
    } else if (r.action == "lista_trocar") {
      std::vector<String> incoming = splitItems(r.message);
      if (incoming.empty()) { r.text = "Não entendi o que colocar no lugar."; return; }
      int out = listsRemove(r.list, items);
      int in = out ? listsAdd(r.list, incoming) : 0;  // não achou o que sai: não mexe na lista
      Serial.printf("Lista:       -%d +%d em \"%s\"\n", out, in, r.list.c_str());
      if (out == 0) r.text = "Não encontrei esse item na lista " + r.list + ".";
    } else if (r.action == "lista_limpar") {
      bool ok = listsClear(r.list);
      Serial.printf("Lista:       \"%s\" apagada: %s\n", r.list.c_str(), ok ? "sim" : "nao existia");
      if (!ok) r.text = "Não encontrei a lista " + r.list + ".";
    }
  } else if (r.action == "enviar_celular") {
    String msg = r.message.length() ? r.message : r.text;
    if (phoneSend(msg)) {
      Serial.printf("Celular:     enviado por %s (%u caracteres)\n", phoneService(), msg.length());
    } else {
      Serial.printf("Celular:     %s falhou - %s\n", phoneService(), phoneLastError());
      r.text = phoneConfigured() ? "Não consegui enviar para o celular." + telegramHint()
                                 : String("O envio para o celular ainda não foi configurado.");
    }
  } else if (r.action == "mostrar_pagina") {
    pageWanted = true;
  } else if (r.action == "trocar_olhos") {
    String want = toAscii(r.label.c_str());
    want.toLowerCase();
    EyesStyle style = want.startsWith("ane") ? EYES_RINGS : want.startsWith("bloco") || want.startsWith("class") || want.startsWith("quadr") ? EYES_BLOCKS
                      : eyesStyle() == EYES_RINGS ? EYES_BLOCKS : EYES_RINGS;
    eyesSetStyle(style);
    cfg.putUChar("olhos", style);
    Serial.printf("Olhos:       %s\n", style == EYES_RINGS ? "aneis" : "blocos");
  } else if (r.action == "tv") {
    String why;
    bool ok = tvDo(r.label, r.level, r.message, why);
    if (why.length()) r.text = why;
    actionNote = ok && why.length();
  } else if (r.action == "dormir") {  // a TV é desligada em silêncio; só avisa se não conseguir
    String why;
    r.text = sleepText();
    if (tvPaired() && !tvDo("desligar", 0, "", why)) r.text += " Não consegui desligar a TV.";
    Serial.printf("Dormir:      %s\n", r.text.c_str());
  } else if (r.action == "volume") {
    if (r.level >= 1) {
      setVolume(r.level, true);
      Serial.printf("Volume:      %d de 10\n", volumeLevel);
    } else {
      r.text = "Não entendi qual volume você quer.";
    }
  }
}

// Confirma uma ação sem gastar voz: som subindo = feito; som descendo = não deu certo (o motivo está na tela)
static void confirmAction(const String &text, bool done) {
  if (speechEndAt) {
    Serial.printf("Assistente:  confirmado em texto %.1f s depois de voce parar de falar (%s)\n",
                  (millis() - speechEndAt) / 1000.0f, done ? "feito" : "nao deu certo");
    speechEndAt = 0;
  }
  if (done) { audioPlayTone(988, 80); audioPlayTone(1319, 140); }
  else      sadTone();
  eyesSet(done ? EYES_IDLE : EYES_SAD);
  if (pageWanted) return;  // o endereço da página aparece logo em seguida
  showTextReply(text, done ? "Feito" : "Nao deu certo", true);
}

static String lastReminder;  // último lembrete avisado, para "o que era mesmo?"

// "segunda 2026-12-07, terca 2026-12-08, ...": evita que o Gemini erre as contas de datas
static String calendarText() {
  static const char *names[] = {"domingo", "segunda", "terca", "quarta", "quinta", "sexta", "sabado"};
  struct tm today;
  if (!getLocalTime(&today, 0)) return "";
  String s;
  for (int d = 0; d < 14; d++) {
    struct tm t = today;
    t.tm_mday += d;
    t.tm_hour = 12;
    mktime(&t);
    char b[40];
    snprintf(b, sizeof(b), "%s%s %04d-%02d-%02d", d ? ", " : "", names[t.tm_wday], t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
    s += b;
  }
  return s;
}

// Resultado de uma troca (pergunta + resposta)
enum Turn {
  TURN_NONE,   // ninguém falou ou deu erro
  TURN_DONE,   // respondeu
  TURN_ASKED,  // respondeu com uma pergunta ao usuário (espera mais pela continuação)
  TURN_AGAIN,  // "Hi ESP" durante a fala: nova pergunta já
  TURN_END,    // usuário encerrou ("obrigado", "para", BOOT)
};

// Uma pergunta e sua resposta. followUp = continuação da conversa (silêncio não é erro).
static Turn askOnce(bool followUp, uint32_t noSpeechMs) {
  // 1. Grava (e já vai abrindo a conexão com o Gemini)
  geminiPrepare();
  if (followUp) audioPlayTone(1200, 40);  // bip curto: "pode continuar"
  else          audioPlayTone(1000, 80);
  delay(150);  // espera o bip terminar para não gravá-lo
  size_t samples = recordQuestion(noSpeechMs, followUp);
  if (samples == 0) {
    if (followUp) {
      Serial.println("Assistente:  fim da conversa");
    } else {
      Serial.println("Assistente:  ninguem falou");
      eyesSet(EYES_SAD);
      audioPlayTone(500, 150);
      delay(1500);
    }
    return TURN_NONE;
  }
  audioPlayTone(1400, 60);
  AudioStats st = audioPrepareVoice(recBuf, samples);
  Serial.printf("Assistente:  pergunta gravada (%.1f s, pico %d, saturadas %u, ganho %.1fx)\n",
                (float)samples / SAMPLE_RATE, st.peakBefore, (unsigned)st.clipped, st.gain);
#if DEBUG_DUMP_AUDIO
  DumpAtEnd dump;
  dump.samples = samples;
#endif

  // 2. Pergunta ao Gemini, com data/hora, tempo, timers, volume e a conversa recente
  eyesSet(EYES_THINK);
  if (millis() - lastTalk > HISTORY_EXPIRE_MIN * 60000UL) historyCount = 0;
  char now[48] = "";
  netDateTime(now, sizeof(now));
  String timers = timersDescribe();  // (tempo e notícias são atualizados no loop, para não atrasar aqui)
  String lists = listsDescribe();
  String context = String("Agora e ") + now + ". " + weatherSummary() + " " + newsSummary() +
                   " Calendario: " + calendarText() +
                   ". Agenda (timers, alarmes e lembretes): " + (timers.length() ? timers : String("vazia")) +
                   (lastReminder.length() ? ". Ultimo lembrete avisado: " + lastReminder : String("")) +
                   ". Google Agenda (so leitura): " + calendarDescribe() +
                   ". Listas: " + (lists.length() ? lists : String("nenhuma")) +
                   ". Envio para celular: " + (phoneConfigured() ? String("configurado (") + phoneService() + ")" : String("nao configurado")) +
                   ". Volume atual: " + volumeLevel + " de 10. Responda a pergunta do audio.";
  if (followUp) context += GEMINI_FOLLOWUP_PROMPT;
  GeminiReply r;
  uint32_t t = millis();
  if (!geminiAsk(recBuf, samples, SAMPLE_RATE, context.c_str(), history, historyCount, r)) {
    showError("Erro Gemini", geminiLastError());
    return TURN_NONE;
  }
  Serial.printf("Assistente:  resposta em %.1f s\n", (millis() - t) / 1000.0f);
  Serial.printf("  pergunta:  %s\n", r.question.c_str());
  Serial.printf("  resposta:  %s\n", r.text.c_str());
  if (r.action != "nenhuma")
    Serial.printf("  acao:      %s (segundos %d, data \"%s\", hora \"%s\", dias 0x%02x, rotulo \"%s\", nivel %d)\n",
                  r.action.c_str(), r.seconds, r.date.c_str(), r.time.c_str(), r.days, r.label.c_str(), r.level);

  if (r.action != "trocar_olhos" && asksNewEyes(r.question)) {
    Serial.println("Assistente:  entendido como \"trocar visual\"");
    r.action = "trocar_olhos";
    r.label = "";
    r.text = "Pronto, troquei o visual.";
    r.followUp = false;
  }

  if (r.action == "dormir") {
    String q = toAscii(r.question.c_str());
    q.toLowerCase();
    if (q.indexOf("modo") < 0 || q.indexOf("dorm") < 0) {
      Serial.println("Assistente:  sem \"modo dormir\" na pergunta: so responde boa noite");
      r.action = "nenhuma";
      if (r.text.isEmpty()) r.text = "Boa noite.";
    }
  }

  // Continuação que não era para o assistente (outra pessoa, TV): volta a esperar o "Hi ESP", sem falar
  if (r.action == "ignorar") {
    Serial.println("Assistente:  fala nao dirigida a ele, ignorada");
    eyesSet(EYES_IDLE);
    return TURN_NONE;
  }

  // "Obrigado", "tchau", "para": encerra sem gastar voz
  if (r.action == "encerrar") {
    Serial.println("Assistente:  conversa encerrada pelo usuario");
    eyesSet(EYES_IDLE);
    audioPlayTone(988, 80); audioPlayTone(740, 120);
    historyCount = 0;
    return TURN_END;
  }

  // 3. Executa a ação, lembra a troca e responde
  String planned = r.text;
  applyAction(r);
  bool done = r.text == planned || actionNote;  // quando não dá certo, applyAction troca o texto pelo motivo
  rememberTurn(r.question.length() ? r.question : String("(pergunta em audio)"), r.text);
  lastTalk = millis();
  if (r.action == "volume" && done) screen2TalkEnd(true);  // a barra de volume já mostra o resultado
  else if (SCREEN2_TALK) {
    bool confirms = !CONFIRM_SPOKEN && r.action != "nenhuma" && r.action != "dormir" && !r.followUp;
    screen2Talk(r.question, r.text, !confirms ? "Resposta" : done ? "Feito" : "Nao deu certo");
  }
  if (r.action == "trocar_olhos") {  // a confirmação são os próprios olhos novos, sem texto por cima
    speechEndAt = 0;
    eyesSet(EYES_IDLE);
    audioPlayTone(988, 80); audioPlayTone(1319, 140);
    delay(1500);
    return TURN_DONE;
  }
  if (r.action == "dormir") {  // fala boa noite, encerra a conversa e os olhos dormem já
    SpeakEnd end = speak(r.text);
    historyCount = 0;
    if (end == SPEAK_CUT_WAKE) return TURN_AGAIN;
    eyesSleepNow();
    return TURN_END;
  }
  if (!CONFIRM_SPOKEN && r.action != "nenhuma" && !r.followUp) {  // (se ele fez uma pergunta a você, fala)
    confirmAction(r.text, done);
    return pageWanted ? TURN_END : TURN_DONE;
  }
  switch (speak(r.text)) {
    case SPEAK_CUT_WAKE:   return TURN_AGAIN;
    case SPEAK_CUT_BUTTON: return TURN_END;
    default:               return pageWanted ? TURN_END : r.followUp ? TURN_ASKED : TURN_DONE;
  }
}

// Conversa completa: a primeira pergunta e as continuações (sem precisar de "Hi ESP")
void askAssistant() {
  if (!netConnected()) { showError("Sem Wi-Fi", "Segure BOOT 3 s\np/ configurar"); return; }
  if (!geminiConfigured()) { showError("Sem chave", "Coloque a chave\nno secrets.h"); return; }

  Turn t = askOnce(false, ASK_NO_SPEECH_MS);
  for (;;) {
    if (t == TURN_AGAIN)
      t = askOnce(false, ASK_NO_SPEECH_MS);
    else if ((t == TURN_DONE || t == TURN_ASKED) && FOLLOWUP_MS > 0)
      t = askOnce(true, t == TURN_ASKED ? FOLLOWUP_ASKED_MS : FOLLOWUP_MS);
    else
      break;
  }
  screen2TalkEnd(t == TURN_END);
  geminiRelease();
}

// ---------------------------------------------------------------------
//  Rede
// ---------------------------------------------------------------------
// Endereço e código da página da placa (para o celular ou computador na mesma rede)
static void showPage() {
  String footer = netIp() + "\nCodigo: " + webCode();
  displayStatus("Pagina", footer.c_str());
}

void afterConnect() {
  String ip = netIp();
  Serial.printf("Wi-Fi:       OK - rede \"%s\", IP %s, sinal %d dBm\n",
                netSsid().c_str(), ip.c_str(), netRssi());
  displayStatus("Wi-Fi OK", ip.c_str());

  int code = netTestHttps(HTTPS_TEST_URL);
  bool httpsOk = code >= 200 && code < 400;
  Serial.printf("Internet:    %s (HTTP %d)\n", httpsOk ? "OK" : "FALHOU", code);

  char t[16];
  uint32_t t0 = millis();
  while (!netTime(t, sizeof(t)) && millis() - t0 < 5000) delay(100);
  bool timeOk = netTime(t, sizeof(t));
  Serial.printf("Hora (NTP):  %s\n", timeOk ? t : "FALHOU");
  Serial.printf("Gemini:      %s\n", geminiConfigured() ? "chave configurada" : "FALTA GEMINI_API_KEY no secrets.h");
  if (httpsOk) {
    weatherUpdate(true);
    newsUpdate(true);
    calendarUpdate(true);
  }
  Serial.printf("Celular:     %s\n", phoneConfigured() ? phoneService() : "nao configurado (CALLMEBOT_* ou TELEGRAM_BOT_TOKEN no secrets.h)");

  char footer[44];
  snprintf(footer, sizeof(footer), "%s\nInternet %s", ip.c_str(), httpsOk ? "OK" : "X");
  displayStatus("Wi-Fi OK", footer);
  if (httpsOk) { audioPlayTone(988, 90); audioPlayTone(1319, 140); }
  delay(2000);
  webStart();
  pageWanted = true;  // mostra o endereço e o código da página em seguida (afterTalk)
}

void showNoWifi() {
  Serial.printf("Wi-Fi:       sem conexao - %s. Segure BOOT 3 s para configurar.\n",
                netStatusText());
  displayStatus("Sem Wi-Fi", "Segure BOOT 3 s\np/ configurar");
  delay(3000);
}

void connectNetwork() {
  displayStatus("Wi-Fi", "Procurando redes...");
  if (netBegin(WIFI_TIMEOUT_MS)) afterConnect();
  else showNoWifi();
}

void openPortal() {
  webStop();  // o portal usa a mesma porta
  if (netOpenPortal()) afterConnect();
  else showNoWifi();
  updateCorner();
}

// ---------------------------------------------------------------------
static void afterTalk();

void setup() {
  Serial.begin(115200);
  delay(500);
  pinMode(PIN_BUTTON, INPUT_PULLUP);

  bool dispOk = displayBegin();
  Serial.printf("OLED:        %s\n", dispOk ? "OK" : "FALHOU (verifique SDA/SCL/endereco)");
  displayStatus("Iniciando");
  eyesBegin();
  Serial.printf("Tela 2:      %s\n", screen2Begin() ? "OK" : "nao encontrada (verifique os fios: SDA 17, SCL 18)");

  bool micOk = audioBeginMic();
  bool spkOk = audioBeginSpeaker();
  Serial.printf("Microfone:   %s\n", micOk ? "OK" : "FALHOU");
  Serial.printf("Alto-falante:%s\n", spkOk ? "OK" : "FALHOU");

  // Buffer da pergunta (8 s = 256 KB) na PSRAM
  recBuf = (int16_t *)ps_malloc(ASK_MAX_SAMPLES * sizeof(int16_t));
  Serial.printf("PSRAM:       %s (%u bytes livres)\n",
                psramFound() ? "OK" : "nao encontrada", ESP.getFreePsram());
  if (!recBuf) Serial.println("ERRO: sem memoria para gravar a pergunta");

  listsBegin();
  timersBegin();
  calendarBegin();
  tvBegin(onTvPairing);
  cfg.begin("cfg", false);
  setVolume(cfg.getUChar("vol", VOLUME_DEFAULT), false);
  eyesSetStyle(cfg.getUChar("olhos", EYES_STYLE_DEFAULT) ? EYES_RINGS : EYES_BLOCKS);
  Serial.printf("Volume:      %d de 10\n", volumeLevel);
  webBegin({[]() { return volumeLevel; }, [](int level) { setVolume(level, true); }});
  audioStreamCallbacks(onVoiceStart, eyesLevel);

  if (spkOk) { audioPlayTone(880, 120); audioPlayTone(1320, 160); }

#if WAKE_ENABLED
  if (wakeBegin())
    Serial.printf("Ativacao:    OK - modelo %s, diga \"Hi ESP\" (blocos de %u amostras)\n",
                  wakeName(), (unsigned)wakeChunkSize());
  else
    Serial.println("Ativacao:    FALHOU - modelo nao encontrado na particao 'model' (use o BOOT)");
#endif

  connectNetwork();
  updateCorner();
  afterTalk();
}

// ---------------------------------------------------------------------
//  Lembrete: bipes, fala o texto e manda para o celular
// ---------------------------------------------------------------------
static String phonePending;           // mensagem que não saiu: tenta de novo a cada minuto
static int phoneTries = 0;
static uint32_t phoneLastTry = 0;

static void servicePhone() {
  if (phonePending.isEmpty() || !netConnected()) return;
  if (phoneTries > 0 && millis() - phoneLastTry < 60000) return;
  phoneLastTry = millis();
  if (phoneSend(phonePending)) {
    Serial.printf("Celular:     lembrete enviado por %s\n", phoneService());
    phonePending = "";
  } else {
    Serial.printf("Celular:     lembrete nao enviado - %s\n", phoneLastError());
    if (++phoneTries >= 5) phonePending = "";
  }
  wakeReset();  // descarta o áudio acumulado durante o envio
}

static void announceReminder(const TimerEvent &ev) {
  char at[24] = "";
  struct tm tm;
  time_t when = ev.when;
  localtime_r(&when, &tm);
  strftime(at, sizeof(at), ev.late ? "%d/%m %H:%M" : "%H:%M", &tm);
  Serial.printf("Lembrete:    \"%s\" (%s%s)\n", ev.label, at, ev.late ? ", atrasado" : "");
  lastReminder = String(ev.label) + " (" + at + ")";
  String text = ev.late ? "Lembrete atrasado, era para " + String(at) + ": " + ev.label + "."
                        : "Lembrete: " + String(ev.label) + ".";

  eyesSet(EYES_ALARM);
  screen2Reminder(ev.label);  // fica junto da hora até alguém usar o assistente
  if (SCREEN2_TALK) screen2Talk("", text, "Lembrete");
  for (int i = 0; i < 3; i++) { audioPlayTone(1319, 120); audioPlayTone(1760, 180); delay(350); }
#if REMINDER_TO_PHONE
  if (phoneConfigured()) {
    phonePending += (phonePending.length() ? "\n" : "") + text;
    phoneTries = 0;
  }
#endif
  SpeakEnd end = SPEAK_DONE;
  if (netConnected()) end = speak(text);
  else                showTextReply(text, "Lembrete");
  if (end == SPEAK_CUT_WAKE && recBuf) { screen2Reminder(""); askAssistant(); }
  screen2TalkEnd(false);
  eyesSet(EYES_IDLE);
  wakeReset();
}

// ---------------------------------------------------------------------
//  Timer tocando: bipes por até ALARM_RING_S; "Hi ESP" ou BOOT param
// ---------------------------------------------------------------------
static bool ringing = false;
static uint32_t ringStart = 0, lastBeep = 0;
static char ringLabel[64] = "";

static void stopRinging(const char *why) {
  ringing = false;
  screen2Ringing("", "");
  Serial.printf("Timer:       \"%s\" parado (%s)\n", ringLabel, why);
  eyesSet(EYES_IDLE);
}

static void serviceTimers() {
  TimerEvent ev;
  if (!ringing && timersTakeExpired(ev)) {
    if (ev.kind == KIND_REMINDER) { announceReminder(ev); return; }
    strlcpy(ringLabel, ev.label, sizeof(ringLabel));
    ringing = true;
    ringStart = millis();
    lastBeep = 0;
    Serial.printf("Timer:       \"%s\" tocando%s\n", ringLabel, ev.late ? " (venceu com a placa desligada)" : "");
    screen2Ringing(ev.kind == KIND_ALARM ? "Alarme" : "Timer", ringLabel);
    eyesSet(EYES_ALARM);
  }
  if (!ringing) return;
  if (millis() - lastBeep > 1000) {
    audioPlayTone(1760, 120); delay(60); audioPlayTone(1760, 120);
    lastBeep = millis();
  }
  if (millis() - ringStart > ALARM_RING_S * 1000UL) stopRinging("tempo esgotado");
}

static uint32_t pageSince = 0;  // a tela "Pagina" está aparecendo desde... (0 = não está)

// Depois de uma conversa: volta aos olhos, ou mostra a página se foi isso que pediram
static void afterTalk() {
  pageSince = 0;
  if (pageWanted && netConnected()) {
    showPage();
    pageSince = max(millis(), 1UL);
  } else {
    eyesSet(EYES_IDLE);
  }
  pageWanted = false;
}

void loop() {
  static int16_t buf[1024];
  static uint32_t lastCorner = 0, lastWeather = 0;
  static bool wasConnected = netConnected();

  // Microfone: alimenta a palavra de ativação (blocos do tamanho que o esp-sr pede)
  size_t want = wakeReady() ? min(wakeChunkSize(), sizeof(buf) / sizeof(buf[0])) : AUDIO_CHUNK;
  size_t n = audioReadMic(buf, want);
  if (wakeReady() && n == want) wakeFeed(buf);

  serviceTimers();
  if (!ringing) servicePhone();
  webLoop();
  switch (webTakeEvent()) {
    case WEB_NEEDS_CODE:  // abriram a página: mostra o código
      if (!ringing) {
        showPage();
        pageSince = max(millis(), 1UL);
      }
      break;
    case WEB_LOGGED_IN:
      if (pageSince) pageSince = 0, eyesSet(EYES_IDLE);
      break;
    default: break;
  }
  if (pageSince && millis() - pageSince > PAGE_SHOW_S * 1000UL) {
    pageSince = 0;
    eyesSet(EYES_IDLE);
  }

  if (wakeDetected()) {
    if (ringing) {  // "Hi ESP" com o timer tocando: só desliga o alarme
      stopRinging("Hi ESP");
      wakeReset();
      return;
    }
    Serial.println("Assistente:  \"Hi ESP\" detectado");
    screen2Reminder("");
    eyesSet(EYES_WAKE);
    if (recBuf) askAssistant();
    afterTalk();
    wakeReset();
    return;
  }

  // Sem Wi-Fi há um tempo: procura outra rede salva visível (como um computador)
  if (!ringing && netMaintain()) {
    webStart();
    weatherUpdate(true);
    newsUpdate(true);
    calendarUpdate(true);
    wakeReset();  // descarta o áudio acumulado durante a busca
  }

  // Avisa no serial quando o Wi-Fi cai ou volta
  bool connected = netConnected();
  if (connected != wasConnected) {
    Serial.printf("Wi-Fi:       %s\n", connected ? ("reconectado - IP " + netIp()).c_str()
                                                 : netStatusText());
    wasConnected = connected;
  }

  if (millis() - lastCorner > 1000) {
    updateCorner();
    eyesNote(connected ? "" : "sem WiFi");  // único texto junto dos olhos
    lastCorner = millis();
  }
  // Google Agenda: só baixa se passou o prazo ou se o link acabou de ser salvo na página
  if (connected && !ringing && calendarUpdate()) wakeReset();
  // Previsão do tempo: confere a cada minuto se já passou WEATHER_REFRESH_MIN
  if (connected && !ringing && millis() - lastWeather > 60000) {
    weatherUpdate();
    newsUpdate();
    wakeReset();  // descarta o áudio acumulado durante o download
    lastWeather = millis();
  }

  // BOOT: toque curto = perguntar; segurar 3 s = configurar Wi-Fi
  if (digitalRead(PIN_BUTTON) == LOW && ringing) {  // com o timer tocando: só desliga o alarme
    while (digitalRead(PIN_BUTTON) == LOW) delay(10);
    stopRinging("BOOT");
    wakeReset();
    return;
  }
  if (digitalRead(PIN_BUTTON) == LOW) {
    screen2Reminder("");
    uint32_t t0 = millis();
    bool longShown = false;
    while (digitalRead(PIN_BUTTON) == LOW) {
      if (!longShown && millis() - t0 >= LONG_PRESS_MS) {
        displayStatus("Solte...", "para configurar\no Wi-Fi");
        audioPlayTone(660, 120);
        longShown = true;
      }
      delay(10);
    }
    uint32_t held = millis() - t0;
    if (held >= LONG_PRESS_MS) {
      openPortal();
    } else if (held >= 30 && recBuf) {  // 30 ms = filtro de ruído (debounce)
      eyesSet(EYES_WAKE);
      askAssistant();
    }
    afterTalk();
    wakeReset();  // descarta o áudio acumulado enquanto o assistente respondia
  }
}
