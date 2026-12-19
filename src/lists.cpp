#include "lists.h"
#include <Preferences.h>
#include "config.h"
#include "display.h"

// Memória: namespace "listas". A chave "_nomes" guarda os nomes das listas (um por linha);
// cada lista fica numa chave "l0".."l9" com os itens separados por linha.
static Preferences prefs;
static std::vector<String> names;

static std::vector<String> split(const String &s) {
  std::vector<String> out;
  int start = 0;
  while (start < (int)s.length()) {
    int nl = s.indexOf('\n', start);
    if (nl < 0) nl = s.length();
    String item = s.substring(start, nl);
    if (item.length()) out.push_back(item);
    start = nl + 1;
  }
  return out;
}

static String join(const std::vector<String> &v, const char *sep) {
  String s;
  for (size_t i = 0; i < v.size(); i++) {
    if (i) s += sep;
    s += v[i];
  }
  return s;
}

static String norm(String s) {  // sem maiúsculas nem espaços nas pontas
  s.trim();
  s.toLowerCase();
  return s;
}

// Para comparar: também sem acentos (o Gemini ora escreve "açúcar", ora "acucar")
static String plain(const String &s) { return norm(toAscii(s.c_str())); }

static String key(size_t i) { return "l" + String(i); }

static void saveNames() { prefs.putString("_nomes", join(names, "\n")); }

static int findList(const String &list) {
  String n = plain(list);
  for (size_t i = 0; i < names.size(); i++)
    if (plain(names[i]) == n) return i;
  return -1;
}

static std::vector<String> load(int idx) { return split(prefs.getString(key(idx).c_str(), "")); }
static void store(int idx, const std::vector<String> &items) { prefs.putString(key(idx).c_str(), join(items, "\n")); }

void listsBegin() {
  prefs.begin("listas", false);
  names = split(prefs.getString("_nomes", ""));
}

int listsAdd(const String &list, const std::vector<String> &items) {
  String name = norm(list.length() ? list : String("notas"));
  int idx = findList(name);
  if (idx < 0) {
    if (names.size() >= LISTS_MAX) return 0;
    names.push_back(name);
    idx = names.size() - 1;
    saveNames();
    store(idx, {});
  }
  std::vector<String> cur = load(idx);
  int added = 0;
  for (String it : items) {
    it.trim();
    it.replace("\n", " ");
    if (!it.length() || cur.size() >= LIST_ITEMS_MAX) continue;
    bool dup = false;
    for (auto &c : cur) dup |= plain(c) == plain(it);
    if (!dup) { cur.push_back(it); added++; }
  }
  store(idx, cur);
  return added;
}

int listsRemove(const String &list, const std::vector<String> &items) {
  int idx = findList(list);
  if (idx < 0) return 0;
  std::vector<String> cur = load(idx), keep;
  int removed = 0;
  for (auto &c : cur) {
    bool match = false;
    for (auto &it : items) {
      String a = plain(c), b = plain(it);
      if (b.length() && (a == b || a.indexOf(b) >= 0 || b.indexOf(a) >= 0)) match = true;
    }
    if (match) removed++;
    else keep.push_back(c);
  }
  store(idx, keep);
  return removed;
}

bool listsClear(const String &list) {
  int idx = findList(list);
  if (idx < 0) return false;
  // Tira a lista e reposiciona as seguintes (as chaves seguem a ordem dos nomes)
  for (size_t i = idx; i + 1 < names.size(); i++) store(i, load(i + 1));
  prefs.remove(key(names.size() - 1).c_str());
  names.erase(names.begin() + idx);
  saveNames();
  return true;
}

std::vector<String> listsNames() { return names; }

std::vector<String> listsItems(const String &list) {
  int idx = findList(list);
  return idx < 0 ? std::vector<String>() : load(idx);
}

bool listsRemoveExact(const String &list, const String &item) {
  int idx = findList(list);
  if (idx < 0) return false;
  std::vector<String> cur = load(idx);
  for (size_t i = 0; i < cur.size(); i++) {
    if (cur[i] != item) continue;
    cur.erase(cur.begin() + i);
    store(idx, cur);
    return true;
  }
  return false;
}

String listsDescribe() {
  String s;
  for (size_t i = 0; i < names.size(); i++) {
    std::vector<String> items = load(i);
    if (s.length()) s += "; ";
    s += names[i] + ": " + (items.empty() ? String("(vazia)") : join(items, ", "));
  }
  return s;
}
