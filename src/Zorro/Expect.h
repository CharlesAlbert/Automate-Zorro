#pragma once
// Seuils sur le résultat du dernier calcul (-expect PF>1, DD<50). Sans dépendance à Windows.

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace az::zorro {

struct Condition {
    std::wstring key;   // tel qu'écrit (PF, DD, Commission_$...)
    std::wstring op;    // > >= < <= = !=
    double value = 0;
    std::wstring text;  // condition d'origine, pour les messages
};

// « PF>1 », « DD <= 50 », « Trades>=100 » ; décimales avec un point (la virgule sépare les
// paramètres). Erreur : nullopt et message.
std::optional<Condition> ParseCondition(const std::wstring& text, std::wstring& error);

// Valeur d'un indicateur dans le résultat (clés = en-têtes du CSV : PF, DD_%, Commission_$...).
// Le nom se compare sans tenir compte des majuscules, avec ou sans unité (_$, _%, _p).
std::optional<std::wstring> FindResultValue(const std::map<std::wstring, std::wstring>& result, const std::wstring& key);

struct ConditionOutcome {
    bool ok = false;
    std::wstring message; // « PF 0.89 > 1 : non »
};
ConditionOutcome Evaluate(const Condition& c, const std::map<std::wstring, std::wstring>& result);

} // namespace az::zorro
