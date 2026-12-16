#include "Executor.h"
#include "CommandLine.h"
#include "Text.h"

#include <algorithm>
#include <exception>

namespace az {

namespace {

struct Step {
    const CommandSpec* spec;
    ParsedCommand cmd;
};

std::wstring Position(const ParsedCommand& c)
{
    return L"commande n°" + std::to_wstring(c.index) + L" (" + c.spelledName +
           L", caractère " + std::to_wstring(c.offset + 1) + L")";
}

std::wstring ArityText(const CommandSpec& s)
{
    if (s.minArgs == s.maxArgs) return std::to_wstring(s.minArgs);
    if (s.maxArgs == kUnlimited) return L"au moins " + std::to_wstring(s.minArgs);
    return L"de " + std::to_wstring(s.minArgs) + L" à " + std::to_wstring(s.maxArgs);
}

ActionResult SafeRun(const CommandSpec& spec, Context& ctx, const Args& args)
{
    try {
        return spec.run(ctx, args);
    } catch (const std::exception& e) {
        return ActionResult::Failure(L"Exception : " + FromUtf8(e.what()));
    } catch (...) {
        return ActionResult::Failure(L"Exception inconnue.");
    }
}

// Paramètres à masquer dans les extraits de la ligne : ceux des commandes sensibles,
// et ceux des commandes inconnues (une faute de frappe peut viser une commande sensible).
bool MustHideArgs(const Registry& reg, const std::wstring& name)
{
    const CommandSpec* s = reg.Find(name);
    return !s || s->sensitiveArgs;
}

std::vector<MaskRange> SensitiveRanges(const Registry& reg, const std::vector<ParsedCommand>& cmds)
{
    std::vector<MaskRange> r;
    for (const auto& c : cmds)
        if (c.argsEnd > c.argsBegin && MustHideArgs(reg, c.name)) r.push_back({ c.argsBegin, c.argsEnd });
    return r;
}

} // namespace

int Executor::Run(const std::wstring& text)
{
    Logger& log = ctx_.log;

    // 1. Analyse syntaxique.
    ParseResult parsed = ParseCommandSequence(text);
    if (!parsed.ok()) {
        const ParseError& pe = *parsed.error;
        log.Error(L"Erreur de syntaxe au caractère " + std::to_wstring(pe.offset + 1) + L" : " + pe.message);
        // Extrait : jamais au-delà de l'erreur (texte non analysé), jamais d'extrait si la
        // commande en cours d'analyse est sensible ou inconnue (ses paramètres ne sont pas délimités).
        if (pe.commandName.empty() || !MustHideArgs(registry_, pe.commandName)) {
            log.Error(L"\n" + FormatErrorPointer(text, pe.offset, SensitiveRanges(registry_, parsed.commands), pe.offset + 1));
        }
        log.Error(L"Aucune action n'a été exécutée.");
        return ExitSyntaxError;
    }

    // 2. Validation de toute la séquence avant la première action.
    std::vector<Step> steps;
    int errors = 0;
    for (const auto& cmd : parsed.commands) {
        const CommandSpec* spec = registry_.Find(cmd.name);
        if (!spec) {
            std::wstring msg = L"Commande inconnue : " + Position(cmd) + L".";
            std::wstring sugg = registry_.Suggest(cmd.name);
            if (!sugg.empty()) msg += L" Vouliez-vous dire -" + sugg + L" ?";
            log.Error(msg);
            log.Error(L"\n" + FormatErrorPointer(text, cmd.offset, SensitiveRanges(registry_, parsed.commands)));
            ++errors;
            continue;
        }
        if (cmd.args.size() < spec->minArgs || cmd.args.size() > spec->maxArgs) {
            log.Error(L"Nombre de paramètres incorrect pour la " + Position(cmd) + L" : " +
                      std::to_wstring(cmd.args.size()) + L" reçu(s), " + ArityText(*spec) +
                      L" attendu(s). Syntaxe : " + spec->syntax);
            // PowerShell lit « 1, 50 » comme un tableau et transmet « 1 50 » sans la virgule.
            if (cmd.args.size() < spec->minArgs && !spec->sensitiveArgs) {
                bool spaced = false;
                for (const auto& arg : cmd.args) spaced = spaced || Trim(arg).find_first_of(L" \t") != std::wstring::npos;
                if (spaced)
                    log.Error(L"Les paramètres se séparent par des virgules. Sous PowerShell, qui retire les virgules, "
                              L"placer --% juste après le nom de l'exécutable (voir docs/Syntaxe.md).");
            }
            ++errors;
            continue;
        }
        if (spec->validate) {
            if (auto problem = spec->validate(cmd.args)) {
                // Le message de validation peut citer la valeur : pas pour une commande sensible.
                log.Error(L"Paramètre invalide pour la " + Position(cmd) + L" : " +
                          (spec->sensitiveArgs ? std::wstring(L"valeur refusée.") : *problem) +
                          L" Syntaxe : " + spec->syntax);
                ++errors;
                continue;
            }
        }
        steps.push_back({ spec, cmd });
    }
    if (errors) {
        log.Error(std::to_wstring(errors) + L" erreur(s) dans la ligne de commande. Aucune action n'a été exécutée.");
        return ExitSyntaxError;
    }

    // 3. Options globales.
    std::vector<Step> sequence;
    std::vector<std::wstring> seenGlobals;
    for (const auto& s : steps) {
        if (s.spec->kind == CommandKind::Global) {
            if (std::find(seenGlobals.begin(), seenGlobals.end(), s.spec->name) != seenGlobals.end() && !s.spec->sensitiveArgs)
                log.Warning(L"Option -" + s.spec->name + L" répétée : la dernière occurrence (" + Position(s.cmd) + L") s'applique.");
            seenGlobals.push_back(s.spec->name);
            ActionResult r = SafeRun(*s.spec, ctx_, s.cmd.args);
            if (!r.ok) {
                log.Error(L"Option " + DescribeInvocation(*s.spec, s.cmd.args) + L" : " + r.message);
                return ExitSyntaxError;
            }
            log.Debug(L"Option globale : " + DescribeInvocation(*s.spec, s.cmd.args));
        } else {
            sequence.push_back(s);
        }
    }

    if (ctx_.afterGlobals) {
        if (auto problem = ctx_.afterGlobals(ctx_)) {
            log.Error(*problem);
            log.Error(L"Aucune action n'a été exécutée.");
            return ExitConfigError;
        }
    }

    const size_t total = sequence.size();
    if (total == 0) {
        log.Info(L"Aucune action à exécuter.");
        return ExitSuccess;
    }

    // 4. Simulation.
    if (ctx_.dryRun) {
        log.Info(L"Mode -dry-run : " + std::to_wstring(total) + L" action(s) seraient exécutées dans cet ordre :");
        for (size_t i = 0; i < total; ++i) {
            const auto& s = sequence[i];
            log.Info(L"  [" + std::to_wstring(i + 1) + L"/" + std::to_wstring(total) + L"] " +
                     DescribeInvocation(*s.spec, s.cmd.args) +
                     (s.spec->modifiesZorro ? L"   (agit sur Zorro)" : L""));
        }
        log.Info(L"Aucune action n'a été exécutée.");
        return ExitSuccess;
    }

    // 5. Exécution séquentielle.
    int failures = 0;
    for (size_t i = 0; i < total; ++i) {
        const auto& s = sequence[i];
        const std::wstring label = L"[" + std::to_wstring(i + 1) + L"/" + std::to_wstring(total) + L"] " +
                                   DescribeInvocation(*s.spec, s.cmd.args);
        while (true) {
            log.Info(label);
            ActionResult r = SafeRun(*s.spec, ctx_, s.cmd.args);
            if (r.ok) {
                if (!r.message.empty()) log.Info(L"    OK : " + r.message);
                else log.Debug(L"    OK");
                break;
            }
            log.Error(L"    ÉCHEC : " + r.message);

            ErrorPolicy policy = ctx_.onError;
            if (policy == ErrorPolicy::Ask) {
                wchar_t choice = ctx_.prompt
                    ? ctx_.prompt(L"Action en échec. [R]éessayer, [C]ontinuer, [A]rrêter ? ")
                    : 0;
                if (choice == L'r') { log.Info(L"    Nouvel essai demandé par l'utilisateur."); continue; }
                if (choice == L'c') { log.Info(L"    Poursuite demandée par l'utilisateur."); ++failures; break; }
                if (choice == 0) log.Warning(L"    Pas de console interactive : la politique 'ask' équivaut à 'stop'.");
                policy = ErrorPolicy::Stop;
            }
            if (policy == ErrorPolicy::Continue) {
                ++failures;
                log.Warning(L"    Politique 'continue' : passage à l'action suivante.");
                break;
            }
            log.Error(L"Exécution arrêtée à l'action " + std::to_wstring(i + 1) + L"/" + std::to_wstring(total) +
                      L". Les actions suivantes n'ont pas été exécutées.");
            return ExitStopped;
        }
    }

    if (failures) {
        log.Warning(L"Terminé avec " + std::to_wstring(failures) + L" action(s) en échec sur " + std::to_wstring(total) + L".");
        return ExitActionsFailed;
    }
    log.Info(L"Terminé : " + std::to_wstring(total) + L" action(s) réussie(s).");
    return ExitSuccess;
}

} // namespace az
