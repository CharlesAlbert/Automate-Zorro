#pragma once
// Rapport de performance écrit par Zorro après un Test (Log\<script>.txt). Sans dépendance à Windows.
//
// Format relevé sur la VM (Zorro 3.112, 16/12/2026) : une ligne de titre, puis des lignes
// « libellé calé sur 20 caractères + valeur » :
//   Test CA_Swing_SRD , Zorro 3.112
//   Bar period          1 hour (avg 228 min)
//   Gross win/loss      2681$-3006$, -8151.8p, lr -319$
//   Profit factor       0.89 (PRR 0.74)
// suivies du tableau mensuel (« Year Jan Feb… ») et de l'analyse de portefeuille, non lus.
// Sans trade, Zorro n'écrit que l'en-tête (jusqu'à « Lot size » ou « Capital invested »).

#include "Performance.h"

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace az::zorro {

struct Report {
    bool found = false;                          // au moins une ligne « libellé  valeur »
    std::wstring title;                          // première ligne
    std::map<std::wstring, std::wstring> values; // libellé -> valeur (texte brut)

    std::wstring Value(const std::wstring& label) const;
};

// Analyse les lignes du rapport (arrêt au tableau mensuel ou à l'analyse de portefeuille).
Report ParseReport(const std::vector<std::wstring>& lines);

// Lit le fichier (UTF-8, sinon octets lus comme Latin-1), 1 Mio et 400 lignes au plus.
std::optional<std::vector<std::wstring>> ReadReportLines(const std::filesystem::path& file, std::wstring& error);

// Nombres d'une valeur, dans l'ordre, avec leur unité éventuelle ($, %, p) :
// « 2681$-3006$, -8151.8p, lr -319$ » -> 2681 $, -3006 $, -8151.8 p, -319 $.
struct ReportNumber {
    std::wstring text; // tel qu'écrit, sans unité (« -8151.8 »)
    wchar_t unit = 0;
};
std::vector<ReportNumber> NumbersIn(const std::wstring& value);

// Colonnes ajoutées au CSV de -results (en-têtes avec unité) et leurs valeurs pour un rapport
// (une valeur par colonne, vide si absente). Les indicateurs déjà présents dans les colonnes
// de la synthèse (PF, SR, Trades...) n'y sont pas répétés.
const std::vector<std::wstring>& ReportColumns();
std::vector<std::wstring> ReportRowValues(const Report& report);

// Complète les indicateurs de la synthèse absents des messages à partir du rapport
// (le script n'affiche pas toujours la synthèse). Renvoie le nombre de valeurs ajoutées.
int FillFromReport(Performance& perf, const Report& report);

} // namespace az::zorro
