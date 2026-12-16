#pragma once
// État partagé pendant l'exécution d'une séquence.

#include "Config.h"
#include "Logger.h"

#include <optional>

#include <map>
#include <string>
#include <vector>
#include <functional>

namespace az {

enum class ErrorPolicy { Stop, Continue, Ask };

const wchar_t* ToString(ErrorPolicy p);

struct Context {
    explicit Context(Logger& l) : log(l) {}

    Logger& log;

    // Options globales (appliquées avant la première action).
    bool dryRun = false;
    std::map<std::wstring, std::wstring> settings; // ex. "process" -> "Zorro64", "pid" -> "1234"
    std::map<std::wstring, std::wstring> settingOrigin; // origine lisible de chaque réglage

    // Configuration lue dans le .ini (ou « aucun fichier »).
    Configuration config;
    std::wstring configExpectedPath; // fichier cherché quand aucun n'a été trouvé

    // Options positionnelles (prennent effet à leur place dans la séquence).
    ErrorPolicy onError = ErrorPolicy::Stop;
    double timeoutSeconds = 30.0;   // délai par défaut des attentes

    // Délai par défaut de -test et -train (clé RunTimeout du .ini ; décision du demandeur : 600 s).
    double runTimeoutSeconds = 600.0;

    // Codes d'erreur Zorro tolérés par -test/-train (clé ErreursTolerees, ex. « 047 »).
    // Défaut : aucun, toute ligne « Error » fait échouer la commande.
    std::vector<std::wstring> toleratedErrors;

    // Éléments de la liste Action de Zorro que -action peut lancer (clé ActionsAutorisees).
    // Défaut : aucun.
    std::vector<std::wstring> allowedActions;

    // Résultat du dernier -test/-train/-action (indicateurs nommés comme les colonnes du CSV :
    // PF, DD_%, Commission_$...), lu par -expect. Vide avant le premier calcul.
    std::map<std::wstring, std::wstring> lastResult;
    std::wstring lastResultLabel; // « Test terminé en 9 s » ; vide : aucun calcul

    // Questions posées à l'utilisateur pour la politique "ask".
    // Renvoie le caractère choisi (minuscule) ou 0 si aucune console interactive.
    std::function<wchar_t(const std::wstring& question)> prompt;

    // Attente, injectable (tests).
    std::function<void(double seconds)> sleep;

    // Sortie console brute (aide, tableaux), sans horodatage ni niveau.
    std::function<void(const std::wstring&)> print;

    // Appelé une fois les options globales appliquées (configuration, ouverture du journal...).
    // Un message d'erreur arrête l'exécution avant la première action.
    std::function<std::optional<std::wstring>(Context&)> afterGlobals;

    std::wstring Setting(const std::wstring& key, const std::wstring& def = L"") const
    {
        auto it = settings.find(key);
        return it == settings.end() ? def : it->second;
    }
};

} // namespace az
