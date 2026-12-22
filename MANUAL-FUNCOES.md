# Manual de Funções do Assistente (ESP32-S3)

> **Versão:** 3 — 22/12/2026
> Este manual explica **como o programa é feito por dentro**: cada função do código, o que ela faz e em que arquivo está.
> Para aprender a **usar** o assistente, veja o [Manual geral](MANUAL.md). Para a montagem, veja o [README](README.md).

## Sumário

1. [Como ler este manual](#1-como-ler-este-manual)
2. [O caminho de uma pergunta](#2-o-caminho-de-uma-pergunta)
3. [Do comando de voz à função](#3-do-comando-de-voz-à-função)
4. [Programa principal: `main.cpp`](#4-programa-principal-maincpp)
5. [Som: `audio.cpp`](#5-som-audiocpp)
6. [Palavra de ativação: `wake.cpp`](#6-palavra-de-ativação-wakecpp)
7. [Inteligência e voz: `gemini.cpp`](#7-inteligência-e-voz-geminicpp)
8. [Tela 1: `display.cpp`](#8-tela-1-displaycpp)
9. [Olhos e chuva Matrix: `eyes.cpp`](#9-olhos-e-chuva-matrix-eyescpp)
10. [Tela 2: `screen2.cpp`](#10-tela-2-screen2cpp)
11. [Timers, alarmes e lembretes: `timers.cpp`](#11-timers-alarmes-e-lembretes-timerscpp)
12. [Listas: `lists.cpp`](#12-listas-listscpp)
13. [Google Agenda: `calendar.cpp`](#13-google-agenda-calendarcpp)
14. [Previsão do tempo: `weather.cpp`](#14-previsão-do-tempo-weathercpp)
15. [Notícias: `news.cpp`](#15-notícias-newscpp)
16. [Envio ao celular: `whatsapp.cpp` e `telegram.cpp`](#16-envio-ao-celular-whatsappcpp-e-telegramcpp)
17. [TV LG: `tv.cpp`](#17-tv-lg-tvcpp)
18. [Wi-Fi, internet e hora: `net.cpp`](#18-wi-fi-internet-e-hora-netcpp)
19. [Página do celular: `web.cpp` e `web_page.h`](#19-página-do-celular-webcpp-e-web_pageh)
20. [O que roda ao mesmo tempo](#20-o-que-roda-ao-mesmo-tempo)
21. [O que fica gravado na placa](#21-o-que-fica-gravado-na-placa)
22. [Funções sem uso no momento](#22-funções-sem-uso-no-momento)
23. [Onde mexer para mudar cada coisa](#23-onde-mexer-para-mudar-cada-coisa)
24. [Histórico](#24-histórico)

---

## 1. Como ler este manual

- **Função** é um pedaço do programa com nome próprio, que faz uma tarefa. Exemplo: `setVolume` muda o volume.
- **Uso geral** quer dizer que outros arquivos podem chamar a função. **Uso interno**, que só o próprio arquivo a usa.
- Os parênteses, quando aparecem, mostram o que a função recebe. Exemplo: `setVolume(nível, salvar)`.
- Os ajustes em letras maiúsculas, como `ASK_SILENCE_MS`, ficam em `include/config.h`.
- Os arquivos com final `.cpp` têm o código; os de mesmo nome com final `.h` são a lista do que os outros podem usar.

---

## 2. O caminho de uma pergunta

| Passo | O que acontece | Funções |
|---|---|---|
| 1 | O microfone é lido o tempo todo, à espera de "Hi ESP" | `loop`, `audioReadMic`, `wakeFeed`, `wakeDetected` |
| 2 | Os olhos arregalam e a conversa começa | `eyesSet`, `askAssistant`, `askOnce` |
| 3 | A conexão com o Gemini já vai abrindo enquanto você fala | `geminiPrepare` |
| 4 | Sua pergunta é gravada até você fazer silêncio | `recordQuestion`, `audioRms`, `rmsToDb` |
| 5 | O som é limpo e o volume dele, ajustado | `audioPrepareVoice` |
| 6 | Vão junto a hora, o tempo, as notícias, a agenda e as listas | `netDateTime`, `weatherSummary`, `newsSummary`, `timersDescribe`, `calendarDescribe`, `listsDescribe` |
| 7 | O Gemini devolve a pergunta entendida, a resposta e a ação | `geminiAsk` |
| 8 | A placa executa a ação, se houver | `applyAction` |
| 9 | A pergunta e a resposta aparecem na tela 2 | `screen2Talk` |
| 10 | A resposta é falada, ou a ação é confirmada com bip e texto | `speak` e `geminiSpeakStream`, ou `confirmAction` |
| 11 | O assistente espera alguns segundos por uma continuação | `askOnce`, de novo |
| 12 | Tudo volta ao repouso | `screen2TalkEnd`, `geminiRelease`, `afterTalk` |

---

## 3. Do comando de voz à função

O Gemini escolhe uma **ação** da lista abaixo, e `applyAction` chama a função correspondente.

| Você diz (exemplo) | Ação | Função que executa |
|---|---|---|
| "Que horas são?", "Vai chover?", "Quem foi Tiradentes?" | `nenhuma` | Só responde: `speak` |
| "Timer de 10 minutos para o bolo" | `timer` | `timersAddIn` |
| "Me acorda às 6 todo dia" | `alarme` | `timersAddAt` |
| "Me lembre da reunião amanhã às 14 h" | `lembrete` | `timersAddAt`; `timersAddIn` se for "daqui a…" |
| "Cancela o timer do bolo" | `cancelar` | `timersCancel` |
| "Fala mais alto", "Volume 5" | `volume` | `setVolume` |
| "Coloca leite e pão na lista de compras" | `lista_adicionar` | `listsAdd` |
| "Tira o leite da lista" | `lista_remover` | `listsRemove` |
| "Troca leite por café na lista" | `lista_trocar` | `listsRemove` e depois `listsAdd` |
| "Apaga a lista de compras" | `lista_limpar` | `listsClear` |
| "Manda isso para o meu celular" | `enviar_celular` | `phoneSend` → `whatsappSend` ou `telegramSend` |
| "Mostra o endereço da página" | `mostrar_pagina` | `showPage` |
| "Trocar visual", "Troque os olhos" | `trocar_olhos` | `eyesSetStyle`; `asksNewEyes` reforça o entendimento |
| "Obrigado", "Tchau" | `encerrar` | Encerra a conversa em `askOnce`, sem gastar voz |
| "Liga a TV", "Abre o YouTube", "Volume da TV em 15" | `tv` | `tvDo` |
| "Modo dormir" | `dormir` | `sleepText`, `tvDo`, `eyesSleepNow` (só com as palavras "modo dormir") |
| Conversa de outra pessoa ou TV na continuação | `ignorar` | `askOnce` volta a esperar "Hi ESP", sem falar |

**Sem ser por voz**

| O que você faz | Função |
|---|---|
| Toque curto no BOOT | `askAssistant` |
| Segurar o BOOT por 3 s | `openPortal` |
| BOOT ou "Hi ESP" com o timer tocando | `stopRinging` |
| BOOT durante a fala | `speak` para o som e encerra a conversa |
| "Hi ESP" durante a fala | `speak` para o som e abre uma pergunta nova |

---

## 4. Programa principal: `main.cpp`

Junta todas as partes. Todas as funções são de uso interno.

**Ligar e repetir**

| Função | O que faz |
|---|---|
| `setup` | Roda uma vez ao ligar: telas, microfone, alto-falante, memória, ativação, rede |
| `loop` | Repete sem parar: escuta "Hi ESP", confere timers, página, Wi-Fi, atualizações e o BOOT |

**Conversa**

| Função | O que faz |
|---|---|
| `askAssistant` | Conversa completa: a primeira pergunta e as continuações |
| `askOnce` | Uma pergunta e a resposta dela; diz se a conversa continua ou acaba |
| `recordQuestion` | Grava a pergunta, para no silêncio e ignora vozes ao fundo |
| `rememberTurn` | Guarda a pergunta e a resposta recentes, para entender "e amanhã?" |
| `calendarText` | Lista as datas dos próximos 14 dias, para o Gemini não errar a conta |
| `afterTalk` | Depois da conversa, volta aos olhos ou mostra o endereço da página |

**Ações e respostas**

| Função | O que faz |
|---|---|
| `applyAction` | Executa a ação pedida; se não der certo, troca a resposta pelo motivo |
| `onTvPairing` | A TV pediu permissão: avisa na tela 2 para aceitar pelo controle |
| `sleepText` | Modo dormir: monta "Boa noite…" com o alarme, o compromisso e a chuva de amanhã |
| `spokenTime` | Escreve a hora para falar: "às 6 e meia", "às 14 horas" |
| `confirmAction` | Confirma com som e texto: som subindo = feito; descendo = não deu certo |
| `asksNewEyes` | Reconhece "trocar visual" ou "trocar olhos", mesmo ouvido como "trocar óleos" |
| `splitItems` | Separa "leite, café e pão" em três itens |
| `timerProblem` | Escreve por que o timer, alarme ou lembrete não foi criado |
| `speak` | Fala a resposta e, enquanto fala, escuta "Hi ESP" e o BOOT; sem voz, mostra texto |
| `onVoiceStart` | Chamada no primeiro som da voz: muda os olhos para "falando" |
| `showTextReply` | Mostra a resposta em texto pelo tempo de leitura |
| `setVolume` | Muda o volume (1 a 10), salva e mostra a barra na tela 2 |
| `showError` | Olhos tristes, som de erro e o motivo na tela |
| `sadTone` | Os dois sons descendo |

**Avisos na hora certa**

| Função | O que faz |
|---|---|
| `serviceTimers` | Confere se algo venceu e toca os bipes por até `ALARM_RING_S` segundos |
| `stopRinging` | Para o timer ou alarme |
| `announceReminder` | Avisa o lembrete: bipes, voz, tela 2 e envio ao celular |
| `servicePhone` | Envia o lembrete ao celular; se falhar, tenta a cada minuto, até 5 vezes |

**Celular**

| Função | O que faz |
|---|---|
| `phoneConfigured` | Diz se há WhatsApp ou Telegram configurado |
| `phoneService` | Nome do serviço em uso; o WhatsApp tem preferência |
| `phoneSend` | Envia pelo serviço em uso |
| `phoneLastError` | Motivo da última falha de envio |
| `telegramHint` | Dica para mandar uma mensagem ao bot, quando falta a conversa |

**Rede, página e botão**

| Função | O que faz |
|---|---|
| `connectNetwork` | Conecta ao Wi-Fi quando a placa liga |
| `afterConnect` | Já conectado: testa a internet, acerta a hora, baixa tempo, notícias e agenda, liga a página |
| `openPortal` | Abre a configuração do Wi-Fi |
| `showNoWifi` | Mostra o aviso "Sem Wi-Fi" |
| `updateCorner` | Escreve "sem WiFi" no canto das telas de texto |
| `showPage` | Mostra o endereço e o código da página |
| `buttonDown` | O BOOT está apertado? |
| `buttonUp` | O BOOT está solto? |
| `dumpAudio` | Diagnóstico: envia a gravação ao computador. Só existe com `DEBUG_DUMP_AUDIO 1` |

---

## 5. Som: `audio.cpp`

**Microfone**

| Função | Uso | O que faz |
|---|---|---|
| `audioBeginMic` | geral | Liga o microfone |
| `audioReadMic` | geral | Lê um trecho do som |
| `audioRms` | geral | Mede a força do som |
| `audioPrepareVoice` | geral | Tira o ruído muito grave e aumenta a gravação fraca (até 8 vezes) |
| `audioWavHeader` | geral | Monta o começo de um arquivo de som WAV, formato enviado ao Gemini |
| `audioRemoveDcAndRms` | geral | Centraliza o som e mede a força (sem uso hoje) |

**Alto-falante**

| Função | Uso | O que faz |
|---|---|---|
| `audioBeginSpeaker` | geral | Liga o alto-falante |
| `audioSetVolume` | geral | Define o volume (0 a 1) |
| `audioPlayTone` | geral | Toca um bip: tom e duração |
| `audioPlay` | geral | Toca um trecho de som pronto |
| `audioSetSpeakerRate` | geral | Ajusta a velocidade do som (16 mil ou 24 mil amostras por segundo) |

**Voz que toca enquanto chega**

| Função | Uso | O que faz |
|---|---|---|
| `audioStreamBegin` | geral | Prepara uma fala nova e para a anterior |
| `audioStreamFormat` | geral | Informa o formato da voz e libera a reprodução |
| `audioStreamWrite` | geral | Guarda mais um pedaço da voz |
| `audioStreamFinish` | geral | Avisa que a voz chegou inteira |
| `audioStreamStop` | geral | Interrompe a fala |
| `audioStreamBusy` | geral | Ainda está tocando? |
| `audioStreamCallbacks` | geral | Liga a voz aos olhos: aviso do primeiro som e do volume |
| `playerTask` | interno | Tarefa que toca a voz; se a internet atrasar, toca silêncio no lugar |

---

## 6. Palavra de ativação: `wake.cpp`

Reconhece "Hi ESP" na própria placa, sem internet.

| Função | Uso | O que faz |
|---|---|---|
| `wakeBegin` | geral | Carrega o modelo da palavra |
| `wakeReady` | geral | O modelo está pronto? |
| `wakeName` | geral | Nome do modelo |
| `wakeChunkSize` | geral | Quanto som o modelo pede por vez |
| `wakeFeed` | geral | Entrega o som do microfone ao modelo |
| `wakeDetected` | geral | Ouviu "Hi ESP"? Responde "sim" uma vez por chamada |
| `wakeReset` | geral | Descarta o som acumulado, para não ativar à toa |
| `fetchTask` | interno | Tarefa que recebe o resultado do modelo |

---

## 7. Inteligência e voz: `gemini.cpp`

Precisa da chave `GEMINI_API_KEY`.

| Função | Uso | O que faz |
|---|---|---|
| `geminiConfigured` | geral | Há chave configurada? |
| `geminiLastError` | geral | Motivo do último erro |
| `geminiPrepare` | geral | Abre a conexão antes da hora, enquanto você fala |
| `geminiRelease` | geral | Fecha a conexão no fim da conversa |
| `geminiAsk` | geral | Envia a pergunta gravada e recebe a resposta e a ação |
| `geminiSpeakStream` | geral | Transforma o texto em voz; tenta de novo se o serviço estiver sobrecarregado |
| `speakOnce` | interno | Uma tentativa de gerar a voz |
| `startPost` | interno | Envia o pedido e espera o começo da resposta |
| `postJson` | interno | Envia o pedido e lê a resposta inteira |
| `worthRetry` | interno | Decide se vale tentar de novo: sobrecarga sim, cota esgotada não |
| `setApiError` | interno | Traduz o erro do Google, como 429 = limite atingido |
| `connectTask` | interno | Tarefa que abre a conexão |
| `waitConnecting` | interno | Espera a conexão terminar de abrir |
| `jsonString` | interno | Prepara um texto para o formato JSON (sem uso hoje) |

**Peças auxiliares**

| Peça | O que faz |
|---|---|
| `PsBuffer` | Espaço de memória que cresce conforme a resposta chega |
| `SpeechDecoder` | Separa a voz do resto da resposta e a converte em som aos poucos |
| `Dechunker` | Tira as marcas que o servidor coloca entre os pedaços |
| `RESPONSE_SCHEMA` | Formulário que o Gemini preenche: pergunta, resposta, ação, itens, hora, data… |

As instruções dadas ao Gemini ficam em `GEMINI_SYSTEM_PROMPT`, no `include/config.h`.

---

## 8. Tela 1: `display.cpp`

Mostra os olhos e as telas de texto, como Wi-Fi, erros e endereço da página.

| Função | Uso | O que faz |
|---|---|---|
| `displayBegin` | geral | Liga a tela 1 |
| `displayIsOk` | geral | A tela respondeu? (sem uso hoje) |
| `displayStatus` | geral | Título grande com um texto pequeno embaixo |
| `displayText` | geral | Texto longo, uma página por vez |
| `displayTextPages` | geral | Conta quantas páginas o texto ocupa |
| `displaySetCorner` | geral | Texto do canto superior direito |
| `displayProgress` | geral | Título com barra de progresso (sem uso hoje) |
| `displayVu` | geral | Medidor do microfone (sem uso hoje) |
| `displayEyesActive` | geral | Dá a tela aos olhos ou a tira deles |
| `displayEyesBeginFrame` | geral | Começa um quadro dos olhos, com a tela limpa |
| `displayEyesEndFrame` | geral | Envia o quadro à tela e ajusta o brilho da noite |
| `nightNow` | geral | Está no horário de brilho reduzido? |
| `oledDim` | geral | Reduz ou devolve o brilho; serve para as duas telas |
| `toAscii` | geral | Tira os acentos do texto |
| `rmsToDb` | geral | Converte a força do som em decibéis |
| `drawHeader` | interno | Desenha o cabeçalho |
| `drawBar` | interno | Desenha uma barra |
| `wrapLines` | interno | Quebra o texto em linhas sem cortar palavras |

---

## 9. Olhos e chuva Matrix: `eyes.cpp`

| Função | Uso | O que faz |
|---|---|---|
| `eyesBegin` | geral | Inicia a animação |
| `eyesSet` | geral | Muda a expressão (lista abaixo) |
| `eyesSetStyle` | geral | Escolhe o visual: anéis ou blocos |
| `eyesStyle` | geral | Diz qual é o visual atual |
| `eyesLevel` | geral | Faz os olhos acompanharem o volume da voz |
| `eyesNote` | geral | Textinho no canto, como "sem WiFi" |
| `eyesSleepNow` | geral | Dorme na hora (modo dormir), sem esperar os minutos parado |
| `eyesTask` | interno | Tarefa que desenha os olhos sem parar, pisca e olha em volta |
| `drawEye` | interno | Desenha um olho em bloco |
| `drawRing` | interno | Desenha um olho em anel |
| `drawRings` | interno | Anima os dois anéis conforme a expressão |
| `drawSleep` | interno | Mostra o "zZ" ao adormecer |
| `drawRain` | interno | Desenha a chuva de números (Matrix) |
| `newDrop` | interno | Sorteia velocidade, tamanho e pausa de uma coluna da chuva |
| `randomGlyph` | interno | Sorteia um número ou símbolo |

**Expressões usadas em `eyesSet`**

| Nome | Quando aparece |
|---|---|
| `EYES_IDLE` | Em repouso; depois de `EYES_SLEEP_MIN` minutos, dorme e começa a chuva |
| `EYES_WAKE` | Ouviu "Hi ESP" |
| `EYES_LISTEN` | Ouvindo você |
| `EYES_THINK` | Esperando o Gemini |
| `EYES_TALK` | Falando |
| `EYES_SAD` | Erro, ou ninguém falou |
| `EYES_ALARM` | Timer, alarme ou lembrete |

---

## 10. Tela 2: `screen2.cpp`

Se houver mais de uma coisa para mostrar, vale esta ordem: timer tocando, compromisso ou lembrete chegando, volume, conversa, timer contando, relógio.

| Função | Uso | O que faz |
|---|---|---|
| `screen2Begin` | geral | Liga a tela 2 e começa a tarefa dela |
| `screen2Available` | geral | A tela 2 está respondendo? |
| `screen2Talk` | geral | Mostra a pergunta entendida e a resposta em texto |
| `screen2TalkEnd` | geral | A conversa acabou: volta ao relógio já, ou depois da última página |
| `screen2TalkLeft` | geral | Quanto tempo falta para ler tudo |
| `screen2TalkSkip` | geral | Passa para a próxima página |
| `screen2Ringing` | geral | Mostra o timer ou alarme tocando |
| `screen2Reminder` | geral | Deixa o lembrete já avisado alternando com a data |
| `screen2Volume` | geral | Mostra a barra de volume por 3 segundos |
| `screenTask` | interno | Tarefa que atualiza a tela a cada segundo e a procura de novo se ela sumir |
| `draw` | interno | Escolhe o que mostrar, na ordem acima |
| `drawClock` | interno | Hora, data e previsão |
| `drawWeather` | interno | Temperatura e chance de chuva, com a gotinha |
| `drawTimer` | interno | Contagem do timer em letras grandes |
| `drawEvent` | interno | Compromisso ou lembrete chegando, ou timer tocando |
| `drawRinging` | interno | Tela do timer tocando, com "Hi ESP = parar" |
| `drawVolume` | interno | Barra de volume |
| `drawTalk` | interno | Escolhe entre a pergunta e a página da resposta |
| `drawTalkPage` | interno | Desenha uma página de texto |
| `locate` | interno | Calcula qual página mostrar, pelo tempo que passou |
| `splitLines` | interno | Separa o texto em linhas |
| `printWrapped` | interno | Escreve um título em várias linhas, sem cortar palavras |
| `printCentered` | interno | Escreve no centro |
| `printRight` | interno | Escreve à direita |
| `setDim` | interno | Brilho reduzido à noite |
| `connectScreen` | interno | Encontra e prepara a tela |
| `answers` | interno | Pergunta se há uma tela em um endereço |

---

## 11. Timers, alarmes e lembretes: `timers.cpp`

Os três usam a mesma memória: até `TIMER_MAX` avisos (20) ao todo.

| Função | Uso | O que faz |
|---|---|---|
| `timersBegin` | geral | Lê os avisos guardados ao ligar |
| `timersAddIn` | geral | Cria um aviso para "daqui a" um tempo |
| `timersAddAt` | geral | Cria um aviso para data e hora, ou para dias da semana |
| `timersCancel` | geral | Cancela pelo nome, por tipo ou todos; se houver dúvida, pede qual |
| `timersGet` | geral | Lê um aviso, para a página do celular |
| `timersRemove` | geral | Apaga um aviso pela página |
| `timersNext` | geral | Próximo aviso de um tipo e quanto falta |
| `timersTakeExpired` | geral | Entrega o aviso que venceu e remarca o que se repete |
| `timersDescribe` | geral | Escreve todos os avisos em texto, para o Gemini |
| `nextTime` | interno | Calcula a próxima vez que a hora cai em um dos dias pedidos |
| `remainingS` | interno | Segundos que faltam |
| `daysText` | interno | Escreve os dias: "todo dia", "de segunda a sexta"… |
| `fill` | interno | Preenche os dados de um aviso |
| `freeSlot` | interno | Procura um espaço livre |
| `norm` | interno | Prepara o nome para comparar, sem acentos nem maiúsculas |
| `clockOk` | interno | A placa já sabe a hora certa? |
| `save` | interno | Grava na memória permanente |

---

## 12. Listas: `lists.cpp`

Até `LISTS_MAX` listas (10), com `LIST_ITEMS_MAX` itens (30) cada uma.

| Função | Uso | O que faz |
|---|---|---|
| `listsBegin` | geral | Lê os nomes das listas ao ligar |
| `listsAdd` | geral | Coloca itens e cria a lista se não existir; não repete item |
| `listsRemove` | geral | Tira itens, aceitando nome parecido e sem acento |
| `listsRemoveExact` | geral | Tira um item de nome idêntico; usada pela página |
| `listsClear` | geral | Apaga a lista inteira |
| `listsNames` | geral | Nomes das listas |
| `listsItems` | geral | Itens de uma lista |
| `listsDescribe` | geral | Escreve todas as listas em texto, para o Gemini |
| `findList` | interno | Procura a lista pelo nome |
| `load` | interno | Lê os itens da memória |
| `store` | interno | Grava os itens na memória |
| `saveNames` | interno | Grava os nomes das listas |
| `key` | interno | Nome da gaveta de memória de cada lista |
| `split` | interno | Separa um texto em itens |
| `join` | interno | Junta os itens em um texto |
| `norm` | interno | Tira maiúsculas e espaços das pontas |
| `plain` | interno | Tira também os acentos: "açúcar" = "acucar" |

---

## 13. Google Agenda: `calendar.cpp`

Só lê a agenda; não cria nem altera compromissos. Busca os próximos `CALENDAR_DAYS` dias (14).

| Função | Uso | O que faz |
|---|---|---|
| `calendarBegin` | geral | Lê o endereço salvo ao ligar |
| `calendarConfigured` | geral | Há endereço salvo? |
| `calendarSetUrl` | geral | Confere e salva o endereço secreto colado na página |
| `calendarStatus` | geral | Situação: "ok", "não configurada" ou o erro |
| `calendarUpdate` | geral | Baixa de novo quando passa o prazo |
| `calendarEvents` | geral | Lista de compromissos |
| `calendarNext` | geral | Próximo compromisso com hora marcada, para a tela 2 |
| `calendarFirstOn` | geral | Primeiro compromisso de um dia (amanhã, no modo dormir) |
| `calendarWhen` | geral | Escreve quando é: "terça 08/12 14:00 às 15:00" |
| `calendarDescribe` | geral | Escreve os compromissos em texto, para o Gemini |
| `calendarParseBegin` | geral | Começa a leitura do arquivo da agenda |
| `calendarParseFeed` | geral | Lê mais um pedaço do arquivo |
| `calendarParseEnd` | geral | Termina: confere, ordena e guarda |
| `download` | interno | Baixa a agenda do Google |
| `fail` | interno | Anota o motivo da falha |
| `onRawLine` | interno | Junta as linhas que vêm quebradas no arquivo |
| `onLine` | interno | Entende uma linha: título, começo, fim, repetição |
| `finishEvent` | interno | Fecha um compromisso e calcula as datas em que ele cai |
| `addOccurrence` | interno | Guarda uma data do compromisso |
| `parseRule` | interno | Lê a regra de repetição |
| `matchesDay` | interno | O compromisso repetido cai neste dia? |
| `parseWhen` | interno | Lê data e hora do arquivo |
| `dayCode` | interno | Converte o dia da semana do arquivo ("MO" = segunda) |
| `dayOf` | interno | Converte uma data em número de dias |
| `civilOf` | interno | Converte o número de dias em data |
| `weekdayOf` | interno | Dia da semana de uma data |
| `monthDays` | interno | Quantos dias tem o mês |
| `today` | interno | O dia de hoje |
| `splitEach` | interno | Separa um texto por vírgula ou ponto e vírgula |
| `unescapeText` | interno | Limpa os símbolos do título |
| `hashOf` | interno | Transforma a identificação do compromisso em número |

---

## 14. Previsão do tempo: `weather.cpp`

Usa o serviço gratuito Open-Meteo, sem chave.

| Função | Uso | O que faz |
|---|---|---|
| `weatherUpdate` | geral | Baixa a previsão a cada `WEATHER_REFRESH_MIN` minutos |
| `weatherSummary` | geral | Previsão em texto, para o Gemini |
| `weatherNow` | geral | Temperatura e chance de chuva para a tela 2; some se tiver mais de 3 horas |
| `weatherRainTomorrow` | geral | Chance de chuva amanhã, para o modo dormir |
| `describe` | interno | Traduz o código do tempo: "nublado", "chuva"… |
| `weekday` | interno | Dia da semana de uma data |

---

## 15. Notícias: `news.cpp`

Usa as manchetes da Agência Brasil, sem chave.

| Função | Uso | O que faz |
|---|---|---|
| `newsUpdate` | geral | Baixa as manchetes a cada `NEWS_REFRESH_MIN` minutos |
| `newsSummary` | geral | Manchetes em texto, para o Gemini |
| `decodeEntities` | interno | Troca códigos da página por sinais normais |

---

## 16. Envio ao celular: `whatsapp.cpp` e `telegram.cpp`

**`whatsapp.cpp`** — usa o CallMeBot; precisa de `CALLMEBOT_PHONE` e `CALLMEBOT_APIKEY`.

| Função | Uso | O que faz |
|---|---|---|
| `whatsappConfigured` | geral | Está configurado? |
| `whatsappSend` | geral | Envia a mensagem |
| `whatsappLastError` | geral | Motivo da última falha |
| `urlEncode` | interno | Prepara acentos e espaços para o endereço de envio |

**`telegram.cpp`** — alternativa; precisa de `TELEGRAM_BOT_TOKEN`.

| Função | Uso | O que faz |
|---|---|---|
| `telegramConfigured` | geral | Está configurado? |
| `telegramSend` | geral | Envia a mensagem |
| `telegramLastError` | geral | Motivo da última falha |
| `findChat` | interno | Descobre a sua conversa com o bot |
| `call` | interno | Faz o pedido ao Telegram |
| `apiUrl` | interno | Monta o endereço do pedido |

---

## 17. TV LG: `tv.cpp`

Controla TVs LG smart (webOS) pela rede, com a mesma conexão que o app da LG usa no celular.

| Função | Uso | O que faz |
|---|---|---|
| `tvBegin` | geral | Lê a permissão, o endereço e o endereço físico guardados |
| `tvPaired` | geral | A TV já deu permissão? |
| `tvDo` | geral | Executa um comando: ligar, desligar, volume, mudo, app, entrada, pausar, canal… |
| `turnOn` | interno | Liga: se a TV está em espera, confere; se está desligada, manda o sinal de acordar |
| `command` | interno | Os demais comandos, depois de conferir se a TV está ligada |
| `connect` | interno | Conecta e se identifica; na primeira vez, espera você aceitar o aviso na TV |
| `discover` | interno | Procura a TV na rede |
| `learnMac` | interno | Guarda o endereço físico da TV, necessário para ligá-la |
| `arpLookup` | interno | Lê esse endereço na tabela da rede da placa |
| `wake` | interno | Manda o sinal que acorda a TV desligada |
| `powerState` | interno | Pergunta se a TV está ligada ou em espera |
| `findApp` | interno | Procura o app pelo nome falado ("globo play" = Globoplay) |
| `volumeChange` | interno | Sobe, desce ou define o volume |
| `request` | interno | Envia um pedido à TV e espera a resposta |
| `wsOpen` | interno | Abre a conexão segura com a TV |
| `wsSend` | interno | Envia uma mensagem |
| `wsRecv` | interno | Recebe uma mensagem |
| `readExact` | interno | Lê uma quantidade exata de dados |

A placa aceita o certificado próprio da TV sem conferir quem o emitiu. Isso só acontece dentro da rede de casa.

---

## 18. Wi-Fi, internet e hora: `net.cpp`

| Função | Uso | O que faz |
|---|---|---|
| `netBegin` | geral | Conecta ao ligar: redes salvas, login pelo celular ou portal |
| `netMaintain` | geral | Sem conexão, procura outra rede salva |
| `netOpenPortal` | geral | Cria a rede "Assistente" para você escolher o Wi-Fi |
| `netConnected` | geral | Está conectado? |
| `netIp` | geral | Endereço da placa na rede |
| `netSsid` | geral | Nome da rede |
| `netRssi` | geral | Força do sinal |
| `netSavedCount` | geral | Quantas redes estão salvas (sem uso hoje) |
| `netStatusText` | geral | Situação da conexão em português |
| `netTime` | geral | Hora, como "14:50" |
| `netDateTime` | geral | Data e hora por extenso |
| `netTestHttps` | geral | Testa um endereço da internet |
| `tryKnownNetworks` | interno | Tenta as redes salvas: a preferida e depois a de sinal mais forte |
| `hasInternet` | interno | A rede tem internet de verdade? |
| `loginViaPhone` | interno | Repassa a conexão ao celular, para fazer o login de redes de escola ou hotel |
| `logLoginPage` | interno | Diagnóstico da página de login |
| `connectPicked` | interno | Segunda tentativa na rede escolhida, corrigindo nome e espaços |
| `loadNets` | interno | Lê as redes salvas |
| `saveNets` | interno | Grava as redes |
| `rememberNet` | interno | Coloca a rede no topo da lista |
| `setPreferred` | interno | Marca a última rede escolhida como preferida |
| `onDisconnect` | interno | Anota o motivo da queda |
| `failText` | interno | Traduz o motivo: "Confira a senha"… |
| `onBoot` | interno | Percebe o BOOT apertado durante o login |

---

## 19. Página do celular: `web.cpp` e `web_page.h`

**Na placa (`web.cpp`)**

| Função | Uso | O que faz |
|---|---|---|
| `webBegin` | geral | Prepara a página e o código de acesso |
| `webStart` | geral | Liga a página |
| `webStop` | geral | Desliga a página, pois o portal de Wi-Fi usa a mesma porta |
| `webLoop` | geral | Atende os pedidos do celular |
| `webCode` | geral | Código de 6 números |
| `webTakeEvent` | geral | Avisa que alguém abriu a página ou acabou de entrar |
| `handleLogin` | interno | Confere o código; 5 erros bloqueiam por 1 minuto |
| `handleState` | interno | Envia volume, listas, avisos e agenda |
| `handleList` | interno | Altera as listas |
| `handleAlert` | interno | Cria, edita e apaga avisos |
| `handleConfig` | interno | Altera o volume e o endereço da Google Agenda |
| `allowed` | interno | Quem pediu já entrou com o código? |
| `readBody` | interno | Lê o pedido e recusa os que não vêm da nossa página |
| `sendJson` | interno | Envia os dados à página |
| `sendError` | interno | Envia uma mensagem de erro |
| `sameText` | interno | Compara o código com segurança |
| `randomHex` | interno | Sorteia a identificação da sessão |

**Endereços atendidos**

| Endereço | Função | Para quê |
|---|---|---|
| `/` | `webBegin` | A página |
| `/manifest.json`, `/icone-180.png`, `/icone-512.png` | `webBegin` | Ícone do app na tela inicial |
| `/api/entrar` | `handleLogin` | Entrar com o código |
| `/api/estado` | `handleState` | Ler os dados |
| `/api/lista` | `handleList` | Mudar listas |
| `/api/aviso` | `handleAlert` | Mudar avisos |
| `/api/ajustes` | `handleConfig` | Volume e Google Agenda |

**No celular (`web_page.h`, em JavaScript)**

| Função | O que faz |
|---|---|
| `load` | Busca os dados da placa |
| `render` | Desenha avisos, compromissos, listas e ajustes |
| `api` | Conversa com a placa |
| `act` | Faz uma mudança e atualiza a tela |
| `edit` | Abre um aviso para editar, ou limpa o formulário |
| `show` | Alterna entre a entrada e as abas |
| `say` | Mostra uma mensagem por 5 segundos |
| `drawDays` | Desenha os botões dos dias da semana |
| `whenText` | Escreve quando o aviso acontece |
| `fill` | Preenche um quadro, ou mostra "Nenhum…" |
| `el` | Cria um pedaço da página |
| `$` | Encontra um pedaço da página pelo nome |

Os desenhos do ícone e os dados do app ficam em `web_icons.h`, que não tem funções.

---

## 20. O que roda ao mesmo tempo

O ESP32-S3 tem dois núcleos, que trabalham em paralelo. Prioridade maior passa na frente.

| Tarefa | Função | Núcleo | Prioridade | Para quê |
|---|---|---|---|---|
| Programa principal | `loop` | 1 | 1 | Conversa, timers e página |
| `wake` | `fetchTask` | 1 | 5 | "Hi ESP" |
| `voz` | `playerTask` | 0 | 3 | Tocar a voz |
| `eyes` | `eyesTask` | 0 | 1 | Olhos e chuva Matrix |
| `tela2` | `screenTask` | 0 | 1 | Tela 2 |
| `conexao` | `connectTask` | 0 | 1 | Abrir a conexão com o Gemini; termina em seguida |

Por isso os olhos continuam se mexendo enquanto a voz toca, e a tela 2 não atrasa a resposta.

---

## 21. O que fica gravado na placa

Continua guardado mesmo sem energia.

| Gaveta | O que guarda | Arquivo |
|---|---|---|
| `cfg` | Volume e visual dos olhos | `main.cpp` |
| `agenda` | Timers, alarmes e lembretes | `timers.cpp` |
| `listas` | Nomes e itens das listas | `lists.cpp` |
| `wifi` | Redes salvas e a preferida | `net.cpp` |
| `gagenda` | Endereço secreto da Google Agenda | `calendar.cpp` |
| `web` | Código de acesso e sessão da página | `web.cpp` |
| `telegram` | Identificação da conversa com o bot | `telegram.cpp` |
| `tv` | Permissão da TV, endereço e endereço físico dela | `tv.cpp` |

As gavetas `wifi`, `gagenda`, `web` e `tv` têm dados secretos. Antes de dar ou vender a placa, apague a memória dela.

---

## 22. Funções sem uso no momento

Existem no código, mas nada as chama hoje. Não atrapalham o funcionamento.

| Função | Arquivo |
|---|---|
| `audioRemoveDcAndRms` | `audio.cpp` |
| `displayIsOk`, `displayProgress`, `displayVu` | `display.cpp` |
| `jsonString` | `gemini.cpp` |
| `netSavedCount` | `net.cpp` |

`dumpAudio` só entra no programa quando `DEBUG_DUMP_AUDIO` vale 1.

---

## 23. Onde mexer para mudar cada coisa

| Quero… | Onde |
|---|---|
| Mudar um tempo, pino, cidade ou limite | `include/config.h` |
| Mudar o jeito de o assistente responder | `GEMINI_SYSTEM_PROMPT`, em `include/config.h` |
| Criar um comando de voz novo | `RESPONSE_SCHEMA` (`gemini.cpp`), a regra em `GEMINI_SYSTEM_PROMPT` e o que ele faz em `applyAction` (`main.cpp`) |
| Criar um visual novo para os olhos | `EyesStyle` (`eyes.h`), uma função de desenho em `eyes.cpp` e a escolha em `applyAction` |
| Mudar a chuva Matrix | `MATRIX_DENSITY` e `MATRIX_SPEED` no `config.h`; o desenho, em `drawRain` |
| Mudar o que aparece na tela 2 | `draw` e `drawClock` (`screen2.cpp`) |
| Mudar ou criar comandos da TV | A regra "TV" em `GEMINI_SYSTEM_PROMPT` e a função `command` (`tv.cpp`) |
| Mudar a página do celular | `web_page.h`; dados novos, em `handleState` (`web.cpp`) |

Depois de mudar, grave a versão nova na placa: [seção 11 do manual geral](MANUAL.md#11-gravar-uma-versão-nova-na-placa).

---

## 24. Histórico

Ao criar, renomear ou tirar uma função, atualize a tabela do arquivo dela e acrescente uma linha aqui.

| Data | Versão | O que mudou |
|---|---|---|
| 19/12/2026 | 1 | Primeira versão: todas as funções do código, comandos de voz, tarefas e memória |
| 22/12/2026 | 2 | Novo `tv.cpp` (TV LG pela rede), `onTvPairing` no `main.cpp` e a gaveta `tv` |
| 22/12/2026 | 3 | Modo dormir: `sleepText` e `spokenTime` no `main.cpp`, `eyesSleepNow`, `calendarFirstOn` e `weatherRainTomorrow` |
