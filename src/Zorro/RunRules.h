#pragma once
// Règles des commandes qui lancent un calcul (-test, -train), sans dépendance à Windows.
// Le suivi est un automate alimenté par des observations périodiques : testable hors Windows.

#include <optional>
#include <string>
#include <vector>

namespace az::zorro {

// Délai maximal d'un calcul : « -test [secondes] ». Sans paramètre, le délai -timeout s'applique.
std::optional<std::wstring> ValidateRunTimeout(const std::vector<std::wstring>& args);
double RunTimeoutSeconds(const std::vector<std::wstring>& args, double defaultSeconds);

// Observation du bouton et de la fenêtre de messages à un instant donné.
struct RunObservation {
    double elapsed = 0;         // secondes depuis le clic
    bool buttonIdle = false;    // le bouton affiche son libellé de repos
    bool messagesChanged = false; // la fenêtre de messages a changé depuis le clic
    bool messagesMoved = false;   // elle a changé depuis l'observation précédente
    bool newDialog = false;     // un nouveau dialogue (#32770) de Zorro est apparu
};

enum class RunState {
    WaitingStart,   // clic envoyé, aucune réaction encore
    Running,        // calcul en cours
    Finished,       // bouton revenu au repos de façon stable
    NoReaction,     // aucune réaction dans le délai de démarrage
    TimedOut,       // calcul toujours en cours au bout du délai
    Dialog          // un dialogue s'est ouvert : intervention humaine requise
};

const wchar_t* ToString(RunState s);

class RunMonitor {
public:
    // Fin du calcul :
    //  - bouton vu occupé : bouton au repos sur stableIdlePolls observations de suite ;
    //  - bouton jamais vu occupé (calcul révélé par les seuls messages, ex. « Compiling… »
    //    avant le passage du bouton sur Stop) : bouton au repos ET messages inchangés depuis
    //    quietSeconds, pour ne pas prendre une compilation pour un calcul terminé.
    RunMonitor(double startTimeoutSeconds, double runTimeoutSeconds, int stableIdlePolls = 2, double quietSeconds = 3.0);

    // Intègre une observation et renvoie l'état. Les états finaux sont définitifs.
    RunState Feed(const RunObservation& o);
    RunState State() const { return state_; }
    bool SawBusyButton() const { return sawBusy_; }

private:
    double startTimeout_, runTimeout_;
    int stablePolls_;
    double quiet_;
    double lastMessageActivity_ = -1;
    int idleStreak_ = 0;
    bool sawBusy_ = false;
    RunState state_ = RunState::WaitingStart;
};

// Indice de la première ligne ajoutée pendant le calcul.
// countBefore et lastBefore : nombre de lignes et dernière ligne avant le clic.
// lineNow : ligne d'indice countBefore-1 relue après le calcul (si countAfter >= countBefore).
// Si la liste a été vidée ou a défilé (la ligne ne correspond plus), toute la liste est
// considérée comme nouvelle (0).
int NewLinesStart(int countBefore, const std::optional<std::wstring>& lastBefore, int countAfter,
                  const std::optional<std::wstring>& lineNow);

enum class MessageKind { Info, Warning, Error, ToleratedError };

// Code à trois chiffres d'une ligne « Error 047: ... » (« 047 »), ou std::nullopt.
std::optional<std::wstring> ZorroErrorCode(const std::wstring& line);

// Les messages d'erreur de Zorro commencent par « Error » (ex. « Error 047: ... »),
// les avertissements par « Warning ». Une erreur dont le code figure dans tolerated
// (clé ErreursTolerees du .ini, codes sur trois chiffres) est ToleratedError : signalée
// sans faire échouer la commande. Une erreur sans code n'est jamais tolérée.
MessageKind ClassifyMessage(const std::wstring& line, const std::vector<std::wstring>& tolerated = {});

} // namespace az::zorro
