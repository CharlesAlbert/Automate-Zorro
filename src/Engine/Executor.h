#pragma once
// Exécution séquentielle d'une séquence de commandes.
//
// 1. analyse de toute la ligne ;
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
