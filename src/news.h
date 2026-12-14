#pragma once
#include <Arduino.h>

// Manchetes do dia (feed RSS configurado em NEWS_RSS_URL).
// O resumo vai junto com cada pergunta, para o Gemini responder "quais as notícias?".

bool newsUpdate(bool force = false);  // baixa de novo se passou NEWS_REFRESH_MIN
const String &newsSummary();          // "" se ainda não conseguiu baixar
