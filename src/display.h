#pragma once
#include <Arduino.h>

// Display OLED SSD1306. Layout:
//   linha 0     : "Assistente"            [canto direito: hora / status Wi-Fi]
//   linha 16-31 : status grande (ex.: "Ouvindo")
//   linha 40+   : barra ou texto pequeno

bool displayBegin();
bool displayIsOk();

// Texto pequeno no canto superior direito (hora, "sem WiFi"...)
void displaySetCorner(const char *txt);

// Status grande + uma linha pequena opcional no rodapé
void displayStatus(const char *status, const char *footer = nullptr);

// Status grande + barra de progresso (0.0 a 1.0)
void displayProgress(const char *status, float frac);

// Texto longo em páginas de 6 linhas (quebra por palavra; acentos viram letras simples,
// porque a fonte do OLED não tem acentos). Retorna o número de páginas.
int displayTextPages(const char *text);
void displayText(const char *title, const char *text, int page);

// Medidor de nível do microfone (tela de espera)
void displayVu(float rms);

// Usado por eyes.cpp. As telas de texto acima desligam os olhos sozinhas.
class Adafruit_SSD1306;
void displayEyesActive(bool on);
Adafruit_SSD1306 *displayEyesBeginFrame();  // nullptr = olhos desligados; senão, tela limpa e travada
void displayEyesEndFrame();                 // envia ao OLED e destrava

// Converte RMS em dB (mesma escala mostrada no OLED)
float rmsToDb(float rms);

// Tira os acentos (o OLED só tem letras simples): "reunião" -> "reuniao"
String toAscii(const char *s);

// Brilho menor à noite (NIGHT_START_H a NIGHT_END_H)
bool nightNow();
void oledDim(Adafruit_SSD1306 &o, bool on);
