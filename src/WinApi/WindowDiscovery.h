#pragma once
// Découverte des processus et fenêtres. Aucun PID ni HWND n'est mémorisé
// d'une exécution à l'autre : tout est redétecté à chaque recherche.

#include <cstdint>
#include <string>
#include <vector>

namespace az::win {

struct Rect { long x = 0, y = 0, width = 0, height = 0; };

struct ProcessInfo {
    unsigned long pid = 0;
    std::wstring exeName;
};

struct WindowInfo {
    std::uintptr_t handle = 0;      // HWND (valeur de cette exécution uniquement)
    std::uintptr_t parent = 0;      // HWND parent (GetParent), 0 pour une fenêtre de premier niveau
    unsigned long pid = 0;
    int controlId = 0;              // GetDlgCtrlID (contrôles enfants)
    int depth = 0;                  // profondeur sous la fenêtre racine (1 = enfant direct)
    std::wstring className;
    std::wstring title;             // titre des fenêtres de premier niveau (GetWindowText, sans message)
    bool visible = false;
    bool enabled = false;
    unsigned long style = 0;
    unsigned long exStyle = 0;
    Rect rect;
};

// Processus dont le nom d'exécutable vaut name ou name.exe (insensible à la casse).
std::vector<ProcessInfo> FindProcesses(const std::wstring& name);

// Fenêtres de premier niveau des processus indiqués (visibles ou non).
std::vector<WindowInfo> TopLevelWindows(const std::vector<unsigned long>& pids);

// Tous les descendants d'une fenêtre, dans l'ordre d'énumération Windows.
std::vector<WindowInfo> ChildWindows(std::uintptr_t root);

// Informations sur une fenêtre donnée.
WindowInfo DescribeWindow(std::uintptr_t handle);

bool IsWindowAlive(std::uintptr_t handle);

std::wstring HandleText(std::uintptr_t handle); // "0x1A2B3C"

} // namespace az::win
