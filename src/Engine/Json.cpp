#include "Json.h"
#include "Text.h"

#include <cstdio>

namespace az {

std::string JsonWriter::Escape(const std::wstring& s)
{
    std::string u = ToUtf8(s);
    std::string r = "\"";
    for (unsigned char c : u) {
        switch (c) {
        case '"': r += "\\\""; break;
        case '\\': r += "\\\\"; break;
        case '\n': r += "\\n"; break;
        case '\r': r += "\\r"; break;
        case '\t': r += "\\t"; break;
        default:
            if (c < 0x20) {
                char b[8];
                std::snprintf(b, sizeof b, "\\u%04x", c);
                r += b;
            } else {
                r += static_cast<char>(c);
            }
        }
    }
    return r + "\"";
}

void JsonWriter::Newline()
{
    out_ += "\n";
    out_.append(hasItems_.size() * 2, ' ');
}

void JsonWriter::BeforeValue()
{
    if (afterKey_) { afterKey_ = false; return; }
    if (!hasItems_.empty()) {
        if (hasItems_.back()) out_ += ",";
        hasItems_.back() = true;
        Newline();
    }
}

JsonWriter& JsonWriter::BeginObject() { BeforeValue(); out_ += "{"; hasItems_.push_back(false); return *this; }
JsonWriter& JsonWriter::BeginArray() { BeforeValue(); out_ += "["; hasItems_.push_back(false); return *this; }

JsonWriter& JsonWriter::EndObject()
{
    bool had = hasItems_.back();
    hasItems_.pop_back();
    if (had) Newline();
    out_ += "}";
    return *this;
}

JsonWriter& JsonWriter::EndArray()
{
    bool had = hasItems_.back();
    hasItems_.pop_back();
    if (had) Newline();
    out_ += "]";
    return *this;
}

JsonWriter& JsonWriter::Key(const std::wstring& k)
{
    BeforeValue();
    out_ += Escape(k) + ": ";
    afterKey_ = true;
    return *this;
}

JsonWriter& JsonWriter::String(const std::wstring& v) { BeforeValue(); out_ += Escape(v); return *this; }
JsonWriter& JsonWriter::Number(long long v) { BeforeValue(); out_ += std::to_string(v); return *this; }
JsonWriter& JsonWriter::Number(double v)
{
    BeforeValue();
    char b[64];
    std::snprintf(b, sizeof b, "%.17g", v);
    out_ += b;
    return *this;
}
JsonWriter& JsonWriter::Bool(bool v) { BeforeValue(); out_ += v ? "true" : "false"; return *this; }
JsonWriter& JsonWriter::Null() { BeforeValue(); out_ += "null"; return *this; }

std::wstring CsvField(const std::wstring& v)
{
    std::wstring r = L"\"";
    // Neutraliser l'interprétation en formule par Excel (= + - @, tabulation, retour chariot),
    // sauf pour un nombre (coordonnée négative d'un écran secondaire, -32000 d'une fenêtre réduite).
    if (!v.empty() && (v[0] == L'=' || v[0] == L'+' || v[0] == L'-' || v[0] == L'@' || v[0] == L'\t' || v[0] == L'\r') &&
        !ParseDouble(v))
        r += L'\'';
    for (wchar_t c : v) {
        if (c == L'"') r += L"\"\"";
        else if (c == L'\r' || c == L'\n') r += L' ';
        else r += c;
    }
    return r + L"\"";
}

} // namespace az
