#include "RunRules.h"
#include "../Engine/Text.h"

namespace az::zorro {

namespace {
constexpr double kMaxRunSeconds = 86400.0; // une journée
}

std::optional<std::wstring> ValidateRunTimeout(const std::vector<std::wstring>& args)
{
    if (args.empty()) return std::nullopt;
    auto v = ParseDouble(Trim(args[0]));
    if (!v || !(*v > 0) || *v > kMaxRunSeconds)
        return L"'" + args[0] + L"' : délai en secondes attendu (supérieur à 0, au plus 86400).";
    return std::nullopt;
}

double RunTimeoutSeconds(const std::vector<std::wstring>& args, double defaultSeconds)
{
    if (!args.empty())
        if (auto v = ParseDouble(Trim(args[0]))) return *v;
    return defaultSeconds;
}

const wchar_t* ToString(RunState s)
{
    switch (s) {
    case RunState::WaitingStart: return L"en attente de démarrage";
    case RunState::Running: return L"en cours";
    case RunState::Finished: return L"terminé";
    case RunState::NoReaction: return L"aucune réaction";
    case RunState::TimedOut: return L"délai dépassé";
    case RunState::Dialog: return L"dialogue ouvert";
    }
    return L"?";
}

RunMonitor::RunMonitor(double startTimeoutSeconds, double runTimeoutSeconds, int stableIdlePolls, double quietSeconds)
    : startTimeout_(startTimeoutSeconds), runTimeout_(runTimeoutSeconds), stablePolls_(stableIdlePolls < 1 ? 1 : stableIdlePolls),
      quiet_(quietSeconds)
{
}

RunState RunMonitor::Feed(const RunObservation& o)
{
    if (state_ == RunState::Finished || state_ == RunState::NoReaction || state_ == RunState::TimedOut ||
        state_ == RunState::Dialog)
        return state_;
    if (o.newDialog) return state_ = RunState::Dialog;
    if (!o.buttonIdle) sawBusy_ = true;
    if (o.messagesMoved || (o.messagesChanged && lastMessageActivity_ < 0)) lastMessageActivity_ = o.elapsed;
    const bool started = sawBusy_ || o.messagesChanged;

    if (!started) {
        if (o.elapsed >= startTimeout_) return state_ = RunState::NoReaction;
        return state_ = RunState::WaitingStart;
    }
    idleStreak_ = o.buttonIdle ? idleStreak_ + 1 : 0;
    const bool quiet = lastMessageActivity_ >= 0 && o.elapsed - lastMessageActivity_ >= quiet_;
    if (sawBusy_ ? idleStreak_ >= stablePolls_ : (o.buttonIdle && quiet)) return state_ = RunState::Finished;
    if (o.elapsed >= runTimeout_) return state_ = RunState::TimedOut;
    return state_ = RunState::Running;
}

int NewLinesStart(int countBefore, const std::optional<std::wstring>& lastBefore, int countAfter,
                  const std::optional<std::wstring>& lineNow)
{
    if (countBefore <= 0) return 0;
    if (countAfter < countBefore) return 0;               // liste vidée
    if (!lastBefore || !lineNow || *lastBefore != *lineNow) return 0; // liste vidée puis remplie, ou défilement
    return countBefore;
}

std::optional<std::wstring> ZorroErrorCode(const std::wstring& line)
{
    const std::wstring t = ToLower(Trim(line));
    if (!StartsWith(t, L"error")) return std::nullopt;
    size_t i = 5;
    while (i < t.size() && t[i] == L' ') ++i;
    size_t j = i;
    while (j < t.size() && t[j] >= L'0' && t[j] <= L'9') ++j;
    if (j == i || j - i > 3) return std::nullopt;
    if (j < t.size() && t[j] != L':' && t[j] != L' ') return std::nullopt;
    std::wstring code = t.substr(i, j - i);
    return std::wstring(3 - code.size(), L'0') + code;
}

MessageKind ClassifyMessage(const std::wstring& line, const std::vector<std::wstring>& tolerated)
{
    const std::wstring t = ToLower(Trim(line));
    if (StartsWith(t, L"error")) {
        if (auto code = ZorroErrorCode(line))
            for (const auto& c : tolerated)
                if (c == *code) return MessageKind::ToleratedError;
        return MessageKind::Error;
    }
    if (StartsWith(t, L"warning")) return MessageKind::Warning;
    return MessageKind::Info;
}

} // namespace az::zorro
