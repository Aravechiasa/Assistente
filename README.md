# Assistente de voz — ESP32-S3

Assistente com palavra de ativação, conversa por IA na nuvem, alto-falante e display OLED.

- [Manual geral](MANUAL.md): como usar o assistente.
- [Manual de Funções](MANUAL-FUNCOES.md): cada função do código e o que ela faz.

## Componentes

| Componente | Modelo | Interface |
|---|---|---|
| Microcontrolador | ESP32-S3-DevKitC-1 **N16R8** (16 MB flash / 8 MB PSRAM) | — |
| Microfone | INMP441 | I2S (entrada) |
| Amplificador | MAX98357A + alto-falante 4–8 Ω, 3 W | I2S (saída) |
| Display | OLED SSD1306 0,96" 128×64 | I2C |

> **A PSRAM é importante:** a palavra de ativação (ESP-SR) e os buffers de áudio da nuvem
> precisam dela. Prefira as placas N16R8 ou N8R8.

## Ligações

| Módulo | Pino do módulo | ESP32-S3 |
|---|---|---|
| **INMP441** | VDD | 3V3 |
| | GND | GND |
| | L/R | GND |
| | SCK | GPIO 4 |
| | WS | GPIO 5 |
| | SD | GPIO 6 |
| **MAX98357A** | VIN | 5V (pino 5V/VBUS da placa) |
| | GND | GND |
| | BCLK | GPIO 15 |
| | LRC | GPIO 16 |
| | DIN | GPIO 7 |
| | GAIN | sem ligação (9 dB) |
| | SD | sem ligação |
| **SSD1306** | VCC | 3V3 |
| | GND | GND |
| | SDA | GPIO 8 |
| | SCL | GPIO 9 |
| **Botão** | — | botão BOOT da placa (GPIO 0) |

Dicas:
- Alimente o MAX98357A pelo **5V**, não pelo 3V3: picos de volume derrubam a tensão e o ESP reinicia.
- **Placas YD-ESP32-S3 (duas USB-C + CH343):** o pino 5V vem desligado da USB. Feche com solda o jumper
  **IN-OUT** para ele fornecer 5V. Sem isso o amplificador fica sem energia (teste: VIN no 3V3 funciona, no 5V não).
  Com o jumper fechado, **nunca ligue uma fonte no pino 5V e o cabo USB ao mesmo tempo** (a fonte alimentaria a USB do
  computador). Um diodo Schottky (1N5819/SS14) em série com a fonte externa evita esse risco.
- Mantenha os fios do microfone curtos e afastados dos fios do alto-falante.
- Toda a pinagem fica em [include/config.h](include/config.h).

## Arquitetura (objetivo final)

```
 "Hi ESP"            fala                 áudio da pergunta        texto           áudio
 ┌──────────┐   ┌────────────┐   ┌──────────────────────────┐   ┌──────────────┐
 │ WakeNet  │──▶│  Grava até │──▶│ Gemini: ouve e responde  │──▶│ Gemini TTS   │──▶ alto-falante
 │ (local)  │   │  silêncio  │   │ (áudio entra, texto sai) │   │ (texto → voz)│
 └──────────┘   └────────────┘   └──────────────────────────┘   └──────────────┘
                           OLED: Ouvindo → Pensando → Falando
```

## Roadmap

1. ✅ **Teste de hardware**: medidor de nível do microfone no OLED, bip no alto-falante e teste de gravar e reproduzir.
2. ✅ **Wi-Fi e configuração**: a rede é escolhida pelo celular (portal) e a placa lembra até 5 redes; hora via NTP, teste HTTPS e status no OLED.
3. ✅ **Assistente com Google Gemini** (plano gratuito): grava a pergunta, o Gemini ouve e responde em texto, o Gemini TTS transforma a resposta em voz.
   - No plano gratuito o Google pode usar o conteúdo enviado para melhorar os produtos: não fale dados pessoais ou de alunos.
   - O código fica preparado para trocar de serviço (ex.: Claude) no futuro.
4. ✅ **Palavra de ativação "Hi ESP"**: WakeNet (esp-sr) roda na própria placa, sem internet. O botão BOOT continua funcionando como alternativa. Olhos animados no OLED.
5. ✅ **Recursos do dia a dia**: timers e despertadores, conversa contínua e previsão do tempo.
6. ✅ **Conforto**: voz em streaming, volume por voz, interromper a fala, relógio na tela de espera.
7. ✅ **Integrações**: listas e anotações, mandar para o celular (WhatsApp ou Telegram), notícias (RSS).
8. ✅ **Confiança**: rede preferida, avisos que sobrevivem a desligar, nova tentativa quando o Gemini falha.
9. ✅ **Lembretes e rotina**: lembretes com data, repetição por dia da semana, resumo do dia.
10. **Trabalho e sala de aula** (adiada para depois das férias): horário das aulas, cronômetro grande, sorteio, ditado, quiz.
11. **Agenda e configuração** ← *fase atual*: ✅ Google Agenda, ✅ página no celular; atualização pelo Wi-Fi fica para depois.
12. **Casa e acabamento**: ✅ TV LG pela rede (ligar, desligar, volume, apps, entradas); gabinete desenhado em duas versões, robô e caixa, **ainda não impressas nem testadas** ([caixa/](caixa/README.md)); outros aparelhos e bateria depois.

### Ideias para depois

- **Comandar o computador por voz** (preferido: programa pequeno no PC que recebe pedidos da placa pela rede):
  - Escrever e salvar no Bloco de Notas, preparar mensagem no WhatsApp, abrir sites.
  - No WhatsApp a mensagem fica pronta e **a pessoa aperta Enviar**; contatos guardados só no PC.
  - Só uma lista fechada de ações, com senha entre a placa e o PC. O PC precisa estar ligado, desbloqueado e na mesma rede.
  - Alternativa sem instalar nada: a placa como teclado USB (entrada USB nativa); digita às cegas, ruim para o WhatsApp.
- **Avisar antes dos compromissos da Google Agenda** (sugestão: 15 min antes).
- **Evitar redes em que o Gemini não responde** (na rede da escola ele falhou duas vezes com a internet funcionando).
- **Voz com cota maior** (ex.: Azure Speech ou Google Cloud; conferir cotas e exigência de cartão antes).
- **Atualização da placa pelo Wi-Fi**, sem cabo.

## Estrutura do código

| Arquivo | Função |
|---|---|
| `include/config.h` | Pinos, áudio e rede |
| `include/secrets.h` | Chave da API do Gemini (**não compartilhar**; modelo em `secrets.example.h`) |
| `src/audio.*` | Microfone e alto-falante (I2S) |
| `src/display.*` | Telas do OLED |
| `src/net.*` | Wi-Fi (redes salvas + portal), hora (NTP) e HTTPS |
| `src/gemini.*` | Pergunta em áudio → resposta em texto → voz (API do Gemini) |
| `src/wake.*` | Palavra de ativação "Hi ESP" (esp-sr / WakeNet) |
| `src/eyes.*` | Olhos animados no OLED (tarefa própria, ~20 quadros/s) |
| `src/timers.*` | Timers, despertadores e lembretes (memória permanente) |
| `src/calendar.*` | Google Agenda, só leitura (endereço secreto iCal) |
| `src/web.*`, `src/web_page.h`, `src/web_icons.h` | Página da placa para o celular (e ícone do app na tela inicial) |
| `src/weather.*` | Previsão do tempo (Open-Meteo) |
| `src/lists.*` | Listas e anotações (memória permanente) |
| `src/telegram.*` | Envio de mensagens para o celular (bot do Telegram) |
| `src/whatsapp.*` | Envio para o WhatsApp (CallMeBot) |
| `src/news.*` | Manchetes de um feed RSS |
| `src/main.cpp` | Fluxo principal |
| `models/srmodels.bin` | Modelo da palavra de ativação (gravado na partição `model`) |
| `tools/srmodels.py` | Faz o upload gravar o `srmodels.bin` junto com o firmware |
| `esp_sr_16.csv` (do framework) | Tabela de partições com a partição `model` (em 0xC10000) |

## Fase 11: Página no celular e Google Agenda

**Abrir a página**
1. O celular precisa estar na **mesma rede** da placa. Redes de escola costumam isolar os aparelhos: lá pode não abrir.
2. Diga "Hi ESP, mostra a página" (ou reinicie a placa): o OLED mostra o **endereço** por 40 s.
3. Abra o endereço no navegador (ex.: `http://192.168.1.7`; em alguns celulares `http://assistente-esp32.local` também
   funciona). O **código** de 6 números aparece no OLED sozinho; digite na página. O navegador fica liberado por 90 dias.

**Abrir com um toque (app na tela inicial)**
1. No celular, abra `http://assistente-esp32.local` (use sempre esse nome: o IP muda de uma rede para outra, e cada
   endereço pede o código de novo). Se o nome não abrir, use o IP e reserve um IP fixo para a placa no roteador.
2. Digite o código do OLED.
3. iPhone: botão **Compartilhar** → **Adicionar à Tela de Início**. Android: menu **⋮** → **Adicionar à tela inicial**.
4. Pronto: o ícone com os olhos abre a agenda direto. O código só volta a ser pedido depois de 90 dias.

**O que dá para fazer:** criar, editar e apagar lembretes e alarmes; mexer nas listas; mudar o volume; ligar a Google Agenda.
- Durante uma conversa a página espera a placa terminar de responder.
- A página usa `http` (sem criptografia própria): use em redes de confiança. Cinco códigos errados bloqueiam por 1 minuto.

**Google Agenda (só leitura)**
1. No computador: calendar.google.com → engrenagem → **Configurações** → nome da agenda → **Integrar agenda** →
   copie o **Endereço secreto no formato iCal**. Contas de escola podem não mostrar essa opção.
2. Na página da placa, em **Ajustes**, cole o endereço e salve.
3. Pergunte "O que tenho amanhã?" ou diga "Bom dia".
- Lê os próximos 14 dias, atualizando a cada 30 min. O Google pode levar horas para incluir mudanças recentes nesse endereço.
- A placa não cria compromissos na Google Agenda nem apita por eles: para ser avisado, crie um lembrete.
- Quem tem o endereço lê a agenda: não compartilhe. Se vazar, use "Redefinir" na mesma tela do Google.
- Os títulos dos compromissos vão para o Gemini junto com cada pergunta (no plano gratuito, o Google pode usar esse conteúdo).
- Horários marcados em outro fuso (viagens) são tratados como horário de Brasília.

## Fases 8 e 9: Confiança, lembretes e rotina

**Lembretes**
- "Me lembra quinta às 14h da reunião", "Me lembra daqui a 20 minutos de ligar pro João",
  "Toda terça às 19h me lembra de levar o lixo". Sem hora, o assistente pergunta.
- Na hora: bipes, a placa **fala** o lembrete e **manda para o WhatsApp** (ou Telegram). Se o envio falhar, tenta de novo
  a cada minuto, até 5 vezes. `lembrete!` fica no canto do OLED até você usar o assistente; "O que era o lembrete?" repete.
- Hora, timers e lembretes aparecem só na segunda tela; a dos olhos fica livre.
- O texto passa pelo Gemini e pelo CallMeBot: não use dados pessoais ou de alunos. `REMINDER_TO_PHONE 0` desliga o envio.

**Alarmes que se repetem:** "Me acorda de segunda a sexta às 6h30", "Todo dia às 22h toca o alarme do remédio".

**Agenda:** "O que tenho amanhã?", "Cancela o lembrete do dentista", "Cancela todos os timers".
Até 20 avisos somando timers, alarmes e lembretes. Ficam salvos: ao religar, o que venceu com a placa desligada é avisado
como atrasado (repetições perdidas só esperam a próxima vez). A placa precisa estar ligada na hora para avisar.

**Resumo do dia:** "Bom dia" ou "resumo do dia" conta o tempo, os avisos de hoje, as tarefas das listas e as manchetes.

**Rede preferida:** a última rede escolhida no portal é tentada primeiro (duas vezes), se o sinal for melhor que
`WIFI_PREF_MIN_RSSI`. As outras continuam por ordem de sinal.

**Nova tentativa:** se o Gemini estiver sobrecarregado (503), a placa tenta até 3 vezes; se não responder em 18 s, tenta
mais uma. Cota esgotada (429) não é repetida. Ajustes: `GEMINI_TRIES`, `GEMINI_TIMEOUT_MS`.

## Fase 7: Integrações

**Listas e anotações** (salvas na placa; sobrevivem a reinícios)
- "Anota leite e café na lista de compras", "O que tem na lista de compras?", "Tira o feijão da lista",
  "Apaga a lista de compras", "Anota que preciso ligar pro dentista" (vai para a lista **notas**).
- Até 10 listas com 30 itens cada (`LISTS_MAX`, `LIST_ITEMS_MAX`).

**Mandar para o WhatsApp** (CallMeBot: gratuito, não oficial, só uso pessoal)
1. Siga a ativação em https://www.callmebot.com/blog/free-api-whatsapp-messages/: adicione o número do bot
   aos contatos e mande a mensagem indicada. Ele responde com a sua **apikey**.
2. Em `include/secrets.h`: `CALLMEBOT_APIKEY` com a apikey e `CALLMEBOT_PHONE` com o **seu** número
   (ex.: `"+5516999999999"`), não o do bot. Grave de novo.
3. Diga: "Manda a lista de compras pro meu WhatsApp".
- Se o WhatsApp estiver configurado, ele é usado; senão, o Telegram.
- As mensagens passam pelos servidores do CallMeBot: não envie dados pessoais ou de alunos.

**Mandar para o celular** (bot do Telegram, gratuito)
1. No Telegram, abra o **@BotFather**, envie `/newbot`, escolha um nome e copie o **token**.
2. Em `include/secrets.h`, na linha `// #define TELEGRAM_BOT_TOKEN ...`, cole o token e tire as `//`. Grave de novo.
3. Abra o seu bot no Telegram e mande qualquer mensagem (ex.: "oi").
4. Diga: "Manda a lista de compras pro meu celular". Na primeira vez a placa descobre a sua conversa e guarda.
- ⚠️ A placa guarda a conversa de **quem mandou mensagem para o bot primeiro**: não divulgue o nome do bot.
  Para trocar de conversa, defina `TELEGRAM_CHAT_ID` no `secrets.h`.

**Notícias** (RSS da Agência Brasil)
- A placa baixa as 8 primeiras manchetes a cada 30 min e envia junto com cada pergunta: "Quais as notícias de hoje?".
- Para outra fonte, troque `NEWS_RSS_URL` e `NEWS_SOURCE` no `config.h` (prefira feeds pequenos, até ~100 KB).

## Fase 6: Conforto

- **Voz em pedaços** (`VOICE_IN_PIECES 1`): o Gemini manda a voz enquanto ainda está gerando, e a placa já começa a tocar.
  Numa resposta longa (~19 s de fala), o primeiro som saiu em 1,6 s (antes, ~4 s). Se a voz picotar, use `VOICE_IN_PIECES 0`.
- **Voz em streaming:** a resposta começa a tocar depois de ~0,5 s de áudio recebido, enquanto o resto ainda está chegando
  (antes esperava o download inteiro). O serial mostra `voz baixada em X s (primeiro som em Y s)`.
- **Confirmações sem voz:** timers, alarmes, lembretes, listas, volume e envio ao celular são confirmados com bip e texto no OLED,
  para poupar a cota de voz (10 falas por dia no plano gratuito). Som subindo = feito; som descendo = não deu certo (o motivo aparece na tela).
  Perguntas, o resumo do dia e os lembretes na hora continuam falados. Para voltar à confirmação falada: `CONFIRM_SPOKEN 1` em `include/config.h`.
- **Volume por voz:** "fala mais alto", "mais baixo", "volume 5". Vai de 1 a 10 e fica salvo (sobrevive a reinícios).
- **Interromper:** durante a fala, diga **"Hi ESP"** para cortar e fazer outra pergunta, ou toque no **BOOT** para parar.
- **Encerrar a conversa:** "obrigado", "tchau", "para", "era só isso". A placa dá dois bipes e volta a esperar (sem gastar voz).
- **Relógio:** fica na segunda tela, com a data e a previsão.

| Ajuste (`include/config.h`) | Para quê |
|---|---|
| `VOLUME_DEFAULT` | Volume inicial (1 a 10), antes de mudar por voz |
| `TONE_RATIO` | Volume dos bipes em relação à voz |
| `STREAM_PREBUFFER_MS` | Áudio acumulado antes de começar a tocar (aumente se a voz "picotar") |
| `STREAM_MAX_S` | Resposta falada mais longa |

## Fase 5: Recursos do dia a dia

O Gemini responde em JSON: a resposta falada **e** uma ação para a placa executar (timer, despertador, cancelar).
Tudo numa única chamada, sem gastar mais cota.

**Timers e despertadores**
- "Me avisa em 10 minutos pra tirar o bolo", "Me acorda às 6 e meia", "Quanto falta pro bolo?", "Cancela o timer do bolo".
- A placa conta o tempo sozinha (sem internet). O próximo timer aparece no canto do OLED (ex.: `bolo 7:10`).
- Quando acaba: bipes e olhos arregalados tremendo por até 1 min. Diga **"Hi ESP"** ou toque no **BOOT** para parar.
- Ficam salvos na placa (veja as fases 8 e 9).

**Conversa contínua**
- Depois de responder, a placa dá um bip curto e ouve por mais 5 s (8 s se o assistente fez uma pergunta).
  Dá para continuar sem "Hi ESP": "Quem descobriu o Brasil?" … "E em que ano?".
- O Gemini lembra as últimas 4 trocas; a conversa é esquecida após 5 min sem uso.
- **Vozes ao fundo** (só na continuação): a placa ignora vozes bem mais fracas que a de quem disse "Hi ESP" (`FOLLOWUP_NEAR_DB`),
  e o Gemini ignora falas que não são para o assistente (conversa de outras pessoas, TV). Nesse caso a conversa acaba em silêncio.
  O serial mostra `nivel da voz`, `voz ao fundo ignorada` ou `fala nao dirigida a ele`. Se ele ignorar você, aumente `FOLLOWUP_NEAR_DB`.

**Previsão do tempo** (Open-Meteo, gratuito, sem chave)
- A placa baixa a previsão de Ibitinga a cada 30 min (agora, hoje, amanhã, depois de amanhã e chuva nas próximas horas)
  e envia junto com cada pergunta: "Vai chover hoje à tarde?", "Qual a máxima amanhã?".

| Ajuste (`include/config.h`) | Para quê |
|---|---|
| `FOLLOWUP_MS` / `FOLLOWUP_ASKED_MS` | Tempo ouvindo a continuação (0 = desliga a conversa contínua) |
| `HISTORY_TURNS` / `HISTORY_EXPIRE_MIN` | Quantas trocas o Gemini lembra e por quanto tempo |
| `TIMER_MAX` / `ALARM_RING_S` | Quantos timers ao mesmo tempo e quanto tempo o alarme toca |
| `WEATHER_CITY`, `WEATHER_LAT`, `WEATHER_LON` | Cidade da previsão (coordenadas: https://open-meteo.com) |

## Fase 4: Palavra de ativação

**Uso:** com a tela em **"Pronto"**, diga **"Hi ESP"** (fala-se "rai í-és-pí") com voz normal, a até ~1–2 m.
Depois do bip, faça a pergunta, como na fase 3. O toque no BOOT continua funcionando.

- O reconhecimento roda na placa: nada é enviado à internet até a palavra ser detectada.
- O upload normal (`pio run -t upload`) grava o firmware **e** o modelo (`Wrote ... at 0x00c10000`).
- Ao ligar, o serial mostra `Ativacao: OK - modelo wn9_hiesp`. Se aparecer `FALHOU`, o modelo não foi gravado.

| Ajuste (`include/config.h`) | Para quê |
|---|---|
| `WAKE_ENABLED` | 0 = desliga a palavra (só o botão) |
| `WAKE_THRESHOLD` | 0 = padrão do modelo; 50 a 99 = exige mais certeza (menos ativações falsas, mas precisa falar mais claro) |
| `EYES_SLEEP_MIN` | Minutos sem uso até os olhos dormirem (0 = nunca) |

| Problema | Provável causa |
|---|---|
| Não reconhece | Fale mais perto e pronuncie as três partes ("Hi" - "E" - "S" - "P"); verifique se o dB no OLED sobe ao falar |
| Ativa sozinho | Aumente `WAKE_THRESHOLD` (ex.: 70) |

**Olhos animados:** depois de ligar, o OLED mostra dois olhos que reagem ao que o assistente está fazendo:

| Olhos | Quando |
|---|---|
| Piscam e olham em volta | Pronto, esperando |
| Chuva de números (Matrix) | Sem uso por `EYES_SLEEP_MIN` minutos (acordam com "Hi ESP") |
| Arregalados | "Hi ESP" detectado |
| Atentos, com ondas dos lados | Ouvindo a pergunta |
| Olhando para cima, com pontinhos | Pensando (esperando o Gemini) |
| Sorrindo e pulando com a voz | Falando |
| Tristes | Não ouviu ou deu erro (em erro, depois mostra o motivo em texto) |

Telas de texto (Wi-Fi, erros, resposta sem voz) aparecem por cima e os olhos voltam depois.
Sem Wi-Fi, aparece "sem WiFi" no canto inferior.

**Trocar a palavra:** outras palavras prontas estão em https://github.com/espressif/esp-sr (pasta `model/wakenet_model`).
Copie a pasta do modelo (ex.: `wn9_alexa`), gere um novo `srmodels.bin` com o `pack_model.py` do esp-sr e substitua `models/srmodels.bin`.
Palavras personalizadas (ex.: "Oi assistente") exigem o serviço de treinamento da Espressif.

## Fase 3: Assistente (Gemini)

**Configuração:** crie uma chave em https://aistudio.google.com/apikey e coloque em `include/secrets.h`:
`#define GEMINI_API_KEY "..."` (nunca compartilhe esse arquivo).

**Uso:**
1. Com a tela em **"Pronto"**, toque no **BOOT** (toque curto).
2. Depois do bip, faça a pergunta. A gravação para sozinha após 1 s de silêncio (bip agudo) ou em 8 s.
3. Os olhos olham para cima enquanto pensa e sorriem enquanto falam.

**Ajustes** (`include/config.h`):

| Ajuste | Para quê |
|---|---|
| `GEMINI_VOICE` | Voz (Kore, Puck, Charon, Aoede, Leda, Orus...) |
| `GEMINI_TTS_MODEL` | `gemini-3.8-flash-lite-tts` (mais rápido) ou `gemini-3.8-flash-tts` (mais natural) |
| `GEMINI_SYSTEM_PROMPT` | Personalidade e tamanho das respostas |
| `VOLUME_DEFAULT` | Volume inicial (depois muda por voz) |
| `ASK_SILENCE_MS` | Silêncio que encerra a pergunta (aumente se cortar no meio) |
| `VAD_MIN_DB` | Sensibilidade: valor mais alto ignora mais ruído do ambiente |
| `DEBUG_DUMP_AUDIO` | 1 = envia cada pergunta gravada pelo serial para análise |

**Limitações do plano gratuito:**
- Sem acesso à internet: o assistente não sabe notícias, resultados ou cotações (a busca do Google não está liberada no plano gratuito). Ele sabe a data, a hora, a previsão do tempo e os timers, que a placa envia junto com a pergunta.
- Há limite de pedidos por minuto e por dia (zera às 5h de Brasília); ao passar, aparece **"HTTP 429 (limite gratuito atingido)"**. Acompanhe em https://aistudio.google.com/rate-limit (veja os dois modelos: o da resposta e o da voz).
- Se a **voz** falhar ou a cota dela acabar, a resposta aparece **em texto no OLED** (dois bips curtos avisam), em páginas: toque no BOOT para passar de página. Depois de um 429 na voz, a placa fica 30 min respondendo só em texto e então tenta a voz de novo.
- O Google pode usar o conteúdo enviado para melhorar os produtos: não fale dados pessoais ou de alunos.
- Tempo de resposta: a conexão com o Gemini (~1,6 s) é aberta enquanto você fala e reaproveitada para a voz; o silêncio do começo e do fim da gravação é cortado. Nos testes, entender e responder levou ~2,5 s (antes ~3,4 s); quando o Gemini está sobrecarregado, demora bem mais.
- O monitor serial mostra `voz comecou X s depois de voce parar de falar`.
- Se ele cortar frases com pausas, aumente `ASK_SILENCE_MS` em `include/config.h` (antes era 1500).

| Problema | Provável causa |
|---|---|
| "Sem chave" | `GEMINI_API_KEY` não definida no `secrets.h` |
| "HTTP 403 (chave invalida?)" | Chave errada ou API bloqueada (contas institucionais podem bloquear) |
| "HTTP 429" | Limite gratuito atingido: espere alguns minutos (ou até o dia seguinte) |
| "Nao ouvi" | Falou baixo ou longe: aproxime-se ou diminua `VAD_MIN_DB` |
| Pergunta cortada no meio | Aumente `ASK_SILENCE_MS` |

## Fase 2: Wi-Fi

Não é preciso recompilar para trocar de rede:

1. Ao ligar, a placa procura as redes que já conhece (até 5).
2. Se nenhuma estiver por perto, o OLED mostra **"Wi-Fi?"** e a placa cria a rede **`Assistente`** (senha **`assistente`**).
3. Conecte o celular nessa rede. A página de configuração abre sozinha; se não abrir, acesse **http://192.168.4.1**.
4. Toque em **Configure WiFi**, escolha a rede da lista, digite a senha e salve. A placa conecta e guarda a rede.
5. Para trocar ou adicionar uma rede a qualquer momento: **segure o BOOT por 3 s** (bip grave) e solte.

**Troca automática (como no computador):** a placa lembra até 5 redes. Se ficar 30 s sem conexão
(rede caiu, ou você levou a placa para outro lugar), ela procura de novo entre as redes salvas;
se não achar, repete a cada minuto. Ajustes: `WIFI_ROAM_AFTER_S`, `WIFI_ROAM_RETRY_S`.
Durante a busca (de alguns segundos a ~20 s por rede salva visível) o "Hi ESP" fica surdo.

**Redes sem internet são puladas:** ao ligar e na troca automática, a placa tenta as redes salvas visíveis (primeiro a
preferida, depois do sinal mais forte ao mais fraco) e só fica na que tiver internet (testa `HTTPS_TEST_URL`). Ao ligar, se nenhuma servir,
oferece o login pelo celular (abaixo) e depois o portal. A rede pulada continua salva.
Se a internet acabar com a placa já conectada (Wi-Fi continua ligado), ela não troca sozinha: reinicie a placa.

**Redes com página de login (escola, hotel):** se a placa conecta mas não há internet, o OLED mostra **"Login"**:

1. Conecte o celular na rede **`Assistente`** (senha **`assistente`**) e desligue os dados móveis. Se o celular avisar
   que a rede não tem internet, escolha continuar conectado.
2. A página de login da rede deve abrir. Se não abrir, acesse **http://neverssl.com** no navegador.
3. Faça o login normalmente. Para a rede, o acesso vem da placa, então é ela que fica liberada.
4. Em alguns segundos aparece **"Liberado!"**, a rede `Assistente` some e o assistente começa a funcionar.

Para desistir e escolher outra rede, aperte **BOOT** (ou espere 5 minutos): abre o portal normal.
Isso acontece ao ligar e também quando a rede escolhida no portal não tem internet. A placa não guarda usuário nem senha
do login; quando ele vencer, reinicie a placa e repita. Enquanto o "Login" está na tela, quem souber a senha da rede
`Assistente` navega pela placa; troque `PORTAL_AP_PASS` se isso for um problema.

O portal fecha sozinho depois de 3 minutos sem uso; a placa continua funcionando sem Wi-Fi.
Nome e senha do portal ficam em `include/config.h` (`PORTAL_AP_NAME`, `PORTAL_AP_PASS`).

Com a rede conectada, o monitor serial deve mostrar:
```
Wi-Fi:       OK - rede "MinhaRede", IP 192.168.x.x, sinal -55 dBm
Internet:    OK (HTTP 204)
Hora (NTP):  14:05
```
e o OLED mostra o IP e depois a hora no canto superior direito ("sem WiFi" se cair).

| Problema | Provável causa |
|---|---|
| Rede não aparece na lista do portal | Rede de 5 GHz (o ESP32 só usa 2,4 GHz) ou longe do roteador |
| Portal não conecta na rede escolhida | O OLED mostra **"Falhou"** com o motivo ("Confira a senha", "Rede nao encontrada") e o portal abre de novo |
| Placa reinicia ao conectar ("Brownout") | Amplificador no 3V3: feche o jumper IN-OUT e use o 5V |
| Internet FALHOU com Wi-Fi OK | Bloqueio de firewall ou login da rede vencido: reinicie a placa e faça o login pelo celular |
| Fez o login e não aparece "Liberado!" | A rede bloqueia o Google, limita aparelhos por usuário ou não aceita o repasse: use o roteador do celular |

## Como usar (fase 1)

1. Instale o **VS Code** e a extensão **PlatformIO IDE**.
2. Abra esta pasta no VS Code.
3. Conecte a placa pela porta USB marcada como **USB** (não a **UART**).
4. Clique em **Upload** e depois em **Monitor** (115200 baud).

O que deve acontecer:
- O OLED mostra "Iniciando", o alto-falante toca dois bips e a tela passa para "Ouvindo", com uma barra que acompanha a sua voz.
- Ao apertar **BOOT**, a placa toca um bip, grava 3 segundos e reproduz o que gravou.
- O monitor serial mostra o status (OK ou FALHOU) de cada componente.

| Problema | Provável causa |
|---|---|
| OLED não liga | SDA e SCL invertidos, ou endereço 0x3D (ajuste `OLED_ADDR`) |
| Barra parada em 0 | L/R do INMP441 solto, ou SCK/WS/SD trocados |
| Gravação baixa ou estourada | Ajuste `MIC_SHIFT` (13 dá mais ganho, 16 dá menos) |
| Sem som | VIN do MAX98357A sem 5V, ou BCLK/LRC trocados |
| Placa reinicia ao tocar | Alimentação fraca: use um cabo USB melhor ou reduza `SPK_VOLUME` |
| Erro de PSRAM | A placa não é N16R8: veja o comentário em `platformio.ini` |
