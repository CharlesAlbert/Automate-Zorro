// Résultat chiffré et fichier CSV de -results (sans Windows).

#include "TestFramework.h"
#include "../src/Zorro/Performance.h"
#include "../src/Zorro/Report.h"

#include <filesystem>
#include <fstream>
#include <sstream>

using namespace az::zorro;

namespace {
// Lignes relevées sur la VM le 16/12/2026 (CA_Swing_SRD).
const std::vector<std::wstring> kVm = {
    L"", L"CA_Swing_SRD start", L"Error 047: AC no 2024 history (History\\AC_2024.t6)....",
    L"Test: CA_Swing_SRD  2025..2026", L"Assets History\\AssetsLiquidSRD.csv", L"",
    L"==================================================================",
    L"  CA_Swing_SRD : TERMINE (backtest, aucun ordre passe).",
    L"  Rapport : Log\\CA_Swing_SRD.txt (ligne Profit factor)",
    L"==================================================================",
    L"Loss -325$  MI -15.09$  DD 699.2%  Capital 10532$",
    L"Trades 254  Win 33.1%  Avg -32.1p  Bars 12",
    L"CAGR -0.91%  PF 0.89  SR -0.43  UI 100%  R2 0.00", L""
};
}

TEST(Perf_LignesDeLaVm)
{
    Performance p = ParsePerformance(kVm);
    CHECK_EQ(p.found, 13);
    CHECK(p.Get(L"Profit") == L"-325");
    CHECK(p.Get(L"MI") == L"-15.09");
    CHECK(p.Get(L"DD") == L"699.2");
    CHECK(p.Get(L"Capital") == L"10532");
    CHECK(p.Get(L"Trades") == L"254");
    CHECK(p.Get(L"WinRate") == L"33.1");
    CHECK(p.Get(L"Avg") == L"-32.1");
    CHECK(p.Get(L"PF") == L"0.89");
    CHECK(p.Get(L"R2") == L"0.00");
    CHECK(p.Summary().find(L"PF 0.89") != std::wstring::npos);
}

TEST(Perf_GainEtLignesEtrangeres)
{
    Performance p = ParsePerformance({ L"Win 1234$  MI 50.5$  DD 12%  Capital 5000$", L"Test: Workshop4 EUR/USD 2020..2024",
                                       L"Trades 10 bla", L"PF 2" });
    CHECK(p.Get(L"Profit") == L"1234");
    CHECK(p.Get(L"Trades").empty());   // « Trades 10 bla » : ligne non retenue
    CHECK(p.Get(L"PF").empty());       // une seule paire : non retenue
    CHECK_EQ(p.found, 4);
    CHECK_EQ(ParsePerformance({ L"AZ_Essai : fin" }).found, 0);
}

TEST(Perf_LigneCsv)
{
    ResultRow r;
    r.date = L"2026-12-16 14:10:01"; r.command = L"test"; r.status = L"OK"; r.durationSeconds = L"10";
    r.script = L"CA_Swing_SRD"; r.asset = L"AC"; r.period = L"60"; r.slider1 = L"0"; r.account = L"Demo";
    r.perf = ParsePerformance(kVm);
    r.message = L"=HYPERLIEN(\"x\")";
    std::wstring line = ResultsLine(r);
    CHECK(line.find(L";-325;-15,09;699,2;10532;254;33,1;-32,1;12;-0,91;0,89;-0,43;100;0,00;") != std::wstring::npos);
    CHECK(line.find(L"\"'=HYPERLIEN(\"\"x\"\")\"") != std::wstring::npos); // formule neutralisée
    CHECK(ResultsHeader().rfind(L"Date;Commande;Statut", 0) == 0);
    CHECK(ResultsHeader().find(L";Profit_$;MI_$;DD_%;Capital_$;Trades;WinRate_%;Avg_p;Bars;CAGR_%;PF;SR;UI_%;R2;") != std::wstring::npos);
}

TEST(Perf_FichierCreeEtCompleteSansMelange)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::path dir = fs::temp_directory_path() / "az-results-test";
    fs::remove_all(dir, ec);
    fs::path file = dir / "resultats.csv";
    ResultRow r;
    r.command = L"test"; r.status = L"OK";
    std::wstring err;
    CHECK(AppendResult(file, r, err));
    CHECK(AppendResult(file, r, err));
    std::string content;
    {
        std::ifstream in(file, std::ios::binary); // fermé avant la suppression (Windows)
        std::stringstream ss;
        ss << in.rdbuf();
        content = ss.str();
    }
    CHECK(content.rfind("\xEF\xBB\xBF" "Date;", 0) == 0);
    size_t lines = 0;
    for (char c : content) if (c == '\n') ++lines;
    CHECK_EQ(lines, size_t(3));
    std::ofstream(dir / "autre.csv", std::ios::binary) << "A;B\r\n";
    CHECK(!AppendResult(dir / "autre.csv", r, err));
    CHECK(err.find(L"autres colonnes") != std::wstring::npos);
    fs::remove_all(dir, ec);
}

TEST(Perf_CheminResultats)
{
    CHECK(!ValidateResultsPath(L"Logs\\resultats.csv").has_value());
    CHECK(!ValidateResultsPath(L"R.CSV").has_value());
    CHECK(ValidateResultsPath(L"resultats.txt").has_value());
    CHECK(ValidateResultsPath(L" ").has_value());
}

TEST(Perf_LigneLanceeSansSuivi)
{
    ResultRow r;
    r.date = L"2026-12-16 15:00:00"; r.command = L"action Chart"; r.status = kStatusUntracked;
    r.durationSeconds = L"5"; r.script = L"CA_Swing_SRD"; r.asset = L"AC"; r.account = L"Demo";
    r.message = L"Action Chart lancée, sans suivi";
    std::wstring line = ResultsLine(r);
    CHECK(line.find(L"\"LANCÉE SANS SUIVI\"") != std::wstring::npos);
    // Les colonnes de performance, du rapport et d'archive sont vides entre « Compte » et « Message ».
    std::wstring expected = L"\"Demo\"";
    for (size_t i = 0; i < PerformanceKeys().size() + ReportColumns().size() + 1; ++i) expected += L";\"\"";
    expected += L";\"Action Chart";
    CHECK(line.find(expected) != std::wstring::npos);
}
