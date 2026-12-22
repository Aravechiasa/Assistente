#pragma once
#include <Arduino.h>

// Olhos animados no OLED. A animação roda numa tarefa própria (~20 quadros/s),
// então continua viva enquanto o Gemini responde ou a voz toca.
// Qualquer tela de texto (displayStatus, displayText...) pausa os olhos;
// eyesSet() os traz de volta.

enum EyesMood {
  EYES_IDLE,    // pisca e olha em volta; depois de EYES_SLEEP_MIN sem uso dorme (chuva de números)
  EYES_WAKE,    // arregalados ("Hi ESP" detectado)
  EYES_LISTEN,  // atentos, com ondas que seguem a voz (eyesLevel)
  EYES_THINK,   // olham para cima, pontinhos girando
  EYES_TALK,    // felizes, pulando com o volume da voz (eyesLevel)
  EYES_SAD,     // erro / não entendeu
  EYES_ALARM,   // timer tocando: arregalados e tremendo
};

enum EyesStyle { EYES_BLOCKS, EYES_RINGS };

void eyesBegin();
void eyesSetStyle(EyesStyle style);
EyesStyle eyesStyle();
void eyesSet(EyesMood mood);
void eyesLevel(float level);  // 0..1: microfone (EYES_LISTEN) ou voz tocando (EYES_TALK)
void eyesSleepNow();  // dorme já (chuva de números), sem esperar EYES_SLEEP_MIN
void eyesNote(const char *txt);  // textinho no canto inferior (ex.: "sem WiFi"); "" apaga
