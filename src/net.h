#pragma once
#include <Arduino.h>

// Rede: Wi-Fi com redes salvas + portal de configuração, hora (NTP) e HTTPS.
//
// Como a placa escolhe a rede:
//  1. Procura, entre as redes salvas (até WIFI_MAX_SAVED), a que estiver disponível.
//  2. Se nenhuma estiver por perto, abre o portal: cria a rede PORTAL_AP_NAME,
//     você conecta pelo celular, escolhe a rede e digita a senha.
//     Se uma rede conecta mas não tem internet (página de login de escola/hotel),
//     a placa repassa a conexão para o celular, e você faz o login por ele.
//  3. A rede escolhida fica salva na memória (não precisa recompilar).

// Conecta (redes salvas ou portal). Retorna true se conectou.
bool netBegin(uint32_t timeoutMs);

// Chame sempre no loop: se ficar sem conexão, procura de novo as redes salvas
// e entra na que estiver visível (bloqueia alguns segundos durante a busca).
// Retorna true quando acabou de conectar numa rede.
bool netMaintain();

// Abre o portal de configuração (bloqueia até configurar ou dar timeout).
// Se a rede escolhida não tiver internet, oferece o login pelo celular.
bool netOpenPortal();

bool netConnected();
String netIp();
String netSsid();
int netRssi();
int netSavedCount();

// Explica em português o estado da conexão (para o serial/OLED)
const char *netStatusText();

// Hora local "HH:MM". Retorna false se o NTP ainda não sincronizou.
bool netTime(char *buf, size_t len);

// Data e hora por extenso: "sabado, 05/12/2026, 14:50"
bool netDateTime(char *buf, size_t len);

// Faz um GET HTTPS e retorna o código HTTP (ou negativo em caso de erro).
int netTestHttps(const char *url);
