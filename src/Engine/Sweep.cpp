#include "Sweep.h"
#include "Text.h"

namespace az {

namespace {

// Plage « a..b » ou « a..b/pas » d'entiers ; nullopt si ce n'est pas une plage.
std::optional<std::vector<std::wstring>> ExpandRange(const std::wstring& v, std::wstring& error)
{
    const auto dots = v.find(L"..");
    if (dots == std::wstring::npos) return std::nullopt;
    std::wstring from = Trim(v.substr(0, dots)), rest = v.substr(dots + 2), to, step = L"1";
    const auto slash = rest.find(L'/');
    to = Trim(slash == std::wstring::npos ? rest : rest.substr(0, slash));
    if (slash != std::wstring::npos) step = Trim(rest.substr(slash + 1));
    auto a = ParseInt(from), b = ParseInt(to), s = ParseInt(step);
    if (!a || !b || !s) { error = L"plage « " + v + L" » : entiers attendus (ex. 10..50 ou 10..50/10)."; return std::vector<std::wstring>{}; }
    if (*s <= 0) { error = L"plage « " + v + L" » : pas strictement positif attendu."; return std::vector<std::wstring>{}; }
    if (*a > *b) { error = L"plage « " + v + L" » : début supérieur à la fin."; return std::vector<std::wstring>{}; }
    std::vector<std::wstring> r;
    for (long long x = *a;; x += *s) {
        if (r.size() >= kMaxSweepValues) {
            error = L"plage « " + v + L" » : plus de " + std::to_wstring(kMaxSweepValues) + L" valeurs.";
            return std::vector<std::wstring>{};
        }
        r.push_back(std::to_wstring(x));
        // Sortie avant l'addition ; écart calculé en non signé (x <= b) : aucun dépassement,
        // même avec des bornes extrêmes de signes opposés.
        if (static_cast<unsigned long long>(*b) - static_cast<unsigned long long>(x) < static_cast<unsigned long long>(*s)) break;
    }
    return r;
}

} // namespace

std::optional<SweepPlan> ParseSweep(const Args& args, std::wstring& error)
{
    if (args.size() < 2) { error = L"un réglage puis au moins une valeur attendus."; return std::nullopt; }
    SweepPlan p;
    p.setting = ToLower(Trim(args[0]));
    std::wstring sliderNumber;
    if (p.setting == L"period") p.command = L"period";
    else if (p.setting == L"asset") p.command = L"asset";
    else if (p.setting == L"slider1" || p.setting == L"slider2" || p.setting == L"slider3") {
        p.command = L"slider";
        sliderNumber = p.setting.substr(6);
    } else {
        error = L"réglage « " + Trim(args[0]) + L" » inconnu (period, slider1, slider2, slider3 ou asset).";
        return std::nullopt;
    }
    for (size_t i = 1; i < args.size(); ++i) {
        const std::wstring v = Trim(args[i]);
        if (v.empty()) { error = L"valeur vide."; return std::nullopt; }
        std::wstring rangeError;
        auto range = ExpandRange(v, rangeError);
        if (!rangeError.empty()) { error = rangeError; return std::nullopt; }
        if (range && p.command == L"asset") { error = L"plage « " + v + L" » : pas de plage pour asset."; return std::nullopt; }
        if (range) p.values.insert(p.values.end(), range->begin(), range->end());
        else p.values.push_back(v);
        if (p.values.size() > kMaxSweepValues) {
            error = L"plus de " + std::to_wstring(kMaxSweepValues) + L" valeurs dans un balayage.";
            return std::nullopt;
        }
    }
    for (const auto& v : p.values)
        p.argsPerValue.push_back(p.command == L"slider" ? Args{ sliderNumber, v } : Args{ v });
    return p;
}

} // namespace az
