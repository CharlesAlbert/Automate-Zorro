#pragma once
// Utilitaires de texte indépendants de la plate-forme (testables hors Windows).

#include <string>
#include <vector>
#include <optional>

namespace az {

std::wstring ToLower(const std::wstring& s);
std::wstring Trim(const std::wstring& s);
bool IEquals(const std::wstring& a, const std::wstring& b);
bool StartsWith(const std::wstring& s, const std::wstring& prefix);
std::wstring Join(const std::vector<std::wstring>& items, const std::wstring& sep);

// Conversion UTF-16 (Windows) / UTF-32 (Linux) -> UTF-8.
std::string ToUtf8(const std::wstring& s);
// UTF-8 -> chaîne large (séquences invalides remplacées par U+FFFD).
std::wstring FromUtf8(const std::string& s);

// Conversions numériques strictes : la chaîne entière doit être consommée.
std::optional<long long> ParseInt(const std::wstring& s);
std::optional<double> ParseDouble(const std::wstring& s);

// Distance d'édition, utilisée pour suggérer une commande proche.
size_t EditDistance(const std::wstring& a, const std::wstring& b);

} // namespace az
