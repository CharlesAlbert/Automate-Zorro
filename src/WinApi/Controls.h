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

// ---------------------------------------------------------------------------
// Écriture (contrôles réversibles uniquement : listes de choix et curseurs).
// Ces fonctions n'envoient aucun clic : elles reproduisent les messages qu'une
// sélection à la souris produit, puis l'appelant relit l'état pour vérifier.

// CB_SETCURSEL. Ne notifie pas la fenêtre parente.
MessageResult SetComboSelection(std::uintptr_t combo, int index);

// Notifie la fenêtre parente d'un changement de sélection : WM_COMMAND CBN_SELCHANGE seul
// (CBN_SELENDOK n'est pas envoyé, pour éviter un double traitement par Zorro).
MessageResult NotifyComboSelection(std::uintptr_t parent, int controlId, std::uintptr_t combo, unsigned timeoutMs);

// TBM_SETPOS (avec redessin). Ne notifie pas la fenêtre parente.
MessageResult SetTrackBarPosition(std::uintptr_t trackBar, long position);

// Notifie la fenêtre parente comme un déplacement à la souris :
// WM_HSCROLL (ou WM_VSCROLL si vertical) TB_THUMBPOSITION puis TB_ENDTRACK.
MessageResult NotifyTrackBarPosition(std::uintptr_t parent, std::uintptr_t trackBar, long position, bool vertical,
                                     unsigned timeoutMs);

// ---------------------------------------------------------------------------
// Lancement d'un calcul (Test, Train) et lecture de la fenêtre de messages.

// PostMessageW : ne bloque pas, même si Zorro calcule dans le traitement du message.
MessageResult PostMessageSafe(std::uintptr_t hwnd, unsigned msg, std::uintptr_t wParam, std::intptr_t lParam);

// Clic sur un bouton : WM_COMMAND BN_CLICKED posté à la fenêtre parente.
// L'appelant vérifie avant que le bouton est visible et actif (le message ne le vérifie pas).
MessageResult PostButtonClick(std::uintptr_t parent, int controlId, std::uintptr_t button);

struct ListBoxLines {
    bool ok = false;
    int count = 0;                    // nombre total de lignes
    std::vector<std::wstring> lines;  // lignes lues, à partir de l'indice demandé
    bool truncated = false;
    std::wstring error;
};

// Lit les lignes [from, from+maxLines) d'une ListBox standard (LB_GETTEXT).
// style : style de la fenêtre ; une liste dessinée par son propriétaire sans LBS_HASSTRINGS
// n'a pas de texte lisible et donne une erreur.
ListBoxLines ReadListBoxLines(std::uintptr_t hwnd, unsigned long style, int from, int maxLines);

// Une seule ligne (std::nullopt si illisible ou hors limites).
std::optional<std::wstring> ReadListBoxLine(std::uintptr_t hwnd, int index);

// Style TBS_VERT.
bool IsVerticalTrackBar(unsigned long style);

} // namespace az::win
