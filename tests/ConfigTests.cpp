#include "TestFramework.h"
#include "../src/Engine/Config.h"
#include "../src/Engine/Ini.h"

using namespace az;

namespace {
Configuration Cfg(const std::string& text) { return ParseConfiguration(text, L"test.ini"); }
TradeRight Right(const Configuration& c, const wchar_t* s, const wchar_t* b,
                 TradeRight limit = TradeRight::Real)
{
    return c.EvaluateTrade(s, b, limit).right;
}
}

// --- Analyseur .ini

TEST(Ini_SectionsKeysCommentsBom)
{
    auto d = ParseIni("\xEF\xBB\xBF; commentaire\r\n# autre\r\n\r\n[A]\r\n  Cle = valeur ; avec point-virgule \r\n[A]\r\nX=\r\n");
    CHECK(d.ok());
    CHECK(d.sections.size() == 2);
    CHECK(d.sections[0].name == L"A");
    CHECK(d.sections[0].line == 4);
    CHECK(d.sections[0].entries[0].key == L"Cle");
    CHECK(d.sections[0].entries[0].value == L"valeur ; avec point-virgule");
    CHECK(d.sections[1].entries[0].value.empty());
}

TEST(Ini_Utf8Accents)
{
    auto d = ParseIni("[Trade]\nCompte=Épargne\n");
    CHECK(d.ok());
    CHECK(d.sections[0].entries[0].value == L"Épargne");
}

TEST(Ini_InvalidUtf8Rejected)
{
    auto d = ParseIni("[Trade]\nCompte=\xC9pargne\n"); // ANSI Windows-1252
    CHECK(!d.ok());
    CHECK(d.errors[0].line == 2);
}

TEST(Ini_Errors)
{
    CHECK(!ParseIni("Cle=1\n").ok());              // avant toute section
    CHECK(!ParseIni("[A\n").ok());                 // en-tête mal formé
    CHECK(!ParseIni("[]\n").ok());                 // nom vide
    CHECK(!ParseIni("[A]\nligne libre\n").ok());   // ni section ni clé
    CHECK(!ParseIni("[A]\n=1\n").ok());            // clé vide
    auto d = ParseIni("[A]\nX=1\nx=2\n");          // clé répétée (casse ignorée)
    CHECK(!d.ok());
    CHECK(d.errors[0].line == 3);
}

// --- Configuration

TEST(Config_NoFileMeansNoTrading)
{
    Configuration c = NoConfiguration();
    auto d = c.EvaluateTrade(L"S", L"B");
    CHECK(d.right == TradeRight::None);
    CHECK(d.reason.find(L"aucun fichier") != std::wstring::npos);
}

TEST(Config_EmptyFileMeansNoTrading)
{
    auto c = Cfg("; rien\n");
    CHECK(c.valid());
    CHECK(Right(c, L"S", L"B") == TradeRight::None);
}

TEST(Config_GeneralOptions)
{
    auto c = Cfg("[AutomateZorro]\nOnError=Continue\nTimeout=12.5\nLogDir=C:\\Logs\\Zorro\nProcess=Zorro64\n");
    CHECK(c.valid());
    CHECK(c.options[L"on-error"].value == L"continue");
    CHECK(c.options[L"timeout"].value == L"12.5");
    CHECK(c.options[L"log-dir"].value == L"C:\\Logs\\Zorro");
    CHECK(c.options[L"log-dir"].line == 4);
}

TEST(Config_AnyErrorDropsEverything)
{
    auto c = Cfg("[AutomateZorro]\nOnError=stop\n[Trade]\nTrade=Real\nCouleur=bleu\n");
    CHECK(!c.valid());
    CHECK(c.options.empty());
    CHECK(c.tradeRules.empty());
    CHECK(Right(c, L"S", L"B") == TradeRight::None);
    CHECK(c.EvaluateTrade(L"S", L"B").reason.find(L"invalide") != std::wstring::npos);
}

TEST(Config_UnknownValuesRejected)
{
    CHECK(!Cfg("[AutomateZorro]\nOnError=parfois\n").valid());
    CHECK(!Cfg("[AutomateZorro]\nTimeout=dix\n").valid());
    CHECK(!Cfg("[AutomateZorro]\nInconnue=1\n").valid());
    CHECK(!Cfg("[Inconnue]\n").valid());
    CHECK(!Cfg("[AutomateZorro]\n[AutomateZorro]\n").valid());
    CHECK(!Cfg("[Trade]\nTrade=Oui\n").valid());
    CHECK(!Cfg("[Trade]\nScript=A\n").valid());               // pas de Trade=
    CHECK(!Cfg("[Trade]\nTrade=Real\nScript=\n").valid());    // liste vide
    CHECK(!Cfg("[Trade]\nTrade=Real\nScript=A,,B\n").valid()); // élément vide
    CHECK(!Cfg("[Trade]\nTrade=Real\nScript=A\nScripts=B\n").valid()); // singulier + pluriel
}

TEST(Config_RequesterExamples)
{
    // Exemples du demandeur, dans l'ordre, avec la règle « la dernière section qui correspond gagne ».
    auto c = Cfg(
        "[Trade]\nTrade=Real\n; tout le monde\n\n"
        "[Trade]\nTrade=Real\nScript=CA_Screener_SRD_Rejeu,CA_Swing_SRD\n\n"
        "[Trade]\nTrade=Real\nScript=CA_Screener_SRD_Rejeu\nBroker=CA-Bourse,ITF_Finance\n\n"
        "[Trade]\nTrade=Non\nScript=CA_Screener_SRD_Rejeu\nBroker=ITF_Finance\n");
    CHECK(c.valid());
    CHECK(c.tradeRules.size() == 4);
    CHECK(Right(c, L"Autre", L"X") == TradeRight::Real);
    CHECK(Right(c, L"CA_Screener_SRD_Rejeu", L"CA-Bourse") == TradeRight::Real);
    CHECK(Right(c, L"CA_Screener_SRD_Rejeu", L"ITF_Finance") == TradeRight::None);
    auto d = c.EvaluateTrade(L"CA_Screener_SRD_Rejeu", L"ITF_Finance");
    CHECK(d.ruleLine == 14);
}

TEST(Config_RestrictiveFile)
{
    auto c = Cfg(
        "[Trade]\nTrade=Real\nScript=CA_Screener_SRD_Rejeu\nBroker=CA-Bourse\n"
        "[Trade]\nTrade=Demo\nScript=CA_Swing_SRD\n");
    CHECK(Right(c, L"CA_Screener_SRD_Rejeu", L"CA-Bourse") == TradeRight::Real);
    CHECK(Right(c, L"CA_Screener_SRD_Rejeu", L"MT4/5 (demo)") == TradeRight::None);
    CHECK(Right(c, L"CA_Swing_SRD", L"CA-Bourse") == TradeRight::Demo);
    CHECK(Right(c, L"Autre", L"CA-Bourse") == TradeRight::None);
}

TEST(Config_CaseInsensitiveNamesAndKeys)
{
    auto c = Cfg("[trade]\ntrade=real\nscripts= ca_screener_srd_rejeu \n");
    CHECK(c.valid());
    CHECK(Right(c, L"CA_Screener_SRD_Rejeu", L"B") == TradeRight::Real);
}

TEST(Config_CommandLineCanOnlyRestrict)
{
    auto c = Cfg("[Trade]\nTrade=Demo\n");
    CHECK(Right(c, L"S", L"B", TradeRight::Real) == TradeRight::Demo); // pas d'élargissement
    CHECK(Right(c, L"S", L"B", TradeRight::None) == TradeRight::None);
    auto r = Cfg("[Trade]\nTrade=Real\n");
    auto d = r.EvaluateTrade(L"S", L"B", TradeRight::Demo);
    CHECK(d.right == TradeRight::Demo);
    CHECK(d.reason.find(L"-trade-limit") != std::wstring::npos);
}

// --- Recherche et application du fichier (ConfigLoader)

#include "../src/Engine/ConfigLoader.h"

#include <filesystem>
#include <cstdint>
#include <tuple>
#include <fstream>

namespace {

struct TempDir {
    std::filesystem::path path;
    TempDir()
    {
        static int counter = 0;
        path = std::filesystem::temp_directory_path() / ("az-config-test-" + std::to_string(++counter) + "-" +
                                                        std::to_string(reinterpret_cast<std::uintptr_t>(this)));
        std::filesystem::remove_all(path);
        std::filesystem::create_directories(path);
    }
    ~TempDir() { std::error_code ec; std::filesystem::remove_all(path, ec); }
    void Write(const std::string& name, const std::string& content) const
    {
        std::ofstream(path / name, std::ios::binary) << content;
    }
};

struct LoaderHarness {
    Logger log{ nullptr };
    Context ctx{ log };
};

} // namespace

TEST(Loader_NoFile)
{
    TempDir d;
    LoaderHarness h;
    CHECK(!LoadConfiguration(h.ctx, d.path, L"AutomateZorro"));
    CHECK(!h.ctx.config.fileFound);
    CHECK(h.ctx.configExpectedPath.find(L"AutomateZorro.ini") != std::wstring::npos);
    CHECK(h.ctx.config.EvaluateTrade(L"S", L"B").right == TradeRight::None);
}

TEST(Loader_NameFollowsExecutable)
{
    TempDir d;
    d.Write("Strat1.ini", "[Trade]\nTrade=Real\n");
    LoaderHarness h1;
    CHECK(!LoadConfiguration(h1.ctx, d.path, L"Strat1"));
    CHECK(h1.ctx.config.fileFound);
    LoaderHarness h2; // AutomateZorro.exe ne lit pas Strat1.ini
    CHECK(!LoadConfiguration(h2.ctx, d.path, L"AutomateZorro"));
    CHECK(!h2.ctx.config.fileFound);
}

TEST(Loader_InvalidFileStopsWithLineNumbers)
{
    TempDir d;
    d.Write("AutomateZorro.ini", "[Trade]\nTrade=Peut-etre\n");
    LoaderHarness h;
    auto problem = LoadConfiguration(h.ctx, d.path, L"AutomateZorro");
    CHECK(problem.has_value());
    CHECK(problem && problem->find(L"ligne 2") != std::wstring::npos);
}

TEST(Loader_ExplicitConfigMustExist)
{
    TempDir d;
    LoaderHarness h;
    h.ctx.settings[L"config"] = (d.path / "absent.ini").wstring();
    CHECK(LoadConfiguration(h.ctx, d.path, L"AutomateZorro").has_value());
}

TEST(Loader_ExplicitConfigUsed)
{
    TempDir d;
    d.Write("autre.ini", "[AutomateZorro]\nProcess=Zorro\n");
    LoaderHarness h;
    h.ctx.settings[L"config"] = (d.path / "autre.ini").wstring();
    CHECK(!LoadConfiguration(h.ctx, d.path, L"AutomateZorro"));
    CHECK(h.ctx.Setting(L"process") == L"Zorro");
}

TEST(Loader_PriorityDefaultsIniCommandLine)
{
    TempDir d;
    d.Write("AutomateZorro.ini", "[AutomateZorro]\nOnError=continue\nTimeout=5\nProcess=ZorroIni\nLogDir=IniLogs\n");
    LoaderHarness h;
    h.ctx.settings[L"process"] = L"ZorroCmd"; // fixé par la ligne de commande
    CHECK(!LoadConfiguration(h.ctx, d.path, L"AutomateZorro"));
    CHECK(h.ctx.Setting(L"process") == L"ZorroCmd");
    CHECK(h.ctx.settingOrigin[L"process"] == L"ligne de commande");
    CHECK(h.ctx.Setting(L"log-dir") == L"IniLogs");
    CHECK(h.ctx.settingOrigin[L"log-dir"] == L".ini ligne 5");
    CHECK(h.ctx.onError == ErrorPolicy::Continue);
    CHECK(h.ctx.timeoutSeconds == 5.0);
}

TEST(Loader_DescribeShowsOriginsAndRules)
{
    TempDir d;
    d.Write("AutomateZorro.ini", "[Trade]\nTrade=Real\nScript=A,B\n");
    LoaderHarness h;
    h.ctx.settings[L"trade-limit"] = L"Demo";
    CHECK(!LoadConfiguration(h.ctx, d.path, L"AutomateZorro"));
    std::wstring all;
    for (const auto& l : DescribeConfiguration(h.ctx)) all += l + L"\n";
    CHECK(all.find(L"ligne 1 : Trade=Real  Script=A,B  Broker=tous") != std::wstring::npos);
    CHECK(all.find(L"-trade-limit = Demo   (ligne de commande)") != std::wstring::npos);
    CHECK(all.find(L"OnError  = stop   (défaut") != std::wstring::npos);
}

// --- Exigences validées par le demandeur (16/12/2026) : un test par exemple et par cas.

namespace {
const char* kExemple1 = "[Trade]\nTrade=Real\n; tout le monde a le droit de passer des ordres\n";
const char* kExemple2 = "[Trade]\nTrade=Real\nScript=CA_Screener_SRD_Rejeu,CA_Swing_SRD\n";
// Exemple 3 sans la ligne Comptes= (clé supprimée le 16/12/2026 : comptes invisibles dans Zorro).
const char* kExemple3 = "[Trade]\nTrade=Real\nScript=CA_Screener_SRD_Rejeu\nBroker=CA-Bourse,ITF_Finance\n";
const char* kExemple4 = "[Trade]\nTrade=Non\nScript=CA_Screener_SRD_Rejeu\nBroker=ITF_Finance\n";
}

TEST(Exemple1_ToutLeMonde)
{
    auto c = Cfg(kExemple1);
    CHECK(c.valid());
    CHECK(Right(c, L"N'importe", L"Quel") == TradeRight::Real);
}

TEST(Exemple2_DeuxScripts)
{
    auto c = Cfg(kExemple2);
    CHECK(Right(c, L"CA_Screener_SRD_Rejeu", L"Tout") == TradeRight::Real);
    CHECK(Right(c, L"CA_Swing_SRD", L"Autre") == TradeRight::Real);
    CHECK(Right(c, L"Autre_Script", L"CA-Bourse") == TradeRight::None);
}

TEST(Exemple3_ScriptBrokers)
{
    auto c = Cfg(kExemple3);
    CHECK(Right(c, L"CA_Screener_SRD_Rejeu", L"CA-Bourse") == TradeRight::Real);
    CHECK(Right(c, L"CA_Screener_SRD_Rejeu", L"ITF_Finance") == TradeRight::Real);
    CHECK(Right(c, L"CA_Screener_SRD_Rejeu", L"Autre") == TradeRight::None);
    CHECK(Right(c, L"CA_Swing_SRD", L"CA-Bourse") == TradeRight::None);
}

TEST(Exemple4_RetraitApresExemple3)
{
    auto c = Cfg(std::string(kExemple3) + kExemple4);
    CHECK(Right(c, L"CA_Screener_SRD_Rejeu", L"CA-Bourse") == TradeRight::Real);
    CHECK(Right(c, L"CA_Screener_SRD_Rejeu", L"ITF_Finance") == TradeRight::None);
    CHECK(Right(c, L"CA_Swing_SRD", L"ITF_Finance") == TradeRight::None);
}

TEST(Exigence1_SingulierPlurielSynonymes)
{
    for (const char* text : { "[Trade]\nTrade=Real\nScript=A\nBroker=B\n",
                              "[Trade]\nTrade=Real\nScripts=A\nBrokers=B\n" }) {
        auto c = Cfg(text);
        CHECK(c.valid());
        CHECK(Right(c, L"A", L"B") == TradeRight::Real);
        CHECK(Right(c, L"A", L"X") == TradeRight::None);
    }
    auto bad = Cfg("[Trade]\nTrade=Real\nStrategie=A\n"); // clé inconnue
    CHECK(!bad.valid());
    CHECK(Right(bad, L"A", L"B") == TradeRight::None);
}

TEST(Exigence2_RealCouvreDemo)
{
    CHECK(RightPermits(TradeRight::Real, AccountKind::Real));
    CHECK(RightPermits(TradeRight::Real, AccountKind::Demo));
    CHECK(RightPermits(TradeRight::Real, AccountKind::Unknown));
    CHECK(RightPermits(TradeRight::Demo, AccountKind::Demo));
    CHECK(!RightPermits(TradeRight::Demo, AccountKind::Real));
    CHECK(!RightPermits(TradeRight::None, AccountKind::Demo));
    CHECK(!RightPermits(TradeRight::None, AccountKind::Real));
}

TEST(Exigence2_CompteIndetermineTraiteCommeReal)
{
    auto c = Cfg("[Trade]\nTrade=Demo\n");
    CHECK(c.EvaluateOrder(L"S", L"B", AccountKind::Demo).allowed);
    CHECK(!c.EvaluateOrder(L"S", L"B", AccountKind::Real).allowed);
    auto d = c.EvaluateOrder(L"S", L"B", AccountKind::Unknown);
    CHECK(!d.allowed);
    CHECK(d.reason.find(L"indéterminé") != std::wstring::npos);
    auto r = Cfg("[Trade]\nTrade=Real\n");
    CHECK(r.EvaluateOrder(L"S", L"B", AccountKind::Unknown).allowed);
    CHECK(!r.EvaluateOrder(L"S", L"B", AccountKind::Real, TradeRight::Demo).allowed); // -trade-limit
}

TEST(DemoNonFiable_DemoTraiteCommeReel)
{
    // Décision du 17/12/2026 : le pilote CA-Bourse ignore le type de compte (Demo = compte réel).
    auto c = Cfg("[AutomateZorro]\nDemoNonFiable = ca-bourse , Autre\n[Trade]\nTrade=Demo\n");
    CHECK(c.valid());
    CHECK(c.IsDemoUnreliable(L" CA-Bourse "));
    CHECK(!c.IsDemoUnreliable(L"CA-Bours"));      // pas de correspondance partielle
    CHECK(!c.IsDemoUnreliable(L""));
    auto d = c.EvaluateOrder(L"S", L"CA-Bourse", AccountKind::Demo);
    CHECK(!d.allowed);
    CHECK(d.reason.find(L"DemoNonFiable") != std::wstring::npos);
    CHECK(c.EvaluateOrder(L"S", L"ITF", AccountKind::Demo).allowed);  // autre broker : inchangé
    auto r = Cfg("[AutomateZorro]\nDemoNonFiable=CA-Bourse\n[Trade]\nTrade=Real\n");
    CHECK(r.EvaluateOrder(L"S", L"CA-Bourse", AccountKind::Demo).allowed);  // Real couvre
    CHECK(!r.EvaluateOrder(L"S", L"CA-Bourse", AccountKind::Demo, TradeRight::Demo).allowed); // -trade-limit demo
    // Sans la clé : comportement d'avant.
    CHECK(Cfg("[Trade]\nTrade=Demo\n").EvaluateOrder(L"S", L"CA-Bourse", AccountKind::Demo).allowed);
    // Liste vide ou élément vide : fichier invalide, aucun droit.
    for (const char* text : { "[AutomateZorro]\nDemoNonFiable=\n", "[AutomateZorro]\nDemoNonFiable=A,,B\n" }) {
        auto bad = Cfg(text);
        CHECK(!bad.valid());
    }
}

TEST(Exigence3_CasseEspacesSansJoker)
{
    auto c = Cfg("[Trade]\nTrade=Real\nScript= CA_Screener_SRD_Rejeu ,  CA_Swing_SRD  \n");
    CHECK(Right(c, L"ca_screener_srd_rejeu", L"B") == TradeRight::Real);
    CHECK(Right(c, L"CA_SWING_SRD", L"B") == TradeRight::Real);
    auto j = Cfg("[Trade]\nTrade=Real\nScript=CA_*\n");
    CHECK(Right(j, L"CA_Swing_SRD", L"B") == TradeRight::None); // pas de joker
    CHECK(Right(j, L"CA_*", L"B") == TradeRight::Real);
}

TEST(Exigence4_ListeVideOuSansTradeRefuse)
{
    for (const char* text : { "[Trade]\nTrade=Real\nScript=\n", "[Trade]\nTrade=Real\nBrokers=\n",
                              "[Trade]\nScript=A\n" }) {
        auto c = Cfg(text);
        CHECK(!c.valid());
        CHECK(!c.EvaluateOrder(L"A", L"B", AccountKind::Demo).allowed);
        CHECK(c.EvaluateOrder(L"A", L"B", AccountKind::Demo).reason.find(L"invalide") != std::wstring::npos);
    }
}

TEST(Relecture_EntiteVideRefusee)
{
    auto c = Cfg("[Trade]\nTrade=Real\n"); // aucune condition : « tous »
    for (auto [s, b] : { std::pair{ L"", L"B" }, std::pair{ L"S", L"  " } }) {
        auto d = c.EvaluateTrade(s, b);
        CHECK(d.right == TradeRight::None);
        CHECK(d.reason.find(L"illisible") != std::wstring::npos);
        CHECK(!c.EvaluateOrder(s, b, AccountKind::Demo).allowed);
    }
}

TEST(Relecture_MatriceDroitTypeDeCompte)
{
    struct Cas { const char* ini; AccountKind kind; bool allowed; };
    const Cas cas[] = {
        { "[Trade]\nTrade=Non\n",  AccountKind::Demo,    false },
        { "[Trade]\nTrade=Non\n",  AccountKind::Real,    false },
        { "[Trade]\nTrade=Non\n",  AccountKind::Unknown, false },
        { "[Trade]\nTrade=Demo\n", AccountKind::Demo,    true  },
        { "[Trade]\nTrade=Demo\n", AccountKind::Real,    false },
        { "[Trade]\nTrade=Demo\n", AccountKind::Unknown, false },
        { "[Trade]\nTrade=Real\n", AccountKind::Demo,    true  },
        { "[Trade]\nTrade=Real\n", AccountKind::Real,    true  },
        { "[Trade]\nTrade=Real\n", AccountKind::Unknown, true  },
    };
    for (const auto& k : cas) CHECK(Cfg(k.ini).EvaluateOrder(L"S", L"B", k.kind).allowed == k.allowed);
}

// --- Décisions du 16/12/2026 après l'inventaire sur la VM.

TEST(Compte_CleSupprimee)
{
    for (const char* text : { "[Trade]\nTrade=Real\nCompte=CTO_CA\n", "[Trade]\nTrade=Real\nComptes=CTO_CA,PEA_CA\n" }) {
        auto c = Cfg(text);
        CHECK(!c.valid());
        CHECK(!c.errors.empty() && c.errors[0].message.find(L"supprimée") != std::wstring::npos);
        CHECK(Right(c, L"S", L"B") == TradeRight::None);
    }
}

TEST(Compte_TypeLuDansLaListeAccount)
{
    CHECK(AccountKindFromText(L"Demo") == AccountKind::Demo);
    CHECK(AccountKindFromText(L"Real") == AccountKind::Real);
    CHECK(AccountKindFromText(L" real ") == AccountKind::Real);
    CHECK(AccountKindFromText(L"") == AccountKind::Unknown);
    CHECK(AccountKindFromText(L"Démo") == AccountKind::Unknown);
    CHECK(AccountKindFromText(L"MT4/5 (demo)") == AccountKind::Unknown);
    auto c = Cfg("[Trade]\nTrade=Demo\n");
    CHECK(c.EvaluateOrder(L"S", L"B", AccountKindFromText(L"Demo")).allowed);
    CHECK(!c.EvaluateOrder(L"S", L"B", AccountKindFromText(L"Real")).allowed);
    CHECK(!c.EvaluateOrder(L"S", L"B", AccountKindFromText(L"?")).allowed);
}

// --- [Train] et RunTimeout (décisions du demandeur du 16/12/2026)

TEST(Train_SansFichierRefuse)
{
    auto d = NoConfiguration().EvaluateTrain(L"CA_Swing_SRD");
    CHECK(!d.allowed);
    CHECK(d.reason.find(L"aucun fichier") != std::wstring::npos);
}

TEST(Train_SansSectionRefuse)
{
    auto c = Cfg("[Trade]\nTrade=Real\n");
    CHECK(c.valid());
    CHECK(!c.EvaluateTrain(L"CA_Swing_SRD").allowed);
}

TEST(Train_DerniereSectionGagne)
{
    auto c = Cfg(
        "[Train]\nTrain=Oui\n"
        "[Train]\nTrain=Non\nScripts=CA_Screener_SRD_Rejeu, CA_Swing_SRD\n");
    CHECK(c.valid());
    CHECK(c.trainRules.size() == 2);
    CHECK(c.EvaluateTrain(L"Workshop4").allowed);
    CHECK(!c.EvaluateTrain(L"ca_swing_srd").allowed);
    CHECK_EQ(c.EvaluateTrain(L"CA_Swing_SRD").ruleLine, 3);
    CHECK(!c.EvaluateTrain(L"  ").allowed); // script illisible : refus
}

TEST(Train_ErreursRejettentLeFichier)
{
    CHECK(!Cfg("[Train]\nScript=X\n").valid());               // Train= absent
    CHECK(!Cfg("[Train]\nTrain=Real\n").valid());             // valeur inconnue
    CHECK(!Cfg("[Train]\nTrain=Oui\nBroker=CA-Bourse\n").valid()); // clé inconnue
    CHECK(!Cfg("[Train]\nTrain=Oui\nScript=\n").valid());     // liste vide
    auto c = Cfg("[Trade]\nTrade=Real\n[Train]\nTrain=Oui\n[Train]\nTrain=Peutetre\n");
    CHECK(!c.valid());
    CHECK(c.trainRules.empty() && c.tradeRules.empty());       // tout est rejeté
}

TEST(RunTimeout_Option)
{
    auto c = Cfg("[AutomateZorro]\nRunTimeout=1800\n");
    CHECK(c.valid());
    CHECK(c.options.at(L"run-timeout").value == L"1800");
    CHECK(!Cfg("[AutomateZorro]\nRunTimeout=0\n").valid());
    CHECK(!Cfg("[AutomateZorro]\nRunTimeout=abc\n").valid());
    CHECK(!Cfg("[AutomateZorro]\nRunTimeout=90000\n").valid());
}

TEST(RunTimeout_DefautEtIni)
{
    LoaderHarness h;
    CHECK_EQ(h.ctx.runTimeoutSeconds, 600.0);
    TempDir d;
    d.Write("AutomateZorro.ini", "[AutomateZorro]\nRunTimeout=1200\n");
    CHECK(!LoadConfiguration(h.ctx, d.path, L"AutomateZorro"));
    CHECK_EQ(h.ctx.runTimeoutSeconds, 1200.0);
}

TEST(ErreursTolerees_Option)
{
    CHECK(ParseErrorCodes(L"047") == std::optional<std::vector<std::wstring>>(std::vector<std::wstring>{ L"047" }));
    CHECK(ParseErrorCodes(L" 47 , 048,47") == std::optional<std::vector<std::wstring>>(std::vector<std::wstring>{ L"047", L"048" }));
    CHECK(!ParseErrorCodes(L"").has_value());
    CHECK(!ParseErrorCodes(L"047,").has_value());
    CHECK(!ParseErrorCodes(L"E047").has_value());
    CHECK(!ParseErrorCodes(L"1234").has_value());
    CHECK(Cfg("[AutomateZorro]\nErreursTolerees=047\n").valid());
    CHECK(!Cfg("[AutomateZorro]\nErreursTolerees=tout\n").valid());
}

TEST(ErreursTolerees_DefautEtIni)
{
    LoaderHarness h;
    CHECK(h.ctx.toleratedErrors.empty());
    TempDir d;
    d.Write("AutomateZorro.ini", "[AutomateZorro]\nErreursTolerees=47\n");
    CHECK(!LoadConfiguration(h.ctx, d.path, L"AutomateZorro"));
    CHECK(h.ctx.toleratedErrors == std::vector<std::wstring>{ L"047" });
}

TEST(ActionsAutorisees_Option)
{
    auto c = Cfg("[AutomateZorro]\nActionsAutorisees=History, Download\n");
    CHECK(c.valid());
    CHECK(c.options.at(L"allowed-actions").value == L"History,Download");
    CHECK(!Cfg("[AutomateZorro]\nActionsAutorisees=\n").valid());
    CHECK(!Cfg("[AutomateZorro]\nActionsAutorisees=History,,Chart\n").valid());
    LoaderHarness h;
    CHECK(h.ctx.allowedActions.empty());
    TempDir d;
    d.Write("AutomateZorro.ini", "[AutomateZorro]\nActionsAutorisees=History, Download\n");
    CHECK(!LoadConfiguration(h.ctx, d.path, L"AutomateZorro"));
    CHECK(h.ctx.allowedActions == (std::vector<std::wstring>{ L"History", L"Download" }));
}

TEST(ActionsAutorisees_CorrespondanceExacte)
{
    const std::vector<std::wstring> allowed = { L"History", L" Download " };
    CHECK(IsActionAllowed(allowed, L"history"));
    CHECK(IsActionAllowed(allowed, L"Download"));
    CHECK(!IsActionAllowed(allowed, L"Hist"));         // pas de correspondance partielle
    CHECK(!IsActionAllowed(allowed, L"History2"));
    CHECK(!IsActionAllowed(allowed, L""));
    CHECK(!IsActionAllowed({}, L"History"));
}
