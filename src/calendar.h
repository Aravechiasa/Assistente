#pragma once
#include <Arduino.h>
#include <vector>

// Google Agenda, só leitura, pelo "Endereço secreto no formato iCal" (um link https que
// termina em .ics). O link é colado na página da placa e fica na memória permanente.
// Quem tem esse link lê a agenda inteira: ele nunca é mostrado na página nem no serial.

struct CalEvent {
  int32_t day;      // dia em que começa (dias desde 1970, hora local)
  int32_t sec;      // segundos desde a meia-noite (0 se for o dia inteiro)
  int32_t dur;      // duração em segundos
  bool allDay;
  String title;
  uint32_t uid;     // para trocar uma ocorrência que foi alterada
  bool repeats;
};

void calendarBegin();
bool calendarConfigured();
bool calendarSetUrl(const String &url);      // "" apaga; false = não é um link https .ics
bool calendarUpdate(bool force = false);     // baixa de novo se passou CALENDAR_REFRESH_MIN
const char *calendarStatus();                // "ok", "nao configurada" ou o motivo da falha
const std::vector<CalEvent> &calendarEvents();
bool calendarNext(time_t now, time_t &when, String &title);  // próximo com hora marcada (pode ser chamada de outra tarefa)
bool calendarFirstOn(int32_t dayOffset, String &title, int32_t &sec);  // 1 = amanhã; sec -1 = dia inteiro
String calendarDescribe();                   // texto para o Gemini
String calendarWhen(const CalEvent &e);      // "terca 08/12 14:00 as 15:00"

// Usado pelo download e por testes: recebe o conteúdo do .ics aos poucos
void calendarParseBegin();
void calendarParseFeed(const char *data, size_t n);
bool calendarParseEnd();                     // false = arquivo incompleto (mantém os eventos anteriores)
