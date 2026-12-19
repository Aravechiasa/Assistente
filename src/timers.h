#pragma once
#include <Arduino.h>

// Timers ("me avisa em 10 minutos"), despertadores ("me acorda às 6h30, de segunda a
// sexta") e lembretes ("me lembra quinta às 14h da reunião").
// Contados pela própria placa: depois de criados, não precisam de internet.
// Ficam na memória permanente: sobrevivem a desligar e reiniciar. O que venceu com a
// placa desligada é avisado quando ela liga e acerta a hora.

enum TimerKind : uint8_t { KIND_TIMER, KIND_ALARM, KIND_REMINDER };
enum TimerResult { TIMER_OK, TIMER_FULL, TIMER_NO_CLOCK, TIMER_BAD_TIME, TIMER_PAST };

struct TimerEvent {
  TimerKind kind;
  char label[64];
  time_t when;  // quando devia tocar (0 = não se sabe)
  bool late;    // venceu com a placa desligada
};

void timersBegin();  // lê o que estava salvo

// Daqui a tantos segundos
TimerResult timersAddIn(TimerKind kind, uint32_t seconds, const char *label);
// Hora marcada. date: "AAAA-MM-DD" ou vazio (próxima vez que der essa hora).
// days: dias da semana em que repete (bit 0 = domingo ... bit 6 = sábado; 0 = uma vez só).
TimerResult timersAddAt(TimerKind kind, const char *date, const char *hhmm, uint8_t days, const char *label);

// Retorna quantos cancelou. label: nome; ou "todos", "timers", "alarmes", "lembretes".
// Vazio só cancela se houver um único; com vários retorna -1 (precisa dizer qual).
int timersCancel(const char *label);

// Para a página da placa: o que está na posição i (0 a TIMER_MAX-1); false = vazia
struct TimerInfo {
  TimerKind kind;
  char label[64];
  time_t when;
  uint8_t days;
};
bool timersGet(int i, TimerInfo &info);
bool timersRemove(int i, const char *label);  // só remove se ainda for o aviso com esse nome

String timersDescribe();                     // texto para o Gemini
bool timersNext(TimerKind kind, char *label, size_t len, int32_t &left);  // o que vence primeiro (segundos)
bool timersShort(char *buf, size_t len);     // texto curto para o OLED (o próximo, se estiver perto)
bool timersTakeExpired(TimerEvent &ev);      // se algum venceu: entrega e remove (ou marca a próxima repetição)
