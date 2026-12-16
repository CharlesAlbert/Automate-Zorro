#pragma once
// Écriture JSON minimale (UTF-8, indentée), sans dépendance externe.

#include <string>
#include <vector>

namespace az {

class JsonWriter {
public:
    JsonWriter& BeginObject();
    JsonWriter& EndObject();
    JsonWriter& BeginArray();
    JsonWriter& EndArray();
    JsonWriter& Key(const std::wstring& k);
    JsonWriter& String(const std::wstring& v);
    JsonWriter& Number(long long v);
    JsonWriter& Number(double v);
    JsonWriter& Bool(bool v);
    JsonWriter& Null();

    // Raccourcis clé + valeur.
    JsonWriter& Field(const std::wstring& k, const std::wstring& v) { return Key(k).String(v); }
    JsonWriter& Field(const std::wstring& k, const wchar_t* v) { return Key(k).String(v); }
    JsonWriter& Field(const std::wstring& k, long long v) { return Key(k).Number(v); }
    JsonWriter& Field(const std::wstring& k, int v) { return Key(k).Number(static_cast<long long>(v)); }
    JsonWriter& Field(const std::wstring& k, long v) { return Key(k).Number(static_cast<long long>(v)); }
    JsonWriter& Field(const std::wstring& k, unsigned long v) { return Key(k).Number(static_cast<long long>(v)); }
    JsonWriter& Field(const std::wstring& k, bool v) { return Key(k).Bool(v); }

    const std::string& Str() const { return out_; }

    static std::string Escape(const std::wstring& s);

private:
    void BeforeValue();
    void Newline();
    std::string out_;
    std::vector<bool> hasItems_; // un niveau par objet/tableau ouvert
    bool afterKey_ = false;
};

// Champ CSV entre guillemets (séparateur ';' compatible avec Excel en français).
std::wstring CsvField(const std::wstring& v);

} // namespace az
