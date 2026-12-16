#include "WriteRules.h"
#include "../Engine/Text.h"

#include <algorithm>

namespace az::zorro {

bool IsSpecialComboItem(const std::wstring& item)
{
    std::wstring t = Trim(item);
    return !t.empty() && t.front() == L'[';
}

ItemMatch MatchComboItem(const std::vector<std::wstring>& items, const std::wstring& wanted, const std::wstring& what)
{
    ItemMatch m;
    const std::wstring w = Trim(wanted);
    if (w.empty()) { m.error = L"nom de " + what + L" vide."; return m; }
    if (IsSpecialComboItem(w)) {
        m.error = L"« " + w + L" » est une entrée spéciale de Zorro (dialogue ou commande) : refusée.";
        return m;
    }
    std::vector<int> found;
    for (size_t i = 0; i < items.size(); ++i)
        if (IEquals(Trim(items[i]), w)) found.push_back(static_cast<int>(i));
    if (found.size() > 1) {
        m.error = L"plusieurs entrées correspondent à « " + w + L" » dans la liste des " + what + L"s : refus par prudence.";
        return m;
    }
    if (found.size() == 1) {
        if (IsSpecialComboItem(items[static_cast<size_t>(found[0])])) {
            m.error = L"« " + w + L" » est une entrée spéciale de Zorro : refusée.";
            return m;
        }
        m.index = found[0];
        return m;
    }
    // Absent : suggestion la plus proche (jamais une entrée spéciale).
    std::wstring best;
    size_t bestDist = std::max<size_t>(3, w.size() / 3 + 1);
    for (const auto& item : items) {
        if (IsSpecialComboItem(item)) continue;
        size_t d = EditDistance(ToLower(Trim(item)), ToLower(w));
        if (d < bestDist) { bestDist = d; best = Trim(item); }
    }
    m.error = what + L" « " + w + L" » absent de la liste de Zorro (" + std::to_wstring(items.size()) + L" entrées).";
    if (!best.empty()) m.error += L" Vouliez-vous dire « " + best + L" » ?";
    return m;
}

std::optional<std::wstring> ValidateItemName(const std::wstring& name, const std::wstring& what)
{
    std::wstring t = Trim(name);
    if (t.empty()) return L"nom de " + what + L" vide.";
    if (IsSpecialComboItem(t)) return L"« " + t + L" » est une entrée spéciale de Zorro (dialogue ou commande) : refusée.";
    return std::nullopt;
}

std::optional<SliderRequest> ParseSliderArgs(const std::vector<std::wstring>& args, std::wstring& error)
{
    if (args.size() != 2) { error = L"deux paramètres attendus : numéro du curseur (1 à 3) et position."; return std::nullopt; }
    auto n = ParseInt(Trim(args[0]));
    if (!n || *n < 1 || *n > 3) { error = L"'" + args[0] + L"' : numéro de curseur invalide (1, 2 ou 3)."; return std::nullopt; }
    auto p = ParseInt(Trim(args[1]));
    if (!p || *p < -1000000000LL || *p > 1000000000LL) {
        error = L"'" + args[1] + L"' : position entière attendue.";
        return std::nullopt;
    }
    SliderRequest r;
    r.number = static_cast<int>(*n);
    r.position = static_cast<long>(*p);
    return r;
}

std::optional<std::wstring> BusyReason(const std::wstring& idleLabel, const std::wstring& displayed)
{
    std::wstring d = Trim(displayed);
    // Les boutons Win32 peuvent porter un accélérateur (&Test).
    d.erase(std::remove(d.begin(), d.end(), L'&'), d.end());
    if (IEquals(d, idleLabel)) return std::nullopt;
    return L"le bouton " + idleLabel + L" affiche « " + Trim(displayed) + L" » au lieu de « " + idleLabel +
           L" » : Zorro semble occupé (script en cours ?).";
}

} // namespace az::zorro
