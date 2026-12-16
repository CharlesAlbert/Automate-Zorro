#include "Report.h"
#include "../Engine/Text.h"

#include <cmath>
#include <cwctype>
#include <fstream>
#include <iterator>

namespace az::zorro {

namespace fs = std::filesystem;

namespace {

bool IsDigit(wchar_t c) { return c >= L'0' && c <= L'9'; }

// Texte d'une valeur avant sa parenthèse : « 1 hour (avg 228 min) » -> « 1 hour ».
std::wstring BeforeParenthesis(const std::wstring& v)
{
    const auto p = v.find(L" (");
    return Trim(p == std::wstring::npos ? v : v.substr(0, p));
}

// Version de Zorro dans le titre : « Test CA_Swing_SRD , Zorro 3.112 » -> « 3.112 ».
std::wstring ZorroVersion(const std::wstring& title)
{
    const auto p = title.rfind(L"Zorro ");
    if (p == std::wstring::npos) return L"";
    std::wstring v;
    for (size_t i = p + 6; i < title.size() && (IsDigit(title[i]) || title[i] == L'.'); ++i) v += title[i];
    return v;
}

// Colonne : libellé du rapport et rang du nombre (ou texte avant parenthèse si index < 0).
struct ColumnSpec {
    const wchar_t* header;
    const wchar_t* label;
    int index; // -1 : texte avant parenthèse ; -2 : texte brut de la valeur ; -3 : version de Zorro (titre)
};

const std::vector<ColumnSpec>& Specs()
{
    static const std::vector<ColumnSpec> specs = {
        { L"Version_Zorro", L"", -3 },
        { L"Bar_period", L"Bar period", -1 },
        { L"Periode_test", L"Test period", -1 },
        { L"Capital_investi_$", L"Capital invested", 0 },
        { L"Gain_brut_$", L"Gross win/loss", 0 },
        { L"Perte_brute_$", L"Gross win/loss", 1 },
        { L"Profit_an_$", L"Average profit", 0 },
        { L"DD_max_$", L"Max drawdown", 0 },
        { L"MAE_$", L"Max drawdown", 2 },
        { L"Temps_baisse_%", L"Total down time", 0 },
        { L"Baisse_max", L"Max down time", -2 },
        { L"Marge_max_$", L"Max open margin", 0 },
        { L"Risque_max_$", L"Max open risk", 0 },
        { L"Volume_$", L"Trade volume", 0 },
        { L"Spread_$", L"Transaction costs", 0 },
        { L"Slippage_$", L"Transaction costs", 1 },
        { L"Rollover_$", L"Transaction costs", 2 },
        { L"Commission_$", L"Transaction costs", 3 },
        { L"Trades_an", L"Number of trades", 1 },
        { L"Gain_max_$", L"Max win/loss", 0 },
        { L"Perte_max_$", L"Max win/loss", 1 },
        { L"Trade_moyen_$", L"Avg trade profit", 0 },
        { L"Barres_max", L"Max trade bars", 0 },
        { L"Temps_marche_%", L"Time in market", 0 },
        { L"Trades_ouverts_max", L"Max open trades", 0 },
        { L"Pertes_suite_max", L"Max loss streak", 0 },
        { L"ROI_%", L"Annual growth rate", 1 },
        { L"PRR", L"Profit factor", 1 },
        { L"Reward_Risk", L"Reward/Risk ratio", 0 },
        { L"Sortino", L"Sharpe ratio", 1 },
    };
    return specs;
}

std::wstring Nth(const Report& r, const std::wstring& label, size_t index)
{
    const auto n = NumbersIn(r.Value(label));
    return index < n.size() ? n[index].text : std::wstring();
}

// Somme de deux nombres du rapport, écrite sans zéros inutiles (2 décimales au plus).
std::wstring Sum(const std::wstring& a, const std::wstring& b)
{
    auto x = ParseDouble(a), y = ParseDouble(b);
    if (!x || !y) return L"";
    const double s = std::round((*x + *y) * 100.0) / 100.0;
    wchar_t buf[64];
    swprintf(buf, 64, L"%.2f", s);
    std::wstring t = buf;
    while (!t.empty() && t.back() == L'0') t.pop_back();
    if (!t.empty() && t.back() == L'.') t.pop_back();
    return t == L"-0" ? L"0" : t;
}

} // namespace

std::wstring Report::Value(const std::wstring& label) const
{
    auto it = values.find(label);
    return it == values.end() ? std::wstring() : it->second;
}

Report ParseReport(const std::vector<std::wstring>& lines)
{
    Report r;
    bool titleSeen = false;
    for (const auto& raw : lines) {
        std::wstring line = raw;
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        if (!titleSeen) {
            if (Trim(line).empty()) continue;
            r.title = Trim(line);
            titleSeen = true;
            continue;
        }
        if (StartsWith(line, L"Year ") || StartsWith(line, L"Portfolio analysis") || StartsWith(line, L"Confidence level"))
            break;
        if (line.empty() || line[0] == L' ') continue;
        // Libellé : texte avant la première suite d'au moins deux espaces, dans les 20 premières colonnes.
        const auto gap = line.find(L"  ");
        if (gap == std::wstring::npos || gap == 0 || gap > 20) continue;
        const std::wstring label = Trim(line.substr(0, gap));
        const std::wstring value = Trim(line.substr(gap));
        if (label.empty() || value.empty()) continue;
        r.values[label] = value;
        r.found = true;
    }
    return r;
}

std::optional<std::vector<std::wstring>> ReadReportLines(const fs::path& file, std::wstring& error)
{
    std::ifstream in(file, std::ios::binary);
    if (!in) { error = L"lecture impossible : " + file.wstring(); return std::nullopt; }
    std::string bytes;
    bytes.resize(1 << 20);
    in.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    bytes.resize(static_cast<size_t>(in.gcount()));
    if (bytes.rfind("\xEF\xBB\xBF", 0) == 0) bytes.erase(0, 3);
    std::wstring text = FromUtf8(bytes);
    if (text.find(L'\xFFFD') != std::wstring::npos) {
        text.clear();
        for (unsigned char c : bytes) text += static_cast<wchar_t>(c);
    }
    std::vector<std::wstring> lines;
    std::wstring cur;
    for (wchar_t c : text) {
        if (c == L'\n') {
            if (!cur.empty() && cur.back() == L'\r') cur.pop_back();
            lines.push_back(cur);
            cur.clear();
            if (lines.size() >= 400) return lines;
        } else {
            cur += c;
        }
    }
    if (!cur.empty()) lines.push_back(cur);
    return lines;
}

std::vector<ReportNumber> NumbersIn(const std::wstring& v)
{
    std::vector<ReportNumber> r;
    size_t i = 0;
    while (i < v.size()) {
        size_t start = i;
        bool sign = (v[i] == L'-' || v[i] == L'+');
        size_t j = sign ? i + 1 : i;
        const bool startsNumber = j < v.size() && (IsDigit(v[j]) || (v[j] == L'.' && j + 1 < v.size() && IsDigit(v[j + 1])));
        // Pas de nombre au milieu d'un mot (R2, AC2...).
        const bool afterLetter = start > 0 && std::iswalpha(v[start - 1]);
        if (!startsNumber || afterLetter) { ++i; continue; }
        bool dot = false;
        while (j < v.size() && (IsDigit(v[j]) || (v[j] == L'.' && !dot))) {
            if (v[j] == L'.') dot = true;
            ++j;
        }
        ReportNumber n;
        n.text = v.substr(start, j - start);
        if (n.text.back() == L'.') n.text.pop_back();
        if (n.text[0] == L'+') n.text.erase(0, 1);
        if (j < v.size() && (v[j] == L'$' || v[j] == L'%')) n.unit = v[j++];
        else if (j < v.size() && v[j] == L'p' && (j + 1 >= v.size() || !std::iswalpha(v[j + 1]))) n.unit = v[j++];
        r.push_back(n);
        i = j;
    }
    return r;
}

const std::vector<std::wstring>& ReportColumns()
{
    static const std::vector<std::wstring> cols = [] {
        std::vector<std::wstring> c;
        for (const auto& s : Specs()) c.push_back(s.header);
        return c;
    }();
    return cols;
}

std::vector<std::wstring> ReportRowValues(const Report& r)
{
    std::vector<std::wstring> out;
    for (const auto& s : Specs()) {
        if (!r.found) { out.push_back(L""); continue; }
        switch (s.index) {
        case -3: out.push_back(ZorroVersion(r.title)); break;
        case -2: out.push_back(r.Value(s.label)); break;
        case -1: out.push_back(BeforeParenthesis(r.Value(s.label))); break;
        default: out.push_back(Nth(r, s.label, static_cast<size_t>(s.index))); break;
        }
    }
    return out;
}

int FillFromReport(Performance& perf, const Report& r)
{
    if (!r.found) return 0;
    const auto& keys = PerformanceKeys();
    if (perf.values.size() != keys.size()) perf.values.assign(keys.size(), L"");
    const std::pair<const wchar_t*, std::wstring> candidates[] = {
        { L"Profit", Sum(Nth(r, L"Gross win/loss", 0), Nth(r, L"Gross win/loss", 1)) },
        { L"MI", Nth(r, L"Average profit", 1) },
        { L"DD", Nth(r, L"Max drawdown", 1) },
        { L"Capital", Nth(r, L"Capital required", 0) },
        { L"Trades", Nth(r, L"Number of trades", 0) },
        { L"WinRate", Nth(r, L"Percent winning", 0) },
        { L"Avg", Nth(r, L"Avg trade profit", 1) },
        { L"Bars", Nth(r, L"Avg trade bars", 0) },
        { L"CAGR", Nth(r, L"Annual growth rate", 0) },
        { L"PF", Nth(r, L"Profit factor", 0) },
        { L"SR", Nth(r, L"Sharpe ratio", 0) },
        { L"UI", Nth(r, L"Ulcer index", 0) },
        { L"R2", Nth(r, L"R2 coefficient", 0) },
    };
    int added = 0;
    for (const auto& [key, value] : candidates) {
        if (value.empty()) continue;
        for (size_t i = 0; i < keys.size(); ++i) {
            if (keys[i] != key || !perf.values[i].empty()) continue;
            perf.values[i] = value;
            ++perf.found;
            ++added;
        }
    }
    return added;
}

} // namespace az::zorro
