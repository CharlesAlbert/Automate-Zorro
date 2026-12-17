#pragma once
// Règles de -trade et -stop, sans dépendance à Windows (testées hors Windows).
// Spécification : docs/Trade.md. Principe : refuser au moindre doute.

#include "../Engine/Config.h"

#include <optional>
#include <string>
#include <vector>

namespace az::zorro {

constexpr double kDefaultTradeFollowSeconds = 60.0;
constexpr double kDefaultStopSeconds = 60.0;
constexpr double kMaxTradeSeconds = 3600.0;

// « -trade <script>, <broker> [, secondes] ».
std::optional<std::wstring> ValidateTradeArgs(const std::vector<std::wstring>& args);
// « -stop garder|fermer [, secondes] ».
std::optional<std::wstring> ValidateStopArgs(const std::vector<std::wstring>& args);
// Délai facultatif en position index ; défaut sinon.
double OptionalSeconds(const std::vector<std::wstring>& args, size_t index, double defaultSeconds);

// Double clé (décision 2) : le script et le broker affichés par Zorro doivent être exactement ceux
// de la ligne de commande (espaces de bord ignorés, majuscules indifférentes, sans
// correspondance partielle ni joker). Vide ou illisible : refus. nullopt : correspondance.
std::optional<std::wstring> DoubleKeyRefusal(const std::wstring& expectedScript, const std::wstring& expectedBroker,
                                             const std::wstring& displayedScript, const std::wstring& displayedBroker);

// Restriction -trade-limit lue dans les réglages ; absente : Real (aucune restriction) ;
// valeur illisible : Non (au moindre doute).
TradeRight TradeLimitFromSetting(const std::wstring& setting);

struct TradeCheck {
    bool allowed = false;
    std::wstring reason;   // lisible, pour le journal (jamais de login ni de code secret)
};

// Décision juste avant le clic sur Trade : double clé, puis droit [Trade] sur le script et le
// broker affichés, confronté au type de compte lu dans la liste Account.
TradeCheck EvaluateTradeStart(const Configuration& config, const std::wstring& expectedScript,
                              const std::wstring& expectedBroker, const std::wstring& displayedScript,
                              const std::wstring& displayedBroker, const std::wstring& accountText, TradeRight limit);

enum class StopMode { Keep, Close };
std::optional<StopMode> ParseStopMode(const std::wstring& text); // « garder » / « fermer »
const wchar_t* ToString(StopMode m);

// Droit de -stop (décision A) : garder est toujours permis ; fermer peut envoyer des ordres réels
// (annulation d'un ordre en attente, vente au marché d'une position exécutée) et exige le droit
// Trade=Real sur le script et le broker relus, quel que soit le compte affiché.
TradeCheck EvaluateStop(StopMode mode, const Configuration& config, const std::wstring& displayedScript,
                        const std::wstring& displayedBroker, const std::wstring& accountText, TradeRight limit);

// Activité de Zorro d'après les libellés des boutons Test, Train et Trade (nullopt : illisible).
// Une session Trade est reconnue par le bouton Trade SEUL : le bouton Test affiche aussi
// « Stop » pendant un calcul.
enum class ZorroActivity { Idle, Calculation, TradeSession, Unknown };
ZorroActivity ClassifyActivity(const std::optional<std::wstring>& testLabel, const std::optional<std::wstring>& trainLabel,
                               const std::optional<std::wstring>& tradeLabel);
const wchar_t* ToString(ZorroActivity a);

// Le libellé d'un bouton est-il celui du repos (« &Trade » compris) ?
bool IsIdleLabel(const std::wstring& displayed, const std::wstring& idleLabel);

// Messages de Zorro pendant -trade et -stop (décision B) : seul leur nombre est journalisé, plus
// les lignes d'erreur et la ligne « Trade: » de démarrage.
bool IsTradeStartLine(const std::wstring& line);   // « Trade: <script> <actif> <date> »
bool IsLogoutLine(const std::wstring& line);       // « Logout.. ok »
// Ligne de barre traitée : « [1: Thu 26-12-17 01:29] (49.70) ». Zorro attend la première barre
// avant d'exécuter le script : constat VM du 17/12/2026, 1 à 2 minutes avec BarPeriod = 1, marché
// fermé (la nuit) ; durée variable selon BarPeriod et l'ouverture du marché.
bool IsBarLine(const std::wstring& line);
std::vector<std::wstring> TradeLinesToShow(const std::vector<std::wstring>& lines,
                                           const std::vector<std::wstring>& tolerated);

// Dialogues « Stop trading? » et « Close open trades? » de Zorro (boutons IDYES et IDNO) : reconnus par
// le texte de leur message et leurs deux boutons, jamais par leurs libellés (langue de Windows). Titre
// non vérifié (seuls les dialogues du processus Zorro sont examinés). Tout écart : non reconnu.
constexpr int kIdYes = 6;
constexpr int kIdNo = 7;
struct DialogContent {
    std::wstring title;
    std::vector<std::wstring> texts;   // textes non vides des contrôles Static
    std::vector<int> buttonIds;        // identifiants des boutons
};
bool IsStopTradingDialog(const DialogContent& d);
// Dialogue « Close open trades? » (Oui/Non), posé par Zorro au Stop quand il a des trades réels
// (observé à l'étape 2b avec un ordre en attente ; pas posé pour un trade fantôme seul).
bool IsCloseTradesDialog(const DialogContent& d);

// Suivi du démarrage d'une session Trade, alimenté par des observations périodiques.
struct TradeObservation {
    double elapsed = 0;            // secondes depuis le clic
    bool tradeButtonBusy = false;  // le bouton Trade n'affiche plus « Trade »
    bool newDialog = false;        // un nouveau dialogue (#32770) de Zorro
    bool startLineSeen = false;    // une ligne « Trade: » est apparue depuis le clic
    bool errorSeen = false;        // une ligne d'erreur non tolérée est apparue depuis le clic
    bool buttonUnreadable = false; // libellé du bouton Trade illisible à ce relevé
};

enum class TradeStartState {
    WaitingStart,        // clic envoyé, bouton encore au repos
    Running,             // session en cours, suivi pas encore terminé
    Started,             // fin du suivi : session en cours, ligne « Trade: » vue -> succès
    EndedByItself,       // session terminée d'elle-même après la ligne « Trade: » -> succès
    EndedWithoutStart,   // session terminée sans ligne « Trade: » (script arrêté) -> échec
    NotConfirmed,        // fin du suivi : bouton occupé mais aucune ligne « Trade: » -> échec
    Error,               // ligne d'erreur de Zorro -> échec, rien n'est arrêté
    Dialog,              // dialogue ouvert -> échec, laissé à l'humain
    NoReaction,          // bouton jamais passé hors repos dans le délai de démarrage -> échec
    Unknown              // bouton Trade illisible trop longtemps -> échec, rien n'est arrêté
};
const wchar_t* ToString(TradeStartState s);
bool IsFinal(TradeStartState s);
bool IsSuccess(TradeStartState s);

class TradeStartMonitor {
public:
    // Bouton illisible (Zorro qui ne répond pas, ex. pendant la connexion au broker) : jamais pris
    // pour une fin ni un démarrage ; illisible sans interruption pendant unreadableLimitSeconds, ou
    // encore illisible à la fin du suivi : Unknown.
    TradeStartMonitor(double startTimeoutSeconds, double followSeconds, int stableIdlePolls = 2,
                      double unreadableLimitSeconds = 20.0);
    TradeStartState Feed(const TradeObservation& o);
    TradeStartState State() const { return state_; }

private:
    double startTimeout_, follow_;
    int stablePolls_;
    int idleStreak_ = 0;
    double unreadableLimit_;
    double unreadableSince_ = -1;
    bool sawBusy_ = false;
    TradeStartState state_ = TradeStartState::WaitingStart;
};

} // namespace az::zorro
