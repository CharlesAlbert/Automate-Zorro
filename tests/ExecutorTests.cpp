#include "TestFramework.h"
#include "../src/Engine/Executor.h"
#include "../src/Actions/EngineActions.h"
#include "../src/Engine/Sweep.h"

using namespace az;

namespace {

struct Harness {
    std::vector<std::wstring> console;
    std::vector<std::wstring> calls;
    Logger log{ [this](LogLevel, const std::wstring& m) { console.push_back(m); } };
    Context ctx{ log };
    Registry reg;
    std::vector<wchar_t> answers;
    double slept = 0;

    Harness()
    {
        RegisterEngineActions(reg);
        ctx.sleep = [this](double s) { slept += s; };
        ctx.print = [this](const std::wstring& m) { console.push_back(m); };
        ctx.prompt = [this](const std::wstring&) -> wchar_t {
            if (answers.empty()) return 0;
            wchar_t c = answers.front();
            answers.erase(answers.begin());
            return c;
        };
        CommandSpec ok;
        ok.name = L"ok"; ok.category = L"T"; ok.syntax = L"-ok [x]"; ok.maxArgs = 1;
        ok.run = [this](Context&, const Args& a) { calls.push_back(L"ok" + (a.empty() ? L"" : a[0])); return ActionResult::Success(); };
        reg.Add(ok);
        CommandSpec ko;
        ko.name = L"ko"; ko.category = L"T"; ko.syntax = L"-ko";
        ko.run = [this](Context&, const Args&) { calls.push_back(L"ko"); return ActionResult::Failure(L"échec simulé"); };
        reg.Add(ko);
        CommandSpec secret;
        secret.name = L"secret"; secret.category = L"T"; secret.syntax = L"-secret <texte>";
        secret.minArgs = secret.maxArgs = 1; secret.sensitiveArgs = true;
        secret.run = [](Context&, const Args&) { return ActionResult::Success(); };
        reg.Add(secret);
    }

    int Run(const std::wstring& line) { Executor e(reg, ctx); return e.Run(line); }

    bool ConsoleContains(const std::wstring& s) const
    {
        for (const auto& l : console) if (l.find(s) != std::wstring::npos) return true;
        return false;
    }
};

} // namespace

TEST(Exec_RunsInOrder)
{
    Harness h;
    CHECK_EQ(h.Run(L"-ok 1 -ok 2 -wait 0.5 -ok 3"), ExitSuccess);
    CHECK(h.calls == (std::vector<std::wstring>{ L"ok1", L"ok2", L"ok3" }));
    CHECK(h.slept == 0.5);
}

TEST(Exec_UnknownCommandBlocksEverything)
{
    Harness h;
    CHECK_EQ(h.Run(L"-ok 1 -tset -ok 2"), ExitSyntaxError);
    CHECK(h.calls.empty());
    CHECK(h.ConsoleContains(L"commande n°2"));
}

TEST(Exec_SuggestionForTypo)
{
    Harness h;
    h.Run(L"-wiat 2");
    CHECK(h.ConsoleContains(L"-wait"));
}

TEST(Exec_ArityCheckedBeforeRunning)
{
    Harness h;
    CHECK_EQ(h.Run(L"-ok -wait"), ExitSyntaxError);
    CHECK(h.calls.empty());
}

TEST(Exec_AideVirgulesPowerShell)
{
    Harness h;
    CommandSpec two;
    two.name = L"deux"; two.category = L"T"; two.syntax = L"-deux <a>, <b>"; two.minArgs = two.maxArgs = 2;
    two.run = [](Context&, const Args&) { return ActionResult::Success(); };
    h.reg.Add(two);
    CHECK_EQ(h.Run(L"-deux 1 50"), ExitSyntaxError);   // ce que PowerShell transmet pour « 1, 50 »
    CHECK(h.ConsoleContains(L"--%"));
    Harness h2;
    h2.reg.Add(two);
    CHECK_EQ(h2.Run(L"-deux 1"), ExitSyntaxError);      // simple oubli : pas d'aide PowerShell
    CHECK(!h2.ConsoleContains(L"--%"));
    CHECK_EQ(h2.Run(L"-deux 1, 50"), ExitSuccess);
}

TEST(Exec_ValidationCheckedBeforeRunning)
{
    Harness h;
    CHECK_EQ(h.Run(L"-ok -wait abc"), ExitSyntaxError);
    CHECK_EQ(h.Run(L"-ok -on-error sometimes"), ExitSyntaxError);
    CHECK(h.calls.empty());
}

TEST(Exec_StopPolicyIsDefault)
{
    Harness h;
    CHECK_EQ(h.Run(L"-ok 1 -ko -ok 2"), ExitStopped);
    CHECK(h.calls == (std::vector<std::wstring>{ L"ok1", L"ko" }));
}

TEST(Exec_ContinuePolicy)
{
    Harness h;
    CHECK_EQ(h.Run(L"-on-error continue -ko -ok 2"), ExitActionsFailed);
    CHECK(h.calls == (std::vector<std::wstring>{ L"ko", L"ok2" }));
}

TEST(Exec_PolicyIsPositional)
{
    Harness h;
    CHECK_EQ(h.Run(L"-on-error continue -ko -on-error stop -ko -ok 3"), ExitStopped);
    CHECK(h.calls == (std::vector<std::wstring>{ L"ko", L"ko" }));
}

TEST(Exec_AskRetryThenContinue)
{
    Harness h;
    h.answers = { L'r', L'c' };
    CHECK_EQ(h.Run(L"-on-error ask -ko -ok 2"), ExitActionsFailed);
    CHECK(h.calls == (std::vector<std::wstring>{ L"ko", L"ko", L"ok2" }));
}

TEST(Exec_AskWithoutConsoleStops)
{
    Harness h;
    CHECK_EQ(h.Run(L"-on-error ask -ko -ok 2"), ExitStopped);
    CHECK(h.calls == (std::vector<std::wstring>{ L"ko" }));
}

TEST(Exec_DryRunExecutesNothing)
{
    Harness h;
    CHECK_EQ(h.Run(L"-ok 1 -ko -dry-run"), ExitSuccess);
    CHECK(h.calls.empty());
    CHECK(h.ConsoleContains(L"[2/2] -ko"));
}

TEST(Exec_SensitiveArgumentsNeverLogged)
{
    Harness h;
    CHECK_EQ(h.Run(L"-secret \"MotDePasse123\""), ExitSuccess);
    CHECK(!h.ConsoleContains(L"MotDePasse123"));
    CHECK(h.ConsoleContains(L"<masqué>"));
}

TEST(Exec_HelpListsCommands)
{
    Harness h;
    CHECK_EQ(h.Run(L"-help"), ExitSuccess);
    CHECK(h.ConsoleContains(L"-on-error stop|continue|ask"));
}

#include "../src/Engine/Json.h"
#include "../src/Engine/CommandLine.h"

TEST(Json_NestedAndEscaped)
{
    JsonWriter j;
    j.BeginObject().Field(L"a", L"x\"y\\z").Key(L"list").BeginArray().Number(1LL).Bool(true).EndArray()
     .Key(L"empty").BeginObject().EndObject().EndObject();
    CHECK(j.Str() == "{\n  \"a\": \"x\\\"y\\\\z\",\n  \"list\": [\n    1,\n    true\n  ],\n  \"empty\": {}\n}");
}

TEST(Csv_QuotesAndNewlines)
{
    CHECK(CsvField(L"a\"b\nc") == L"\"a\"\"b c\"");
}

// --- Confidentialité des paramètres sensibles dans les chemins d'erreur.

namespace {
bool Leaks(const Harness& h, const std::wstring& secret)
{
    return h.ConsoleContains(secret);
}
}

TEST(Exec_SecretHiddenWhenLaterCommandUnknown)
{
    Harness h;
    CHECK_EQ(h.Run(L"-secret MonSecret -wiat 1"), ExitSyntaxError);
    CHECK(!Leaks(h, L"MonSecret"));
    CHECK(h.ConsoleContains(L"-wiat"));
}

TEST(Exec_SecretHiddenWhenEarlierCommandUnknown)
{
    Harness h;
    CHECK_EQ(h.Run(L"-wiat 1 -secret MonSecret"), ExitSyntaxError);
    CHECK(!Leaks(h, L"MonSecret"));
}

TEST(Exec_UnknownCommandArgumentsHidden)
{
    Harness h; // une faute de frappe sur une commande sensible ne doit rien révéler
    CHECK_EQ(h.Run(L"-secrte MonSecret"), ExitSyntaxError);
    CHECK(!Leaks(h, L"MonSecret"));
}

TEST(Exec_SecretHiddenOnParseErrorInsideSecret)
{
    Harness h;
    CHECK_EQ(h.Run(L"-secret \"MonSecret"), ExitSyntaxError);
    CHECK(!Leaks(h, L"MonSecret"));
}

TEST(Exec_SecretHiddenOnParseErrorAfterSecret)
{
    Harness h;
    CHECK_EQ(h.Run(L"-secret MonSecret -wait 1,,2"), ExitSyntaxError);
    CHECK(!Leaks(h, L"MonSecret"));
}

TEST(Exec_NothingShownAfterParseError)
{
    Harness h; // le texte non analysé qui suit l'erreur n'est pas recopié
    CHECK_EQ(h.Run(L"-wait \"1 -secret MonSecret"), ExitSyntaxError);
    CHECK(!Leaks(h, L"MonSecret"));
}

TEST(Exec_SecretHiddenOnArityError)
{
    Harness h;
    CHECK_EQ(h.Run(L"-secret Mon, Secret"), ExitSyntaxError);
    CHECK(!Leaks(h, L"Mon"));
}

TEST(Exec_SecretHiddenOnDryRun)
{
    Harness h;
    CHECK_EQ(h.Run(L"-dry-run -secret MonSecret"), ExitSuccess);
    CHECK(!Leaks(h, L"MonSecret"));
}

TEST(Exec_RepeatedGlobalWarns)
{
    Harness h;
    CHECK_EQ(h.Run(L"-log-dir a -log-dir b -ok"), ExitSuccess);
    CHECK(h.ConsoleContains(L"répétée"));
    CHECK(h.ctx.Setting(L"log-dir") == L"b");
}

TEST(Parse_NonAsciiCommandNameRejected)
{
    auto r = ParseCommandSequence(L"-étape 1");
    CHECK(!r.ok());
}

TEST(Pointer_MasksAndLimit)
{
    std::wstring t = L"-secret abc -wait x";
    std::wstring p = FormatErrorPointer(t, 12, { { 7, 12 } });
    CHECK(p.find(L"abc") == std::wstring::npos);
    CHECK(p.find(L"<masqué>") != std::wstring::npos);
    std::wstring q = FormatErrorPointer(L"-wait 1 -x secret", 6, {}, 7);
    CHECK(q.find(L"secret") == std::wstring::npos);
}

TEST(Csv_FormulaNeutralized)
{
    CHECK(CsvField(L"=1+1") == L"\"'=1+1\"");
    CHECK(CsvField(L"-5") == L"\"-5\"");
    CHECK(CsvField(L"-32000") == L"\"-32000\"");
    CHECK(CsvField(L"-cmd") == L"\"'-cmd\"");
    CHECK(CsvField(L"@x") == L"\"'@x\"");
    CHECK(CsvField(L"abc") == L"\"abc\"");
}

#include "../src/Engine/Text.h"

TEST(Utf8_RoundTrip)
{
    std::wstring s = L"écriture « Zorro » €";
    CHECK(FromUtf8(ToUtf8(s)) == s);
    CHECK(FromUtf8("\xC3") == std::wstring(1, static_cast<wchar_t>(0xFFFD)));
}

TEST(Exec_AfterGlobalsErrorStopsEverything)
{
    Harness h;
    h.ctx.afterGlobals = [](Context&) -> std::optional<std::wstring> { return std::wstring(L"Configuration invalide : test"); };
    CHECK_EQ(h.Run(L"-ok 1"), ExitConfigError);
    CHECK(h.calls.empty());
    CHECK(h.ConsoleContains(L"Configuration invalide"));
}

TEST(Exec_TradeLimitValidated)
{
    Harness h;
    CHECK_EQ(h.Run(L"-trade-limit toujours -ok"), ExitSyntaxError);
    CHECK_EQ(h.Run(L"-trade-limit DEMO -ok"), ExitSuccess);
    CHECK(h.ctx.Setting(L"trade-limit") == L"Demo");
}

// --- Scénarios

#include <filesystem>
#include <fstream>

namespace {
struct ScenarioFile {
    std::filesystem::path path;
    explicit ScenarioFile(const std::string& content, const char* name = "scenario-test.txt")
    {
        static int n = 0;
        path = std::filesystem::temp_directory_path() / (std::to_string(++n) + "-" + name);
        std::ofstream(path, std::ios::binary) << content;
    }
    ~ScenarioFile() { std::error_code ec; std::filesystem::remove(path, ec); }
    std::wstring W() const { return path.wstring(); }
};
}

TEST(Scenario_ExpanseALaPlace)
{
    Harness h;
    ScenarioFile f("\xEF\xBB\xBF# essai\r\n-ok 2\r\n\r\n; autre commentaire\n-ok 3 -ok 4\n");
    CHECK_EQ(h.Run(L"-ok 1 -scenario \"" + f.W() + L"\" -ok 5"), ExitSuccess);
    CHECK(h.calls == (std::vector<std::wstring>{ L"ok1", L"ok2", L"ok3", L"ok4", L"ok5" }));
}

TEST(Scenario_ValideAvantToutAvecFichierEtLigne)
{
    Harness h;
    ScenarioFile f("-ok 2\n-wiat 3\n", "mon-scenario.txt");
    CHECK_EQ(h.Run(L"-ok 1 -scenario \"" + f.W() + L"\""), ExitSyntaxError);
    CHECK(h.calls.empty());
    CHECK(h.ConsoleContains(L"mon-scenario.txt ligne 2"));
    CHECK(h.ConsoleContains(L"-wait"));
}

TEST(Scenario_ErreurDeSyntaxeLocalisee)
{
    Harness h;
    ScenarioFile f("-ok 2\n-ok \"3\n", "syntaxe.txt");
    CHECK_EQ(h.Run(L"-scenario \"" + f.W() + L"\""), ExitSyntaxError);
    CHECK(h.ConsoleContains(L"syntaxe.txt ligne 2"));
    CHECK(h.calls.empty());
}

TEST(Scenario_FichierAbsentOuImbrique)
{
    Harness h;
    CHECK_EQ(h.Run(L"-scenario \"/chemin/inexistant/az.txt\""), ExitSyntaxError);
    CHECK(h.ConsoleContains(L"introuvable"));
    Harness h2;
    ScenarioFile inner("-ok 1\n");
    ScenarioFile outer("-scenario \"" + inner.path.string() + "\"\n");
    CHECK_EQ(h2.Run(L"-scenario \"" + outer.W() + L"\""), ExitSyntaxError);
    CHECK(h2.ConsoleContains(L"imbriqué"));
}

TEST(Scenario_SecretMasqueEtUtf8Strict)
{
    Harness h;
    ScenarioFile f("-secret \"MotDePasse123\" -inconnue x\n");
    CHECK_EQ(h.Run(L"-scenario \"" + f.W() + L"\""), ExitSyntaxError);
    for (const auto& l : h.console) CHECK(l.find(L"MotDePasse123") == std::wstring::npos);
    Harness h2;
    ScenarioFile bad("-ok \xC3\x28\n");
    CHECK_EQ(h2.Run(L"-scenario \"" + bad.W() + L"\""), ExitSyntaxError);
    CHECK(h2.ConsoleContains(L"UTF-8"));
}

TEST(Scenario_DryRunIndiqueLOrigine)
{
    Harness h;
    ScenarioFile f("-ok 2\n", "plan.txt");
    CHECK_EQ(h.Run(L"-dry-run -scenario \"" + f.W() + L"\""), ExitSuccess);
    CHECK(h.ConsoleContains(L"plan.txt ligne 1]"));
    CHECK(h.calls.empty());
}

TEST(Preflight_RefuseToutAvantLaPremiereAction)
{
    Harness h;
    CommandSpec guarded;
    guarded.name = L"garde"; guarded.category = L"T"; guarded.syntax = L"-garde <x>"; guarded.minArgs = guarded.maxArgs = 1;
    guarded.preflight = [](const Context&, const Args& a) -> std::optional<std::wstring> {
        if (a[0] == L"interdit") return std::wstring(L"non autorisé");
        return std::nullopt;
    };
    guarded.run = [](Context&, const Args&) { return ActionResult::Success(); };
    h.reg.Add(guarded);
    CHECK_EQ(h.Run(L"-ok 1 -garde interdit"), ExitSyntaxError);
    CHECK(h.calls.empty());
    CHECK(h.ConsoleContains(L"non autorisé"));
    CHECK_EQ(h.Run(L"-dry-run -ok 1 -garde interdit"), ExitSyntaxError); // aussi en simulation
    CHECK_EQ(h.Run(L"-ok 1 -garde permis"), ExitSuccess);
}

TEST(Scenario_OptionLigneDeCommandeSeulement)
{
    Harness h;
    CommandSpec cfg;
    cfg.name = L"cfg"; cfg.category = L"T"; cfg.syntax = L"-cfg <f>"; cfg.minArgs = cfg.maxArgs = 1;
    cfg.kind = CommandKind::Global; cfg.commandLineOnly = true;
    cfg.run = [](Context&, const Args&) { return ActionResult::Success(); };
    h.reg.Add(cfg);
    ScenarioFile f("-ok 1\n-cfg autre.ini\n", "cfg.txt");
    CHECK_EQ(h.Run(L"-scenario \"" + f.W() + L"\""), ExitSyntaxError);
    CHECK(h.ConsoleContains(L"interdite dans un scénario"));
    CHECK(h.calls.empty());
    CHECK_EQ(h.Run(L"-cfg autre.ini -ok 1"), ExitSuccess); // sur la ligne de commande : permis
}

TEST(Scenario_ConfigReelleInterdite)
{
    Harness h; // -config est enregistrée par RegisterEngineActions
    ScenarioFile f("-config autre.ini\n", "config.txt");
    CHECK_EQ(h.Run(L"-scenario \"" + f.W() + L"\""), ExitSyntaxError);
    CHECK(h.ConsoleContains(L"-config interdite dans un scénario"));
    CHECK(h.ConsoleContains(L"config.txt ligne 1"));
    Harness h2;
    CHECK_EQ(h2.Run(L"-dry-run -scenario \"" + f.W() + L"\""), ExitSyntaxError); // aussi en simulation
    Harness h3;
    ScenarioFile limit("-trade-limit demo\n", "limite.txt");
    CHECK_EQ(h3.Run(L"-dry-run -scenario \"" + limit.W() + L"\""), ExitSuccess); // restreindre reste permis
}

// ---------------------------------------------------------------------------
// Balayages (-sweep ... -end-sweep)

namespace {
void AddSettingFakes(Harness& h)
{
    for (const wchar_t* name : { L"period", L"asset" }) {
        CommandSpec s;
        s.name = name; s.category = L"T"; s.syntax = L"-x"; s.minArgs = s.maxArgs = 1;
        std::wstring n = name;
        s.run = [&h, n](Context&, const Args& a) { h.calls.push_back(n + L"=" + a[0]); return ActionResult::Success(); };
        h.reg.Add(s);
    }
    CommandSpec sl;
    sl.name = L"slider"; sl.category = L"T"; sl.syntax = L"-slider n, v"; sl.minArgs = sl.maxArgs = 2;
    sl.run = [&h](Context&, const Args& a) { h.calls.push_back(L"slider" + a[0] + L"=" + a[1]); return ActionResult::Success(); };
    h.reg.Add(sl);
}
} // namespace

TEST(Sweep_AnalyseDesValeurs)
{
    std::wstring err;
    auto p = ParseSweep({ L"slider1", L"10..30/10", L"55" }, err);
    CHECK(p.has_value());
    if (p) {
        CHECK(p->command == L"slider");
        CHECK(p->values == (std::vector<std::wstring>{ L"10", L"20", L"30", L"55" }));
        CHECK(p->argsPerValue[0] == (Args{ L"1", L"10" }));
    }
    p = ParseSweep({ L"PERIOD", L"60", L"240" }, err);
    CHECK(p && p->command == L"period" && p->argsPerValue[1] == Args{ L"240" });
    p = ParseSweep({ L"asset", L"AC", L"BNP" }, err);
    CHECK(p && p->values.size() == 2);
    CHECK(!ParseSweep({ L"asset", L"1..3" }, err));
    CHECK(!ParseSweep({ L"slider4", L"1" }, err));
    CHECK(!ParseSweep({ L"slider1" }, err));
    CHECK(!ParseSweep({ L"slider1", L"5..1" }, err));
    CHECK(!ParseSweep({ L"slider1", L"1..5/0" }, err));
    CHECK(!ParseSweep({ L"slider1", L"a..b" }, err));
    CHECK(!ParseSweep({ L"slider1", L"0..200" }, err)); // plus de 100 valeurs
    // Bornes proches de LLONG_MAX : pas de dépassement (sortie de boucle avant l'addition).
    p = ParseSweep({ L"slider1", L"9223372036854775800..9223372036854775807/10" }, err);
    CHECK(p && p->values == (std::vector<std::wstring>{ L"9223372036854775800" }));
    p = ParseSweep({ L"slider1", L"9223372036854775806..9223372036854775807" }, err);
    CHECK(p && p->values == (std::vector<std::wstring>{ L"9223372036854775806", L"9223372036854775807" }));
    CHECK(!ParseSweep({ L"slider1", L"-9223372036854775807..9223372036854775807" }, err)); // > 100 valeurs
    p = ParseSweep({ L"slider1", L"-9223372036854775807..9223372036854775807/9223372036854775807" }, err);
    CHECK(p && p->values == (std::vector<std::wstring>{ L"-9223372036854775807", L"0", L"9223372036854775807" }));
    p = ParseSweep({ L"slider1", L"1..7/3" }, err);
    CHECK(p && p->values == (std::vector<std::wstring>{ L"1", L"4", L"7" }));
    CHECK(ParseSweep({ L"slider1", L"-10..-5" }, err).has_value());
}

TEST(Sweep_DeveloppeEtExecute)
{
    Harness h;
    AddSettingFakes(h);
    CHECK_EQ(h.Run(L"-ok a -sweep period, 60, 240 -ok t -end-sweep -ok z"), ExitSuccess);
    CHECK(h.calls == (std::vector<std::wstring>{ L"oka", L"period=60", L"okt", L"period=240", L"okt", L"okz" }));
}

TEST(Sweep_Imbrique)
{
    Harness h;
    AddSettingFakes(h);
    CHECK_EQ(h.Run(L"-sweep asset, A, B -sweep slider2, 1..2 -ok -end-sweep -end-sweep"), ExitSuccess);
    CHECK(h.calls == (std::vector<std::wstring>{ L"asset=A", L"slider2=1", L"ok", L"slider2=2", L"ok",
                                                 L"asset=B", L"slider2=1", L"ok", L"slider2=2", L"ok" }));
}

TEST(Sweep_PlanEtOrigine)
{
    Harness h;
    AddSettingFakes(h);
    CHECK_EQ(h.Run(L"-dry-run -sweep period, 60 -ok -end-sweep"), ExitSuccess);
    CHECK(h.calls.empty());
    CHECK(h.ConsoleContains(L"[balayage period=60]"));
}

TEST(Sweep_Erreurs)
{
    Harness h;
    AddSettingFakes(h);
    CHECK_EQ(h.Run(L"-sweep period, 60 -ok"), ExitSyntaxError);
    CHECK(h.ConsoleContains(L"sans -end-sweep"));
    CHECK_EQ(h.Run(L"-ok -end-sweep"), ExitSyntaxError);
    CHECK(h.ConsoleContains(L"sans -sweep"));
    CHECK_EQ(h.Run(L"-sweep inconnu, 1 -ok -end-sweep"), ExitSyntaxError);
    CHECK_EQ(h.Run(L"-sweep period, 60 -dry-run -end-sweep"), ExitSyntaxError);
    CHECK(h.ConsoleContains(L"interdite dans un balayage"));
    CHECK_EQ(h.Run(L"-sweep slider1, 1..4 -sweep slider2, 1..4 -sweep slider3, 1..4 -sweep period, 60 -ok -end-sweep -end-sweep -end-sweep -end-sweep"),
             ExitSyntaxError);
    CHECK(h.ConsoleContains(L"imbriqués"));
    CHECK_EQ(h.Run(L"-sweep slider1, 1..100 -sweep slider2, 1..100 -ok -end-sweep -end-sweep"), ExitSyntaxError);
    CHECK(h.ConsoleContains(L"trop grand"));
    CHECK(h.calls.empty());
}

// --- Session Trade : combinaisons (docs/Trade.md)

namespace {
void AddTradeFakes(Harness& h)
{
    CommandSpec t;
    t.name = L"trade"; t.category = L"T"; t.syntax = L"-trade s, b"; t.minArgs = t.maxArgs = 2;
    t.modifiesZorro = true; t.startsTrade = true;
    t.run = [&h](Context&, const Args& a) { h.calls.push_back(L"trade " + a[0]); return ActionResult::Success(); };
    h.reg.Add(t);
    CommandSpec st;
    st.name = L"stop"; st.category = L"T"; st.syntax = L"-stop m"; st.minArgs = st.maxArgs = 1;
    st.modifiesZorro = true; st.allowedAfterTrade = true;
    st.run = [&h](Context&, const Args& a) { h.calls.push_back(L"stop " + a[0]); return ActionResult::Success(); };
    h.reg.Add(st);
    CommandSpec sel;
    sel.name = L"select"; sel.category = L"T"; sel.syntax = L"-select s"; sel.minArgs = sel.maxArgs = 1; sel.modifiesZorro = true;
    sel.run = [&h](Context&, const Args& a) { h.calls.push_back(L"select " + a[0]); return ActionResult::Success(); };
    h.reg.Add(sel);
}
} // namespace

TEST(Trade_Combinaisons)
{
    {
        Harness h;
        AddSettingFakes(h);
        AddTradeFakes(h);
        // Avant -trade, tout est permis ; après, seulement ce qui ne modifie pas Zorro, et -stop.
        CHECK_EQ(h.Run(L"-select S -period 60 -trade S, B -ok -wait 1 -stop garder"), ExitSuccess);
        CHECK(h.calls == (std::vector<std::wstring>{ L"select S", L"period=60", L"trade S", L"ok", L"stop garder" }));
    }
    {
        Harness h;
        AddSettingFakes(h);
        AddTradeFakes(h);
        CHECK_EQ(h.Run(L"-trade S, B -select T"), ExitSyntaxError);
        CHECK(h.ConsoleContains(L"interdit après -trade"));
        CHECK_EQ(h.Run(L"-trade S, B -ok -select U"), ExitSyntaxError);
        CHECK_EQ(h.Run(L"-trade S, B -stop garder -trade S, B"), ExitSyntaxError);
        CHECK(h.ConsoleContains(L"Un seul -trade"));
        CHECK_EQ(h.Run(L"-sweep period, 60, 240 -trade S, B -end-sweep"), ExitSyntaxError);
        CHECK(h.ConsoleContains(L"interdit dans un balayage"));
        CHECK(h.calls.empty());
    }
}

TEST(Trade_DansUnScenario)
{
    Harness h;
    AddTradeFakes(h);
    ScenarioFile f("# session\n-select S\n-trade S, B\n", "trade-scenario.txt");
    CHECK_EQ(h.Run(L"-scenario \"" + f.W() + L"\" -ok"), ExitSuccess);
    CHECK(h.calls == (std::vector<std::wstring>{ L"select S", L"trade S", L"ok" }));
    CHECK(h.ConsoleContains(L"Origine : ") && h.ConsoleContains(L"trade-scenario.txt ligne 3"));
    // Les règles s'appliquent après développement du scénario.
    Harness h2;
    AddTradeFakes(h2);
    ScenarioFile g("-trade S, B\n", "trade2.txt");
    CHECK_EQ(h2.Run(L"-scenario \"" + g.W() + L"\" -select T"), ExitSyntaxError);
    CHECK(h2.calls.empty());
}
