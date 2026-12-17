#pragma once
// Registre des commandes : chaque commande déclare sa syntaxe, son aide,
// son nombre de paramètres, sa validation préalable et son exécution.

#include "Context.h"

#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace az {

struct ActionResult {
    bool ok = true;
    std::wstring message;

    static ActionResult Success(std::wstring m = L"") { return { true, std::move(m) }; }
    static ActionResult Failure(std::wstring m) { return { false, std::move(m) }; }
};

enum class CommandKind {
    Global,     // option de configuration : appliquée avant toute action, position indifférente
    Sequenced   // action ou réglage positionnel : exécuté à sa place dans la séquence
};

using Args = std::vector<std::wstring>;

struct CommandSpec {
    std::wstring name;              // sans tiret, en minuscules
    std::wstring category;          // regroupement pour l'aide
    std::wstring syntax;            // ex. L"-wait <secondes>"
    std::wstring summary;           // aide sur une ligne
    std::wstring details;           // aide détaillée (facultative)
    size_t minArgs = 0;
    size_t maxArgs = 0;
    CommandKind kind = CommandKind::Sequenced;
    bool sensitiveArgs = false;     // les paramètres ne sont jamais journalisés
    bool modifiesZorro = false;     // agit sur l'interface Zorro (information pour -dry-run et l'aide)
    bool commandLineOnly = false;   // interdite dans un fichier de scénario (ex. -config)
    bool startsTrade = false;       // démarre une session Trade (-trade) : une seule par exécution,
                                    // jamais dans un balayage, rien qui modifie Zorro après
    bool allowedAfterTrade = false; // permise après -trade bien qu'elle agisse sur Zorro (-stop)

    // Validation des paramètres avant toute exécution : renvoie un message d'erreur ou rien.
    std::function<std::optional<std::wstring>(const Args&)> validate;
    // Contrôle après chargement de la configuration, avant la première action (y compris en
    // -dry-run) : autorisations connues d'avance. Renvoie un motif de refus ou rien.
    std::function<std::optional<std::wstring>(const Context&, const Args&)> preflight;
    // Exécution.
    std::function<ActionResult(Context&, const Args&)> run;
};

constexpr size_t kUnlimited = std::numeric_limits<size_t>::max();

class Registry {
public:
    void Add(CommandSpec spec);
    const CommandSpec* Find(const std::wstring& name) const;
    std::vector<const CommandSpec*> All() const; // tri par catégorie puis nom
    std::wstring Suggest(const std::wstring& unknownName) const;

private:
    std::map<std::wstring, CommandSpec> specs_;
};

// Formate les paramètres pour le journal, en respectant sensitiveArgs.
std::wstring DescribeInvocation(const CommandSpec& spec, const Args& args);

} // namespace az
