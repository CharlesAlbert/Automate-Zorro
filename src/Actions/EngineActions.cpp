#include "EngineActions.h"
#include "../Engine/Sweep.h"
#include "../Engine/Executor.h"
#include "../Engine/Text.h"
#include "../Version.h"

namespace az {

namespace {

std::optional<std::wstring> ValidateSeconds(const Args& a)
{
    auto v = ParseDouble(a[0]);
    if (!v || *v < 0 || *v > 86400) return L"'" + a[0] + L"' n'est pas une durée valide en secondes (0 à 86400, point décimal).";
    return std::nullopt;
}

} // namespace

std::wstring HelpText(const Registry& registry, const std::wstring& command)
{
    if (!command.empty()) {
        std::wstring name = ToLower(command);
        if (StartsWith(name, L"-")) name = name.substr(1);
        const CommandSpec* s = registry.Find(name);
        if (!s) return L"Commande inconnue : -" + name;
        std::wstring t = s->syntax + L"\n    " + s->summary + L"\n";
        if (!s->details.empty()) t += L"\n" + s->details + L"\n";
        t += s->kind == CommandKind::Global
                 ? L"\n    Option globale : s'applique à toute la séquence, quelle que soit sa position.\n"
                 : L"\n    Exécutée à sa place dans la séquence.\n";
        if (s->modifiesZorro) t += L"    Agit sur l'interface Zorro.\n";
        return t;
    }

    std::wstring t;
    t += std::wstring(AUTOMATEZORRO_NAME) + L" " + AUTOMATEZORRO_VERSION + L" - pilotage de l'interface Zorro64\n\n";
    t += L"Usage : AutomateZorro.exe -commande p1, p2, ... -commande ...\n";
    t += L"  Les commandes sont exécutées une à une, dans l'ordre de la ligne.\n";
    t += L"  Les paramètres sont séparés par des virgules ; utiliser des guillemets\n";
    t += L"  pour un texte contenant des virgules ou commençant par un tiret.\n";
    t += L"  Voir docs/Syntaxe.md pour la grammaire complète.\n";
    std::wstring category;
    for (const CommandSpec* s : registry.All()) {
        if (s->category != category) {
            category = s->category;
            t += L"\n" + category + L" :\n";
        }
        std::wstring syntax = s->syntax;
        if (syntax.size() < 34) syntax += std::wstring(34 - syntax.size(), L' ');
        t += L"  " + syntax + L" " + s->summary + L"\n";
    }
    t += L"\nCodes de sortie : 0 succès, 1 actions en échec (poursuivies), 2 arrêt sur erreur,\n";
    t += L"                  3 ligne de commande invalide, 4 erreur interne, 5 configuration invalide.\n";
    t += L"Aide d'une commande : AutomateZorro.exe -help <commande>\n";
    return t;
}

void RegisterEngineActions(Registry& r)
{
    const std::wstring cat = L"1. Moteur";

    {
        CommandSpec s;
        s.name = L"help"; s.category = cat; s.syntax = L"-help [commande]";
        s.summary = L"Affiche l'aide générale ou celle d'une commande.";
        s.minArgs = 0; s.maxArgs = 1;
        const Registry* reg = &r;
        s.run = [reg](Context& c, const Args& a) {
            if (c.print) c.print(HelpText(*reg, a.empty() ? L"" : a[0]));
            return ActionResult::Success();
        };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"version"; s.category = cat; s.syntax = L"-version";
        s.summary = L"Affiche la version d'AutomateZorro.";
        s.run = [](Context&, const Args&) {
            return ActionResult::Success(AutomateZorroIdentity());
        };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"dry-run"; s.category = cat; s.syntax = L"-dry-run";
        s.summary = L"Valide et affiche la séquence sans rien exécuter.";
        s.kind = CommandKind::Global;
        s.run = [](Context& c, const Args&) { c.dryRun = true; return ActionResult::Success(); };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"verbose"; s.category = cat; s.syntax = L"-verbose";
        s.summary = L"Affiche aussi les messages de débogage à la console.";
        s.kind = CommandKind::Global;
        s.run = [](Context& c, const Args&) { c.log.SetVerbose(true); return ActionResult::Success(); };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"log-dir"; s.category = cat; s.syntax = L"-log-dir <répertoire>";
        s.summary = L"Répertoire des journaux et rapports (défaut : Logs à côté de l'exécutable).";
        s.kind = CommandKind::Global; s.minArgs = 1; s.maxArgs = 1;
        s.run = [](Context& c, const Args& a) { c.settings[L"log-dir"] = a[0]; return ActionResult::Success(); };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"config"; s.category = cat; s.syntax = L"-config <fichier.ini>";
        s.summary = L"Fichier de configuration à lire (défaut : <nom de l'exe>.ini du dossier courant).";
        s.details =
            L"    Sans -config, AutomateZorro cherche dans le dossier courant un fichier portant le nom\n"
            L"    de l'exécutable avec l'extension .ini (AutomateZorro.ini, ou Strat1.ini pour Strat1.exe).\n"
            L"    Avec -config, le fichier doit exister. Interdite dans un scénario (le fichier\n"
            L"    désigné peut accorder des droits) : sur la ligne de commande seulement.\n"
            L"    Voir docs/Configuration.md.";
        s.kind = CommandKind::Global; s.minArgs = s.maxArgs = 1; s.commandLineOnly = true;
        s.run = [](Context& c, const Args& a) { c.settings[L"config"] = a[0]; return ActionResult::Success(); };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"trade-limit"; s.category = cat; s.syntax = L"-trade-limit non|demo|real";
        s.summary = L"Restreint le droit de passer des ordres accordé par le .ini (ne peut pas l'élargir).";
        s.kind = CommandKind::Global; s.minArgs = s.maxArgs = 1;
        s.validate = [](const Args& a) -> std::optional<std::wstring> {
            if (ParseTradeRight(a[0])) return std::nullopt;
            return L"valeur '" + a[0] + L"' inconnue (non, demo ou real).";
        };
        s.run = [](Context& c, const Args& a) { c.settings[L"trade-limit"] = ToString(*ParseTradeRight(a[0])); return ActionResult::Success(); };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"on-error"; s.category = cat; s.syntax = L"-on-error stop|continue|ask";
        s.summary = L"Politique d'erreur pour les actions qui suivent (défaut : stop).";
        s.details =
            L"    stop     : arrête la séquence à la première action en échec (code de sortie 2).\n"
            L"    continue : journalise l'échec et passe à l'action suivante (code de sortie 1).\n"
            L"    ask      : demande à la console : réessayer, continuer ou arrêter.\n"
            L"               Sans console interactive, 'ask' se comporte comme 'stop'.\n"
            L"    La politique peut changer plusieurs fois dans une même séquence.";
        s.minArgs = 1; s.maxArgs = 1;
        s.validate = [](const Args& a) -> std::optional<std::wstring> {
            std::wstring v = ToLower(a[0]);
            if (v == L"stop" || v == L"continue" || v == L"ask") return std::nullopt;
            return L"valeur '" + a[0] + L"' inconnue (stop, continue ou ask).";
        };
        s.run = [](Context& c, const Args& a) {
            std::wstring v = ToLower(a[0]);
            c.onError = v == L"stop" ? ErrorPolicy::Stop : v == L"continue" ? ErrorPolicy::Continue : ErrorPolicy::Ask;
            return ActionResult::Success(L"politique d'erreur : " + v);
        };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"timeout"; s.category = cat; s.syntax = L"-timeout <secondes>";
        s.summary = L"Délai maximal par défaut des attentes pour les actions qui suivent (défaut : 30).";
        s.minArgs = 1; s.maxArgs = 1; s.validate = ValidateSeconds;
        s.run = [](Context& c, const Args& a) {
            c.timeoutSeconds = *ParseDouble(a[0]);
            return ActionResult::Success(L"délai par défaut : " + a[0] + L" s");
        };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = L"wait"; s.category = cat; s.syntax = L"-wait <secondes>";
        s.summary = L"Attend le nombre de secondes indiqué (décimales acceptées).";
        s.minArgs = 1; s.maxArgs = 1; s.validate = ValidateSeconds;
        s.run = [](Context& c, const Args& a) {
            if (c.sleep) c.sleep(*ParseDouble(a[0]));
            return ActionResult::Success();
        };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = kScenarioCommand; s.category = cat; s.syntax = L"-scenario <fichier>";
        s.summary = L"Insère à cette place les commandes d'un fichier (une ou plusieurs par ligne).";
        s.details =
            L"    Fichier texte UTF-8 ; lignes vides et lignes commençant par # ou ; ignorées.\n"
            L"    Chaque ligne est complète (une commande ne continue pas sur la ligne suivante).\n"
            L"    Tout le scénario est validé avant la première action ; les erreurs citent le\n"
            L"    fichier et la ligne. Un scénario ne peut pas en appeler un autre.";
        s.minArgs = s.maxArgs = 1;
        // Jamais exécutée : l'Executor remplace la commande par le contenu du fichier.
        s.run = [](Context&, const Args&) { return ActionResult::Failure(L"-scenario non développé (erreur interne)."); };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = kSweepCommand; s.category = cat; s.syntax = L"-sweep <period|slider1|slider2|slider3|asset>, <valeurs...>";
        s.summary = L"Répète les commandes jusqu'à -end-sweep pour chaque valeur d'un réglage.";
        s.details =
            L"    Valeurs séparées par des virgules ; pour period et les sliders, plages a..b ou\n"
            L"    a..b/pas (entiers). Avant chaque répétition, la commande de réglage est insérée\n"
            L"    (-period v, -slider n, v, -asset v). Ex. : -sweep slider1, 10..50/10 -test\n"
            L"    -end-sweep. Balayages imbriqués : 3 niveaux, 100 valeurs chacun, 2000 commandes\n"
            L"    au plus. Tout est développé et validé avant la première action (-dry-run montre\n"
            L"    le plan). Le réglage n'est pas rétabli à la fin : ajouter la commande voulue.";
        s.minArgs = 2; s.maxArgs = kUnlimited;
        s.run = [](Context&, const Args&) { return ActionResult::Failure(L"-sweep non développé (erreur interne)."); };
        r.Add(s);
    }
    {
        CommandSpec s;
        s.name = kEndSweepCommand; s.category = cat; s.syntax = L"-end-sweep";
        s.summary = L"Termine le bloc répété par -sweep.";
        s.run = [](Context&, const Args&) { return ActionResult::Failure(L"-end-sweep non développé (erreur interne)."); };
        r.Add(s);
    }
}

} // namespace az
