#pragma once
// Configuration d'AutomateZorro lue dans un fichier .ini.
//
// Emplacement : <dossier courant>\<nom de l'exécutable>.ini, ou le fichier désigné par -config.
// Priorité des options : valeurs par défaut < .ini < ligne de commande.
// Droit de passer des ordres : seul le .ini peut l'accorder ; la ligne de commande
// (-trade-limit) peut seulement le restreindre. Sans .ini valide : aucun droit.
// Voir docs/Configuration.md.

#include "Ini.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace az {

enum class TradeRight { None = 0, Demo = 1, Real = 2 };

const wchar_t* ToString(TradeRight r);                       // "Non", "Demo", "Real"
std::optional<TradeRight> ParseTradeRight(const std::wstring& s); // insensible à la casse

// Type du compte affiché dans Zorro. Unknown : type non déterminé avec certitude,
// traité comme Real (exigence du demandeur : refus au moindre doute).
enum class AccountKind { Demo, Real, Unknown };

const wchar_t* ToString(AccountKind k);

// Type déduit du texte sélectionné dans la liste Account de Zorro (ID 1003), qui contient
// « Demo » et « Real » (inventaire du 16/12/2026, règle validée par le demandeur).
// Toute autre valeur, y compris vide ou illisible : Unknown.
AccountKind AccountKindFromText(const std::wstring& accountComboText);

// Real autorise les comptes démo et réels ; Demo, seulement les comptes démo ; Non, rien.
bool RightPermits(TradeRight right, AccountKind kind);

struct OrderDecision {
    bool allowed = false;
    TradeRight right = TradeRight::None;
    std::wstring reason;     // explication lisible, pour le journal
};

// Règle issue d'une section [Trade]. Une liste vide signifie « tous » (clé absente).
// Pas de critère de compte : les comptes nommés ne sont pas visibles dans Zorro, seulement
// dans les scripts (décision du demandeur du 16/12/2026).
struct TradeRule {
    TradeRight right = TradeRight::None;
    std::vector<std::wstring> scripts, brokers;
    int line = 0; // ligne de l'en-tête [Trade]
};

struct TradeDecision {
    TradeRight right = TradeRight::None;
    int ruleLine = 0;        // section [Trade] décisive (0 : aucune)
    std::wstring reason;     // explication lisible, pour le journal
};

// Règle issue d'une section [Train] : autorisation d'entraîner (Train réécrit les paramètres
// entraînés du script, ce qui change le comportement des ordres réels suivants ; décision du
// demandeur du 16/12/2026). Liste de scripts vide : tous.
struct TrainRule {
    bool allowed = false;
    std::vector<std::wstring> scripts;
    int line = 0; // ligne de l'en-tête [Train]
};

struct TrainDecision {
    bool allowed = false;
    int ruleLine = 0;
    std::wstring reason;
};

struct ConfigValue {
    std::wstring value;
    int line = 0;            // ligne dans le .ini
};

struct Configuration {
    std::wstring path;                            // fichier lu (vide : aucun fichier)
    bool fileFound = false;
    std::map<std::wstring, ConfigValue> options;  // clés normalisées : on-error, timeout, run-timeout, tolerated-errors, allowed-actions, log-dir, process
    std::vector<TradeRule> tradeRules;
    std::vector<TrainRule> trainRules;
    std::vector<IniError> errors;

    // Brokers dont le compte Demo n'est pas fiable (clé DemoNonFiable de [AutomateZorro]) : leur
    // plugin ignore le type de compte et se connecte au compte réel même en Demo (cas de CA-Bourse,
    // décision du demandeur du 17/12/2026). Pour eux, un compte Demo est traité comme réel.
    std::vector<std::wstring> demoUnreliableBrokers;
    int demoUnreliableLine = 0;

    // Le broker figure-t-il dans DemoNonFiable ? Comparaison exacte, insensible à la casse, espaces
    // de bord ignorés ; liste vide : aucun.
    bool IsDemoUnreliable(const std::wstring& broker) const;

    bool valid() const { return errors.empty(); }

    // Droit pour le script et le broker lus dans Zorro juste avant l'ordre. Les sections [Trade] sont
    // parcourues dans l'ordre du fichier ; chaque section qui correspond remplace le droit
    // courant (la dernière gagne). Droit initial : Non. limit : restriction de la ligne de commande.
    TradeDecision EvaluateTrade(const std::wstring& script, const std::wstring& broker,
                                TradeRight limit = TradeRight::Real) const;

    // Autorisation de -train pour le script lu dans Zorro juste avant le clic. Même principe que
    // [Trade] : sections dans l'ordre du fichier, la dernière qui correspond gagne, défaut Non.
    TrainDecision EvaluateTrain(const std::wstring& script) const;

    // Décision finale pour un ordre : droit calculé, puis confronté au type du compte. Un compte
    // Demo d'un broker de DemoNonFiable est traité comme réel.
    OrderDecision EvaluateOrder(const std::wstring& script, const std::wstring& broker,
                                AccountKind kind, TradeRight limit = TradeRight::Real) const;
};

// L'élément de la liste Action figure-t-il dans ActionsAutorisees ? Comparaison exacte,
// insensible à la casse, espaces de bord ignorés ; jamais de correspondance partielle.
bool IsActionAllowed(const std::vector<std::wstring>& allowed, const std::wstring& item);

// Liste de codes d'erreur Zorro (« 047, 48 ») normalisés sur trois chiffres ; std::nullopt si
// un élément est vide ou n'est pas un nombre de 1 à 3 chiffres.
std::optional<std::vector<std::wstring>> ParseErrorCodes(const std::wstring& value);

// Analyse le contenu d'un .ini (octets UTF-8). path sert aux messages.
Configuration ParseConfiguration(const std::string& bytes, const std::wstring& path);

// Configuration « aucun fichier » : options par défaut, aucun droit de passer des ordres.
Configuration NoConfiguration();

} // namespace az
