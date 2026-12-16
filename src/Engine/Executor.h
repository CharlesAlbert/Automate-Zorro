#pragma once
// Exécution séquentielle d'une séquence de commandes.
//
// 1. analyse de toute la ligne, puis expansion des fichiers -scenario (une ou plusieurs
//    commandes par ligne, commentaires #) à leur place dans la séquence ;
// 2. validation de toute la séquence (commandes inconnues, nombre et forme des paramètres) ;
// 3. application des options globales ;
// 4. en -dry-run : affichage du plan sans rien exécuter ;
// 5. exécution action par action, dans l'ordre, avec la politique d'erreur en vigueur.

#include "Registry.h"

#include <string>

namespace az {

enum ExitCode : int {
    ExitSuccess = 0,          // toutes les actions ont réussi
    ExitActionsFailed = 1,    // au moins un échec, poursuivi (politique continue ou ask)
    ExitStopped = 2,          // exécution arrêtée sur une erreur
    ExitSyntaxError = 3,      // ligne de commande invalide : rien n'a été exécuté
    ExitInternalError = 4,    // erreur interne inattendue
    ExitConfigError = 5       // configuration (.ini, -config) invalide : rien n'a été exécuté
};

// Commande développée par l'Executor : « -scenario <fichier> » est remplacée, à sa place,
// par les commandes du fichier. Un scénario ne peut pas en appeler un autre.
inline constexpr const wchar_t* kScenarioCommand = L"scenario";
inline constexpr size_t kMaxScenarioBytes = 1024 * 1024;

class Executor {
public:
    Executor(const Registry& registry, Context& ctx) : registry_(registry), ctx_(ctx) {}

    // text : la séquence de commandes, nom du programme déjà retiré.
    int Run(const std::wstring& text);

private:
    const Registry& registry_;
    Context& ctx_;
};

} // namespace az
