#pragma once
#include <Arduino.h>
#include <vector>

// Google Gemini (API REST, HTTPS com certificado verificado).
//  - geminiAsk:   envia a pergunta gravada (áudio) e recebe a resposta em texto
//  - geminiSpeakStream: transforma o texto em voz, tocando enquanto baixa

bool geminiConfigured();          // GEMINI_API_KEY definida no secrets.h?
const char *geminiLastError();    // descrição do último erro, em português

// Abre a conexão em segundo plano; chame quando a pessoa começa a falar (não bloqueia).
void geminiPrepare();
// Fecha a conexão quando a conversa acaba (libera memória).
void geminiRelease();

// Uma troca anterior da conversa (para perguntas de continuação)
struct GeminiTurn {
  String question, answer;
};

// Resposta estruturada (o Gemini responde em JSON)
struct GeminiReply {
  String question;        // transcrição da pergunta
  String text;            // resposta a ser falada
  String action;          // "nenhuma", "timer", "alarme", "lembrete", "cancelar", "volume", "encerrar",
                          // "lista_adicionar", "lista_remover", "lista_trocar", "lista_limpar", "enviar_celular", "mostrar_pagina", "trocar_olhos", "tv" ou
                          // "ignorar" (continuação: a fala não era para o assistente)
  int seconds = 0;        // timer (ou lembrete "daqui a..."): duração
  int level = 0;          // volume: novo nível (1 a 10); tv: volume ou quanto mudar
  String list;            // listas: nome da lista
  std::vector<String> items;  // listas: itens
  String message;         // enviar_celular: texto a enviar; lista_trocar: o que entra no lugar; tv: app ou entrada
  String time;            // alarme/lembrete: "HH:MM"
  String date;            // alarme/lembrete: "AAAA-MM-DD" (vazio = próxima vez que der a hora)
  uint8_t days = 0;       // alarme/lembrete: dias em que repete (bit 0 = domingo; 0 = não repete)
  String label;           // timer/alarme/lembrete/cancelar: nome (ex.: "bolo"); tv: o comando (ligar, desligar...)
  bool followUp = false;  // a resposta terminou com uma pergunta ao usuário
};

// pcm: amostras de 16 bits mono em `rate` Hz. context: texto extra (data, hora, tempo, timers).
// history: trocas anteriores (mais antiga primeiro).
bool geminiAsk(const int16_t *pcm, size_t samples, uint32_t rate, const char *context,
               const GeminiTurn *history, size_t historyCount, GeminiReply &reply);

// Fala o texto: baixa a voz e já vai tocando enquanto chega (audioStream*).
// keepGoing é chamada durante o download; se retornar false, interrompe.
// Retorna false se nenhum áudio chegou (aí geminiLastError() diz o motivo).
// Ao retornar true, o áudio pode ainda estar tocando: veja audioStreamBusy().
bool geminiSpeakStream(const String &text, bool (*keepGoing)());
