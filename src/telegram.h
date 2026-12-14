#pragma once
#include <Arduino.h>

// Envia mensagens para o seu celular por um bot do Telegram (gratuito).
// Configure TELEGRAM_BOT_TOKEN no secrets.h. Na primeira vez, mande qualquer
// mensagem para o bot no Telegram: a placa descobre a sua conversa e guarda.

bool telegramConfigured();
bool telegramSend(const String &text);
const char *telegramLastError();
