// Règles de -test et -train (sans Windows).

#include "TestFramework.h"
#include "../src/Zorro/RunRules.h"

using namespace az::zorro;

namespace {
RunObservation Obs(double t, bool idle, bool changed = false, bool dialog = false, bool moved = false)
{
    RunObservation o;
    o.elapsed = t; o.buttonIdle = idle; o.messagesChanged = changed; o.newDialog = dialog; o.messagesMoved = moved;
    return o;
}
}

TEST(Run_DelaiParametre)
{
    CHECK(!ValidateRunTimeout({}).has_value());
    CHECK(!ValidateRunTimeout({ L"600" }).has_value());
    CHECK(!ValidateRunTimeout({ L"0.5" }).has_value());
    CHECK(ValidateRunTimeout({ L"0" }).has_value());
    CHECK(ValidateRunTimeout({ L"-3" }).has_value());
    CHECK(ValidateRunTimeout({ L"abc" }).has_value());
    CHECK(ValidateRunTimeout({ L"90000" }).has_value());
    CHECK_EQ(RunTimeoutSeconds({}, 30.0), 30.0);
    CHECK_EQ(RunTimeoutSeconds({ L"600" }, 30.0), 600.0);
}

TEST(Run_CalculNormal)
{
    RunMonitor m(10, 60);
    CHECK(m.Feed(Obs(0.5, true)) == RunState::WaitingStart);
    CHECK(m.Feed(Obs(1.0, false)) == RunState::Running);      // bouton « Stop »
    CHECK(m.Feed(Obs(5.0, false, true)) == RunState::Running);
    CHECK(m.Feed(Obs(6.0, true, true)) == RunState::Running); // repos, à confirmer
    CHECK(m.Feed(Obs(6.5, true, true)) == RunState::Finished);
    CHECK(m.SawBusyButton());
    CHECK(m.Feed(Obs(7.0, false)) == RunState::Finished);     // état final définitif
}

TEST(Run_CalculTresCourt)
{
    // Terminé avant la première observation : seul le changement des messages le révèle.
    // Sans bouton vu occupé, il faut 3 s de calme (bouton au repos, messages inchangés).
    RunMonitor m(10, 60);
    CHECK(m.Feed(Obs(0.5, true, true, false, true)) == RunState::Running);
    CHECK(m.Feed(Obs(1.0, true, true)) == RunState::Running);
    CHECK(m.Feed(Obs(3.0, true, true)) == RunState::Running);
    CHECK(m.Feed(Obs(3.5, true, true)) == RunState::Finished);
    CHECK(!m.SawBusyButton());
}

TEST(Run_CompilationPuisBoutonOccupeTardivement)
{
    // « Compiling... » écrit, bouton encore au repos pendant 2 s, puis Stop : pas de fin prématurée.
    RunMonitor m(10, 600);
    CHECK(m.Feed(Obs(0.5, true, true, false, true)) == RunState::Running);  // Compiling...
    CHECK(m.Feed(Obs(1.0, true, true)) == RunState::Running);
    CHECK(m.Feed(Obs(1.5, true, true, false, true)) == RunState::Running);  // autre ligne
    CHECK(m.Feed(Obs(2.5, true, true)) == RunState::Running);
    CHECK(m.Feed(Obs(3.0, false, true)) == RunState::Running);              // bouton sur Stop
    CHECK(m.Feed(Obs(100, false, true, false, true)) == RunState::Running);
    CHECK(m.Feed(Obs(100.5, true, true)) == RunState::Running);
    CHECK(m.Feed(Obs(101, true, true)) == RunState::Finished);
    CHECK(m.SawBusyButton());
}

TEST(Run_RepriseApresRepos)
{
    // Un retour bref au repos (entre deux phases) ne suffit pas : il faut deux observations de suite.
    RunMonitor m(10, 60);
    m.Feed(Obs(1, false));
    CHECK(m.Feed(Obs(2, true)) == RunState::Running);
    CHECK(m.Feed(Obs(3, false)) == RunState::Running);
    CHECK(m.Feed(Obs(4, true)) == RunState::Running);
    CHECK(m.Feed(Obs(5, true)) == RunState::Finished);
}

TEST(Run_AucuneReaction)
{
    RunMonitor m(10, 60);
    CHECK(m.Feed(Obs(5, true)) == RunState::WaitingStart);
    CHECK(m.Feed(Obs(10, true)) == RunState::NoReaction);
}

TEST(Run_DelaiDepasse)
{
    RunMonitor m(10, 60);
    m.Feed(Obs(1, false));
    CHECK(m.Feed(Obs(59, false)) == RunState::Running);
    CHECK(m.Feed(Obs(60, false)) == RunState::TimedOut);
}

TEST(Run_Dialogue)
{
    RunMonitor m(10, 60);
    m.Feed(Obs(1, false));
    CHECK(m.Feed(Obs(2, false, false, true)) == RunState::Dialog);
}

TEST(Run_LignesNouvelles)
{
    CHECK_EQ(NewLinesStart(3, std::wstring(L"c"), 7, std::wstring(L"c")), 3);  // ajout simple
    CHECK_EQ(NewLinesStart(3, std::wstring(L"c"), 2, std::nullopt), 0);        // liste vidée
    CHECK_EQ(NewLinesStart(3, std::wstring(L"c"), 9, std::wstring(L"x")), 0);  // vidée puis remplie
    CHECK_EQ(NewLinesStart(0, std::nullopt, 4, std::nullopt), 0);              // liste vide au départ
    CHECK_EQ(NewLinesStart(3, std::nullopt, 5, std::wstring(L"c")), 0);        // ligne illisible : tout
}

TEST(Run_TypeDeMessage)
{
    CHECK(ClassifyMessage(L"Error 047: not enough bars") == MessageKind::Error);
    CHECK(ClassifyMessage(L"  error: file not found") == MessageKind::Error);
    CHECK(ClassifyMessage(L"Warning 048: ...") == MessageKind::Warning);
    CHECK(ClassifyMessage(L"Test: Workshop4 EUR/USD 2020..2024") == MessageKind::Info);
    CHECK(ClassifyMessage(L"No error") == MessageKind::Info);
}

TEST(Run_CodeErreurEtTolerance)
{
    CHECK(ZorroErrorCode(L"Error 047: AC no 2024 history") == std::optional<std::wstring>(L"047"));
    CHECK(ZorroErrorCode(L"error 47 : x") == std::optional<std::wstring>(L"047"));
    CHECK(!ZorroErrorCode(L"Error: file not found").has_value());
    CHECK(!ZorroErrorCode(L"Error 1234: x").has_value());
    CHECK(!ZorroErrorCode(L"Error 04x: x").has_value());
    CHECK(!ZorroErrorCode(L"Test: Workshop4").has_value());
    const std::vector<std::wstring> tol = { L"047" };
    CHECK(ClassifyMessage(L"Error 047: AC no 2024 history (History\\AC_2024.t6)....", tol) == MessageKind::ToleratedError);
    CHECK(ClassifyMessage(L"Error 048: x", tol) == MessageKind::Error);
    CHECK(ClassifyMessage(L"Error: sans code", tol) == MessageKind::Error);
    CHECK(ClassifyMessage(L"Error 047: x") == MessageKind::Error); // défaut : rien n'est toléré
}
