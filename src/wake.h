#pragma once
#include <Arduino.h>

// Palavra de ativação ("Hi ESP") com o esp-sr da Espressif (roda na própria placa,
// sem internet). O modelo fica na partição "model" (models/srmodels.bin).
//
// Uso: no loop, leia wakeChunkSize() amostras do microfone e chame wakeFeed().
// Quando wakeDetected() retornar true, a palavra foi ouvida.

bool wakeBegin();            // carrega o modelo; false se não houver modelo gravado
bool wakeReady();
const char *wakeName();      // nome do modelo carregado (ex.: "wn9_hiesp")
size_t wakeChunkSize();      // amostras por chamada de wakeFeed()
void wakeFeed(const int16_t *samples);
bool wakeDetected();         // true uma vez por detecção
void wakeReset();            // descarta o áudio acumulado (chamar depois de responder)
