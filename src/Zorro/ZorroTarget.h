#pragma once
// Localisation de la fenêtre principale de Zorro, redétectée à chaque appel.

#include "../Engine/Context.h"
#include "../WinApi/WindowDiscovery.h"

#include <optional>
#include <string>
#include <vector>

namespace az::zorro {

struct Target {
    std::wstring processName;
    unsigned long pid = 0;
    win::WindowInfo mainWindow;
    std::vector<win::WindowInfo> otherWindows; // autres fenêtres de premier niveau du processus
};

// Utilise les réglages "process" (défaut Zorro64) et "pid" du contexte.
// En cas d'échec, renvoie std::nullopt et un message détaillé dans error.
std::optional<Target> FindTarget(const Context& ctx, std::wstring& error);

} // namespace az::zorro
