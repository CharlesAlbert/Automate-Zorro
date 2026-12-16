#include "Ini.h"
#include "Text.h"

namespace az {

namespace {

bool IsValidUtf8(const std::string& s, size_t& badOffset)
{
    for (size_t i = 0; i < s.size();) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        size_t len = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 0;
        if (len == 0 || i + len > s.size()) { badOffset = i; return false; }
        for (size_t k = 1; k < len; ++k) {
            if ((static_cast<unsigned char>(s[i + k]) >> 6) != 0x2) { badOffset = i; return false; }
        }
        i += len;
    }
    return true;
}

} // namespace

IniDocument ParseIni(const std::string& bytes)
{
    IniDocument doc;
    std::string data = bytes;
    if (data.size() >= 3 && data.compare(0, 3, "\xEF\xBB\xBF") == 0) data.erase(0, 3);

    size_t bad = 0;
    if (!IsValidUtf8(data, bad)) {
        int line = 1;
        for (size_t i = 0; i < bad; ++i) if (data[i] == '\n') ++line;
        doc.errors.push_back({ line, L"Fichier non encodé en UTF-8 (enregistrer le fichier en UTF-8)." });
        return doc;
    }

    const std::wstring text = FromUtf8(data);
    int lineNo = 0;
    size_t pos = 0;
    while (pos <= text.size()) {
        size_t eol = text.find(L'\n', pos);
        std::wstring raw = text.substr(pos, eol == std::wstring::npos ? std::wstring::npos : eol - pos);
        pos = eol == std::wstring::npos ? text.size() + 1 : eol + 1;
        ++lineNo;
        if (!raw.empty() && raw.back() == L'\r') raw.pop_back();

        std::wstring line = Trim(raw);
        if (line.empty() || line[0] == L';' || line[0] == L'#') continue;

        if (line[0] == L'[') {
            if (line.back() != L']') {
                doc.errors.push_back({ lineNo, L"En-tête de section mal formé (']' attendu en fin de ligne)." });
                continue;
            }
            std::wstring name = Trim(line.substr(1, line.size() - 2));
            if (name.empty() || name.find_first_of(L"[]") != std::wstring::npos) {
                doc.errors.push_back({ lineNo, L"Nom de section vide ou invalide." });
                continue;
            }
            doc.sections.push_back({ name, lineNo, {} });
            continue;
        }

        size_t eq = line.find(L'=');
        if (eq == std::wstring::npos) {
            doc.errors.push_back({ lineNo, L"Ligne incomprise : ni section, ni Clé=Valeur, ni commentaire." });
            continue;
        }
        std::wstring key = Trim(line.substr(0, eq));
        std::wstring value = Trim(line.substr(eq + 1));
        if (key.empty()) {
            doc.errors.push_back({ lineNo, L"Clé vide avant '='." });
            continue;
        }
        if (doc.sections.empty()) {
            doc.errors.push_back({ lineNo, L"Clé '" + key + L"' avant toute section." });
            continue;
        }
        auto& entries = doc.sections.back().entries;
        bool duplicate = false;
        for (const auto& e : entries) {
            if (IEquals(e.key, key)) {
                doc.errors.push_back({ lineNo, L"Clé '" + key + L"' déjà définie ligne " + std::to_wstring(e.line) +
                                                   L" dans la même section." });
                duplicate = true;
                break;
            }
        }
        if (!duplicate) entries.push_back({ key, value, lineNo });
    }
    return doc;
}

} // namespace az
