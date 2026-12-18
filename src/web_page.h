#pragma once
#include <Arduino.h>

// Página servida pela placa (tudo num arquivo só: funciona sem internet)
static const char WEB_PAGE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="pt-BR">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Assistente</title>
<meta name="theme-color" content="#0b6e5b">
<meta name="apple-mobile-web-app-capable" content="yes">
<meta name="mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-title" content="Assistente">
<link rel="manifest" href="/manifest.json">
<link rel="apple-touch-icon" href="/icone-180.png">
<link rel="icon" type="image/png" href="/icone-180.png">
<style>
:root{color-scheme:light dark;--bg:#f3f5f4;--card:#fff;--ink:#17211e;--dim:#5b6863;--line:#d9dfdc;--acc:#0b6e5b;--on:#fff;--bad:#b3261e}
@media(prefers-color-scheme:dark){:root{--bg:#101614;--card:#1a2320;--ink:#e6eeeb;--dim:#9aa9a3;--line:#2f3b37;--acc:#5fd0b5;--on:#06231c;--bad:#ff9a90}}
*{box-sizing:border-box}
[hidden]{display:none!important}
body{margin:0;background:var(--bg);color:var(--ink);font:16px/1.45 system-ui,sans-serif}
main{max-width:560px;margin:0 auto;padding:16px 16px 96px}
h1{font-size:20px;margin:4px 0 16px}
h2{font-size:17px;margin:24px 0 8px}
p{margin:8px 0}
.dim{color:var(--dim);font-size:14px}
.card{background:var(--card);border:1px solid var(--line);border-radius:12px;padding:12px 14px;margin:0 0 12px}
.row{display:flex;gap:8px;align-items:center}
.row>.grow{flex:1;min-width:0;overflow-wrap:anywhere}
.item{padding:8px 0;border-top:1px solid var(--line)}
.item:first-child{border-top:0}
label{display:block;margin:10px 0 4px;font-size:14px;color:var(--dim)}
input,select,button{font:inherit;color:inherit;min-height:44px;border-radius:8px;border:1px solid var(--line);background:var(--bg);padding:8px 10px}
input,select{width:100%;min-width:0}
input[type=range]{padding:0;border:0;accent-color:var(--acc)}
button{cursor:pointer;white-space:nowrap}
button.main{background:var(--acc);color:var(--on);border-color:var(--acc);font-weight:600}
button.plain{border-color:transparent;background:none;color:var(--acc)}
button.bad{color:var(--bad)}
:focus-visible{outline:2px solid var(--acc);outline-offset:2px}
.days{display:flex;gap:4px}
.days button{flex:1;padding:0;min-width:0}
.days button[aria-pressed=true]{background:var(--acc);color:var(--on);border-color:var(--acc)}
nav{position:fixed;left:0;right:0;bottom:0;background:var(--card);border-top:1px solid var(--line)}
nav div{max-width:560px;margin:0 auto;display:flex}
nav button{flex:1;border:0;border-radius:0;background:none;min-height:56px;color:var(--dim)}
nav button[aria-current=page]{color:var(--acc);font-weight:600;box-shadow:inset 0 3px var(--acc)}
#msg{position:fixed;left:16px;right:16px;bottom:72px;max-width:528px;margin:0 auto;background:var(--ink);color:var(--bg);border-radius:8px;padding:12px 14px}
ol{padding-left:20px;margin:8px 0}
</style>
</head>
<body>
<main>
<h1>Assistente</h1>

<form id="login" class="card" hidden>
  <p>Olhe a tela da placa: o código de 6 números está aparecendo agora.</p>
  <p class="dim">Ele fica 40 segundos. Se sumir, atualize esta página para ver de novo.</p>
  <label for="code">Código</label>
  <input id="code" inputmode="numeric" autocomplete="off" maxlength="6" required>
  <p><button class="main">Entrar</button></p>
  <p class="dim">Para abrir com um toque, sem digitar nada: abra <strong>http://assistente-esp32.local</strong>,
  entre com o código e use <strong>Adicionar à Tela de Início</strong> (iPhone: botão Compartilhar;
  Android: menu ⋮). O código só é pedido de novo depois de 90 dias.</p>
</form>

<section id="agenda" hidden>
  <form id="alert" class="card">
    <strong id="formTitle">Novo aviso</strong>
    <label for="aName">O que lembrar</label>
    <input id="aName" maxlength="60" required>
    <div class="row">
      <div class="grow"><label for="aHour">Hora</label><input id="aHour" type="time" required></div>
      <div class="grow"><label for="aKind">Tipo</label>
        <select id="aKind"><option value="lembrete">Lembrete</option><option value="alarme">Alarme</option></select></div>
    </div>
    <label>Repetir toda semana</label>
    <div class="days" id="aDays"></div>
    <div id="dateBox"><label for="aDate">Data (vazio = próxima vez que der essa hora)</label><input id="aDate" type="date"></div>
    <p class="row"><button class="main">Salvar</button><button type="button" class="plain" id="aCancel" hidden>Cancelar</button></p>
    <p class="dim">O lembrete é falado e vai para o celular. O alarme só apita.</p>
  </form>
  <h2>Avisos da placa</h2>
  <div id="alerts" class="card"></div>
  <h2>Google Agenda</h2>
  <div id="events" class="card"></div>
</section>

<section id="listas" hidden>
  <div id="lists"></div>
  <form id="newList" class="card">
    <strong>Nova lista</strong>
    <label for="lName">Nome</label><input id="lName" maxlength="30" placeholder="compras" required>
    <label for="lItem">Primeiro item</label><input id="lItem" maxlength="60" required>
    <p><button class="main">Criar lista</button></p>
  </form>
</section>

<section id="ajustes" hidden>
  <div class="card">
    <label for="vol">Volume da voz: <span id="volNow"></span> de 10</label>
    <input id="vol" type="range" min="1" max="10">
  </div>
  <form id="cal" class="card">
    <strong>Google Agenda</strong>
    <p id="calState"></p>
    <ol class="dim">
      <li>No computador, abra calendar.google.com e clique na engrenagem, depois em Configurações.</li>
      <li>À esquerda, clique no nome da sua agenda e depois em Integrar agenda.</li>
      <li>Copie o “Endereço secreto no formato iCal” e cole aqui.</li>
    </ol>
    <label for="calUrl">Endereço secreto</label>
    <input id="calUrl" type="password" autocomplete="off" required>
    <p class="row"><button class="main">Salvar</button><button type="button" class="plain bad" id="calOff" hidden>Desligar agenda</button></p>
    <p class="dim">Quem tem esse endereço lê a sua agenda. Cole só em uma rede de confiança (casa ou roteador do celular). Os compromissos dos próximos dias vão para o Gemini junto com cada pergunta.</p>
  </form>
</section>
</main>
<div id="msg" role="status" hidden></div>
<nav id="nav" hidden><div>
  <button data-tab="agenda">Agenda</button><button data-tab="listas">Listas</button><button data-tab="ajustes">Ajustes</button>
</div></nav>

<script>
const $ = id => document.getElementById(id);
const DAYS = ['D','S','T','Q','Q','S','S'];
const FULL = ['domingo','segunda','terça','quarta','quinta','sexta','sábado'];
let state = null, editing = null, days = 0, tab = 'agenda', msgTimer;

function el(tag, text, cls) {
  const e = document.createElement(tag);
  if (text != null) e.textContent = text;
  if (cls) e.className = cls;
  return e;
}
function say(text) {
  $('msg').textContent = text;
  $('msg').hidden = false;
  clearTimeout(msgTimer);
  msgTimer = setTimeout(() => $('msg').hidden = true, 5000);
}
async function api(path, body) {
  let r, d;
  try {
    r = await fetch('/api/' + path, body ? {method:'POST', headers:{'Content-Type':'application/json','X-Assistente':'1'}, body:JSON.stringify(body)} : {});
    d = await r.json();
  } catch (e) {
    say('A placa não respondeu. Ela pode estar conversando; tente de novo.');
    return null;
  }
  if (r.status == 401 && path != 'entrar') { show(false); return null; }
  if (!r.ok) { say(d.erro || 'Não deu certo.'); return null; }
  return d;
}
async function act(path, body, done) {
  const d = await api(path, body);
  if (!d) return false;
  state = d;
  render();
  if (done) say(done);
  return true;
}
function show(inside) {
  $('login').hidden = inside;
  $('nav').hidden = !inside;
  for (const t of ['agenda','listas','ajustes']) $(t).hidden = !inside || t != tab;
  document.querySelectorAll('nav button').forEach(b => {
    if (b.dataset.tab == tab) b.setAttribute('aria-current', 'page'); else b.removeAttribute('aria-current');
  });
}
function drawDays() {
  $('aDays').replaceChildren(...DAYS.map((d, i) => {
    const b = el('button', d);
    b.type = 'button';
    b.setAttribute('aria-label', FULL[i]);
    b.setAttribute('aria-pressed', !!(days & 1 << i));
    b.onclick = () => { days ^= 1 << i; drawDays(); $('aDays').children[i].focus(); };
    return b;
  }));
  $('dateBox').hidden = days != 0;
}
function edit(a) {
  editing = a;
  days = a ? a.dias : 0;
  $('formTitle').textContent = a ? 'Editar aviso' : 'Novo aviso';
  $('aName').value = a ? a.nome : '';
  $('aHour').value = a ? a.hora : '';
  $('aDate').value = a && !a.dias ? a.data : '';
  $('aKind').value = a ? a.tipo : 'lembrete';
  $('aCancel').hidden = !a;
  drawDays();
  if (a) { $('alert').scrollIntoView({block:'start'}); $('aName').focus(); }
}
function whenText(a) {
  if (a.dias == 127) return 'Todo dia às ' + a.hora;
  if (a.dias == 62) return 'De segunda a sexta às ' + a.hora;
  if (a.dias) return FULL.filter((_, i) => a.dias & 1 << i).join(', ') + ' às ' + a.hora;
  const p = a.data.split('-').map(Number);
  return FULL[new Date(p[0], p[1] - 1, p[2]).getDay()] + ', ' + p[2] + '/' + p[1] + ' às ' + a.hora;
}
function fill(box, rows, empty) { box.replaceChildren(...(rows.length ? rows : [el('p', empty, 'dim')])); }

function render() {
  fill($('alerts'), [...state.avisos].sort((a, b) => a.quando - b.quando).map(a => {
    const row = el('div', null, 'row item'), txt = el('div', null, 'grow');
    txt.append(el('div', a.nome), el('div', a.tipo + ': ' + whenText(a), 'dim'));
    row.append(txt);
    if (a.tipo != 'timer') {
      const e = el('button', 'Editar', 'plain');
      e.onclick = () => edit(a);
      row.append(e);
    }
    const x = el('button', 'Apagar', 'plain bad');
    x.onclick = () => { if (confirm('Apagar “' + a.nome + '”?')) act('aviso', {op:'apagar', id:a.id, antigo:a.nome}, 'Aviso apagado'); };
    row.append(x);
    return row;
  }), 'Nenhum aviso marcado.');

  const g = state.google;
  fill($('events'), g.eventos.map(e => {
    const row = el('div', null, 'item');
    row.append(el('div', e.titulo), el('div', e.quando, 'dim'));
    return row;
  }), !g.configurada ? 'Não configurada. Veja em Ajustes.' : g.estado == 'ok' ? 'Nenhum compromisso nos próximos dias.' : 'Estado: ' + g.estado);

  $('lists').replaceChildren(...state.listas.map(l => {
    const card = el('div', null, 'card'), head = el('div', null, 'row');
    const del = el('button', 'Apagar lista', 'plain bad');
    del.onclick = () => { if (confirm('Apagar a lista “' + l.nome + '” inteira?')) act('lista', {op:'apagar', lista:l.nome}, 'Lista apagada'); };
    const name = el('strong', l.nome, 'grow');
    head.append(name, del);
    card.append(head);
    for (const i of l.itens) {
      const row = el('div', null, 'row item'), x = el('button', 'Tirar', 'plain');
      x.setAttribute('aria-label', 'Tirar ' + i);
      x.onclick = () => act('lista', {op:'remover', lista:l.nome, item:i});
      row.append(el('div', i, 'grow'), x);
      card.append(row);
    }
    const f = el('form', null, 'row'), inp = el('input');
    inp.maxLength = 60;
    inp.required = true;
    inp.placeholder = 'Novo item';
    inp.setAttribute('aria-label', 'Novo item em ' + l.nome);
    inp.dataset.list = l.nome;
    f.append(inp, el('button', 'Adicionar'));
    f.onsubmit = async ev => {
      ev.preventDefault();
      if (await act('lista', {op:'adicionar', lista:l.nome, item:inp.value}))
        document.querySelectorAll('#lists input').forEach(n => { if (n.dataset.list == l.nome) n.focus(); });
    };
    card.append(f);
    return card;
  }));

  $('vol').value = state.volume;
  $('volNow').textContent = state.volume;
  $('calState').textContent = g.configurada ? (g.estado == 'ok' ? 'Funcionando: ' + g.eventos.length + ' compromisso(s) nos próximos dias.' : 'Configurada. Estado: ' + g.estado + '.') : 'Não configurada.';
  $('calOff').hidden = !g.configurada;
}

$('login').onsubmit = async e => {
  e.preventDefault();
  if (await api('entrar', {codigo:$('code').value})) load();
};
$('alert').onsubmit = async e => {
  e.preventDefault();
  const b = {op:'salvar', nome:$('aName').value, hora:$('aHour').value, data:days ? '' : $('aDate').value, dias:days, tipo:$('aKind').value};
  if (editing) { b.id = editing.id; b.antigo = editing.nome; }
  if (await act('aviso', b, 'Aviso salvo')) edit(null);
};
$('aCancel').onclick = () => edit(null);
$('newList').onsubmit = async e => {
  e.preventDefault();
  if (await act('lista', {op:'adicionar', lista:$('lName').value, item:$('lItem').value}, 'Lista criada')) e.target.reset();
};
$('vol').oninput = () => $('volNow').textContent = $('vol').value;
$('vol').onchange = () => act('ajustes', {volume:+$('vol').value}, 'Volume salvo');
$('cal').onsubmit = async e => {
  e.preventDefault();
  if (await act('ajustes', {link:$('calUrl').value}, 'Salvo. A placa está baixando a agenda.')) { $('calUrl').value = ''; setTimeout(load, 12000); }
};
$('calOff').onclick = () => { if (confirm('Desligar a Google Agenda?')) act('ajustes', {link:''}, 'Agenda desligada'); };
document.querySelectorAll('nav button').forEach(b => b.onclick = () => { tab = b.dataset.tab; show(true); scrollTo(0, 0); });

async function load() {
  const d = await api('estado');
  if (!d) return;
  state = d;
  render();
  show(true);
}
document.addEventListener('visibilitychange', () => { if (!document.hidden && state) load(); });
edit(null);
load();
</script>
</body>
</html>
)HTML";
