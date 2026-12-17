// Règles de -trade et -stop (sans Windows). Spécification : docs/Trade.md.

#include "TestFramework.h"
#include "../src/Zorro/Archive.h"
#include "../src/Zorro/TradeRules.h"

#include <filesystem>
#include <fstream>

using namespace az;
using namespace az::zorro;

namespace {
Configuration Cfg(const std::string& text) { return ParseConfiguration(text, L"test.ini"); }

const char* kIni =
    "[Trade]\nTrade=Real\nScript=CA_Screener_SRD_Rejeu\nBroker=CA-Bourse\n"
    "[Trade]\nTrade=Demo\nScript=CA_AssetsCA_Verification\n";
} // namespace

TEST(Trade_Parametres)
{
    CHECK(!ValidateTradeArgs({ L"CA_Screener_SRD_Rejeu", L"CA-Bourse" }));
    CHECK(!ValidateTradeArgs({ L"S", L"B", L"120" }));
    CHECK(ValidateTradeArgs({ L"S" }));
    CHECK(ValidateTradeArgs({ L"", L"B" }));
    CHECK(ValidateTradeArgs({ L"S", L"  " }));
    CHECK(ValidateTradeArgs({ L"[New Script]", L"B" }));
    CHECK(ValidateTradeArgs({ L"S", L"B", L"0" }));
    CHECK(ValidateTradeArgs({ L"S", L"B", L"4000" }));
    CHECK(OptionalSeconds({ L"S", L"B" }, 2, 60) == 60);
    CHECK(OptionalSeconds({ L"S", L"B", L"90" }, 2, 60) == 90);
    // -stop : garder ou fermer obligatoire, sans valeur par défaut.
    CHECK(!ValidateStopArgs({ L"garder" }));
    CHECK(!ValidateStopArgs({ L"garder", L"30" }));
    // fermer : de nouveau accepté à l'analyse (étape 2b : « Close open trades? » observé).
    CHECK(!ValidateStopArgs({ L"FERMER", L"30" }));
    CHECK(!ValidateStopArgs({ L"fermer" }));
    CHECK(ValidateStopArgs({ L"fermer", L"0" }));
    CHECK(ValidateStopArgs({}));
    CHECK(ValidateStopArgs({ L"oui" }));
    CHECK(ValidateStopArgs({ L"garder", L"-1" }));
    CHECK(ParseStopMode(L" Garder ") == StopMode::Keep);
    CHECK(ParseStopMode(L"fermer") == StopMode::Close);
    CHECK(!ParseStopMode(L"ferme"));
}

TEST(Trade_DoubleCleExacte)
{
    CHECK(!DoubleKeyRefusal(L"CA_Screener_SRD_Rejeu", L"CA-Bourse", L" ca_screener_srd_rejeu ", L"CA-BOURSE"));
    // Aucune correspondance partielle.
    CHECK(DoubleKeyRefusal(L"CA", L"CA-Bourse", L"CA_Screener_SRD_Rejeu", L"CA-Bourse"));
    CHECK(DoubleKeyRefusal(L"CA_Screener_SRD_Rejeu", L"CA-Bourse", L"CA", L"CA-Bourse"));
    CHECK(DoubleKeyRefusal(L"CA_Screener_SRD_Rejeu", L"CA", L"CA_Screener_SRD_Rejeu", L"CA-Bourse"));
    CHECK(DoubleKeyRefusal(L"CA_Screener*", L"CA-Bourse", L"CA_Screener_SRD_Rejeu", L"CA-Bourse"));
    // Vide ou illisible : refus.
    CHECK(DoubleKeyRefusal(L"S", L"B", L"", L"B"));
    CHECK(DoubleKeyRefusal(L"S", L"B", L"S", L"  "));
    auto r = DoubleKeyRefusal(L"CA_Swing_SRD", L"CA-Bourse", L"CA_Screener_SRD_Rejeu", L"CA-Bourse");
    CHECK(r && r->find(L"CA_Swing_SRD") != std::wstring::npos);
}

TEST(Trade_DroitAuClic)
{
    const Configuration c = Cfg(kIni);
    CHECK(c.valid());
    // Real sur ce script et ce broker : démo et réel.
    CHECK(EvaluateTradeStart(c, L"CA_Screener_SRD_Rejeu", L"CA-Bourse", L"CA_Screener_SRD_Rejeu", L"CA-Bourse", L"Real", TradeRight::Real).allowed);
    CHECK(EvaluateTradeStart(c, L"CA_Screener_SRD_Rejeu", L"CA-Bourse", L"CA_Screener_SRD_Rejeu", L"CA-Bourse", L"Demo", TradeRight::Real).allowed);
    // -trade-limit restreint.
    CHECK(!EvaluateTradeStart(c, L"CA_Screener_SRD_Rejeu", L"CA-Bourse", L"CA_Screener_SRD_Rejeu", L"CA-Bourse", L"Real", TradeRight::Demo).allowed);
    CHECK(!EvaluateTradeStart(c, L"CA_Screener_SRD_Rejeu", L"CA-Bourse", L"CA_Screener_SRD_Rejeu", L"CA-Bourse", L"Demo", TradeRight::None).allowed);
    // Demo : compte réel ou incertain refusé.
    CHECK(EvaluateTradeStart(c, L"CA_AssetsCA_Verification", L"CA-Bourse", L"CA_AssetsCA_Verification", L"CA-Bourse", L"Demo", TradeRight::Real).allowed);
    CHECK(!EvaluateTradeStart(c, L"CA_AssetsCA_Verification", L"CA-Bourse", L"CA_AssetsCA_Verification", L"CA-Bourse", L"Real", TradeRight::Real).allowed);
    CHECK(!EvaluateTradeStart(c, L"CA_AssetsCA_Verification", L"CA-Bourse", L"CA_AssetsCA_Verification", L"CA-Bourse", L"", TradeRight::Real).allowed);
    CHECK(!EvaluateTradeStart(c, L"CA_AssetsCA_Verification", L"CA-Bourse", L"CA_AssetsCA_Verification", L"CA-Bourse", L"Live", TradeRight::Real).allowed);
    // Script sans section : refus ; double clé fausse : refus même avec le droit.
    CHECK(!EvaluateTradeStart(c, L"CA_Swing_SRD", L"CA-Bourse", L"CA_Swing_SRD", L"CA-Bourse", L"Demo", TradeRight::Real).allowed);
    auto k = EvaluateTradeStart(c, L"CA", L"CA-Bourse", L"CA_Screener_SRD_Rejeu", L"CA-Bourse", L"Demo", TradeRight::Real);
    CHECK(!k.allowed && k.reason.find(L"double clé") != std::wstring::npos);
    // Sans fichier : aucun droit.
    CHECK(!EvaluateTradeStart(NoConfiguration(), L"S", L"B", L"S", L"B", L"Demo", TradeRight::Real).allowed);
    // -trade-limit : absent = aucune restriction, illisible = Non.
    CHECK(TradeLimitFromSetting(L"") == TradeRight::Real);
    CHECK(TradeLimitFromSetting(L"Demo") == TradeRight::Demo);
    CHECK(TradeLimitFromSetting(L"???") == TradeRight::None);
}

TEST(Trade_DroitDuStop)
{
    const Configuration c = Cfg(kIni);
    // garder : toujours permis, même sans fichier.
    CHECK(EvaluateStop(StopMode::Keep, NoConfiguration(), L"", L"", L"", TradeRight::None).allowed);
    // fermer : droit Trade=Real exigé, quel que soit le compte affiché.
    CHECK(EvaluateStop(StopMode::Close, c, L"CA_Screener_SRD_Rejeu", L"CA-Bourse", L"Demo", TradeRight::Real).allowed);
    CHECK(!EvaluateStop(StopMode::Close, c, L"CA_AssetsCA_Verification", L"CA-Bourse", L"Demo", TradeRight::Real).allowed);
    CHECK(!EvaluateStop(StopMode::Close, c, L"CA_Screener_SRD_Rejeu", L"CA-Bourse", L"Demo", TradeRight::Demo).allowed);
    CHECK(EvaluateStop(StopMode::Close, c, L"CA_Screener_SRD_Rejeu", L"CA-Bourse", L"Demo", TradeRight::Real).reason.find(L"droit Real exigé") != std::wstring::npos);
    CHECK(EvaluateStop(StopMode::Close, c, L"CA_Screener_SRD_Rejeu", L"CA-Bourse", L"Real", TradeRight::Real).allowed);
    CHECK(!EvaluateStop(StopMode::Close, c, L"CA_Screener_SRD_Rejeu", L"CA-Bourse", L"Real", TradeRight::Demo).allowed);
    CHECK(!EvaluateStop(StopMode::Close, c, L"CA_AssetsCA_Verification", L"CA-Bourse", L"Real", TradeRight::Real).allowed);
    CHECK(!EvaluateStop(StopMode::Close, c, L"CA_Swing_SRD", L"CA-Bourse", L"Demo", TradeRight::Real).allowed);
    CHECK(!EvaluateStop(StopMode::Close, c, L"", L"CA-Bourse", L"Demo", TradeRight::Real).allowed);
    CHECK(!EvaluateStop(StopMode::Close, NoConfiguration(), L"S", L"B", L"Demo", TradeRight::Real).allowed);
}

TEST(Trade_SessionParLeBoutonTrade)
{
    CHECK(ClassifyActivity(L"Test", L"Train", L"Trade") == ZorroActivity::Idle);
    CHECK(ClassifyActivity(L"&Test", L"&Train", L"&Trade") == ZorroActivity::Idle);
    // Session Trade : bouton Trade sur « Stop » (observé le 17/12/2026).
    CHECK(ClassifyActivity(L"Test", L"Train", L"Stop") == ZorroActivity::TradeSession);
    // Le bouton Test sur « Stop » est un calcul, jamais une session Trade.
    CHECK(ClassifyActivity(L"Stop", L"Train", L"Trade") == ZorroActivity::Calculation);
    CHECK(ClassifyActivity(L"Test", L"Stop", L"Trade") == ZorroActivity::Calculation);
    // Illisible : inconnu.
    CHECK(ClassifyActivity(L"Test", L"Train", std::nullopt) == ZorroActivity::Unknown);
    CHECK(ClassifyActivity(std::nullopt, L"Train", L"Trade") == ZorroActivity::Unknown);
}

TEST(Trade_FiltrageDesMessages)
{
    const std::vector<std::wstring> lines = {
        L"CA_AssetsCA_Verification start", L"Login 0 CA-Bourse..", L"!CA-Bourse : session obtenue (compte 12345678)",
        L"Trade: CA_AssetsCA_Verification AC 2026-12-16", L"Assets History\\AssetsCAC40.csv",
        L"Error 047: AC no 2024 history", L"Error 053: broker refuse", L"[ASSETS-CA] AC prix=49.70", L"Logout.. ok" };
    const auto shown = TradeLinesToShow(lines, { L"047" });
    CHECK(shown == (std::vector<std::wstring>{ L"Trade: CA_AssetsCA_Verification AC 2026-12-16", L"Error 047: AC no 2024 history",
                                               L"Error 053: broker refuse" }));
    for (const auto& l : shown) CHECK(l.find(L"12345678") == std::wstring::npos);
    CHECK(IsTradeStartLine(L"  Trade: X AC 2026-12-16"));
    CHECK(!IsTradeStartLine(L"Trades 254  Win 33.1%"));
    CHECK(IsLogoutLine(L"Logout.. ok"));
    CHECK(IsBarLine(L"[1: Thu 26-12-17 01:29] (49.70)"));
    CHECK(IsBarLine(L"  [123: Fri 26-12-18 09:00]"));
    CHECK(!IsBarLine(L"[ASSETS-CA] AC prix=49.70"));
    CHECK(!IsBarLine(L"[Stop] at 23:51"));
    CHECK(!IsBarLine(L"[: x]"));
    CHECK(!IsLogoutLine(L"Login 0 CA-Bourse.."));
}

TEST(Trade_DialogueStopTrading)
{
    CHECK(IsStopTradingDialog({ L"Zorro64", { L"Stop trading?" }, { kIdYes, kIdNo } }));
    CHECK(IsStopTradingDialog({ L"Zorro64", { L"  Stop trading?  " }, { kIdNo, kIdYes } }));
    // Autre texte, bouton manquant ou supplémentaire, texte en plus : non reconnu.
    CHECK(!IsStopTradingDialog({ L"Zorro64", { L"Close open trades?" }, { kIdYes, kIdNo } }));
    CHECK(!IsStopTradingDialog({ L"Zorro64", { L"Stop trading" }, { kIdYes, kIdNo } }));
    CHECK(!IsStopTradingDialog({ L"Zorro64", { L"Stop trading?" }, { kIdYes } }));
    CHECK(!IsStopTradingDialog({ L"Zorro64", { L"Stop trading?" }, { kIdYes, kIdNo, 2 } }));
    CHECK(!IsStopTradingDialog({ L"Zorro64", { L"Stop trading?" }, { 1, 2 } }));
    CHECK(!IsStopTradingDialog({ L"Zorro64", { L"Stop trading?", L"Positions ouvertes : 3" }, { kIdYes, kIdNo } }));
    CHECK(!IsStopTradingDialog({ L"Zorro64", {}, { kIdYes, kIdNo } }));
    // « Close open trades? » (étape 2b) : même rigueur.
    CHECK(IsCloseTradesDialog({ L"Zorro64", { L"Close open trades?" }, { kIdYes, kIdNo } }));
    CHECK(IsCloseTradesDialog({ L"Zorro64", { L" close open trades? " }, { kIdNo, kIdYes } }));
    CHECK(!IsCloseTradesDialog({ L"Zorro64", { L"Stop trading?" }, { kIdYes, kIdNo } }));
    CHECK(!IsCloseTradesDialog({ L"Zorro64", { L"Close open trades" }, { kIdYes, kIdNo } }));
    CHECK(!IsCloseTradesDialog({ L"Zorro64", { L"Close open trades?" }, { kIdYes, kIdNo, 2 } }));
    CHECK(!IsCloseTradesDialog({ L"Zorro64", { L"Close open trades?" }, { kIdYes, kIdYes } }));
    CHECK(!IsCloseTradesDialog({ L"Zorro64", { L"Close open trades?", L"3 trades" }, { kIdYes, kIdNo } }));
}

TEST(Trade_SuiviDuDemarrage)
{
    auto run = [](std::vector<TradeObservation> obs) {
        TradeStartMonitor m(15, 60);
        TradeStartState s = TradeStartState::WaitingStart;
        for (const auto& o : obs) s = m.Feed(o);
        return s;
    };
    // Démarrage confirmé puis fin du suivi : succès.
    CHECK(run({ { 1, true }, { 10, true, false, true }, { 60, true, false, true } }) == TradeStartState::Started);
    // Bouton occupé sans ligne « Trade: » à la fin du suivi : non confirmé.
    CHECK(run({ { 1, true }, { 60, true } }) == TradeStartState::NotConfirmed);
    // Fin naturelle après la ligne « Trade: » (CA_AssetsCA_Verification) : succès.
    CHECK(run({ { 1, true, false, true }, { 20, false, false, true }, { 20.5, false, false, true } }) == TradeStartState::EndedByItself);
    // Script arrêté avant de démarrer (garde-fou de CA_Swing_SRD) : échec.
    CHECK(run({ { 1, true }, { 1.5, false }, { 2, false } }) == TradeStartState::EndedWithoutStart);
    // Un seul relevé au repos ne suffit pas.
    CHECK(run({ { 1, true, false, true }, { 2, false, false, true } }) == TradeStartState::Running);
    // Dialogue ou erreur : échec immédiat, même session démarrée.
    CHECK(run({ { 1, true, false, true }, { 2, true, true, true } }) == TradeStartState::Dialog);
    CHECK(run({ { 1, true, false, true }, { 2, true, false, true, true } }) == TradeStartState::Error);
    // Bouton illisible (Zorro qui ne répond pas pendant la connexion au broker) : jamais un succès ;
    // toléré moins de 20 s ; au-delà, ou encore illisible à la fin du suivi : inconnu.
    auto unreadable = [](double t) { TradeObservation u{ t, false, false, true }; u.buttonUnreadable = true; return u; };
    CHECK(run({ { 1, true, false, true }, unreadable(2), unreadable(10), unreadable(22.5) }) == TradeStartState::Unknown);
    CHECK(run({ unreadable(0.5), unreadable(1), unreadable(15) }) == TradeStartState::WaitingStart);
    CHECK(run({ unreadable(0.5), unreadable(12), { 12.5, true }, { 30, true, false, true }, { 60, true, false, true } }) == TradeStartState::Started);
    CHECK(run({ { 1, true, false, true }, unreadable(50), unreadable(60) }) == TradeStartState::Unknown);
    CHECK(run({ { 1, true, false, true }, unreadable(2), { 3, true, false, true }, unreadable(22), { 60, true, false, true } }) == TradeStartState::Started);
    CHECK(!IsSuccess(TradeStartState::Unknown));
    // Aucune réaction.
    CHECK(run({ { 5, false }, { 15, false } }) == TradeStartState::NoReaction);
    // Les états finaux sont définitifs.
    TradeStartMonitor m(15, 60);
    m.Feed({ 1, true, true });
    CHECK(m.Feed({ 2, true, false, true }) == TradeStartState::Dialog);
    CHECK(IsSuccess(TradeStartState::Started) && IsSuccess(TradeStartState::EndedByItself));
    CHECK(!IsSuccess(TradeStartState::NotConfirmed) && !IsSuccess(TradeStartState::EndedWithoutStart));
}

TEST(Trade_ArchiveHorsDepotGit)
{
    namespace fs = std::filesystem;
    const fs::path base = fs::temp_directory_path() / "az-trade-git-test";
    std::error_code ec;
    fs::remove_all(base, ec);
    fs::create_directories(base / "depot" / ".git");
    fs::create_directories(base / "depot" / "Archives");
    fs::create_directories(base / "ailleurs");
    // Dossier dans le dépôt, existant ou non : refusé.
    CHECK(GitRepositoryContaining(base / "depot" / "Archives").has_value());
    CHECK(GitRepositoryContaining(base / "depot" / "Archives" / "pas-encore-cree").has_value());
    CHECK(GitRepositoryContaining(base / "depot") == std::filesystem::weakly_canonical(base / "depot"));
    // .git sous forme de fichier (sous-module, worktree) : aussi un dépôt.
    fs::create_directories(base / "wt" / "x");
    std::ofstream(base / "wt" / ".git") << "gitdir: ailleurs\n";
    CHECK(GitRepositoryContaining(base / "wt" / "x").has_value());
    // Hors dépôt (si le dossier temporaire n'est pas lui-même dans un dépôt).
    if (!GitRepositoryContaining(fs::temp_directory_path())) CHECK(!GitRepositoryContaining(base / "ailleurs"));
    fs::remove_all(base, ec);
}
