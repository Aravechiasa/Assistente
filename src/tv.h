#pragma once
#include <Arduino.h>

// TV LG smart (webOS) pela rede Wi-Fi: liga, desliga, volume, mudo, apps, entradas, pausa e canal.
// A TV é procurada sozinha na rede. Na primeira vez a TV mostra um aviso pedindo permissão:
// aceite pelo controle. A chave recebida fica guardada na placa (namespace "tv").

void tvBegin(void (*onPairing)());  // onPairing: chamada quando a TV mostra o aviso (avise a pessoa)
bool tvPaired();                    // já tem permissão da TV?

// Executa um comando. cmd: ligar, desligar, volume, volume_mais, volume_menos, mudo, som,
// app, entrada, pausar, continuar, canal_mais, canal_menos.
// level: volume (0 a 100) ou quanto subir/descer; arg: nome do app ou da entrada ("HDMI 1").
// Se não der certo, devolve false e o motivo em `why` (em português, para mostrar ou falar).
// Se der certo, `why` pode trazer um aviso (ex.: "A TV já estava ligada.").
bool tvDo(const String &cmd, int level, const String &arg, String &why);
