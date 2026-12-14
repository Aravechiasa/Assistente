#pragma once
#include <Arduino.h>

// Página da placa para o celular ou computador na mesma rede: listas, avisos, Google Agenda
// e volume. O acesso pede um código de 6 números que só aparece no OLED.
// Tudo roda dentro do loop (webLoop), então não disputa dados com o assistente.

struct WebHooks {
  int (*getVolume)();
  void (*setVolume)(int level);
};

void webBegin(const WebHooks &hooks);  // lê/cria o código de acesso
void webStart();                       // liga o servidor (pode chamar de novo sem problema)
void webStop();                        // desliga (o portal de Wi-Fi usa a mesma porta)
void webLoop();
const char *webCode();
// Novidades desde a última chamada: alguém abriu a página sem estar liberado (mostre o
// código no OLED) ou acabou de entrar (o código pode sair da tela)
enum WebEvent { WEB_NOTHING, WEB_NEEDS_CODE, WEB_LOGGED_IN };
WebEvent webTakeEvent();
