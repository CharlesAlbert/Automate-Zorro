#include "TradeRules.h"
#include "RunRules.h"
#include "../Engine/Text.h"

#include <algorithm>

namespace az::zorro {

namespace {

std::optional<std::wstring> ValidateSeconds(const std::wstring& text)
{
    auto v = ParseDouble(Trim(text));
    if (!v || !(*v > 0) || *v > kMaxTradeSeconds)
        return L"'" + text + L"' : délai en secondes attendu (supérieur à 0, au plus 3600).";
    return std::nullopt;
}

std::wstring Shown(const std::wstring& s)
{
    return Trim(s).empty() ? std::wstring(L"<vide>") : L"« " + Trim(s) + L" »";
}

} // namespace

std::optional<std::wstring> ValidateTradeArgs(const std::vector<std::wstring>& args)
{
    if (args.size() < 2 || args.size() > 3) return L"script et broker attendus, puis un délai facultatif.";
    if (Trim(args[0]).empty()) return std::wstring(L"nom du script attendu.");
    if (Trim(args[1]).empty()) return std::wstring(L"nom du broker attendu.");
    if (Trim(args[0]).front() == L'[') return L"« " + Trim(args[0]) + L" » n'est pas un nom de script.";
    if (args.size() == 3) return ValidateSeconds(args[2]);
    return std::nullopt;
}

std::optional<std::wstring> ValidateStopArgs(const std::vector<std::wstring>& args)
{
    if (args.empty() || args.size() > 2) return L"garder ou fermer attendu, puis un délai facultatif.";
    const auto mode = ParseStopMode(args[0]);
    if (!mode)
        return L"'" + args[0] + L"' : garder (positions laissées ouvertes) attendu ; aucune valeur par défaut.";
    // Décision du 17/12/2026 : avec Zorro 3.11, Stop ne propose pas de fermer les trades (observé avec un
    // trade fantôme). Tant qu'un moyen fiable n'est pas établi, « fermer » est refusé plutôt que de laisser
    // croire les positions fermées.
    if (*mode == StopMode::Close)
        return std::wstring(L"fermeture des positions non disponible avec Zorro 3.11 : utiliser -stop garder, "
                            L"puis fermer les positions dans Zorro ou chez le broker.");
    if (args.size() == 2) return ValidateSeconds(args[1]);
    return std::nullopt;
}

double OptionalSeconds(const std::vector<std::wstring>& args, size_t index, double defaultSeconds)
{
    if (index < args.size())
        if (auto v = ParseDouble(Trim(args[index]))) return *v;
    return defaultSeconds;
}

std::optional<std::wstring> DoubleKeyRefusal(const std::wstring& expectedScript, const std::wstring& expectedBroker,
                                             const std::wstring& displayedScript, const std::wstring& displayedBroker)
{
    if (Trim(displayedScript).empty()) return std::wstring(L"script affiché par Zorro vide ou illisible.");
    if (Trim(displayedBroker).empty()) return std::wstring(L"broker affiché par Zorro vide ou illisible.");
    if (Trim(expectedScript).empty() || Trim(expectedBroker).empty())
        return std::wstring(L"script et broker attendus sur la ligne de commande.");
    if (!IEquals(Trim(expectedScript), Trim(displayedScript)))
        return L"Zorro affiche le script " + Shown(displayedScript) + L", la commande attend " + Shown(expectedScript) + L".";
    if (!IEquals(Trim(expectedBroker), Trim(displayedBroker)))
        return L"Zorro affiche le broker " + Shown(displayedBroker) + L", la commande attend " + Shown(expectedBroker) + L".";
    return std::nullopt;
}

TradeRight TradeLimitFromSetting(const std::wstring& setting)
{
    if (Trim(setting).empty()) return TradeRight::Real;
    auto r = ParseTradeRight(Trim(setting));
    return r ? *r : TradeRight::None;
}

TradeCheck EvaluateTradeStart(const Configuration& config, const std::wstring& expectedScript,
                              const std::wstring& expectedBroker, const std::wstring& displayedScript,
                              const std::wstring& displayedBroker, const std::wstring& accountText, TradeRight limit)
{
    if (auto refusal = DoubleKeyRefusal(expectedScript, expectedBroker, displayedScript, displayedBroker))
        return { false, L"double clé : " + *refusal };
    if (!config.fileFound) return { false, L"aucun fichier de configuration : aucun droit de passer des ordres" };
    const AccountKind kind = AccountKindFromText(accountText);
    OrderDecision d = config.EvaluateOrder(Trim(displayedScript), Trim(displayedBroker), kind, limit);
    return { d.allowed, d.reason + L" (liste Account " + Shown(accountText) + L")" };
}

std::optional<StopMode> ParseStopMode(const std::wstring& text)
{
    const std::wstring t = ToLower(Trim(text));
    if (t == L"garder") return StopMode::Keep;
    if (t == L"fermer") return StopMode::Close;
    return std::nullopt;
}

const wchar_t* ToString(StopMode m)
{
    return m == StopMode::Keep ? L"garder" : L"fermer";
}

TradeCheck EvaluateStop(StopMode mode, const Configuration& config, const std::wstring& displayedScript,
                        const std::wstring& displayedBroker, const std::wstring& accountText, TradeRight limit)
{
    if (mode == StopMode::Keep) return { true, L"garder : aucun ordre envoyé, aucun droit requis" };
    if (Trim(displayedScript).empty()) return { false, L"fermer : script affiché par Zorro vide ou illisible" };
    if (Trim(displayedBroker).empty()) return { false, L"fermer : broker affiché par Zorro vide ou illisible" };
    if (!config.fileFound) return { false, L"fermer : aucun fichier de configuration, aucun droit de passer des ordres" };
    const AccountKind kind = AccountKindFromText(accountText);
    OrderDecision d = config.EvaluateOrder(Trim(displayedScript), Trim(displayedBroker), kind, limit);
    return { d.allowed, L"fermer : " + d.reason + L" (liste Account " + Shown(accountText) + L")" };
}

bool IsIdleLabel(const std::wstring& displayed, const std::wstring& idleLabel)
{
    std::wstring d = Trim(displayed);
    d.erase(std::remove(d.begin(), d.end(), L'&'), d.end());
    return IEquals(d, idleLabel);
}

ZorroActivity ClassifyActivity(const std::optional<std::wstring>& testLabel, const std::optional<std::wstring>& trainLabel,
                               const std::optional<std::wstring>& tradeLabel)
{
    if (!tradeLabel) return ZorroActivity::Unknown;
    if (!IsIdleLabel(*tradeLabel, L"Trade")) return ZorroActivity::TradeSession;
    if (!testLabel || !trainLabel) return ZorroActivity::Unknown;
    if (!IsIdleLabel(*testLabel, L"Test") || !IsIdleLabel(*trainLabel, L"Train")) return ZorroActivity::Calculation;
    return ZorroActivity::Idle;
}

const wchar_t* ToString(ZorroActivity a)
{
    switch (a) {
    case ZorroActivity::Idle: return L"repos";
    case ZorroActivity::Calculation: return L"calcul";
    case ZorroActivity::TradeSession: return L"trade";
    case ZorroActivity::Unknown: return L"inconnu";
    }
    return L"inconnu";
}

bool IsTradeStartLine(const std::wstring& line)
{
    return StartsWith(Trim(line), L"Trade:");
}

bool IsLogoutLine(const std::wstring& line)
{
    return StartsWith(ToLower(Trim(line)), L"logout");
}

bool IsBarLine(const std::wstring& line)
{
    const std::wstring t = Trim(line);
    if (t.size() < 3 || t[0] != L'[') return false;
    size_t i = 1;
    while (i < t.size() && t[i] >= L'0' && t[i] <= L'9') ++i;
    return i > 1 && i < t.size() && t[i] == L':';
}

std::vector<std::wstring> TradeLinesToShow(const std::vector<std::wstring>& lines, const std::vector<std::wstring>& tolerated)
{
    std::vector<std::wstring> shown;
    for (const auto& line : lines) {
        const MessageKind k = ClassifyMessage(line, tolerated);
        if (k == MessageKind::Error || k == MessageKind::ToleratedError || IsTradeStartLine(line)) shown.push_back(line);
    }
    return shown;
}

bool IsStopTradingDialog(const DialogContent& d)
{
    if (d.texts.size() != 1 || !IEquals(Trim(d.texts[0]), L"Stop trading?")) return false;
    if (d.buttonIds.size() != 2) return false;
    const bool yes = std::count(d.buttonIds.begin(), d.buttonIds.end(), kIdYes) == 1;
    const bool no = std::count(d.buttonIds.begin(), d.buttonIds.end(), kIdNo) == 1;
    return yes && no;
}

const wchar_t* ToString(TradeStartState s)
{
    switch (s) {
    case TradeStartState::WaitingStart: return L"en attente de démarrage";
    case TradeStartState::Running: return L"session en cours";
    case TradeStartState::Started: return L"session démarrée";
    case TradeStartState::EndedByItself: return L"session terminée d'elle-même";
    case TradeStartState::EndedWithoutStart: return L"session terminée sans démarrer";
    case TradeStartState::NotConfirmed: return L"démarrage non confirmé";
    case TradeStartState::Error: return L"erreur signalée par Zorro";
    case TradeStartState::Dialog: return L"dialogue ouvert";
    case TradeStartState::NoReaction: return L"aucune réaction";
    case TradeStartState::Unknown: return L"état inconnu";
    }
    return L"?";
}

bool IsFinal(TradeStartState s)
{
    return s != TradeStartState::WaitingStart && s != TradeStartState::Running;
}

bool IsSuccess(TradeStartState s)
{
    return s == TradeStartState::Started || s == TradeStartState::EndedByItself;
}

TradeStartMonitor::TradeStartMonitor(double startTimeoutSeconds, double followSeconds, int stableIdlePolls,
                                     double unreadableLimitSeconds)
    : startTimeout_(startTimeoutSeconds), follow_(followSeconds), stablePolls_(stableIdlePolls < 1 ? 1 : stableIdlePolls),
      unreadableLimit_(unreadableLimitSeconds)
{
}

TradeStartState TradeStartMonitor::Feed(const TradeObservation& o)
{
    if (IsFinal(state_)) return state_;
    if (o.newDialog) return state_ = TradeStartState::Dialog;
    if (o.errorSeen) return state_ = TradeStartState::Error;
    // Bouton illisible : jamais pris pour une fin ni pour un démarrage.
    if (o.buttonUnreadable) {
        if (unreadableSince_ < 0) unreadableSince_ = o.elapsed;
        if (o.elapsed - unreadableSince_ >= unreadableLimit_ || o.elapsed >= follow_) return state_ = TradeStartState::Unknown;
        return state_;
    }
    unreadableSince_ = -1;
    if (o.tradeButtonBusy) {
        sawBusy_ = true;
        idleStreak_ = 0;
    }
    if (!sawBusy_) {
        if (o.elapsed >= std::min(startTimeout_, follow_)) return state_ = TradeStartState::NoReaction;
        return state_ = TradeStartState::WaitingStart;
    }
    if (!o.tradeButtonBusy && ++idleStreak_ >= stablePolls_)
        return state_ = o.startLineSeen ? TradeStartState::EndedByItself : TradeStartState::EndedWithoutStart;
    if (o.elapsed >= follow_ && o.tradeButtonBusy)
        return state_ = o.startLineSeen ? TradeStartState::Started : TradeStartState::NotConfirmed;
    return state_ = TradeStartState::Running;
}

} // namespace az::zorro
