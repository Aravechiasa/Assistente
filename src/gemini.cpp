#include "gemini.h"
#include <NetworkClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "mbedtls/base64.h"
#include "config.h"
#include "audio.h"

#if __has_include("secrets.h")
#include "secrets.h"
#endif
#ifndef GEMINI_API_KEY
#define GEMINI_API_KEY ""
#endif

#define GEMINI_URL(model) "https://generativelanguage.googleapis.com/v1beta/models/" model ":generateContent"
#define GEMINI_STREAM_URL(model) "https://generativelanguage.googleapis.com/v1beta/models/" model ":streamGenerateContent?alt=sse"

static String lastError;

bool geminiConfigured() { return strlen(GEMINI_API_KEY) > 0; }
const char *geminiLastError() { return lastError.c_str(); }

// ---------------------------------------------------------------------
//  Buffer que cresce na PSRAM; recebe a resposta HTTP (aceita "chunked")
// ---------------------------------------------------------------------
class PsBuffer : public Stream {
 public:
  uint8_t *data = nullptr;
  size_t len = 0, cap = 0;
  ~PsBuffer() { free(data); }
  bool reserve(size_t n) {
    if (n <= cap) return true;
    uint8_t *p = (uint8_t *)ps_realloc(data, n);
    if (!p) return false;
    data = p;
    cap = n;
    return true;
  }
  size_t write(uint8_t c) override { return write(&c, 1); }
  size_t write(const uint8_t *b, size_t n) override {
    if (len + n + 1 > cap && !reserve(max(cap * 2, len + n + 1 + 4096))) return 0;
    memcpy(data + len, b, n);
    len += n;
    data[len] = 0;
    return n;
  }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
};

static String jsonString(const char *s) {
  JsonDocument d;
  d.set(s);
  String out;
  serializeJson(d, out);
  return out;  // já com aspas e caracteres escapados
}

// Extrai a mensagem de erro que a API devolve em JSON
static void setApiError(int code, const PsBuffer &out) {
  JsonDocument filter;
  filter["error"]["message"] = true;
  JsonDocument doc;
  const char *msg = nullptr;
  if (out.len && !deserializeJson(doc, (const char *)out.data, out.len,
                                  DeserializationOption::Filter(filter)))
    msg = doc["error"]["message"];
  lastError = "HTTP " + String(code);
  if (code == 400) lastError += " (pedido invalido)";
  if (code == 403) lastError += " (chave invalida?)";
  if (code == 429) lastError += " (limite gratuito atingido)";
  if (msg) lastError += ": " + String(msg).substring(0, 120);
}

// Vale tentar de novo? Sem resposta/conexão ou serviço sobrecarregado (5xx).
// Cota esgotada (429) e pedido errado (4xx) não melhoram repetindo.
// Sem resposta já custou GEMINI_TIMEOUT_MS de espera: aí só repete uma vez.
static bool worthRetry(int code, int tried) {
  if (code >= 500) return tried < GEMINI_TRIES;
  return code < 0 && tried < 2;
}

// ---------------------------------------------------------------------
//  Uma conexão só, aberta enquanto a pessoa ainda fala (geminiPrepare) e
//  usada para a pergunta e para a voz: abrir uma conexão segura leva tempo.
// ---------------------------------------------------------------------
#define GEMINI_HOST "generativelanguage.googleapis.com"
static NetworkClientSecure client;
static HTTPClient http;                    // fica vivo: ao ser destruído, fecharia a conexão
static volatile bool connecting = false;   // a tarefa está usando `client`: ninguém mais mexe nele
static volatile bool dropWhenDone = false;
static uint32_t lastUse = 0;

static void connectTask(void *) {
  uint32_t t = millis();
  client.stop();
  client.useBuiltinCACertBundle();  // verifica o certificado do servidor
  bool ok = client.connect(GEMINI_HOST, 443, 8000);
  Serial.printf("Gemini:      conexao %s em %.1f s\n", ok ? "aberta" : "falhou", (millis() - t) / 1000.0f);
  if (dropWhenDone) client.stop();
  lastUse = millis();
  connecting = false;
  vTaskDelete(nullptr);
}

static void waitConnecting() {
  while (connecting) delay(5);
}

void geminiPrepare() {
  dropWhenDone = false;
  if (connecting || !geminiConfigured()) return;
  if (millis() - lastUse < 60000 && client.connected()) return;  // a da pergunta anterior ainda serve
  connecting = true;
  if (xTaskCreatePinnedToCore(connectTask, "conexao", 10240, nullptr, 1, nullptr, 0) != pdPASS) connecting = false;
}

void geminiRelease() {
  dropWhenDone = true;
  if (!connecting) client.stop();
}

// Envia o pedido e espera o começo da resposta. Depois de ler o corpo, chame http.end().
static int startPost(const char *url, const uint8_t *body, size_t bodyLen) {
  waitConnecting();
  for (;;) {
    bool reused = client.connected();
    if (!reused) client.useBuiltinCACertBundle();
    http.setReuse(true);
    if (!http.begin(client, url)) {
      lastError = "falha ao iniciar HTTPS";
      return -1;
    }
    http.setConnectTimeout(10000);
    http.setTimeout(GEMINI_TIMEOUT_MS);
    http.addHeader("Content-Type", "application/json");
    http.addHeader("x-goog-api-key", GEMINI_API_KEY);
    uint32_t t = millis();
    int code = http.POST((uint8_t *)body, bodyLen);
    lastUse = millis();
    if (code > 0) return code;
    lastError = "sem resposta: " + HTTPClient::errorToString(code);
    http.end();
    client.stop();
    // A conexão reaproveitada tinha caído sem avisar: abre outra já, sem contar como tentativa
    if (!reused || millis() - t > 5000) return code;
  }
}

static int postJson(const char *url, const uint8_t *body, size_t bodyLen, PsBuffer &out) {
  int code = startPost(url, body, bodyLen);
  if (code <= 0) return code;
  int size = http.getSize();
  if (size > 0) out.reserve(size + 1);
  int got = http.writeToStream(&out);
  http.end();
  lastUse = millis();
  if (got < 0) {  // a resposta não chegou inteira
    client.stop();
    lastError = "resposta incompleta";
    return got;
  }
  if (code != 200) setApiError(code, out);
  return code;
}

// ---------------------------------------------------------------------
//  Pergunta: áudio WAV em base64 -> resposta em texto
// ---------------------------------------------------------------------
// Formato da resposta: o Gemini preenche este JSON (resposta + ação para a placa executar)
static const char *RESPONSE_SCHEMA = R"({
  "type": "OBJECT",
  "properties": {
    "pergunta": {"type": "STRING"},
    "resposta": {"type": "STRING"},
    "acao": {"type": "STRING", "enum": ["nenhuma", "timer", "alarme", "lembrete", "cancelar", "volume", "encerrar",
                                         "lista_adicionar", "lista_remover", "lista_trocar", "lista_limpar", "enviar_celular", "mostrar_pagina", "trocar_olhos", "tv", "dormir", "ignorar"]},
    "nivel": {"type": "INTEGER"},
    "lista": {"type": "STRING"},
    "itens": {"type": "ARRAY", "description": "listas: um elemento por item citado; em lista_trocar, so os que saem; sem lista, vazio", "items": {"type": "STRING"}},
    "texto": {"type": "STRING", "description": "enviar_celular: o conteudo; lista_trocar: o que entra no lugar; tv: o app ou a entrada; senao vazio"},
    "segundos": {"type": "INTEGER"},
    "hora": {"type": "STRING"},
    "data": {"type": "STRING"},
    "dias": {"type": "ARRAY", "items": {"type": "STRING", "enum": ["dom", "seg", "ter", "qua", "qui", "sex", "sab"]}},
    "rotulo": {"type": "STRING", "description": "timer/alarme/lembrete/cancelar: o nome; tv: o comando (ligar, desligar, volume, volume_mais, volume_menos, mudo, som, app, entrada, pausar, continuar, canal_mais, canal_menos); senao vazio"},
    "continuar": {"type": "BOOLEAN"}
  },
  "required": ["pergunta", "resposta", "acao", "itens", "texto", "rotulo", "continuar"]
})";

static const char *AUDIO_MARK = "@@AUDIO@@";

bool geminiAsk(const int16_t *pcm, size_t samples, uint32_t rate, const char *context,
               const GeminiTurn *history, size_t historyCount, GeminiReply &reply) {
  reply = GeminiReply();
  if (!geminiConfigured()) { lastError = "configure GEMINI_API_KEY"; return false; }

  // 1. Monta o WAV
  size_t pcmBytes = samples * sizeof(int16_t);
  size_t wavBytes = 44 + pcmBytes;
  uint8_t *wav = (uint8_t *)ps_malloc(wavBytes);
  if (!wav) { lastError = "sem memoria (wav)"; return false; }
  audioWavHeader(wav, pcmBytes, rate);
  memcpy(wav + 44, pcm, pcmBytes);

  // 2. Monta o JSON (histórico + contexto + áudio). O áudio entra no lugar de AUDIO_MARK.
  JsonDocument req;
  req["systemInstruction"]["parts"][0]["text"] = GEMINI_SYSTEM_PROMPT;
  JsonArray contents = req["contents"].to<JsonArray>();
  for (size_t i = 0; i < historyCount; i++) {
    JsonObject u = contents.add<JsonObject>();
    u["role"] = "user";
    u["parts"][0]["text"] = history[i].question;
    JsonObject m = contents.add<JsonObject>();
    m["role"] = "model";
    m["parts"][0]["text"] = history[i].answer;
  }
  JsonObject cur = contents.add<JsonObject>();
  cur["role"] = "user";
  cur["parts"][0]["text"] = context;
  cur["parts"][1]["inlineData"]["mimeType"] = "audio/wav";
  cur["parts"][1]["inlineData"]["data"] = AUDIO_MARK;
  req["generationConfig"]["responseMimeType"] = "application/json";
  deserializeJson(req["generationConfig"]["responseSchema"].to<JsonVariant>(), RESPONSE_SCHEMA);
  String json;
  serializeJson(req, json);
  int mark = json.indexOf(AUDIO_MARK);
  String pre = json.substring(0, mark);
  String postStr = json.substring(mark + strlen(AUDIO_MARK));
  const char *post = postStr.c_str();
  size_t b64Len = 0;
  mbedtls_base64_encode(nullptr, 0, &b64Len, wav, wavBytes);  // tamanho necessário
  size_t bodyCap = pre.length() + b64Len + strlen(post) + 1;
  uint8_t *body = (uint8_t *)ps_malloc(bodyCap);
  if (!body) { free(wav); lastError = "sem memoria (json)"; return false; }
  memcpy(body, pre.c_str(), pre.length());
  size_t written = 0;
  mbedtls_base64_encode(body + pre.length(), b64Len, &written, wav, wavBytes);
  free(wav);
  size_t bodyLen = pre.length() + written;
  memcpy(body + bodyLen, post, strlen(post));
  bodyLen += strlen(post);

  // 3. Envia
  PsBuffer out;
  int code = 0;
  for (int i = 1;; i++) {
    out.len = 0;
    code = postJson(GEMINI_URL(GEMINI_MODEL), body, bodyLen, out);
    if (!worthRetry(code, i)) break;
    Serial.printf("Gemini:      %s; tentativa %d\n", lastError.c_str(), i + 1);
    delay(GEMINI_RETRY_MS * i);
  }
  free(body);
  if (code != 200) return false;

  // 4. Lê o texto da resposta (que é o JSON pedido no RESPONSE_SCHEMA)
  JsonDocument doc;
  if (deserializeJson(doc, (const char *)out.data, out.len)) {
    lastError = "resposta JSON invalida";
    return false;
  }
  String raw;
  for (JsonObject part : doc["candidates"][0]["content"]["parts"].as<JsonArray>()) {
    if (part["thought"] | false) continue;  // ignora "pensamentos" do modelo
    const char *t = part["text"];
    if (t) raw += t;
  }
  JsonDocument r;
  if (!raw.isEmpty() && !deserializeJson(r, raw)) {
    reply.question = r["pergunta"] | "";
    reply.text = r["resposta"] | "";
    reply.action = r["acao"] | "nenhuma";
    reply.seconds = r["segundos"] | 0;
    reply.level = r["nivel"] | 0;
    reply.list = r["lista"] | "";
    for (JsonVariant it : r["itens"].as<JsonArray>()) reply.items.push_back(it.as<String>());
    reply.message = r["texto"] | "";
    reply.time = r["hora"] | "";
    reply.date = r["data"] | "";
    for (JsonVariant d : r["dias"].as<JsonArray>()) {
      static const char *names[] = {"dom", "seg", "ter", "qua", "qui", "sex", "sab"};
      for (int i = 0; i < 7; i++)
        if (d.as<String>() == names[i]) reply.days |= 1 << i;
    }
    reply.label = r["rotulo"] | "";
    reply.followUp = r["continuar"] | false;
  } else {
    reply.text = raw;  // não veio JSON: usa o texto como está
    reply.action = "nenhuma";
  }
  reply.text.replace("*", "");  // remove marcações de markdown que sobrarem
  reply.text.trim();
  if (reply.text.isEmpty() && reply.action != "encerrar" && reply.action != "ignorar") {
    const char *why = doc["promptFeedback"]["blockReason"];
    if (!why) why = doc["candidates"][0]["finishReason"];
    if (!why) why = "?";
    lastError = "resposta vazia (" + String(why) + ")";
    return false;
  }
  return true;
}

// ---------------------------------------------------------------------
//  Voz em streaming: texto -> resposta JSON com áudio em base64.
//  A resposta é lida aos poucos: o base64 é decodificado e o áudio vai
//  para o alto-falante enquanto o resto ainda está chegando.
//  VOICE_IN_PIECES: o Gemini manda vários eventos ("data: {...}"), cada um com
//  um pedaço do áudio (PCM 24 kHz sem cabeçalho); os pedaços são emendados.
// ---------------------------------------------------------------------
class SpeechDecoder {
 public:
  explicit SpeechDecoder(bool pieces = false) : pieces(pieces) {}
  bool gotAudio() const { return samples > 0; }
  bool finished() const { return state == DONE; }
  void feed(const uint8_t *p, size_t n) {
    for (size_t i = 0; i < n && state != DONE; i++) onChar((char)p[i]);
  }
  void end() { flushPcm(); }

 private:
  bool pieces;  // vários pedaços de áudio: depois de um, procura o próximo
  enum { SEARCH, COLON, QUOTE, B64, DONE } state = SEARCH;
  char window[6] = {0};  // últimos caracteres, para achar "data"
  char quad[4];
  int nq = 0;
  // WAV
  enum { RIFF, CHUNK_HDR, FMT, SKIP, PCM } wav = RIFF;
  uint8_t hdr[16];
  size_t nh = 0;
  uint32_t chunkLeft = 0;  // bytes restantes do bloco atual
  uint32_t rate = 24000;
  bool rawPcm = false;
  int16_t out[256];
  size_t nout = 0;
  int lowByte = -1;
  size_t samples = 0;

  void onChar(char c) {
    switch (state) {
      case SEARCH:
        memmove(window, window + 1, 5);
        window[5] = c;
        if (!memcmp(window, "\"data\"", 6)) state = COLON;
        break;
      case COLON: if (c == ':') state = QUOTE; break;
      case QUOTE: if (c == '"') state = B64; break;
      case B64:
        if (c == '"') {  // fim deste pedaço de áudio
          nq = 0;
          memset(window, 0, sizeof(window));
          state = pieces ? SEARCH : DONE;
          flushPcm();
          break;
        }
        if (c == '\\') break;  // "\/" escapado: ignora a barra invertida
        quad[nq++] = c;
        if (nq == 4) { decodeQuad(); nq = 0; }
        break;
      case DONE: break;
    }
  }

  static int b64val(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+' || c == '-') return 62;
    if (c == '/' || c == '_') return 63;
    return -1;  // '=' (preenchimento)
  }

  void decodeQuad() {
    int v[4];
    for (int i = 0; i < 4; i++) v[i] = b64val(quad[i]);
    if (v[0] < 0 || v[1] < 0) return;
    onByte((v[0] << 2) | (v[1] >> 4));
    if (v[2] < 0) return;
    onByte(((v[1] & 15) << 4) | (v[2] >> 2));
    if (v[3] < 0) return;
    onByte(((v[2] & 3) << 6) | v[3]);
  }

  void onByte(uint8_t b) {
    switch (wav) {
      case RIFF:  // "RIFF" <tamanho> "WAVE"
        hdr[nh++] = b;
        if (nh == 12) {
          nh = 0;
          if (!memcmp(hdr, "RIFF", 4) && !memcmp(hdr + 8, "WAVE", 4)) {
            wav = CHUNK_HDR;
          } else {  // sem cabeçalho: PCM puro 24 kHz
            rawPcm = true;
            wav = PCM;
            chunkLeft = 0xFFFFFFFF;
            audioStreamFormat(rate);
            for (int i = 0; i < 12; i++) pcmByte(hdr[i]);
          }
        }
        break;
      case CHUNK_HDR:  // <id de 4 letras> <tamanho>
        hdr[nh++] = b;
        if (nh == 8) {
          nh = 0;
          memcpy(&chunkLeft, hdr + 4, 4);
          if (!memcmp(hdr, "fmt ", 4)) wav = FMT;
          else if (!memcmp(hdr, "data", 4)) {
            if (chunkLeft == 0) chunkLeft = 0xFFFFFFFF;  // tamanho desconhecido
            wav = PCM;
            audioStreamFormat(rate);
          } else wav = SKIP;
          if (wav != PCM && chunkLeft & 1) chunkLeft++;  // blocos têm tamanho par
          if (wav != PCM && chunkLeft == 0) wav = CHUNK_HDR;
        }
        break;
      case FMT:  // taxa de amostragem nos bytes 4..7
        if (nh < sizeof(hdr)) hdr[nh] = b;
        nh++;
        if (--chunkLeft == 0) {
          if (nh >= 8) memcpy(&rate, hdr + 4, 4);
          nh = 0;
          wav = CHUNK_HDR;
        }
        break;
      case SKIP:
        if (--chunkLeft == 0) wav = CHUNK_HDR;
        break;
      case PCM:
        if (chunkLeft == 0) { state = DONE; break; }  // fim dos dados (ignora o resto)
        if (chunkLeft != 0xFFFFFFFF) chunkLeft--;
        pcmByte(b);
        if (chunkLeft == 0) { state = DONE; flushPcm(); }
        break;
    }
  }

  void pcmByte(uint8_t b) {
    if (lowByte < 0) { lowByte = b; return; }
    out[nout++] = (int16_t)(lowByte | (b << 8));
    lowByte = -1;
    if (nout == sizeof(out) / sizeof(out[0])) flushPcm();
  }

  void flushPcm() {
    if (!nout) return;
    audioStreamWrite(out, nout);
    samples += nout;
    nout = 0;
  }
};

// Tira as marcas de tamanho que o servidor põe entre os pedaços da resposta ("chunked")
class Dechunker {
 public:
  explicit Dechunker(bool on) : state(on ? SIZE : RAW) {}
  bool finished() const { return state == END; }
  void feed(const uint8_t *p, size_t n, SpeechDecoder &dec) {
    while (n && state != END) {
      if (state == RAW) { dec.feed(p, n); return; }
      if (state == DATA) {
        size_t k = min(n, left);
        dec.feed(p, k);
        p += k; n -= k; left -= k;
        if (left == 0) state = AFTER;
        continue;
      }
      char c = *p++;
      n--;
      if (state == AFTER) { if (c == '\n') state = SIZE; }  // quebra de linha depois do pedaço
      else if (c == '\n') {
        state = left ? DATA : END;
        ext = false;
      } else if (c == ';') ext = true;  // o que vem depois do ";" não faz parte do tamanho
      else if (!ext && isxdigit((uint8_t)c)) left = left * 16 + (c <= '9' ? c - '0' : (c | 32) - 'a' + 10);
    }
  }

 private:
  enum { RAW, SIZE, DATA, AFTER, END } state;
  size_t left = 0;
  bool ext = false;
};

// Uma tentativa. code: resposta HTTP (200 = chegou; negativo = sem resposta)
static bool speakOnce(const String &text, bool (*keepGoing)(), int &code) {

  JsonDocument req;
  req["contents"][0]["parts"][0]["text"] = text;
  req["generationConfig"]["responseModalities"][0] = "AUDIO";
  req["generationConfig"]["speechConfig"]["voiceConfig"]["prebuiltVoiceConfig"]["voiceName"] = GEMINI_VOICE;
  String body;
  serializeJson(req, body);

  audioStreamBegin();
  code = startPost(VOICE_IN_PIECES ? GEMINI_STREAM_URL(GEMINI_TTS_MODEL) : GEMINI_URL(GEMINI_TTS_MODEL),
                   (const uint8_t *)body.c_str(), body.length());
  if (code != 200) {
    if (code > 0) {
      PsBuffer out;
      http.writeToStream(&out);
      setApiError(code, out);
      http.end();
    }
    return false;
  }

  SpeechDecoder dec(VOICE_IN_PIECES);
  Dechunker chunks(http.getSize() < 0);  // sem tamanho total = resposta em pedaços
  NetworkClient *s = &client;
  static uint8_t buf[2048];
  uint32_t lastData = millis();
  while (!dec.finished() && !chunks.finished()) {
    if (keepGoing && !keepGoing()) { audioStreamStop(); break; }  // interrompido (BOOT)
    int n = s->available();
    if (n > 0) {
      n = s->read(buf, min(n, (int)sizeof(buf)));
      if (n > 0) { chunks.feed(buf, n, dec); lastData = millis(); }
    } else if (!s->connected()) {
      break;
    } else if (millis() - lastData > 10000) {
      break;  // parou de chegar dados
    } else {
      delay(2);
    }
  }
  dec.end();
  audioStreamFinish();
  http.end();
  client.stop();  // sobrou um resto da resposta nela; a próxima pergunta abre outra enquanto você fala
  if (!dec.gotAudio()) {
    audioStreamStop();
    lastError = "audio nao encontrado na resposta";
    return false;
  }
  return true;
}

bool geminiSpeakStream(const String &text, bool (*keepGoing)()) {
  if (!geminiConfigured()) { lastError = "configure GEMINI_API_KEY"; return false; }
  for (int i = 1;; i++) {
    int code = 0;
    if (speakOnce(text, keepGoing, code)) return true;
    if (!worthRetry(code, i) || (keepGoing && !keepGoing())) return false;
    Serial.printf("Gemini:      voz: %s; tentativa %d\n", lastError.c_str(), i + 1);
    delay(GEMINI_RETRY_MS * i);
  }
}
