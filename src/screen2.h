#pragma once
#include <Arduino.h>

// Segunda tela OLED: hora, data e previsão; com timer ligado, a contagem; e o
// compromisso ou lembrete nos últimos EVENT_SHOW_S segundos antes da hora.
// Tem barramento I2C e tarefa próprios: não interfere na tela dos olhos.
// Pode ser ligada ou desligada dos fios com a placa funcionando.
bool screen2Begin();  // false = tela não encontrada (continua procurando)

// Texto em páginas: a pergunta entendida (se houver) e depois a resposta
bool screen2Available();
void screen2Talk(const String &question, const String &answer, const char *title = "Resposta");
void screen2TalkEnd(bool now);  // a conversa acabou: volta ao relógio já, ou depois da última página
uint32_t screen2TalkLeft();     // quanto falta para dar tempo de ler tudo (ms)
void screen2TalkSkip();         // passa para a próxima página

void screen2Ringing(const char *title, const char *label);  // timer ou alarme tocando; "" = parou
void screen2Reminder(const char *label);  // lembrete já avisado, junto da hora; "" = apaga
void screen2Volume(int level);  // mostra a barra de volume (1 a 10) por 3 segundos
