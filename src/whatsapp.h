#pragma once
#include <Arduino.h>

// Envia mensagens para o seu WhatsApp pelo CallMeBot (serviço gratuito, não oficial, só uso pessoal).
// Configure CALLMEBOT_PHONE e CALLMEBOT_APIKEY no secrets.h (veja o README).
// As mensagens passam pelos servidores do CallMeBot: não envie dados pessoais sensíveis.

bool whatsappConfigured();
bool whatsappSend(const String &text);
const char *whatsappLastError();
