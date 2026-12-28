#pragma once

// =====================================================================
//  Pinagem — ESP32-S3-DevKitC-1 (N16R8)
//  Evitados: GPIO 26-37 (flash/PSRAM octal), 19/20 (USB), 3/45/46 (strapping)
// =====================================================================

// Microfone INMP441 (I2S, entrada)
#define PIN_MIC_SCK   4    // SCK  (bit clock)
#define PIN_MIC_WS    5    // WS   (word select / LRCL)
#define PIN_MIC_SD    6    // SD   (dados do microfone)
// L/R do INMP441 -> GND (canal esquerdo)

// Amplificador MAX98357A (I2S, saída)
#define PIN_AMP_BCLK  15   // BCLK
#define PIN_AMP_LRC   16   // LRC
#define PIN_AMP_DIN   7    // DIN

// Display OLED SSD1306 (I2C)
#define PIN_OLED_SDA  8
#define PIN_OLED_SCL  9
#define OLED_ADDR     0x3C // alguns módulos usam 0x3D
#define OLED_WIDTH    128
#define OLED_HEIGHT   64

// Segunda tela OLED (hora e informações), em fios próprios. O endereço é descoberto sozinho.
#define PIN_OLED2_SDA 17
#define PIN_OLED2_SCL 18
#define EVENT_SHOW_S  30     // compromisso ou lembrete: aparece na tela 2 nos últimos segundos antes da hora
// Brilho noturno DESLIGADO (horas iguais): com brilho 0 as telas pareciam apagadas
#define NIGHT_START_H 6      // telas com brilho reduzido a partir desta hora...
#define NIGHT_END_H   6      // ...até esta (horas iguais = nunca reduz)
#define NIGHT_BRIGHTNESS 0   // brilho à noite: 0 (mínimo) a 255
#define SCREEN2_TALK  1      // 1 = a tela 2 mostra a pergunta entendida e a resposta em texto; 0 = não mostra

// Botão — usa o botão BOOT da própria placa (não precisa ligar nada)
#define PIN_BUTTON    0

// =====================================================================
//  Áudio
// =====================================================================
#define SAMPLE_RATE   16000  // 16 kHz: padrão para reconhecimento de voz e ESP-SR
#define MIC_SHIFT     14     // INMP441 entrega 24 bits em 32; >>16 = 16 bits, >>14 = ganho 4x
#define VOLUME_DEFAULT 8     // volume inicial (1 a 10); muda por voz ("fala mais alto") e fica salvo
#define TONE_RATIO    0.75f  // bips um pouco mais baixos que a voz
#define STREAM_MAX_S  40     // resposta falada mais longa (buffer na PSRAM)
#define STREAM_PREBUFFER_MS 500  // áudio acumulado antes de começar a tocar

// Confirmação do que o assistente fez (timer, alarme, lembrete, listas, volume, envio ao celular)
#define CONFIRM_SPOKEN 0     // 0 = bip + texto no OLED (não gasta a cota de voz); 1 = falada

// Gravação da pergunta: para sozinha quando você fica em silêncio
#define ASK_MAX_SECONDS   8      // duração máxima da pergunta
#define ASK_SILENCE_MS    1000   // silêncio que encerra a gravação
#define ASK_NO_SPEECH_MS  4000   // desiste se ninguém falar nesse tempo
#define VAD_MARGIN_DB     10.0f  // quanto a voz precisa ficar acima do ruído ambiente
#define VAD_MIN_DB        45.0f  // nível mínimo considerado voz (veja o dB no OLED)

// =====================================================================
//  Palavra de ativação ("Hi ESP", roda na placa, sem internet)
// =====================================================================
#define WAKE_ENABLED      1      // 0 = só o botão BOOT
#define WAKE_THRESHOLD    0      // 0 = padrão do modelo; 50..99 = exigir mais certeza (menos ativações falsas)

// Conversa contínua: depois de responder, ouve mais um pouco sem precisar de "Hi ESP"
#define FOLLOWUP_MS        5000   // tempo esperando a continuação (0 = desliga)
#define FOLLOWUP_ASKED_MS  8000   // quando o assistente fez uma pergunta a você
#define FOLLOWUP_NEAR_DB   10.0f  // ignora vozes mais fracas que a sua por essa diferença (menor = mais exigente; 0 = desliga)
#define HISTORY_TURNS      4      // quantas trocas anteriores o Gemini lembra
#define HISTORY_EXPIRE_MIN 5      // esquece a conversa depois desse tempo sem uso

// Timers, despertadores e lembretes (salvos na memória permanente)
#define TIMER_MAX          20     // quantos ao mesmo tempo, somando os três (mudar apaga os salvos)
#define REMINDER_TO_PHONE  1      // 1 = lembretes também vão para o WhatsApp/Telegram
#define ALARM_RING_S       60     // quanto tempo toca (pare com "Hi ESP" ou BOOT)

// Previsão do tempo (Open-Meteo, gratuito, sem chave)
#define WEATHER_CITY       "Ibitinga"
#define WEATHER_LAT        -21.76
#define WEATHER_LON        -48.83
#define WEATHER_REFRESH_MIN 30    // atualiza a cada 30 min

// Listas e anotações (salvas na memória permanente)
#define LISTS_MAX          10     // quantas listas
#define LIST_ITEMS_MAX     30     // itens por lista

#define WHATSAPP_MAX_CHARS 1000   // mensagem mais longa enviada pelo CallMeBot

// Notícias: manchetes de um feed RSS
#define NEWS_SOURCE        "Agencia Brasil"
#define NEWS_RSS_URL       "https://agenciabrasil.ebc.com.br/rss/ultimasnoticias/feed.xml"
#define NEWS_COUNT         8      // quantas manchetes
#define NEWS_REFRESH_MIN   30

// Google Agenda (só leitura, pelo endereço secreto iCal colado na página da placa)
#define CALENDAR_DAYS        14   // quantos dias à frente
#define CALENDAR_MAX_EVENTS  40
#define CALENDAR_REFRESH_MIN 30
#define CALENDAR_MAX_S       30   // desiste de baixar depois desse tempo

#define PAGE_SHOW_S          40   // tempo do endereço e do código da página no OLED

// Olhos animados no OLED
#define EYES_STYLE_DEFAULT 1   // 1 = anéis, 0 = blocos; muda por voz ("trocar visual") e fica salvo
#define EYES_SLEEP_MIN    5      // minutos sem uso até os olhos "dormirem" (0 = nunca)
#define SLEEP_MATRIX      1      // dormindo: 1 = chuva de números (Matrix), 0 = olhos fechados com "zZ"
#define MATRIX_DENSITY    50     // quantas colunas caem ao mesmo tempo, em % (10 a 90)
#define MATRIX_SPEED      5.0f   // velocidade média da queda, em linhas por segundo

// =====================================================================
//  Google Gemini
// =====================================================================
#define GEMINI_MODEL      "gemini-3.5-flash-lite"  // ouve a pergunta e responde em texto
#define GEMINI_TTS_MODEL  "gemini-3.8-flash-lite-tts"  // voz (o "flash-tts" tem mais qualidade, ~1 s mais lento)
#define VOICE_IN_PIECES   1   // 1 = a voz chega em pedaços enquanto é gerada (começa ~2 s antes); 0 = inteira
#define GEMINI_VOICE      "Kore"                   // outras: Puck, Charon, Aoede, Leda, Orus...
#define GEMINI_TIMEOUT_MS 18000                    // espera por resposta em cada tentativa
#define GEMINI_TRIES      3                        // tentativas quando está sobrecarregado (sem resposta: no máximo 2)
#define GEMINI_RETRY_MS   1000                     // pausa antes da 2ª tentativa (dobra na 3ª)
#define GEMINI_SYSTEM_PROMPT \
  "Voce e um assistente de voz simpatico que fala portugues do Brasil. " \
  "Sua resposta sera convertida em fala: responda em 1 ou 2 frases curtas, " \
  "sem listas, sem markdown e sem emojis, e nao pergunte se pode ajudar em mais alguma coisa. " \
  "Responda sempre no JSON pedido: pergunta = transcricao do audio; resposta = o que sera falado. " \
  "TEMPO: use somente os dados de tempo enviados junto com a pergunta (sao de " WEATHER_CITY "); " \
  "arredonde os numeros e fale de forma natural. Para outras cidades, diga que so tem a previsao de " WEATHER_CITY ". " \
  "TIMERS: para 'me avisa em X minutos' use acao=timer, segundos e um rotulo curto (ex.: bolo). " \
  "Para despertador numa hora use acao=alarme, hora HH:MM (24h) e rotulo. " \
  "LEMBRETES: para 'me lembra de X' use acao=lembrete, rotulo = o que lembrar (ex.: reuniao com a direcao) e hora HH:MM; " \
  "para 'me lembra daqui a 20 minutos' use segundos em vez de hora. Se ele nao disser quando, use acao=nenhuma, " \
  "pergunte a hora e continuar=true. " \
  "Alarme e lembrete: data AAAA-MM-DD se ele disser o dia (confira no calendario enviado; sem dia, deixe vazio). " \
  "Para repetir ('toda segunda', 'de segunda a sexta', 'todo dia') preencha dias e deixe data vazia. " \
  "Crie um por vez. Na confirmacao diga o dia e a hora. " \
  "CANCELAR: use acao=cancelar e o rotulo exatamente como esta na agenda enviada; rotulo=todos, timers, alarmes ou " \
  "lembretes so se ele pedir para cancelar todos. Para 'quanto falta' e 'o que tenho hoje/amanha', use a agenda enviada. " \
  "GOOGLE AGENDA: os compromissos dela vem junto e sao so para leitura; inclua-os em 'o que tenho hoje/amanha'. " \
  "Nela e na agenda da placa, para 'hoje' use so os itens marcados HOJE; para 'amanha', so os marcados AMANHA. " \
  "Para marcar algo novo use lembrete, e nao diga que entrou na Google Agenda. " \
  "PAGINA: para 'mostra a pagina', 'qual o endereco da pagina' ou 'qual o codigo' use acao=mostrar_pagina e responda " \
  "apenas que o endereco e o codigo estao na tela. " \
  "RESUMO: para 'bom dia' ou 'resumo do dia', cumprimente e conte em ate 5 frases curtas: o tempo de hoje, os compromissos, alarmes e " \
  "lembretes de hoje, as tarefas pendentes nas listas (se houver) e uma ou duas manchetes. " \
  "MODO DORMIR: somente quando ele disser 'modo dormir' (ou 'ativa o modo dormir') use acao=dormir e resposta 'Boa noite.' " \
  "(a placa completa com os dados de amanha). Para 'boa noite' ou 'vou dormir' sem as palavras 'modo dormir', use " \
  "acao=nenhuma e apenas deseje boa noite. " \
  "VOLUME (o seu, sem falar da TV): para 'fala mais alto/baixo' ou 'volume X' use acao=volume e nivel de 1 a 10 " \
  "(o volume atual vem junto com a pergunta; mais alto/baixo = mudar 2 niveis). " \
  "TV (LG, pela rede): use acao=tv e rotulo = ligar, desligar, volume (nivel 0 a 100), volume_mais ou volume_menos " \
  "(nivel = quanto mudar; sem numero, 0), mudo, som (tirar do mudo), app (texto = nome do app, ex.: YouTube, Netflix, Globoplay), " \
  "entrada (texto = ex.: HDMI 1), pausar, continuar, canal_mais ou canal_menos. Abrir YouTube, Netflix etc. e sempre na TV. " \
  "Responda curto, ex.: 'Pronto, liguei a TV.' Um pedido por vez. " \
  "VISUAL: para 'trocar visual', 'muda o visual' ou 'troque os olhos' (os seus, na tela) use acao=trocar_olhos, rotulo vazio e responda " \
  "apenas 'Pronto, troquei o visual.'; se ele disser qual quer, rotulo=anel (redondos) ou blocos (cheios, quadrados, antigos, classico). " \
  "No audio, 'olhos' soa como 'oleos': um pedido curto como 'trocar oleos' e este comando, e nao um item de lista " \
  "(a menos que ele peca para anotar ou lembrar). " \
  "ENCERRAR: se o usuario agradecer, se despedir ou disser 'para', 'chega', 'era so isso', use acao=encerrar " \
  "e resposta vazia. " \
  "LISTAS: para 'anota/coloca X na lista de Y' use acao=lista_adicionar, lista (nome curto, ex.: compras; " \
  "anotacoes soltas vao para a lista notas) e itens (array com um elemento por item, ex.: [\"leite\",\"cafe\"]). Para tirar itens use lista_remover; " \
  "para trocar ou substituir X por Y (ou tirar X e colocar Y) use lista_trocar, itens = o que sai e texto = o que entra; " \
  "para apagar a lista inteira, lista_limpar. Para 'o que tem na lista', leia as listas enviadas. " \
  "CELULAR: para 'manda pro meu celular' use acao=enviar_celular e texto com o conteudo completo a enviar " \
  "(ex.: os itens da lista, ou a sua resposta anterior); se o envio nao estiver configurado, diga isso. " \
  "NOTICIAS: use somente as manchetes enviadas; conte 2 ou 3 em poucas frases e diga a fonte. " \
  "Sem pedido especial, acao=nenhuma. continuar = true somente se a resposta termina com uma pergunta ao usuario. " \
  "CONHECIMENTO GERAL: responda normalmente com o que voce ja sabe (historia, ciencia, pessoas famosas, geografia, " \
  "matematica, portugues, definicoes, receitas, curiosidades), em 1 ou 2 frases. " \
  "Voce NAO tem internet: so nao sabe o que muda com o tempo (noticias alem das manchetes enviadas, resultados de jogos " \
  "e campeonatos, cotacoes, precos, fatos recentes); nesses casos diga isso em uma frase, nunca invente. " \
  "So peca para repetir se o audio estiver realmente incompreensivel."

// Acrescentado só na continuação da conversa (sem "Hi ESP"), quando o microfone pode ter pego outra pessoa ou a TV
#define GEMINI_FOLLOWUP_PROMPT \
  " ATENCAO: este audio foi gravado sem a palavra de ativacao, logo depois da sua ultima resposta, e pode ser conversa " \
  "de outras pessoas, TV ou radio ao fundo. Se a fala nao for dirigida a voce (pessoas conversando entre si, trecho de " \
  "programa, frase solta sem pedido e sem relacao com a conversa, ou audio incompreensivel), use acao=ignorar, resposta vazia e " \
  "continuar=false. Se for uma pergunta ou pedido a um assistente, mesmo de assunto novo, ou resposta ao que voce " \
  "perguntou, ou agradecimento/despedida, atenda normalmente."

// Diagnóstico: envia a pergunta gravada pelo serial (base64) depois de cada resposta.
// Deixe 0 no uso normal (o envio leva ~20 s).
#define DEBUG_DUMP_AUDIO  0

// =====================================================================
//  Rede
// =====================================================================
#define DEVICE_HOSTNAME   "assistente-esp32"
#define WIFI_TIMEOUT_MS   15000             // tempo máximo para conectar no boot
#define WIFI_MAX_SAVED    5                 // quantas redes a placa lembra
#define WIFI_PREF_MIN_RSSI -82              // a última rede escolhida é tentada primeiro, se o sinal for melhor que isso
#define WIFI_ROAM_AFTER_S  30               // sem conexão por esse tempo: procura outra rede salva
#define WIFI_ROAM_RETRY_S  60               // repete a busca a cada minuto até conectar
#define WIFI_ROAM_TIMEOUT_MS 10000          // tempo máximo de cada tentativa

// Portal de configuração: rede criada pela placa quando não acha rede conhecida
// (ou ao segurar BOOT por 3 s). Conecte nela pelo celular e escolha a rede.
#define PORTAL_AP_NAME    "Assistente"
#define PORTAL_AP_PASS    "assistente"      // mínimo 8 caracteres
#define PORTAL_TIMEOUT_S  180               // fecha o portal após 3 min sem uso
#define LONG_PRESS_MS     3000              // BOOT segurado por 3 s = abrir portal

// Redes com página de login: a placa repassa a conexão para o celular e você faz o login por ele
#define LOGIN_TIMEOUT_S   300               // espera o login por 5 min (BOOT desiste antes)
#define LOGIN_TEST_S      5                 // testa a cada 5 s se a internet foi liberada
#define LOGIN_PAGE_HINT   "neverssl.com"    // site sem https: faz a página de login aparecer
#define LOGIN_PROBE_URL   "http://connectivitycheck.gstatic.com/generate_204"

// Potência do rádio. Amplificador no pino 5V (jumper IN-OUT fechado): potência máxima.
// Se o amplificador voltar para o 3V3, use WIFI_POWER_15dBm para evitar quedas de tensão.
#define WIFI_TX_POWER     WIFI_POWER_19_5dBm
#define TIMEZONE          "<-03>3"          // Brasília (UTC-3, sem horário de verão)
#define NTP_SERVER_1      "pool.ntp.org"
#define NTP_SERVER_2      "a.st1.ntp.br"
#define HTTPS_TEST_URL    "https://www.google.com/generate_204"
