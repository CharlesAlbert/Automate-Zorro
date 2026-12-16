#include "Expect.h"
#include "../Engine/Text.h"

#include <cmath>

namespace az::zorro {

std::optional<Condition> ParseCondition(const std::wstring& text, std::wstring& error)
{
    const std::wstring t = Trim(text);
    static const wchar_t* const ops[] = { L">=", L"<=", L"!=", L">", L"<", L"=" }; // les doubles d'abord
    for (const wchar_t* op : ops) {
        const auto pos = t.find(op);
        if (pos == std::wstring::npos) continue;
        Condition c;
        c.key = Trim(t.substr(0, pos));
        c.op = op;
        c.text = t;
        const std::wstring v = Trim(t.substr(pos + std::wstring(op).size()));
        if (c.key.empty()) { error = L"« " + t + L" » : nom d'indicateur manquant."; return std::nullopt; }
        if (c.key.find_first_of(L"<>=!") != std::wstring::npos) { error = L"« " + t + L" » : opérateur mal écrit."; return std::nullopt; }
        auto d = ParseDouble(v);
        if (!d) {
            error = L"« " + t + L" » : nombre attendu après " + c.op + L" (décimales avec un point, ex. 1.5).";
            return std::nullopt;
        }
        c.value = *d;
        return c;
    }
    error = L"« " + t + L" » : opérateur attendu (>, >=, <, <=, = ou !=), ex. PF>1.";
    return std::nullopt;
}

std::optional<std::wstring> FindResultValue(const std::map<std::wstring, std::wstring>& result, const std::wstring& key)
{
    const std::wstring k = Trim(key);
    for (const auto& [name, value] : result) {
        std::wstring bare = name;
        for (const wchar_t* suffix : { L"_$", L"_%", L"_p" })
            if (bare.size() > 2 && bare.compare(bare.size() - 2, 2, suffix) == 0) { bare.resize(bare.size() - 2); break; }
        if (IEquals(k, name) || IEquals(k, bare)) return value;
    }
    return std::nullopt;
}

ConditionOutcome Evaluate(const Condition& c, const std::map<std::wstring, std::wstring>& result)
{
    ConditionOutcome o;
    auto v = FindResultValue(result, c.key);
    if (!v) { o.message = c.text + L" : indicateur inconnu"; return o; }
    if (v->empty()) { o.message = c.text + L" : valeur absente du résultat"; return o; }
    auto d = ParseDouble(*v);
    if (!d) { o.message = c.text + L" : valeur « " + *v + L" » non numérique"; return o; }
    const double x = *d, y = c.value;
    const double eps = 1e-9 * std::max(1.0, std::fabs(y));
    if (c.op == L">") o.ok = x > y;
    else if (c.op == L">=") o.ok = x >= y - eps;
    else if (c.op == L"<") o.ok = x < y;
    else if (c.op == L"<=") o.ok = x <= y + eps;
    else if (c.op == L"=") o.ok = std::fabs(x - y) <= eps;
    else if (c.op == L"!=") o.ok = std::fabs(x - y) > eps;
    o.message = c.text + L" : " + c.key + L" vaut " + *v + (o.ok ? L", respecté" : L", NON respecté");
    return o;
}

} // namespace az::zorro
