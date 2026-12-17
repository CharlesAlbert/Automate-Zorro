#include "WriteRules.h"
#include "../Engine/Text.h"

#include <algorithm>
#include <cwctype>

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
    if (!p) {
        error = L"'" + args[1] + L"' : position entière attendue.";
        return std::nullopt;
    }
    if (*p < -32768 || *p > 32767) {
        error = L"'" + args[1] + L"' : position hors de -32768..32767 (limite des notifications de curseur).";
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

std::optional<std::wstring> ZorroVersionFromTitle(const std::wstring& title)
{
    const std::wstring t = Trim(title);
    const size_t sp = t.find(L' ');
    if (sp == std::wstring::npos) return std::nullopt;
    const std::wstring product = t.substr(0, sp);
    if (product.size() < 5 || !IEquals(product.substr(0, 5), L"Zorro")) return std::nullopt;
    for (size_t i = 5; i < product.size(); ++i)
        if (!iswalnum(product[i])) return std::nullopt;
    size_t end = sp + 1;
    while (end < t.size() && (iswdigit(t[end]) || t[end] == L'.')) ++end;
    const std::wstring version = t.substr(sp + 1, end - sp - 1);
    if (version.empty() || !iswdigit(version.front()) || !iswdigit(version.back())) return std::nullopt;
    // Le numéro doit être suivi de la fin du titre ou d'un séparateur, pas d'une lettre (« 3.11b »).
    if (end < t.size() && t[end] != L' ') return std::nullopt;
    return product + L" " + version;
}

const std::vector<std::wstring>& ValidatedZorroVersions()
{
    static const std::vector<std::wstring> versions = { L"Zorro64 3.11" };
    return versions;
}

std::optional<std::wstring> WriteRefusalForTitle(const std::wstring& title)
{
    auto v = ZorroVersionFromTitle(title);
    if (!v) return L"version de Zorro illisible dans le titre « " + title + L" » : modification refusée.";
    for (const auto& ok : ValidatedZorroVersions())
        if (IEquals(*v, ok)) return std::nullopt;
    return L"version « " + *v + L" » non validée (validées : " + Join(ValidatedZorroVersions(), L", ") +
           L") : modification refusée. Lancer -inspect et faire valider la cartographie des contrôles.";
}

const PeriodScale& ValidatedPeriodScale()
{
    // Relevé par -period-scale sur la VM le 16/12/2026 (Zorro64 3.11), positions 1..19.
    static const PeriodScale scale{ 1, { L"1", L"2", L"3", L"4", L"5", L"10", L"15", L"20", L"30", L"45",
                                         L"60", L"90", L"120", L"180", L"240", L"360", L"480", L"720", L"1440" } };
    return scale;
}

bool SameDisplayedValue(const std::wstring& a, const std::wstring& b)
{
    auto x = ParseDouble(Trim(a));
    auto y = ParseDouble(Trim(b));
    if (x && y) return *x == *y;
    return IEquals(Trim(a), Trim(b));
}

std::optional<std::wstring> ValidatePeriodValue(const std::wstring& value)
{
    auto v = ParseDouble(Trim(value));
    if (!v || !(*v > 0)) return L"'" + value + L"' : période positive attendue (valeur affichée par Zorro, ex. 60).";
    return std::nullopt;
}

std::optional<std::wstring> ScaleProblem(const std::vector<std::wstring>& values)
{
    for (size_t i = 0; i < values.size(); ++i)
        for (size_t j = i + 1; j < values.size(); ++j)
            if (SameDisplayedValue(values[i], values[j]))
                return L"échelle ambiguë : la valeur « " + Trim(values[i]) + L" » apparaît aux rangs " +
                       std::to_wstring(i + 1) + L" et " + std::to_wstring(j + 1) + L".";
    return std::nullopt;
}

PeriodLookup PositionForPeriod(const PeriodScale& scale, long trackMin, long trackMax, const std::wstring& wanted)
{
    PeriodLookup r;
    if (scale.values.empty()) {
        r.error = L"échelle du curseur Period non relevée pour cette version de Zorro : lancer -period-scale "
                  L"et transmettre le résultat pour qu'elle soit validée.";
        return r;
    }
    if (auto problem = ScaleProblem(scale.values)) { r.error = *problem + L" Conversion refusée."; return r; }
    const long last = scale.firstPosition + static_cast<long>(scale.values.size()) - 1;
    if (trackMin != scale.firstPosition || trackMax != last) {
        r.error = L"la plage du curseur Period (" + std::to_wstring(trackMin) + L".." + std::to_wstring(trackMax) +
                  L") ne correspond pas à l'échelle validée (" + std::to_wstring(scale.firstPosition) + L".." +
                  std::to_wstring(last) + L") : refus. Relancer -period-scale.";
        return r;
    }
    for (size_t i = 0; i < scale.values.size(); ++i) {
        if (SameDisplayedValue(scale.values[i], wanted)) {
            r.ok = true;
            r.position = scale.firstPosition + static_cast<long>(i);
            return r;
        }
    }
    r.error = L"période « " + Trim(wanted) + L" » absente de l'échelle de Zorro : " + FormatPeriodScale(scale.values) + L".";
    return r;
}

std::wstring FormatPeriodScale(const std::vector<std::wstring>& values)
{
    return Join(values, L", ");
}

const std::vector<std::wstring>& LaunchableExecutables()
{
    static const std::vector<std::wstring> names = { L"Zorro64.exe" };
    return names;
}

std::optional<std::wstring> LaunchRefusal(const std::wstring& exeFileName, const std::wstring& processSetting)
{
    const std::wstring name = Trim(exeFileName);
    bool listed = false;
    for (const auto& n : LaunchableExecutables()) listed = listed || IEquals(name, n);
    if (!listed) return L"« " + name + L" » : seul Zorro64.exe peut être lancé.";
    const std::wstring process = Trim(processSetting);
    if (!process.empty() && !IEquals(process, L"Zorro64") && !IEquals(process, L"Zorro64.exe"))
        return L"-launch refusé : le réglage -process vise « " + process + L" », pas Zorro64.";
    return std::nullopt;
}

std::optional<std::wstring> BrokerSideEffect(const BrokerSideView& before, const BrokerSideView& after)
{
    if (!before.readable || !after.readable) return std::wstring(L"listes Account et Script illisibles");
    if (after.accountItems != before.accountItems)
        return L"le contenu de la liste Account a changé (" + std::to_wstring(before.accountItems.size()) + L" -> " +
               std::to_wstring(after.accountItems.size()) + L" entrée(s))";
    if (after.account != before.account)
        return L"la liste Account est passée de « " + before.account + L" » à « " + after.account + L" »";
    if (after.script != before.script)
        return L"la liste Script est passée de « " + before.script + L" » à « " + after.script + L" »";
    return std::nullopt;
}

} // namespace az::zorro
