#include "Performance.h"
#include "Report.h"
#include "../Engine/Json.h"
#include "../Engine/Text.h"

#include <fstream>
#include <sstream>

namespace az::zorro {

namespace {

// Unité d'une valeur : $, %, p ou rien.
bool SplitValue(const std::wstring& token, std::wstring& number, wchar_t& unit)
{
    if (token.empty()) return false;
    unit = 0;
    std::wstring n = token;
    wchar_t last = n.back();
    if (last == L'$' || last == L'%' || last == L'p') { unit = last; n.pop_back(); }
    if (!ParseDouble(n)) return false;
    number = n;
    return true;
}

int KeyIndex(const std::wstring& key)
{
    const auto& keys = PerformanceKeys();
    for (size_t i = 0; i < keys.size(); ++i)
        if (keys[i] == key) return static_cast<int>(i);
    return -1;
}

std::vector<std::wstring> Tokens(const std::wstring& line)
{
    std::vector<std::wstring> t;
    std::wistringstream in(line);
    std::wstring w;
    while (in >> w) t.push_back(w);
    return t;
}

// Nombre au format attendu par un tableur français : virgule décimale, sans guillemets.
std::wstring CsvNumberOrText(const std::wstring& v)
{
    if (!v.empty() && ParseDouble(v)) {
        std::wstring r = v;
        for (auto& c : r) if (c == L'.') c = L',';
        return r;
    }
    return CsvField(v);
}

} // namespace

const std::vector<std::wstring>& PerformanceKeys()
{
    static const std::vector<std::wstring> keys = {
        L"Profit", L"MI", L"DD", L"Capital", L"Trades", L"WinRate", L"Avg", L"Bars",
        L"CAGR", L"PF", L"SR", L"UI", L"R2"
    };
    return keys;
}

std::wstring PerformanceUnitSuffix(const std::wstring& key)
{
    if (key == L"Profit" || key == L"MI" || key == L"Capital") return L"_$";
    if (key == L"DD" || key == L"WinRate" || key == L"CAGR" || key == L"UI") return L"_%";
    if (key == L"Avg") return L"_p";
    return L"";
}

std::wstring Performance::Get(const std::wstring& key) const
{
    int i = KeyIndex(key);
    return i < 0 || static_cast<size_t>(i) >= values.size() ? std::wstring() : values[static_cast<size_t>(i)];
}

std::wstring Performance::Summary() const
{
    std::vector<std::wstring> parts;
    const auto& keys = PerformanceKeys();
    for (size_t i = 0; i < keys.size() && i < values.size(); ++i)
        if (!values[i].empty()) parts.push_back(keys[i] + L" " + values[i]);
    return Join(parts, L", ");
}

Performance ParsePerformance(const std::vector<std::wstring>& lines)
{
    Performance p;
    p.values.assign(PerformanceKeys().size(), L"");
    for (const auto& line : lines) {
        const auto t = Tokens(line);
        if (t.size() < 4 || t.size() % 2 != 0) continue;
        std::vector<std::pair<int, std::wstring>> pairs;
        bool ok = true;
        for (size_t i = 0; i < t.size() && ok; i += 2) {
            std::wstring number;
            wchar_t unit = 0;
            if (!SplitValue(t[i + 1], number, unit)) { ok = false; break; }
            const std::wstring name = t[i];
            std::wstring key;
            if ((name == L"Win" || name == L"Loss") && unit == L'$') key = L"Profit";
            else if (name == L"Win" && unit == L'%') key = L"WinRate";
            else if (name == L"MI" || name == L"DD" || name == L"Capital" || name == L"Trades" || name == L"Avg" ||
                     name == L"Bars" || name == L"CAGR" || name == L"PF" || name == L"SR" || name == L"UI" || name == L"R2")
                key = name;
            else { ok = false; break; } // nom inconnu : pas une ligne de synthèse
            if (key == L"Profit" && name == L"Loss" && !number.empty() && number[0] != L'-') number = L"-" + number;
            pairs.push_back({ KeyIndex(key), number });
        }
        if (!ok || pairs.size() < 2) continue;
        for (const auto& [index, number] : pairs) {
            if (p.values[static_cast<size_t>(index)].empty()) ++p.found;
            p.values[static_cast<size_t>(index)] = number;
        }
    }
    return p;
}

std::wstring ResultsHeader()
{
    std::vector<std::wstring> cols = { L"Date", L"Commande", L"Statut", L"Duree_s", L"Script", L"Actif", L"Period",
                                       L"Slider1", L"Slider2", L"Slider3", L"Compte" };
    // Unités dans l'en-tête : les valeurs sont écrites sans unité.
    for (const auto& k : PerformanceKeys()) cols.push_back(k + PerformanceUnitSuffix(k));
    for (const auto& c : ReportColumns()) cols.push_back(c);
    cols.push_back(L"Archive");
    cols.push_back(L"Message");
    return Join(cols, L";");
}

std::wstring ResultsLine(const ResultRow& r)
{
    std::vector<std::wstring> f = {
        CsvField(r.date), CsvField(r.command), CsvField(r.status), CsvNumberOrText(r.durationSeconds),
        CsvField(r.script), CsvField(r.asset), CsvNumberOrText(r.period),
        CsvNumberOrText(r.slider1), CsvNumberOrText(r.slider2), CsvNumberOrText(r.slider3), CsvField(r.account)
    };
    for (const auto& k : PerformanceKeys()) f.push_back(CsvNumberOrText(r.perf.Get(k)));
    // Rapport : les nombres en virgule décimale ; les textes (périodes, version) entre guillemets.
    // La version de Zorro (3.112) reste du texte, pour ne pas devenir le nombre 3,112.
    const auto& reportCols = ReportColumns();
    for (size_t i = 0; i < reportCols.size(); ++i) {
        const std::wstring v = i < r.report.size() ? r.report[i] : std::wstring();
        f.push_back(reportCols[i] == L"Version_Zorro" ? CsvField(v) : CsvNumberOrText(v));
    }
    f.push_back(CsvField(r.archive));
    f.push_back(CsvField(r.message));
    return Join(f, L";");
}

bool AppendResult(const std::filesystem::path& file, const ResultRow& row, std::wstring& error)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    const bool fresh = !fs::exists(file, ec) || fs::file_size(file, ec) == 0;
    const std::string header = ToUtf8(ResultsHeader());
    if (!fresh) {
        std::ifstream in(file, std::ios::binary);
        std::string first;
        std::getline(in, first);
        if (first.rfind("\xEF\xBB\xBF", 0) == 0) first.erase(0, 3);
        if (!first.empty() && first.back() == '\r') first.pop_back();
        if (first != header) {
            error = L"le fichier " + file.wstring() + L" existe avec d'autres colonnes : choisir un autre fichier.";
            return false;
        }
    } else if (file.has_parent_path()) {
        fs::create_directories(file.parent_path(), ec);
    }
    std::ofstream out(file, std::ios::binary | std::ios::app);
    if (!out) { error = L"écriture impossible : " + file.wstring(); return false; }
    if (fresh) out << "\xEF\xBB\xBF" << header << "\r\n";
    out << ToUtf8(ResultsLine(row)) << "\r\n";
    if (!out) { error = L"écriture impossible : " + file.wstring(); return false; }
    return true;
}

std::optional<std::wstring> ValidateResultsPath(const std::wstring& path)
{
    std::wstring t = Trim(path);
    if (t.empty()) return L"nom de fichier vide.";
    if (!IEquals(std::filesystem::path(t).extension().wstring(), L".csv")) return L"'" + t + L"' : extension .csv attendue.";
    return std::nullopt;
}

} // namespace az::zorro
