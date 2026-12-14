#pragma once
#include <Arduino.h>
#include <vector>

// Listas e anotações ("anota arroz na lista de compras", "o que tem na lista?").
// Ficam salvas na memória permanente (sobrevivem a reinícios).
// Cada lista tem um nome (ex.: "compras", "tarefas", "notas") e itens curtos.

void listsBegin();
int listsAdd(const String &list, const std::vector<String> &items);     // retorna quantos entraram
int listsRemove(const String &list, const std::vector<String> &items);  // retorna quantos saíram
bool listsClear(const String &list);                                     // apaga a lista inteira
// Para a página da placa
std::vector<String> listsNames();
std::vector<String> listsItems(const String &list);
bool listsRemoveExact(const String &list, const String &item);  // só o item com esse nome exato
// Texto para o Gemini, ex.: "compras: arroz, feijao; notas: ligar para o dentista"
String listsDescribe();
