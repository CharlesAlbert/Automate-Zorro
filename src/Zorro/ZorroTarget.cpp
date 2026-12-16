#include "ZorroTarget.h"
#include "../Engine/Text.h"
#include "../WinApi/System.h"
#include "../WinApi/WinInclude.h"

#include <algorithm>

namespace az::zorro {

std::optional<Target> FindTarget(const Context& ctx, std::wstring& error)
{
    const std::wstring processName = ctx.Setting(L"process", L"Zorro64");
    const std::wstring pidText = ctx.Setting(L"pid");

    auto processes = win::FindProcesses(processName);
    // Seule la session interactive courante est pilotable : ignorer les autres sessions (RDP...).
    const auto mySession = win::SessionOf(GetCurrentProcessId());
    // Un processus dont la session n'a pas pu être lue est conservé : la suite (fenêtre visible
    // dans cette session) tranchera, sans le compter à tort parmi les autres sessions.
    size_t otherSessions = 0;
    if (mySession) {
        processes.erase(std::remove_if(processes.begin(), processes.end(),
                                       [&](const win::ProcessInfo& p) {
                                           auto s = win::SessionOf(p.pid);
                                           bool other = s && *s != *mySession;
                                           if (other) ++otherSessions;
                                           return other;
                                       }),
                        processes.end());
    }
    if (!pidText.empty()) {
        unsigned long wanted = static_cast<unsigned long>(ParseInt(pidText).value_or(0));
        processes.erase(std::remove_if(processes.begin(), processes.end(),
                                       [wanted](const win::ProcessInfo& p) { return p.pid != wanted; }),
                        processes.end());
        if (processes.empty()) {
            error = L"Aucun processus '" + processName + L"' avec le PID " + pidText + L" dans cette session Windows.";
            return std::nullopt;
        }
    }
    if (processes.empty()) {
        error = L"Aucun processus '" + processName + L"' n'est en cours d'exécution dans cette session. "
                L"Démarrer Zorro, ou préciser le nom avec -process.";
        if (otherSessions)
            error += L" (" + std::to_wstring(otherSessions) + L" instance(s) dans d'autres sessions Windows, non pilotables d'ici.)";
        return std::nullopt;
    }
    if (processes.size() > 1) {
        error = L"Plusieurs instances de '" + processName + L"' sont ouvertes ; préciser laquelle avec -pid :";
        for (const auto& p : processes) {
            std::wstring title;
            for (const auto& w : win::TopLevelWindows({ p.pid }))
                if (w.visible && !w.title.empty()) { title = w.title; break; }
            error += L"\n    PID " + std::to_wstring(p.pid) + L"  " + title;
        }
        return std::nullopt;
    }

    Target t;
    t.processName = processName;
    t.pid = processes.front().pid;
    auto windows = win::TopLevelWindows({ t.pid });

    // Choix de la fenêtre principale : visible, de préférence une boîte de dialogue (#32770)
    // dont le titre commence par "Zorro", puis la plus grande.
    auto score = [](const win::WindowInfo& w) {
        int s = 0;
        if (StartsWith(ToLower(w.title), L"zorro")) s += 2;
        if (w.className == L"#32770") s += 1;
        return s;
    };
    const win::WindowInfo* best = nullptr;
    for (const auto& w : windows) {
        if (!w.visible) continue;
        if (!best || score(w) > score(*best) ||
            (score(w) == score(*best) && w.rect.width * w.rect.height > best->rect.width * best->rect.height))
            best = &w;
    }
    if (!best) {
        error = L"Le processus '" + processName + L"' (PID " + std::to_wstring(t.pid) +
                L") n'a aucune fenêtre visible. Zorro est-il dans la même session interactive, non minimisé dans la zone de notification ?";
        return std::nullopt;
    }
    t.mainWindow = *best;
    for (const auto& w : windows)
        if (w.handle != best->handle) t.otherWindows.push_back(w);
    return t;
}

} // namespace az::zorro
