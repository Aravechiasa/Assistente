#pragma once
#include <Arduino.h>

// Áudio: microfone INMP441 (entrada) e amplificador MAX98357A (saída), ambos I2S.

static const size_t AUDIO_CHUNK = 512;  // 32 ms a 16 kHz

bool audioBeginMic();
bool audioBeginSpeaker();

// Lê n amostras de 16 bits do microfone. Retorna quantas foram lidas.
size_t audioReadMic(int16_t *out, size_t n);

void audioPlay(const int16_t *buf, size_t n);

// Volume geral (0.0 a 1.0): voz e bips
void audioSetVolume(float v);

// ---- Voz em streaming: toca enquanto o áudio ainda está chegando ----
// Uma tarefa própria toca o que já chegou; quem baixa só vai acrescentando.
void audioStreamBegin();                             // zera o buffer (antes do download)
void audioStreamFormat(uint32_t rate);               // chegou o formato: começa a tocar após o pré-buffer
size_t audioStreamWrite(const int16_t *s, size_t n);  // acrescenta amostras
void audioStreamFinish();                            // download acabou: toca o resto e para
void audioStreamStop();                              // interrompe já
bool audioStreamBusy();                              // ainda tocando?
// Avisos da tarefa de reprodução: começou a tocar / volume do trecho atual (0..1)
void audioStreamCallbacks(void (*onStart)(), void (*onLevel)(float));

// Muda a taxa do alto-falante (a voz do Gemini vem em 24 kHz; os bips usam SAMPLE_RATE)
bool audioSetSpeakerRate(uint32_t rate);
void audioPlayTone(float freq, int ms);

// Remove o nível DC (offset) do buffer e retorna o RMS.
float audioRemoveDcAndRms(int16_t *buf, size_t n);

// RMS sem alterar o buffer (desconta o nível DC).
float audioRms(const int16_t *buf, size_t n);

struct AudioStats {
  int peakBefore = 0;   // pico antes do ajuste
  size_t clipped = 0;   // amostras saturadas ("estouradas") na gravação
  float gain = 1.0f;    // ganho automático aplicado
};

// Escreve o cabeçalho WAV de 44 bytes (PCM 16 bits mono).
void audioWavHeader(uint8_t *h, size_t pcmBytes, uint32_t rate);

// Prepara a gravação para envio: filtro contínuo de DC + ganho automático.
AudioStats audioPrepareVoice(int16_t *buf, size_t n);
