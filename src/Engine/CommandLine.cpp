#include "CommandLine.h"
#include "Text.h"

#include <algorithm>
#include <cwctype>

namespace az {

namespace {

// Noms de commande en ASCII uniquement : iswalpha dépend de la locale et de la bibliothèque C.
bool IsAsciiLetter(wchar_t c) { return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z'); }
bool IsNameStart(wchar_t c) { return IsAsciiLetter(c); }
bool IsNameChar(wchar_t c) { return IsAsciiLetter(c) || (c >= L'0' && c <= L'9') || c == L'-' || c == L'_'; }

// Une commande commence par '-' suivi d'une lettre, hors guillemets,
// en début de texte ou après un blanc. "-5" ou "-0.5" restent des paramètres.
bool IsCommandStart(const std::wstring& t, size_t i)
{
    if (i >= t.size() || t[i] != L'-') return false;
    if (i + 1 >= t.size() || !IsNameStart(t[i + 1])) return false;
    return i == 0 || std::iswspace(t[i - 1]);
}

struct Piece {
    std::wstring value;
    bool quoted = false;      // au moins une partie entre guillemets
    bool empty = true;        // aucun caractère significatif
    size_t offset = 0;
};

} // namespace

std::wstring StripProgramName(const std::wstring& raw)
{
    size_t i = 0;
    while (i < raw.size() && std::iswspace(raw[i])) ++i;
    if (i < raw.size() && raw[i] == L'"') {
        ++i;
        while (i < raw.size() && raw[i] != L'"') ++i;
        if (i < raw.size()) ++i; // guillemet fermant
    } else {
        while (i < raw.size() && !std::iswspace(raw[i])) ++i;
    }
    while (i < raw.size() && std::iswspace(raw[i])) ++i;
    return raw.substr(i);
}

ParseResult ParseCommandSequence(const std::wstring& t)
{
    ParseResult result;
    size_t i = 0;
    const size_t n = t.size();

    std::wstring currentName;
    size_t currentOffset = 0;
    auto fail = [&](size_t off, const std::wstring& msg) {
        result.error = ParseError{ off, msg, currentName, currentOffset };
        return result;
    };

    while (true) {
        while (i < n && std::iswspace(t[i])) ++i;
        if (i >= n) break;

        if (!IsCommandStart(t, i)) {
            return fail(i, L"Une commande doit commencer par '-' suivi d'une lettre "
                           L"(un paramètre ne peut pas précéder la première commande).");
        }

        ParsedCommand cmd;
        cmd.offset = i;
        currentOffset = i;
        cmd.index = result.commands.size() + 1;
        size_t nameStart = i + 1;
        size_t j = nameStart;
        while (j < n && IsNameChar(t[j])) ++j;
        currentName = ToLower(t.substr(nameStart, j - nameStart));
        if (j < n && !std::iswspace(t[j])) {
            return fail(j, L"Caractère inattendu dans le nom de commande '" +
                               t.substr(i, j - i) + L"'. Séparer la commande de ses paramètres par un espace.");
        }
        cmd.spelledName = t.substr(i, j - i);
        cmd.name = ToLower(t.substr(nameStart, j - nameStart));
        if (!cmd.name.empty() && cmd.name.back() == L'-') {
            return fail(j - 1, L"Un nom de commande ne peut pas se terminer par '-'.");
        }

        // Zone des paramètres : jusqu'à la prochaine commande hors guillemets.
        std::vector<Piece> pieces;
        Piece cur;
        cur.offset = j;
        bool inQuotes = false;
        size_t quoteOffset = 0;
        bool anyContent = false;   // la zone contient autre chose que des blancs
        std::wstring pendingSpace; // blancs internes, conservés seulement s'ils sont suivis d'un caractère

        size_t k = j;
        for (; k < n; ++k) {
            wchar_t c = t[k];
            if (inQuotes) {
                if (c == L'"') {
                    if (k + 1 < n && t[k + 1] == L'"') { // "" -> guillemet littéral
                        cur.value += L'"';
                        ++k;
                    } else {
                        inQuotes = false;
                    }
                } else {
                    cur.value += c;
                }
                continue;
            }
            if (IsCommandStart(t, k)) break;
            if (c == L'"') {
                if (!cur.empty) cur.value += pendingSpace;
                pendingSpace.clear();
                if (cur.empty) cur.offset = k;
                inQuotes = true;
                quoteOffset = k;
                cur.quoted = true;
                cur.empty = false;
                anyContent = true;
                continue;
            }
            if (c == L',') {
                anyContent = true;
                pieces.push_back(cur);
                cur = Piece{};
                cur.offset = k + 1;
                pendingSpace.clear();
                continue;
            }
            if (std::iswspace(c)) {
                if (!cur.empty) pendingSpace += c;
                continue;
            }
            if (!cur.empty) cur.value += pendingSpace;
            pendingSpace.clear();
            if (cur.empty) cur.offset = k;
            cur.value += c;
            cur.empty = false;
            anyContent = true;
        }
        if (inQuotes) {
            return fail(quoteOffset, L"Guillemet ouvrant sans guillemet fermant.");
        }
        if (anyContent) {
            pieces.push_back(cur);
            for (const auto& p : pieces) {
                if (p.empty && !p.quoted) {
                    return fail(p.offset, L"Paramètre vide dans '" + cmd.spelledName +
                                              L"'. Utiliser \"\" pour passer une chaîne vide.");
                }
                cmd.args.push_back(p.value);
            }
        }
        cmd.argsBegin = j;
        cmd.argsEnd = k;
        result.commands.push_back(std::move(cmd));
        currentName.clear();
        i = k;
    }
    return result;
}

std::wstring FormatErrorPointer(const std::wstring& text, size_t offset,
                                const std::vector<MaskRange>& masks, size_t limit)
{
    // Texte affichable : plages masquées remplacées, coupé à limit.
    const std::wstring hidden = L"<masqué>";
    const size_t stop = std::min(limit, text.size());
    std::wstring shown;
    size_t shownOffset = std::wstring::npos;
    for (size_t i = 0; i < stop;) {
        const MaskRange* m = nullptr;
        for (const auto& r : masks)
            if (i == r.begin && r.end > r.begin) { m = &r; break; }
        if (m) {
            // Conserver le blanc qui sépare la commande de ses paramètres.
            if (shownOffset == std::wstring::npos && offset >= i && offset < m->end) shownOffset = shown.size();
            shown += L" " + hidden + L" ";
            i = std::min(m->end, stop);
            continue;
        }
        if (i == offset) shownOffset = shown.size();
        shown += text[i];
        ++i;
    }
    if (shownOffset == std::wstring::npos) shownOffset = shown.size();

    // Fenêtre autour de l'erreur pour les lignes longues.
    const size_t before = 50, after = 30;
    size_t start = shownOffset > before ? shownOffset - before : 0;
    size_t end = std::min(shown.size(), shownOffset + after);
    std::wstring line = (start > 0 ? L"..." : L"") + shown.substr(start, end - start) + (end < shown.size() ? L"..." : L"");
    size_t caret = (shownOffset - start) + (start > 0 ? 3 : 0);
    return L"  " + line + L"\n  " + std::wstring(caret, L' ') + L"^";
}

} // namespace az
