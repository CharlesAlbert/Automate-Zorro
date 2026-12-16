#include "ControlMap.h"
#include "../Engine/Text.h"

namespace az::zorro {

std::wstring RoleOf(int c)
{
    switch (c) {
    case id::Login: return L"Login";
    case id::Password: return L"Code secret";
    case id::Status: return L"Status";
    case id::Broker: return L"Broker";
    case id::Account: return L"Account";
    case id::Script: return L"Script";
    case id::Asset: return L"Asset";
    case id::Action: return L"Action";
    case id::PeriodSlider: return L"Period (curseur)";
    case id::PeriodEdit: return L"Period (valeur)";
    case id::Slider1Label: return L"Slider1 (libellé)";
    case id::Slider1: return L"Slider1 (curseur)";
    case id::Slider1Edit: return L"Slider1 (valeur)";
    case id::Slider2Label: return L"Slider2 (libellé)";
    case id::Slider2: return L"Slider2 (curseur)";
    case id::Slider2Edit: return L"Slider2 (valeur)";
    case id::Slider3Label: return L"Slider3 (libellé)";
    case id::Slider3: return L"Slider3 (curseur)";
    case id::Slider3Edit: return L"Slider3 (valeur)";
    case id::Help: return L"Bouton Help";
    case id::Edit: return L"Bouton Edit";
    case id::Test: return L"Bouton Test";
    case id::Train: return L"Bouton Train";
    case id::Trade: return L"Bouton Trade";
    case id::Result: return L"Bouton Result";
    case id::Messages: return L"Messages (ListBox)";
    default: return L"";
    }
}

TextPolicy TextPolicyFor(int c, const std::wstring& className, bool directChild)
{
    if (directChild && (c == id::Login || c == id::Password)) return TextPolicy::MaskCredential;

    std::wstring cls = ToLower(className);
    if (cls == L"listbox") return TextPolicy::CountOnly;
    if (cls == L"edit" || StartsWith(cls, L"richedit")) {
        if (!directChild) return TextPolicy::MaskByDefault;
        switch (c) {
        case id::PeriodEdit:
        case id::Slider1Edit:
        case id::Slider2Edit:
        case id::Slider3Edit:
            return TextPolicy::Read; // valeurs numériques des curseurs
        default:
            return TextPolicy::MaskByDefault;
        }
    }
    return TextPolicy::Read;
}

const wchar_t* ToString(TextPolicy p)
{
    switch (p) {
    case TextPolicy::Read: return L"lu";
    case TextPolicy::MaskCredential: return L"masqué (identifiant de connexion)";
    case TextPolicy::MaskByDefault: return L"masqué (saisie hors liste blanche)";
    case TextPolicy::CountOnly: return L"non lu (nombre de lignes uniquement)";
    }
    return L"?";
}

} // namespace az::zorro
