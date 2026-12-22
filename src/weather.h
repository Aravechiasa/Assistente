#pragma once
#include <Arduino.h>

// Previsão do tempo da cidade configurada (Open-Meteo: gratuito, sem chave).
// O resumo vai junto com cada pergunta, para o Gemini responder com dados reais.

bool weatherUpdate(bool force = false);  // baixa de novo se passou WEATHER_REFRESH_MIN
bool weatherNow(int &degrees, int &rain);  // agora e chance de chuva hoje (%); false = sem dados recentes
bool weatherRainTomorrow(int &rain);       // chance de chuva amanhã (%); false = sem dados recentes
const String &weatherSummary();          // "" se ainda não conseguiu baixar
