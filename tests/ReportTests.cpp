// Rapport de performance de Zorro (Log\<script>.txt), sans Windows.
// Extrait au format relevé sur la VM (Zorro 3.112), valeurs et nom de script fictifs ;
// le tableau mensuel et l'analyse de portefeuille (liste d'actifs) ne sont pas lus.

#include "TestFramework.h"
#include "../src/Zorro/Report.h"

#include <filesystem>
#include <fstream>

using namespace az::zorro;

namespace {
const std::vector<std::wstring> kReport = {
    L"Test S , Zorro 3.112",
    L"",
    L"Simulated account   History\\Assets.csv ",
    L"Bar period          1 hour (avg 200 min)",
    L"Total allocated     10000 bars",
    L"Test period         2025-02-03..2026-11-20 (4000 bars)",
    L"Lookback period     170 bars (26 days)",
    L"Backtest mode       Bars (slippage 5.0 sec)",
    L"Capital invested    20000$",
    L"",
    L"Gross win/loss      2500$-2800$, -8000.5p, lr -290$",
    L"Average profit      -160$/year, -13.50$/month, -0.62$/day",
    L"Max drawdown        -700$ 650.5% (MAE -750$)",
    L"Total down time     97% (TAE 45%)",
    L"Max down time       50 weeks from Feb 2025",
    L"Max open margin     10000$",
    L"Max open risk       200$",
    L"Trade volume        380000$ (210000$/year)",
    L"Transaction costs   -12.50$ spr, -190$ slp, 0$ rol, -900$ com",
    L"Capital required    10500$",
    L"",
    L"Number of trades    250 (140/year, 3/week)",
    L"Percent winning     33.0%",
    L"Max win/loss        170$ / -115$",
    L"Avg trade profit    -1.20$ -32.0p (+800.0p / -440.0p)",
    L"Avg trade slippage  -0.76$ -19.0p (+16.0p / -37.0p)",
    L"Avg trade bars      12 (+20 / -9)",
    L"Max trade bars      40 (6 days)",
    L"Time in market      78%",
    L"Max open trades     7",
    L"Max loss streak     11 (uncorrelated 15)",
    L"",
    L"Annual growth rate  -0.80% (ROI -0.85%)",
    L"Profit factor       0.89 (PRR 0.74)",
    L"Reward/Risk ratio   -0.4",
    L"Sharpe ratio        -0.43 (Sortino -0.48)",
    L"R2 coefficient      0.000",
    L"Ulcer index         100.0%",
    L"",
    L"Year Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec Total%",
    L"2025      -2   1  -0  -1  -0  -0  -0  -0  -1   0   0    -3",
    L"",
    L"Portfolio analysis  Perf  ProF  Win/Loss   Wgt%",
    L"AA:avg              .1000  1.98    3/4    -21.5  ",
};

std::wstring Column(const std::vector<std::wstring>& values, const std::wstring& header)
{
    const auto& cols = ReportColumns();
    for (size_t i = 0; i < cols.size() && i < values.size(); ++i)
        if (cols[i] == header) return values[i];
    return L"<absent>";
}
} // namespace

TEST(Report_NombresDUneValeur)
{
    auto n = NumbersIn(L"2681$-3006$, -8151.8p, lr -319$");
    CHECK_EQ(n.size(), 4u);
    if (n.size() == 4) {
        CHECK(n[0].text == L"2681" && n[0].unit == L'$');
        CHECK(n[1].text == L"-3006" && n[1].unit == L'$');
        CHECK(n[2].text == L"-8151.8" && n[2].unit == L'p');
        CHECK(n[3].text == L"-319" && n[3].unit == L'$');
    }
    n = NumbersIn(L"-1.28$ -32.1p (+800.8p / -443.6p)");
    CHECK_EQ(n.size(), 4u);
    if (n.size() == 4) CHECK(n[2].text == L"800.8");
    n = NumbersIn(L"12 ticks  16.3 pips range");
    CHECK_EQ(n.size(), 2u);
    if (n.size() == 2) CHECK(n[1].unit == 0); // « pips » n'est pas l'unité p
    CHECK(NumbersIn(L"R2 0.5").size() == 1u);  // pas de nombre au milieu d'un mot
    CHECK(NumbersIn(L"aucun").empty());
}

TEST(Report_LibellesEtArret)
{
    const Report r = ParseReport(kReport);
    CHECK(r.found);
    CHECK(r.title == L"Test S , Zorro 3.112");
    CHECK(r.Value(L"Bar period") == L"1 hour (avg 200 min)");
    CHECK(r.Value(L"Profit factor") == L"0.89 (PRR 0.74)");
    CHECK(r.Value(L"Simulated account") == L"History\\Assets.csv");
    CHECK(r.Value(L"AA:avg").empty());   // analyse de portefeuille non lue
    CHECK(r.Value(L"2025").empty());     // tableau mensuel non lu
}

TEST(Report_ColonnesDuCsv)
{
    const auto v = ReportRowValues(ParseReport(kReport));
    CHECK_EQ(v.size(), ReportColumns().size());
    CHECK(Column(v, L"Version_Zorro") == L"3.112");
    CHECK(Column(v, L"Bar_period") == L"1 hour");
    CHECK(Column(v, L"Periode_test") == L"2025-02-03..2026-11-20");
    CHECK(Column(v, L"Capital_investi_$") == L"20000");
    CHECK(Column(v, L"Gain_brut_$") == L"2500");
    CHECK(Column(v, L"Perte_brute_$") == L"-2800");
    CHECK(Column(v, L"Profit_an_$") == L"-160");
    CHECK(Column(v, L"DD_max_$") == L"-700");
    CHECK(Column(v, L"MAE_$") == L"-750");
    CHECK(Column(v, L"Temps_baisse_%") == L"97");
    CHECK(Column(v, L"Baisse_max") == L"50 weeks from Feb 2025");
    CHECK(Column(v, L"Volume_$") == L"380000");
    CHECK(Column(v, L"Spread_$") == L"-12.50");
    CHECK(Column(v, L"Slippage_$") == L"-190");
    CHECK(Column(v, L"Rollover_$") == L"0");
    CHECK(Column(v, L"Commission_$") == L"-900");
    CHECK(Column(v, L"Trades_an") == L"140");
    CHECK(Column(v, L"Gain_max_$") == L"170");
    CHECK(Column(v, L"Perte_max_$") == L"-115");
    CHECK(Column(v, L"Trade_moyen_$") == L"-1.20");
    CHECK(Column(v, L"Barres_max") == L"40");
    CHECK(Column(v, L"Temps_marche_%") == L"78");
    CHECK(Column(v, L"Trades_ouverts_max") == L"7");
    CHECK(Column(v, L"Pertes_suite_max") == L"11");
    CHECK(Column(v, L"ROI_%") == L"-0.85");
    CHECK(Column(v, L"PRR") == L"0.74");
    CHECK(Column(v, L"Reward_Risk") == L"-0.4");
    CHECK(Column(v, L"Sortino") == L"-0.48");
}

TEST(Report_SansTradeEnTeteSeul)
{
    // Rapport sans trade : Zorro n'écrit que l'en-tête.
    const Report r = ParseReport({ L"Test T BNP, Zorro 3.112", L"", L"Bar period          10 min (avg 39 min)",
                                   L"Test period         2025-04-01..2025-12-31 (9942 bars)", L"Lot size            1.00" });
    CHECK(r.found);
    CHECK(r.Value(L"Number of trades").empty());
    const auto v = ReportRowValues(r);
    CHECK(Column(v, L"Bar_period") == L"10 min");
    CHECK(Column(v, L"Trades_an").empty());
    Performance p;
    CHECK_EQ(FillFromReport(p, r), 0);
    CHECK(ReportRowValues(ParseReport({})).size() == ReportColumns().size());
    CHECK(!ParseReport({}).found);
}

TEST(Report_CompleteLaSynthese)
{
    const Report r = ParseReport(kReport);
    Performance p = ParsePerformance({});
    CHECK_EQ(FillFromReport(p, r), 13);
    CHECK(p.Get(L"Profit") == L"-300"); // 2500 - 2800
    CHECK(p.Get(L"MI") == L"-13.50");
    CHECK(p.Get(L"DD") == L"650.5");
    CHECK(p.Get(L"Capital") == L"10500");
    CHECK(p.Get(L"Trades") == L"250");
    CHECK(p.Get(L"WinRate") == L"33.0");
    CHECK(p.Get(L"Avg") == L"-32.0");
    CHECK(p.Get(L"Bars") == L"12");
    CHECK(p.Get(L"CAGR") == L"-0.80");
    CHECK(p.Get(L"PF") == L"0.89");
    CHECK(p.Get(L"SR") == L"-0.43");
    CHECK(p.Get(L"UI") == L"100.0");
    CHECK(p.Get(L"R2") == L"0.000");
    // Les valeurs lues dans les messages ont priorité.
    Performance q = ParsePerformance({ L"Trades 254  Win 33.1%  Avg -32.1p  Bars 12" });
    CHECK_EQ(FillFromReport(q, r), 9);
    CHECK(q.Get(L"Trades") == L"254");
}

TEST(Report_LectureDuFichier)
{
    namespace fs = std::filesystem;
    const fs::path f = fs::temp_directory_path() / "az_rapport.txt";
    {
        std::ofstream out(f, std::ios::binary);
        out << "Test S , Zorro 3.112\r\n\r\nBar period          1 hour (avg 200 min)\r\nMax down time       5 weeks \xE9t\xE9";
    }
    std::wstring err;
    auto lines = ReadReportLines(f, err);
    CHECK(lines.has_value());
    if (lines) {
        CHECK_EQ(lines->size(), 4u);
        CHECK((*lines)[2] == L"Bar period          1 hour (avg 200 min)");
        CHECK((*lines)[3] == L"Max down time       5 weeks été"); // Latin-1 accepté
    }
    std::error_code ec;
    fs::remove(f, ec);
    CHECK(!ReadReportLines(fs::temp_directory_path() / "az_absent_rapport.txt", err).has_value());
}
