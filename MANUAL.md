# Manual do Assistente de Voz (ESP32-S3)

> **Versão do manual:** 9 — 27/12/2026
> Este manual acompanha o desenvolvimento: a cada funcionalidade nova, ele é atualizado junto com o código
> e a mudança é registrada no [Histórico de alterações](#13-histórico-de-alterações), no fim.
> Detalhes técnicos de montagem e de cada fase estão no [README](README.md).
> As funções do código, uma a uma, estão no [Manual de Funções](MANUAL-FUNCOES.md).

## Sumário

1. [Visão geral](#1-visão-geral)
2. [Primeiros passos: ligar e conectar ao Wi-Fi](#2-primeiros-passos-ligar-e-conectar-ao-wi-fi)
3. [Como conversar com o assistente](#3-como-conversar-com-o-assistente)
4. [Tudo o que ele faz (com exemplos)](#4-tudo-o-que-ele-faz-com-exemplos)
5. [Sons, olhos e telas: o que cada um quer dizer](#5-sons-olhos-e-telas-o-que-cada-um-quer-dizer)
6. [App no celular: a página da placa e o ícone na tela inicial](#6-app-no-celular-a-página-da-placa-e-o-ícone-na-tela-inicial)
7. [Limites do plano gratuito](#7-limites-do-plano-gratuito)
8. [Chaves e senhas: quais são, onde colocar e onde obter](#8-chaves-e-senhas-quais-são-onde-colocar-e-onde-obter)
9. [Arquivos do projeto e suas funções](#9-arquivos-do-projeto-e-suas-funções)
10. [Ajustes mais usados](#10-ajustes-mais-usados)
11. [Gravar uma versão nova na placa](#11-gravar-uma-versão-nova-na-placa)
12. [Problemas comuns](#12-problemas-comuns)
13. [Histórico de alterações](#13-histórico-de-alterações)

---

## 1. Visão geral

O assistente é uma placa ESP32-S3 com microfone, alto-falante e uma telinha OLED com dois olhos animados.
Uma segunda telinha mostra a hora, a data, a previsão do tempo, os timers e os compromissos chegando.

- Você chama dizendo **"Hi ESP"** e faz a pergunta ou o pedido.
- A pergunta vai para o **Google Gemini** (inteligência artificial na nuvem), que entende e responde.
- A resposta volta **falada** (voz do Gemini) ou, quando a voz não está disponível, **em texto na tela**.
- Timers, alarmes, lembretes e listas ficam **guardados na própria placa**, mesmo se ela for desligada.
- Uma **página no celular** permite ver e editar avisos e listas, mudar o volume e ligar a Google Agenda.

> **Privacidade:** no plano gratuito, o Google pode usar o que é enviado para melhorar os produtos.
> Não fale dados pessoais ou de alunos.

---

## 2. Primeiros passos: ligar e conectar ao Wi-Fi

1. Ligue a placa pelo cabo USB (entrada **COM**) ou por uma fonte de 5 V.
2. A tela mostra o andamento e a placa procura as redes Wi-Fi que já conhece (até 5).
3. Conectou: ela toca dois bips, mostra o IP e, em seguida, o **endereço da página e o código** por 40 segundos.

**Primeira vez, ou rede nova**
1. Se não achar nenhuma rede conhecida, a tela mostra **"Wi-Fi?"** e a placa cria a rede **`Assistente`**
   (senha **`assistente`**).
2. No celular, conecte nessa rede. A página de configuração abre sozinha (se não abrir: **http://192.168.4.1**).
3. Toque em **Configure WiFi**, escolha a rede, digite a senha e salve.
4. Para trocar ou adicionar uma rede a qualquer momento: **segure o BOOT por 3 segundos** e solte.

**Redes com página de login (escola, hotel)**
1. Se a rede conecta mas não libera a internet, a tela mostra **"Login"**.
2. Conecte o celular na rede **`Assistente`** (senha **`assistente`**) e desligue os dados móveis.
3. A página de login da rede abre (se não abrir, acesse **http://neverssl.com**). Faça o login normalmente.
4. Aparece **"Liberado!"** e o assistente começa a funcionar.

**Troca automática:** se a rede cair por mais de 30 s, a placa procura outra rede salva. A última rede escolhida
no portal tem preferência, e redes sem internet são puladas.

> O ESP32 só usa redes de **2,4 GHz**.

---

## 3. Como conversar com o assistente

| Para... | Faça |
|---|---|
| Chamar | Diga **"Hi ESP"** (fala-se "rai í-és-pí"), espere o bip e fale. Ou dê **um toque no BOOT**. |
| Continuar a conversa | Depois da resposta, ele dá um bip curto e ouve por mais **5 s** (8 s se ele fez uma pergunta). Fale sem repetir "Hi ESP". |
| Interromper a fala | Diga **"Hi ESP"** (já faz outra pergunta) ou toque no **BOOT** (para tudo). |
| Encerrar a conversa | Diga **"Obrigado"**, **"Tchau"**, **"Para"** ou **"Era só isso"**. |
| Parar um alarme tocando | Diga **"Hi ESP"** ou toque no **BOOT**. |
| Passar a página do texto na tela | Toque no **BOOT**. |
| Configurar o Wi-Fi | **Segure o BOOT por 3 s**. |

**Dicas**
- A gravação termina sozinha depois de **1 s de silêncio** (ou 8 s no máximo).
- Fale de até 1–2 m da placa, com voz normal.
- **Vozes ao fundo:** na continuação da conversa, ele ignora vozes bem mais fracas que a sua e falas que não são
  para ele (pessoas conversando, TV). Se ele ignorar você, chame de novo com "Hi ESP".
- Ele lembra as **últimas 4 trocas** ("Quem descobriu o Brasil?" … "E em que ano?") e esquece a conversa após
  5 minutos sem uso.

---

## 4. Tudo o que ele faz (com exemplos)

As frases são exemplos: pode falar do seu jeito.

### 4.1 Perguntas e conhecimento geral
- "Quem foi Albert Einstein?", "Qual a capital da Austrália?", "Por que o céu é azul?", "Como faço bolo de cenoura?"
- Ele **não** sabe o que muda com o tempo: resultados de jogos, cotações, preços, fatos recentes. Nesses casos ele
  diz que não sabe, sem inventar.

### 4.2 Data, hora e tempo em Ibitinga
- "Que horas são?", "Que dia é hoje?"
- "Vai chover hoje à tarde?", "Qual a máxima amanhã?" (previsão de hoje até depois de amanhã, atualizada a cada 30 min).

### 4.3 Notícias
- "Quais as notícias de hoje?" — ele conta 2 ou 3 manchetes da **Agência Brasil** (atualizadas a cada 30 min).

### 4.4 Timers
- "Me avisa em 10 minutos pra tirar o bolo", "Quanto falta pro bolo?", "Cancela o timer do bolo".
- Quando acaba: bipes e olhos agitados por até 1 minuto, com o nome do timer na segunda tela.

### 4.5 Despertadores (alarmes)
- "Me acorda às 6 e meia", "Me acorda de segunda a sexta às 6h30", "Todo dia às 22h toca o alarme do remédio".
- "Cancela todos os alarmes".

### 4.6 Lembretes
- "Me lembra quinta às 14h da reunião", "Me lembra daqui a 20 minutos de ligar pro João",
  "Toda terça às 19h me lembra de levar o lixo". Sem hora, ele pergunta.
- Na hora: bipes, ele **fala** o lembrete e **manda para o seu WhatsApp**.
- "O que era o lembrete?" repete o último. "Cancela o lembrete do dentista" apaga.
- Na segunda tela, o lembrete aparece nos **últimos 30 segundos** e, depois do aviso, fica revezando com a data até você usar o assistente.
- Ficam salvos: se a placa estiver desligada na hora, ela avisa como **atrasado** quando ligar.
- Até **20 avisos** somando timers, alarmes e lembretes.

### 4.7 Agenda e resumo do dia
- "O que tenho hoje?", "O que tenho amanhã?" — inclui os avisos da placa e a **Google Agenda** (se ligada; veja 6.4).
- **"Bom dia"** ou **"Resumo do dia"**: tempo, compromissos, avisos, tarefas das listas e manchetes.

### 4.8 Listas e anotações
- "Anota leite e café na lista de compras", "O que tem na lista de compras?",
  "Tira o café da lista de compras", "Troca o leite por café na lista de compras", "Apaga a lista de compras".
- "Anota que preciso ligar pro dentista" (vai para a lista **notas**).
- Até 10 listas com 30 itens cada.

### 4.9 Mandar para o seu celular (WhatsApp)
- "Manda a lista de compras pro meu WhatsApp", "Manda essa resposta pro meu celular".
- Envia só para o **seu** número (configurado na chave do CallMeBot; veja a seção 8).

### 4.10 Volume
- "Fala mais alto", "Fala mais baixo", "Volume 5" (de 1 a 10; fica salvo).

### 4.11 Página no celular
- "Mostra a página" — o endereço e o código aparecem na tela por 40 s (veja a seção 6).

### 4.12 Confirmações sem voz
Para poupar a cota de voz (seção 7), quando ele **faz** algo (timer, alarme, lembrete, lista, volume, envio ao
celular), a confirmação é um **bip + texto na tela**, sem falar:

| Som | Significado |
|---|---|
| Dois bips **subindo** + "Feito" | Deu certo |
| Dois bips **descendo** + "Nao deu certo" | Não deu certo; o motivo aparece na tela |

Os comandos da TV (seção 4.13) também confirmam assim.
Perguntas, o resumo do dia e os lembretes na hora continuam falados. Para voltar às confirmações faladas
(por exemplo, com um plano pago): `CONFIRM_SPOKEN 1` em `include/config.h` (seção 10).

### 4.13 TV LG (pela rede Wi-Fi)
Funciona com TVs LG smart (sistema webOS) ligadas na mesma rede Wi-Fi do assistente. Não precisa comprar nada.

| Você diz | O que acontece |
|---|---|
| "Liga a TV" / "Desliga a TV" | Liga ou desliga (a TV leva uns 5 s para acender) |
| "Aumenta o volume da TV" / "Abaixa o som da TV" | Sobe ou desce 3 pontos; "aumenta 10" muda 10 |
| "Coloca o volume da TV em 15" | Volume exato, de 0 a 100 |
| "Tira o som da TV" / "Volta o som da TV" | Mudo e volta do mudo |
| "Abre o YouTube" (ou Netflix, Globoplay, Disney+...) | Abre o app instalado na TV |
| "Coloca no HDMI 1" | Troca a entrada |
| "Pausa o vídeo" / "Continua" | Pausa ou continua |
| "Passa o canal" / "Volta o canal" | Muda o canal (TV aberta) |

- **Primeira vez:** a TV mostra um aviso pedindo permissão, e a tela 2 diz "Aceite o aviso na tela da TV".
  Aceite pelo controle. A permissão fica guardada na placa.
- Diga **"da TV"** no volume: "fala mais alto" sem falar da TV muda o volume **do assistente**.
- A placa procura a TV sozinha na rede, mesmo que o endereço dela mude.
- Para **ligar**, a placa usa um sinal pela rede. Ela aprende o endereço físico da TV na primeira conexão,
  com a TV ligada.

### 4.14 Modo dormir
Diga **"Modo dormir"** na hora de deitar. Ele:
1. Desliga a TV (se estiver ligada).
2. Fala o primeiro alarme de amanhã, o primeiro compromisso e se vai chover. Ex.: *"Boa noite. Seu primeiro alarme
   amanhã é às 6 e meia. Primeiro compromisso: reunião na escola, às 14 horas. Amanhã pode chover, 70 por cento de chance."*
3. Encerra a conversa, e os olhos dormem na hora (chuva Matrix).

- Só as palavras **"modo dormir"** ativam. "Boa noite" e "vou dormir" recebem só um "boa noite": assim uma visita
  que cumprimenta o assistente não desliga a TV.
- O resumo é montado pela própria placa, com os alarmes, lembretes, Google Agenda e previsão de verdade.
- Depois da meia-noite, ele fala do dia que está começando ("Não tem alarme para hoje").
- Só diz que pode chover com chance de 40% ou mais. A resposta é falada (gasta 1 das 10 falas do dia).
- Leva uns 10 a 17 s até começar a falar, porque desliga a TV antes.

---

## 5. Sons, olhos e telas: o que cada um quer dizer

**Olhos**

Há dois estilos: **anéis** (redondos) e **blocos** (cheios). Diga **"trocar visual"** (ou "trocar olhos") para alternar,
ou peça "visual anel" / "visual clássico". A escolha fica salva, mesmo desligando a placa.

| Quando | Anéis | Blocos |
|---|---|---|
| Pronto, esperando | Piscam (às vezes só um) e olham em volta | Piscam e olham em volta |
| 5 min sem uso | Fecham e começa a **chuva de números** do Matrix (acordam com "Hi ESP") | Igual |
| "Hi ESP" detectado | Pulam e ficam grandes | Arregalados |
| Ouvindo a pergunta | O anel engrossa com a sua voz | Atentos, com ondas dos lados |
| Pensando (esperando o Gemini) | Anel girando, como "carregando" | Olham para cima, com pontinhos |
| Falando | Pulsam com a voz dele | Sorriem e pulam |
| Fim da conversa | Sorriem (`^ ^`) um instante | — |
| Não ouviu ou deu erro | Caídos, tristes (depois mostra o motivo) | Tristes |
| Timer ou alarme tocando | Grandes, tremendo e piscando | Arregalados e tremendo |

**Sons**

| Som | Significado |
|---|---|
| Bip médio | Pode falar (depois do "Hi ESP") |
| Bip curto e agudo | Pode continuar a conversa |
| Bip agudo | Gravou a sua pergunta |
| Dois bips subindo | Ligou no Wi-Fi / ação feita |
| Dois bips descendo, graves | Erro ou ação que não deu certo |
| Dois bips descendo, agudos | Conversa encerrada ("obrigado", "tchau") |
| Um bip grave | Ninguém falou depois do "Hi ESP" |
| Dois bips curtos iguais | A resposta vai aparecer **em texto** (sem voz) |
| Três pares de bips agudos | Chegou a hora de um lembrete |

**Tela dos olhos:** não mostra hora nem atividades; isso fica só na segunda tela. Aparecem nela apenas "sem WiFi",
os avisos de conexão, o endereço da página e os erros.

**Segunda tela (informações):**

| Quando | O que mostra |
|---|---|
| Normal | Hora grande, dia e data, temperatura de agora e, ao lado da gotinha, a chance de chuva de hoje |
| Conversando | Primeiro **o que ele entendeu** ("Voce disse"), depois a **resposta em texto**, em páginas, enquanto a voz fala. Fica até a conversa acabar. Sem acentos |
| Volume mudou (por voz ou pela página) | Número e barra do volume, por 3 segundos |
| Timer ou alarme tocando | O nome e "Hi ESP = parar" |
| Sem voz, ou confirmando uma ação | O texto da resposta, ou "Feito" / "Nao deu certo" com o motivo. O **BOOT** passa a página |
| Timer ligado | Contagem regressiva grande, com o nome e a hora em cima. Com vários, o que vence primeiro |
| Últimos 30 s antes de um compromisso da agenda ou lembrete | O título e quantos segundos faltam. Tem prioridade sobre o resto |

- Aparece `--:--` até a placa acertar a hora pela internet. Sem previsão recente (3 h), ficam só a hora e a data.
- O brilho das **duas telas** é o mesmo dia e noite. Dá para reduzir à noite: seção 10.
- A resposta fica visível para quem estiver perto, inclusive a da agenda. Para desligar: `SCREEN2_TALK 0` (seção 10).
- Compromissos de **dia inteiro** não aparecem, porque não têm hora marcada.
- Compromisso criado ou mudado em cima da hora pode não aparecer: a agenda é baixada de tempos em tempos.
- Os números andam uns pontinhos a cada minuto de propósito, para não marcar a tela.

| Pino da tela | Tela 1 (olhos) | Tela 2 (informações) |
|---|---|---|
| GND | GND | GND |
| VCC | 3V3 | 3V3 |
| SCL | GPIO 9 | GPIO 18 |
| SDA | GPIO 8 | GPIO 17 |

---

## 6. App no celular: a página da placa e o ícone na tela inicial

A placa tem uma página própria, que abre no navegador do celular ou do computador **na mesma rede Wi-Fi**.

### 6.1 Abrir a página pela primeira vez
1. O celular precisa estar no **mesmo Wi-Fi** da placa (não nos dados móveis).
2. No navegador, abra **http://assistente-esp32.local**
   - Use sempre esse nome: o IP muda de uma rede para outra, e cada endereço pede o código de novo.
   - Se o nome não abrir (alguns Android não reconhecem), use o IP que aparece na tela, por exemplo
     `http://192.168.1.23`.
3. A tela da placa mostra um **código de 6 números**. Digite na página e toque em **Entrar**.
4. O navegador fica liberado por **90 dias**.

### 6.2 Criar o ícone na tela inicial (abrir com um toque)
Depois de entrar (passo 6.1), crie o atalho. O ícone tem os **olhos do assistente**.

| Celular / navegador | Como criar |
|---|---|
| **iPhone — Safari** | Botão **Compartilhar** (quadrado com seta) → **Adicionar à Tela de Início** → **Adicionar** |
| **iPhone — Edge** | Menu **···** → **Compartilhar** → **Adicionar à Tela de Início**. Se não aparecer, faça pelo Safari. |
| **Android — Chrome** | Menu **⋮** → **Adicionar à tela inicial** → **Adicionar** |
| **Android — Edge** | Menu **···** (embaixo, no meio) → **Adicionar ao telefone** / **Adicionar à tela inicial** |
| **Computador — Edge** | Menu **···** → **Mais ferramentas** → **Fixar na barra de tarefas** |

- Abra a agenda **pelo ícone**. No iPhone, ele pode pedir o código mais uma vez (o ícone guarda a liberação
  separada do navegador). Depois, fica liberado por 90 dias.
- O ícone funciona em qualquer rede, **desde que o celular e a placa estejam no mesmo Wi-Fi**.
  Redes de escola e de convidados costumam bloquear a comunicação entre aparelhos; aí a página não abre.

### 6.3 O que dá para fazer na página
- Criar, editar e apagar **lembretes e alarmes** (inclusive com repetição por dia da semana).
- Ver os **avisos da placa** e os compromissos da **Google Agenda**.
- Criar listas, adicionar e remover itens.
- Mudar o **volume**.
- Em **Ajustes**: ligar a Google Agenda (6.4).

### 6.4 Ligar a Google Agenda (só leitura)
1. No computador: **calendar.google.com** → engrenagem → **Configurações** → clique no nome da agenda →
   **Integrar agenda** → copie o **Endereço secreto no formato iCal** (termina em `.ics`).
   Contas de escola podem não mostrar essa opção.
2. Na página da placa, em **Ajustes**, cole o endereço e salve.
3. Pergunte "O que tenho amanhã?".
- A placa lê os próximos 14 dias, a cada 30 min. O Google pode levar horas para incluir mudanças recentes.
- A placa **não** cria compromissos na Google Agenda nem apita por eles: para ser avisado, crie um lembrete.
- **Quem tem esse endereço lê a sua agenda:** não compartilhe. Se vazar, use **Redefinir** na mesma tela do Google.

---

## 7. Limites do plano gratuito

| Limite | O que acontece |
|---|---|
| **Voz: 10 falas por dia** | Depois disso, as respostas aparecem **em texto na tela** (dois bips curtos avisam). A placa tenta a voz de novo a cada 30 min. A cota volta por volta das **5h** (horário de Brasília). |
| **Respostas (texto)** | Limite separado do da voz; no uso até agora, não chegou a acabar. Se acabar, aparece "HTTP 429" na tela. |
| **Gemini sobrecarregado (erro 503)** | A placa tenta até 3 vezes sozinha; a resposta pode demorar mais. |
| **Sem busca na internet** | Ele não sabe notícias além das manchetes, resultados de jogos, cotações e preços. |

Acompanhe o uso em **https://aistudio.google.com/rate-limit**.

**Tempo de resposta (medido):** depois que você para de falar, o Gemini responde em ~1,6 a 2,5 s.
A voz chega **em pedaços** enquanto é gerada, então começa a tocar ~1,6 s depois, mesmo em respostas longas.

---

## 8. Chaves e senhas: quais são, onde colocar e onde obter

As chaves ficam no arquivo **`include/secrets.h`**, que **nunca** vai para o GitHub nem deve ser compartilhado.
Para criar: copie `include/secrets.example.h` para `include/secrets.h`, preencha e grave na placa (seção 11).

| Chave / senha | Para que serve | Onde colocar | Onde obter | Obrigatória? |
|---|---|---|---|---|
| `GEMINI_API_KEY` | Entender as perguntas, responder e gerar a voz | `include/secrets.h` | **https://aistudio.google.com/apikey** → *Create API key* (conta Google pessoal; contas de escola podem bloquear) | **Sim** |
| `CALLMEBOT_APIKEY` | Enviar mensagens e lembretes ao **WhatsApp** | `include/secrets.h` | **https://www.callmebot.com/blog/free-api-whatsapp-messages/**: adicione o número do bot aos contatos, mande a mensagem indicada, e ele responde com a *apikey* | Não (sem ela, não envia ao WhatsApp) |
| `CALLMEBOT_PHONE` | O **seu** número de WhatsApp (destino das mensagens) | `include/secrets.h` | O seu número, com país e DDD, ex.: `+5516999999999` (não o número do bot) | Junto com a anterior |
| `TELEGRAM_BOT_TOKEN` | Enviar ao **Telegram** (usado só se o WhatsApp não estiver configurado) | `include/secrets.h` | No Telegram, fale com **@BotFather** → `/newbot` → copie o *token*. Depois mande qualquer mensagem ao seu bot. | Não |
| `TELEGRAM_CHAT_ID` | Fixar a conversa do Telegram (opcional) | `include/secrets.h` | Normalmente não precisa: a placa descobre sozinha na primeira mensagem | Não |
| `WIFI_SSID` / `WIFI_PASSWORD` | Uma rede fixa que a placa sempre tenta | `include/secrets.h` | Nome e senha da sua rede (2,4 GHz) | Não (o portal do Wi-Fi já resolve) |
| Senhas das redes Wi-Fi | Conectar à internet | **Portal** "Assistente" (seção 2) — ficam na memória da placa | Com quem administra a rede | Sim (ao menos uma rede) |
| Endereço secreto iCal | Ler a **Google Agenda** | **Página da placa → Ajustes** — fica na memória da placa | Google Agenda → Configurações → Integrar agenda (seção 6.4) | Não |
| Código de 6 números | Entrar na página da placa | — | Aparece na **tela da placa** ao abrir a página ou dizer "Mostra a página" | — |
| Senha do portal (`assistente`) | Entrar na rede "Assistente" da placa | `include/config.h` (`PORTAL_AP_PASS`) | Definida no projeto; troque se quiser | — |

**Funções que usam cada chave**

| Funcionalidade | Chave necessária |
|---|---|
| Perguntas, respostas, voz, timers/alarmes/lembretes/listas por voz, resumo do dia | `GEMINI_API_KEY` |
| Lembrete na hora chegando ao celular, "Manda pro meu WhatsApp" | `CALLMEBOT_APIKEY` + `CALLMEBOT_PHONE` (ou `TELEGRAM_BOT_TOKEN`) |
| "O que tenho amanhã?" com compromissos da Google Agenda | Endereço secreto iCal (colado na página) |
| Previsão do tempo, notícias, hora | Nenhuma (serviços gratuitos sem chave) |
| Página no celular | Nenhuma chave; só o código de 6 números |

**Cuidados**
- Nunca cole as chaves em chats, fóruns ou e-mails, nem envie o `secrets.h` a ninguém.
- Se uma chave vazar: apague-a e crie outra no mesmo site (no Gemini, em *aistudio.google.com/apikey*).
- O `secrets.h` está protegido do Git pelo `.gitignore` e também por `.git/info/exclude`
  (a extensão pioarduino do VS Code às vezes reescreve o `.gitignore`; veja a seção 11).

---

## 9. Arquivos do projeto e suas funções

**Pasta principal**

| Arquivo | Função | Precisa de chave? |
|---|---|---|
| `MANUAL.md` | Este manual | — |
| `MANUAL-FUNCOES.md` | Manual de Funções: cada função do código e o que ela faz | — |
| `README.md` | Detalhes técnicos: componentes, ligações, fases e ajustes | — |
| `platformio.ini` | Configuração da compilação: placa, porta (COM21), memória, bibliotecas | — |
| `comandos-do-assistente.png` | Folha com exemplos de comandos para imprimir | — |
| `docs/comandos.html` | Original da folha de comandos: mude aqui e gere a imagem de novo | — |
| `.gitignore` | Lista do que o Git não envia ao GitHub (inclui o `secrets.h`) | — |
| `.gitignore.optional`, `.vscode/extensions.json.optional` | Cópias criadas pela extensão pioarduino do VS Code | — |
| `.vscode/extensions.json` | Extensões recomendadas para o VS Code | — |
| `.claude/launch.json` | Configuração de pré-visualização usada pelo Claude (não afeta a placa) | — |

**Pasta `include/`**

| Arquivo | Função | Precisa de chave? |
|---|---|---|
| `config.h` | **Todos os ajustes**: pinos, áudio, tempos, cidade do tempo, notícias, modelos do Gemini, instruções ao Gemini, Wi-Fi | — |
| `secrets.h` | **As suas chaves** (não vai para o GitHub) | **É onde ficam as chaves** |
| `secrets.example.h` | Modelo do `secrets.h`, sem chaves, com explicações | — |

**Pasta `src/` (programa da placa)**

| Arquivo | Função | Precisa de chave? |
|---|---|---|
| `main.cpp` | Fluxo principal: ouvir, perguntar, executar ações, falar, confirmar, avisos na hora | Usa as que os outros usam |
| `audio.cpp` / `.h` | Microfone e alto-falante: gravar, bips, volume e tocar a voz enquanto chega | — |
| `wake.cpp` / `.h` | Palavra de ativação "Hi ESP" (roda na placa, sem internet) | — |
| `gemini.cpp` / `.h` | Envia a pergunta ao Gemini, lê a resposta e a ação, gera a voz em pedaços | **`GEMINI_API_KEY`** |
| `display.cpp` / `.h` | Telas do OLED: textos, páginas, relógio, medidor | — |
| `eyes.cpp` / `.h` | Olhos animados (anéis e blocos) | — |
| `screen2.cpp` / `.h` | Segunda tela: hora, data, previsão, conversa em texto, timer e compromisso chegando | — |
| `net.cpp` / `.h` | Wi-Fi: redes salvas, portal, login pelo celular, troca automática, hora (NTP) | `WIFI_SSID` (opcional) |
| `timers.cpp` / `.h` | Timers, alarmes e lembretes guardados na memória | — |
| `lists.cpp` / `.h` | Listas e anotações guardadas na memória | — |
| `weather.cpp` / `.h` | Previsão do tempo (Open-Meteo) | — |
| `news.cpp` / `.h` | Manchetes (RSS da Agência Brasil) | — |
| `calendar.cpp` / `.h` | Leitura da Google Agenda | Endereço iCal (pela página) |
| `whatsapp.cpp` / `.h` | Envio ao WhatsApp (CallMeBot) | **`CALLMEBOT_APIKEY`**, **`CALLMEBOT_PHONE`** |
| `telegram.cpp` / `.h` | Envio ao Telegram (alternativa) | **`TELEGRAM_BOT_TOKEN`** |
| `tv.cpp` / `.h` | TV LG pela rede: liga, desliga, volume, apps, entradas | Permissão aceita na TV (fica na placa) |
| `web.cpp` / `.h` | Servidor da página: código de acesso, avisos, listas, volume, Google Agenda, ícone do app | — |
| `web_page.h` | A página em si (HTML, aparência e funcionamento) | — |
| `web_icons.h` | Ícone do app na tela inicial e o "manifesto" que transforma a página em app | — |

**Outras pastas**

| Arquivo | Função |
|---|---|
| `models/srmodels.bin` | Modelo da palavra "Hi ESP", gravado numa área própria da placa |
| `tools/srmodels.py` | Faz a gravação incluir o `srmodels.bin` |

---

## 10. Ajustes mais usados

Todos ficam em **`include/config.h`**. Depois de mudar, grave de novo na placa (seção 11).

| Ajuste | Valor atual | Para quê |
|---|---|---|
| `CONFIRM_SPOKEN` | 0 | 0 = confirmações com bip e texto; 1 = faladas |
| `VOICE_IN_PIECES` | 1 | 1 = voz em pedaços (mais rápida); 0 = voz inteira (use se picotar) |
| `ASK_SILENCE_MS` | 1000 | Silêncio que encerra a pergunta (aumente se cortar frases) |
| `VAD_MIN_DB` | 45 | Sensibilidade do microfone (maior = ignora mais ruído) |
| `FOLLOWUP_MS` | 5000 | Tempo ouvindo a continuação (0 = desliga a conversa contínua) |
| `FOLLOWUP_NEAR_DB` | 10 | Quanto mais fraca que a sua uma voz ao fundo pode ser para ser ignorada |
| `VOLUME_DEFAULT` | 8 | Volume inicial (depois muda por voz) |
| `GEMINI_VOICE` | Kore | Voz (Puck, Charon, Aoede, Leda, Orus...) |
| `WEATHER_CITY`, `WEATHER_LAT`, `WEATHER_LON` | Ibitinga | Cidade da previsão |
| `EVENT_SHOW_S` | 30 | Segundos antes em que o compromisso ou lembrete aparece na segunda tela |
| `NIGHT_START_H`, `NIGHT_END_H` | 6 / 6 | Horário do brilho reduzido nas duas telas. Horas iguais = desligado (atual); 22 / 6 = das 22h às 6h |
| `NIGHT_BRIGHTNESS` | 0 | Brilho à noite, de 0 a 255, se o horário acima estiver ligado. Com 0 as telas parecem apagadas |
| `SCREEN2_TALK` | 1 | 1 = pergunta e resposta em texto na segunda tela; 0 = não mostra |
| `REMINDER_TO_PHONE` | 1 | 1 = lembretes também vão ao WhatsApp |
| `EYES_STYLE_DEFAULT` | 1 | Estilo dos olhos antes da primeira troca por voz: 1 = anéis, 0 = blocos |
| `EYES_SLEEP_MIN` | 5 | Minutos até os olhos dormirem |
| `SLEEP_MATRIX` | 1 | Com os olhos dormindo: 1 = chuva de números (Matrix); 0 = olhos fechados com "zZ" |
| `MATRIX_DENSITY` | 50 | Quantas colunas caem ao mesmo tempo, em % (10 a 90) |
| `MATRIX_SPEED` | 5.0f | Velocidade da queda (menor = mais lenta) |
| `PORTAL_AP_NAME`, `PORTAL_AP_PASS` | Assistente / assistente | Nome e senha da rede de configuração |

---

## 11. Gravar uma versão nova na placa

1. Ligue a placa pela entrada **COM** (porta COM21 no computador). A entrada **USB** grava, mas não mostra as mensagens.
2. No VS Code com a extensão pioarduino/PlatformIO: **Upload**. Pelo terminal (PowerShell), na pasta do projeto:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -t upload
```

3. Se aparecer **"Failed to install Python dependencies"**, grave no modo sem internet (os pacotes já estão instalados):

```powershell
$env:PLATFORMIO_OFFLINE = "1"; & "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe" run -t upload
```

4. Se aparecer **"Could not open COM21"**: confira o cabo e feche qualquer monitor serial aberto.

**Antes de enviar ao GitHub:** confira que o `secrets.h` continua protegido (deve mostrar uma linha com `secrets.h`):

```powershell
git check-ignore -v include/secrets.h
```

---

## 12. Problemas comuns

| Problema | O que fazer |
|---|---|
| Não reconhece "Hi ESP" | Fale mais perto, pronunciando "Hi" - "E" - "S" - "P". Ou use o BOOT. |
| Ativa sozinho | Aumente `WAKE_THRESHOLD` (ex.: 70) |
| "Não ouvi" | Fale mais alto ou mais perto, ou diminua `VAD_MIN_DB` |
| Pergunta cortada no meio | Aumente `ASK_SILENCE_MS` (ex.: 1500) |
| Responde em texto em vez de falar | Cota de voz do dia acabou: volta por volta das 5h |
| "Erro Gemini" | Gemini sobrecarregado (tente de novo) ou rede que bloqueia o Gemini (algumas redes de escola): troque de rede |
| Segunda tela apagada | Confira os fios (SDA 17, SCL 18, 3V3, GND). A placa procura a tela de novo a cada 2 s, sem precisar reiniciar |
| "HTTP 403" | Chave do Gemini errada ou bloqueada |
| Voz picotando | Use `VOICE_IN_PIECES 0` ou aproxime a placa do roteador |
| Página não abre no celular | Celular e placa no mesmo Wi-Fi; tente o IP da tela em vez do nome; redes de escola podem bloquear |
| Página pede o código toda vez | Abra sempre pelo mesmo endereço (`assistente-esp32.local`) ou pelo ícone |
| Lembrete não chega ao WhatsApp | Confira `CALLMEBOT_APIKEY` e `CALLMEBOT_PHONE`; a placa tenta de novo a cada minuto, até 5 vezes |
| Placa reinicia ao falar alto | Alimentação fraca: use o 5V (jumper IN-OUT fechado) e um cabo melhor |
| Não acha o Wi-Fi | A rede precisa ser de 2,4 GHz; segure o BOOT 3 s para abrir o portal |
| "Não encontrei a TV na rede" | A TV e o assistente precisam estar no mesmo Wi-Fi; ligue a TV pelo controle e peça de novo |
| "A TV não deu permissão" | Peça de novo com a TV ligada e aceite o aviso na tela dela |
| "Mandei ligar, mas a TV não respondeu" | Ligue pelo controle uma vez; se continuar, veja se a TV tem a opção "Ligar via Wi-Fi" e ative |
| Mudou o volume do assistente em vez do da TV | Diga "da TV": "aumenta o volume **da TV**" |

---

## 13. Histórico de alterações

Ao criar uma funcionalidade nova, atualize as seções afetadas, o [Manual de Funções](MANUAL-FUNCOES.md) e acrescente uma linha aqui.

| Data | Versão do manual | O que mudou |
|---|---|---|
| 17/12/2026 | 1 | Primeira versão: todas as funcionalidades até aqui, ícone na tela inicial, chaves e arquivos. Inclui confirmações sem voz, filtro de vozes ao fundo, voz em pedaços, conhecimento geral e app na tela inicial. |
| 19/12/2026 | 2 | Segunda tela OLED: hora, data, previsão do tempo, pergunta e resposta em texto, barra de volume, brilho menor à noite, contagem do timer e compromisso ou lembrete nos últimos 30 s. |
| 19/12/2026 | 3 | Olhos em anel, com animações próprias, e o comando de voz "troque os olhos". Brilho menor à noite também na tela dos olhos. Trocar um item por outro na lista passa a funcionar. |
| 19/12/2026 | 4 | Hora, timers, lembretes e respostas em texto saíram da tela dos olhos e ficam só na segunda tela. Comando "trocar visual", e "trocar olhos" entendido mesmo quando soa como "trocar óleos". |
| 19/12/2026 | 5 | Com os olhos dormindo, chuva de números no estilo Matrix, em qualquer visual. |
| 19/12/2026 | 6 | Novo [Manual de Funções](MANUAL-FUNCOES.md), separado deste, com cada função do código. |
| 22/12/2026 | 7 | Controle da TV LG pela rede: ligar, desligar, volume, mudo, apps, entradas, pausa e canal (seção 4.13). |
| 22/12/2026 | 7.1 | Folha de comandos atualizada (TV, troca de itens na lista, "trocar visual") e o original dela guardado em `docs/comandos.html`. |
| 22/12/2026 | 8 | Modo dormir (seção 4.14): desliga a TV, fala o alarme, o compromisso e a chuva de amanhã e os olhos dormem. |
| 27/12/2026 | 9 | Brilho noturno desligado: no mínimo, as duas telas pareciam apagadas depois das 22h. |
