#pragma once
// Résultat chiffré d'un calcul Zorro, lu dans les lignes de la fenêtre de messages,
// et écriture d'une ligne par calcul dans un fichier CSV (-results). Sans dépendance à Windows.
//
// Lignes de synthèse de Zorro (relevé VM du 16/12/2026) :
//   Loss -325$  MI -15.09$  DD 699.2%  Capital 10532$
//   Trades 254  Win 33.1%  Avg -32.1p  Bars 12
//   CAGR -0.91%  PF 0.89  SR -0.43  UI 100%  R2 0.00

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace az::zorro {

// Indicateurs reconnus, dans l'ordre des colonnes du CSV.
// Profit : « Win 123$ » ou « Loss -325$ » ; WinRate : « Win 33.1% ».
const std::vector<std::wstring>& PerformanceKeys();

// Unité d'un indicateur pour l'en-tête CSV : « _$ », « _% », « _p » (pips) ou rien.
std::wstring PerformanceUnitSuffix(const std::wstring& key);

struct Performance {
    std::vector<std::wstring> values; // une valeur par clé de PerformanceKeys(), vide si absente
    int found = 0;                    // nombre d'indicateurs trouvés

    std::wstring Get(const std::wstring& key) const;
    std::wstring Summary() const;     // « PF 0.89, CAGR -0.91%... » pour le journal
};

// Analyse les lignes ; une ligne n'est retenue que si elle est entièrement faite de paires
// « Nom valeur » et contient au moins deux indicateurs connus. Les dernières valeurs gagnent.
Performance ParsePerformance(const std::vector<std::wstring>& lines);

// Statuts de la colonne Statut. « Lancée sans suivi » : -action sans calcul ni message dans
// le délai de démarrage (décision du demandeur) ; les colonnes de performance restent vides.
inline const wchar_t* const kStatusOk = L"OK";
inline const wchar_t* const kStatusFailed = L"ÉCHEC";
inline const wchar_t* const kStatusUntracked = L"LANCÉE SANS SUIVI";

// Ligne de résultat d'un calcul.
struct ResultRow {
    std::wstring date, command, status, durationSeconds;
    std::wstring script, asset, period, slider1, slider2, slider3, account;
    Performance perf;
    std::vector<std::wstring> report; // une valeur par colonne de ReportColumns() (Report.h), ou vide
    std::wstring archive;             // sous-dossier de -archive, vide sans archivage
    std::wstring message;
};

std::wstring ResultsHeader();
std::wstring ResultsLine(const ResultRow& row); // sans fin de ligne

// Ajoute la ligne au fichier (créé avec BOM UTF-8 et en-tête s'il n'existe pas ou est vide).
// Refuse un fichier existant dont l'en-tête diffère (colonnes changées) : pas de mélange.
bool AppendResult(const std::filesystem::path& file, const ResultRow& row, std::wstring& error);

// Validation du nom de fichier de -results.
std::optional<std::wstring> ValidateResultsPath(const std::wstring& path);

} // namespace az::zorro
