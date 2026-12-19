#pragma once
#include <Arduino.h>

// Segunda tela OLED: hora, data e previsão; com timer ligado, a contagem; e o
// compromisso ou lembrete nos últimos EVENT_SHOW_S segundos antes da hora.
// Tem barramento I2C e tarefa próprios: não interfere na tela dos olhos.
// Pode ser ligada ou desligada dos fios com a placa funcionando.
bool screen2Begin();  // false = tela não encontrada (continua procurando)

// Conversa em texto: mostra a pergunta entendida e depois a resposta, em páginas
void screen2Talk(const String &question, const String &answer);
void screen2TalkEnd(bool now);  // a conversa acabou: volta ao relógio já, ou depois da última página

void screen2Volume(int level);  // mostra a barra de volume (1 a 10) por 3 segundos
