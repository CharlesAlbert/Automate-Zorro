#pragma once
// Recherche, lecture et application du fichier de configuration.

#include "Context.h"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace az {

// Cherche <workingDir>/<exeStem>.ini, ou le fichier du réglage "config" (-config), le lit,
// et applique ses options sans écraser celles de la ligne de commande.
// Renvoie un message d'erreur si le fichier est invalide ou si -config désigne un fichier absent.
std::optional<std::wstring> LoadConfiguration(Context& ctx, const std::filesystem::path& workingDir,
                                              const std::wstring& exeStem);

// Configuration effective et origine de chaque valeur, pour -dry-run et le journal.
std::vector<std::wstring> DescribeConfiguration(const Context& ctx);

// Restriction -trade-limit de la ligne de commande (Real si absente).
TradeRight TradeLimit(const Context& ctx);

} // namespace az
