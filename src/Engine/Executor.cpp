#include "Executor.h"
#include "CommandLine.h"
#include "Sweep.h"
#include "Text.h"

#include <algorithm>
#include <deque>
#include <exception>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace az {

namespace {

// Commande à valider, avec le texte où elle a été analysée (ligne de commande ou ligne
// d'un scénario) pour les extraits d'erreur.
struct Item {
    ParsedCommand cmd;
    const std::wstring* text = nullptr;
    std::vector<MaskRange> masks;
    std::wstring origin;   // vide : ligne de commande ; sinon « fichier ligne N »
};

struct Step {
    const CommandSpec* spec;
    ParsedCommand cmd;
    std::wstring origin;
};

std::wstring Position(const ParsedCommand& c, const std::wstring& origin = L"")
{
    return L"commande n°" + std::to_wstring(c.index) + L" (" + c.spelledName + L", " +
           (origin.empty() ? std::wstring() : origin + L", ") + L"caractère " + std::to_wstring(c.offset + 1) + L")";
}

// Lecture d'un fichier de scénario : UTF-8 strict (BOM facultatif), 1 Mo au plus.
std::optional<std::wstring> ReadScenario(const std::wstring& path, std::wstring& error)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path p(path);
    if (!fs::exists(p, ec)) { error = L"fichier introuvable"; return std::nullopt; }
    if (!fs::is_regular_file(p, ec)) { error = L"ce n'est pas un fichier"; return std::nullopt; }
    auto size = fs::file_size(p, ec);
    if (ec || size > kMaxScenarioBytes) { error = L"fichier illisible ou trop volumineux (1 Mo maximum)"; return std::nullopt; }
    std::ifstream in(p, std::ios::binary);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    if (!in && !in.eof()) { error = L"erreur de lecture"; return std::nullopt; }
    std::string bytes = buffer.str();
    if (bytes.rfind("\xEF\xBB\xBF", 0) == 0) bytes.erase(0, 3);
    std::wstring text = FromUtf8(bytes);
    if (ToUtf8(text) != bytes) { error = L"encodage invalide (UTF-8 attendu)"; return std::nullopt; }
    return text;
}

std::vector<std::wstring> SplitLines(const std::wstring& text)
{
    std::vector<std::wstring> lines;
    std::wstring current;
    for (wchar_t ch : text) {
        if (ch == L'\n') { lines.push_back(current); current.clear(); }
        else if (ch != L'\r') current += ch;
    }
    lines.push_back(current);
    return lines;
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

// Développement des balayages : items[begin, end) -> out. Renvoie false après une erreur
// (journalisée, errors incrémenté) ; le développement s'arrête alors.
bool ExpandSweeps(const Registry& reg, const std::vector<Item>& items, size_t begin, size_t end, size_t depth,
                  const std::wstring& context, std::vector<Item>& out, Logger& log, int& errors)
{
    auto withContext = [&](const std::wstring& origin, const std::wstring& tag) {
        std::wstring o = origin;
        if (!tag.empty()) o += (o.empty() ? L"" : L", ") + tag;
        return o;
    };
    for (size_t i = begin; i < end; ++i) {
        const Item& it = items[i];
        if (it.cmd.name == kEndSweepCommand) {
            log.Error(L"-end-sweep sans -sweep correspondant (" + Position(it.cmd, it.origin) + L").");
            ++errors;
            return false;
        }
        if (it.cmd.name != kSweepCommand) {
            if (!context.empty()) {
                if (const CommandSpec* spec = reg.Find(it.cmd.name); spec && spec->kind == CommandKind::Global) {
                    log.Error(L"Option globale " + it.cmd.spelledName + L" interdite dans un balayage (" +
                              Position(it.cmd, it.origin) + L") : la placer hors de -sweep ... -end-sweep.");
                    ++errors;
                    return false;
                }
                if (const CommandSpec* spec = reg.Find(it.cmd.name); spec && spec->startsTrade) {
                    log.Error(it.cmd.spelledName + L" interdit dans un balayage (" + Position(it.cmd, it.origin) +
                              L") : chaque valeur ouvrirait une session Trade.");
                    ++errors;
                    return false;
                }
            }
            Item copy = it;
            copy.origin = withContext(it.origin, context);
            out.push_back(copy);
        } else {
            // Fin correspondante (balayages imbriqués comptés).
            size_t j = i + 1, level = 1;
            for (; j < end; ++j) {
                if (items[j].cmd.name == kSweepCommand) ++level;
                else if (items[j].cmd.name == kEndSweepCommand && --level == 0) break;
            }
            if (j >= end) {
                log.Error(L"-sweep sans -end-sweep (" + Position(it.cmd, it.origin) + L").");
                ++errors;
                return false;
            }
            if (depth + 1 > kMaxSweepDepth) {
                log.Error(L"Plus de " + std::to_wstring(kMaxSweepDepth) + L" balayages imbriqués (" + Position(it.cmd, it.origin) + L").");
                ++errors;
                return false;
            }
            std::wstring error;
            auto plan = ParseSweep(it.cmd.args, error);
            if (!plan) {
                log.Error(L"Paramètre invalide pour la " + Position(it.cmd, it.origin) + L" : " + error +
                          L" Syntaxe : -sweep <period|slider1|slider2|slider3|asset>, <valeurs...> ... -end-sweep");
                ++errors;
                return false;
            }
            for (size_t k = 0; k < plan->values.size(); ++k) {
                const std::wstring tag = withContext(context, L"balayage " + plan->setting + L"=" + plan->values[k]);
                Item gen = it;
                gen.cmd.name = plan->command;
                gen.cmd.spelledName = L"-" + plan->command;
                gen.cmd.args = plan->argsPerValue[k];
                gen.origin = withContext(it.origin, tag);
                out.push_back(gen);
                if (!ExpandSweeps(reg, items, i + 1, j, depth + 1, tag, out, log, errors)) return false;
                if (out.size() > kMaxExpandedCommands) {
                    log.Error(L"Balayage trop grand : plus de " + std::to_wstring(kMaxExpandedCommands) +
                              L" commandes après développement (" + Position(it.cmd, it.origin) + L").");
                    ++errors;
                    return false;
                }
            }
            i = j; // reprend après -end-sweep
        }
    }
    return true;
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

    // 1 bis. Expansion des scénarios, à leur place dans la séquence.
    std::deque<std::wstring> texts{ text };
    std::vector<Item> items;
    int errors = 0;
    const std::vector<MaskRange> lineMasks = SensitiveRanges(registry_, parsed.commands);
    for (const auto& cmd : parsed.commands) {
        if (cmd.name != kScenarioCommand) {
            items.push_back({ cmd, &texts.front(), lineMasks, L"" });
            continue;
        }
        if (cmd.args.size() != 1 || Trim(cmd.args[0]).empty()) {
            log.Error(L"Paramètre incorrect pour la " + Position(cmd) + L" : un nom de fichier attendu. Syntaxe : -scenario <fichier>");
            ++errors;
            continue;
        }
        const std::wstring path = Trim(cmd.args[0]);
        std::wstring readError;
        auto content = ReadScenario(path, readError);
        if (!content) {
            log.Error(L"Scénario « " + path + L" » (" + Position(cmd) + L") : " + readError + L".");
            ++errors;
            continue;
        }
        const std::wstring fileName = std::filesystem::path(path).filename().wstring();
        size_t added = 0;
        const auto lines = SplitLines(*content);
        for (size_t n = 0; n < lines.size(); ++n) {
            const std::wstring trimmed = Trim(lines[n]);
            if (trimmed.empty() || trimmed[0] == L'#' || trimmed[0] == L';') continue;
            texts.push_back(trimmed);
            const std::wstring& lineText = texts.back();
            const std::wstring origin = fileName + L" ligne " + std::to_wstring(n + 1);
            ParseResult pr = ParseCommandSequence(lineText);
            if (!pr.ok()) {
                const ParseError& pe = *pr.error;
                log.Error(L"Erreur de syntaxe dans " + origin + L", caractère " + std::to_wstring(pe.offset + 1) + L" : " + pe.message);
                if (pe.commandName.empty() || !MustHideArgs(registry_, pe.commandName))
                    log.Error(L"\n" + FormatErrorPointer(lineText, pe.offset, SensitiveRanges(registry_, pr.commands), pe.offset + 1));
                ++errors;
                continue;
            }
            const std::vector<MaskRange> masks = SensitiveRanges(registry_, pr.commands);
            for (const auto& c : pr.commands) {
                if (c.name == kScenarioCommand) {
                    log.Error(L"Scénario imbriqué refusé dans " + origin + L" : un scénario ne peut pas en appeler un autre.");
                    ++errors;
                    continue;
                }
                if (const CommandSpec* spec = registry_.Find(c.name); spec && spec->commandLineOnly) {
                    log.Error(L"Option " + c.spelledName + L" interdite dans un scénario (" + origin +
                              L") : la mettre sur la ligne de commande.");
                    ++errors;
                    continue;
                }
                items.push_back({ c, &lineText, masks, origin });
                ++added;
            }
        }
        log.Debug(L"Scénario « " + path + L" » : " + std::to_wstring(added) + L" commande(s).");
    }
    // 1 ter. Développement des balayages (-sweep ... -end-sweep).
    if (!errors) {
        std::vector<Item> expanded;
        if (ExpandSweeps(registry_, items, 0, items.size(), 0, L"", expanded, log, errors)) items = std::move(expanded);
    }
    for (size_t i = 0; i < items.size(); ++i) items[i].cmd.index = i + 1;

    // 2. Validation de toute la séquence avant la première action.
    std::vector<Step> steps;
    for (const auto& item : items) {
        const ParsedCommand& cmd = item.cmd;
        const std::wstring where = Position(cmd, item.origin);
        const CommandSpec* spec = registry_.Find(cmd.name);
        if (!spec) {
            std::wstring msg = L"Commande inconnue : " + where + L".";
            std::wstring sugg = registry_.Suggest(cmd.name);
            if (!sugg.empty()) msg += L" Vouliez-vous dire -" + sugg + L" ?";
            log.Error(msg);
            log.Error(L"\n" + FormatErrorPointer(*item.text, cmd.offset, item.masks));
            ++errors;
            continue;
        }
        if (cmd.args.size() < spec->minArgs || cmd.args.size() > spec->maxArgs) {
            log.Error(L"Nombre de paramètres incorrect pour la " + where + L" : " +
                      std::to_wstring(cmd.args.size()) + L" reçu(s), " + ArityText(*spec) +
                      L" attendu(s). Syntaxe : " + spec->syntax);
            // PowerShell lit « 1, 50 » comme un tableau et transmet « 1 50 » sans la virgule.
            if (cmd.args.size() < spec->minArgs && !spec->sensitiveArgs && item.origin.empty()) {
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
                log.Error(L"Paramètre invalide pour la " + where + L" : " +
                          (spec->sensitiveArgs ? std::wstring(L"valeur refusée.") : *problem) +
                          L" Syntaxe : " + spec->syntax);
                ++errors;
                continue;
            }
        }
        steps.push_back({ spec, cmd, item.origin });
    }
    // 2 bis. Session Trade (docs/Trade.md) : un seul -trade par exécution, et après lui rien qui
    // modifie Zorro (sauf -stop).
    if (!errors) {
        const Step* trade = nullptr;
        for (const auto& s : steps) {
            if (s.spec->startsTrade) {
                if (trade) {
                    log.Error(L"Un seul " + s.cmd.spelledName + L" par exécution : " + Position(s.cmd, s.origin) +
                              L" refusé (déjà " + Position(trade->cmd, trade->origin) + L").");
                    ++errors;
                } else {
                    trade = &s;
                }
            } else if (trade && s.spec->modifiesZorro && !s.spec->allowedAfterTrade) {
                log.Error(s.cmd.spelledName + L" interdit après " + trade->cmd.spelledName + L" (" + Position(s.cmd, s.origin) +
                          L") : pendant une session Trade, seules des commandes qui ne modifient pas Zorro sont permises (et -stop).");
                ++errors;
            }
        }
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
                log.Warning(L"Option -" + s.spec->name + L" répétée : la dernière occurrence (" + Position(s.cmd, s.origin) + L") s'applique.");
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

    // Autorisations vérifiables d'avance (ex. ActionsAutorisees) : toute la ligne est refusée.
    int refused = 0;
    for (const auto& s : sequence) {
        if (!s.spec->preflight) continue;
        if (auto problem = s.spec->preflight(ctx_, s.cmd.args)) {
            log.Error(L"Refus pour la " + Position(s.cmd, s.origin) + L" : " + *problem);
            ++refused;
        }
    }
    if (refused) {
        log.Error(std::to_wstring(refused) + L" commande(s) refusée(s) par la configuration. Aucune action n'a été exécutée.");
        return ExitSyntaxError;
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
                     (s.spec->modifiesZorro ? L"   (agit sur Zorro)" : L"") +
                     (s.origin.empty() ? std::wstring() : L"   [" + s.origin + L"]"));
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
            if (s.spec->startsTrade && !s.origin.empty()) log.Info(L"    Origine : " + s.origin);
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
