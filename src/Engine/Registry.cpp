#include "Registry.h"
#include "Text.h"

#include <algorithm>
#include <stdexcept>

namespace az {

const wchar_t* ToString(ErrorPolicy p)
{
    switch (p) {
    case ErrorPolicy::Stop: return L"stop";
    case ErrorPolicy::Continue: return L"continue";
    case ErrorPolicy::Ask: return L"ask";
    }
    return L"?";
}

void Registry::Add(CommandSpec spec)
{
    std::wstring key = ToLower(spec.name);
    if (specs_.count(key)) throw std::logic_error("Commande déclarée deux fois");
    spec.name = key;
    specs_.emplace(key, std::move(spec));
}

const CommandSpec* Registry::Find(const std::wstring& name) const
{
    auto it = specs_.find(ToLower(name));
    return it == specs_.end() ? nullptr : &it->second;
}

std::vector<const CommandSpec*> Registry::All() const
{
    std::vector<const CommandSpec*> r;
    for (const auto& kv : specs_) r.push_back(&kv.second);
    std::stable_sort(r.begin(), r.end(), [](const CommandSpec* a, const CommandSpec* b) {
        return a->category < b->category;
    });
    return r;
}

std::wstring Registry::Suggest(const std::wstring& unknownName) const
{
    std::wstring best;
    size_t bestDist = 3; // au-delà de 2 modifications, aucune suggestion
    for (const auto& kv : specs_) {
        size_t d = EditDistance(ToLower(unknownName), kv.first);
        if (d < bestDist) { bestDist = d; best = kv.first; }
    }
    return best;
}

std::wstring DescribeInvocation(const CommandSpec& spec, const Args& args)
{
    std::wstring s = L"-" + spec.name;
    if (args.empty()) return s;
    if (spec.sensitiveArgs) return s + L" " + Redacted();
    std::vector<std::wstring> quoted;
    for (const auto& a : args) {
        bool needQuotes = a.empty() || a.find_first_of(L" \t,\"") != std::wstring::npos;
        if (!needQuotes) { quoted.push_back(a); continue; }
        std::wstring q = L"\"";
        for (wchar_t c : a) { if (c == L'"') q += L"\"\""; else q += c; }
        quoted.push_back(q + L"\"");
    }
    return s + L" " + Join(quoted, L", ");
}

} // namespace az
