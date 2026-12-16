#pragma once
// Lecture des contrôles Windows standards d'un autre processus.
//
// Tous les messages passent par SendMessageTimeout : une fenêtre Zorro occupée
// ou figée ne peut pas bloquer l'automate.
// Les messages WM_GETTEXT, CB_GETLBTEXT, LB_GETTEXT... sont transférés entre
// processus par Windows pour les contrôles standards.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace az::win {

constexpr unsigned kDefaultMessageTimeoutMs = 2000;

struct MessageResult {
    bool ok = false;
    std::intptr_t value = 0;
    unsigned long error = 0;    // GetLastError() en cas d'échec (0 = délai dépassé)
};

MessageResult SendMessageSafe(std::uintptr_t hwnd, unsigned msg, std::uintptr_t wParam, std::intptr_t lParam,
                              unsigned timeoutMs = kDefaultMessageTimeoutMs);

std::wstring DescribeFailure(const MessageResult& r);

// Texte d'un contrôle (WM_GETTEXTLENGTH + WM_GETTEXT).
// NE PAS appeler sur un champ d'identification : le contenu transiterait en mémoire.
std::optional<std::wstring> ReadControlText(std::uintptr_t hwnd, std::wstring* error = nullptr);

struct ComboState {
    int count = 0;
    int selected = -1;
    std::wstring selectedText;
    std::vector<std::wstring> items;
    bool truncated = false;
    std::wstring error;
};
ComboState ReadCombo(std::uintptr_t hwnd, int maxItems);

struct TrackBarState {
    bool ok = false;
    long minimum = 0, maximum = 0, position = 0;
    std::wstring error;
};
TrackBarState ReadTrackBar(std::uintptr_t hwnd);

struct ListBoxState {
    bool ok = false;
    int count = 0;
    std::wstring error;
};
ListBoxState ReadListBoxCount(std::uintptr_t hwnd); // nombre de lignes uniquement

struct ButtonState {
    bool ok = false;
    int check = 0; // BST_UNCHECKED / BST_CHECKED / BST_INDETERMINATE
};
ButtonState ReadButtonCheck(std::uintptr_t hwnd);

} // namespace az::win
