#pragma once
// Cartographie des contrôles de la fenêtre principale de Zorro64 et règles de confidentialité.
//
// Source : inspection UI Automation du 15/12/2026 (Zorro64 3.11). Ces identifiants
// doivent être revérifiés par -inspect à chaque version de Zorro ; les écritures ne sont
// permises que sur les versions de ValidatedZorroVersions() (WriteRules.cpp).

#include <string>

namespace az::zorro {

namespace id {
constexpr int Login = 1000;      // SENSIBLE : jamais lu
constexpr int Password = 1001;   // SENSIBLE : jamais lu
constexpr int Status = 1002;
constexpr int Broker = 1017;
constexpr int Account = 1003;
constexpr int Script = 1031;
constexpr int Asset = 1027;
constexpr int Action = 1023;
constexpr int PeriodSlider = 1053;
constexpr int PeriodEdit = 1054;
constexpr int Slider1Label = 1061, Slider1 = 1041, Slider1Edit = 1044;
constexpr int Slider2Label = 1063, Slider2 = 1043, Slider2Edit = 1048;
constexpr int Slider3Label = 1064, Slider3 = 1050, Slider3Edit = 1051;
constexpr int Help = 1018;
constexpr int Edit = 1065;
constexpr int Test = 1016;
constexpr int Train = 1019;
constexpr int Trade = 1062;
constexpr int Result = 1015;
constexpr int Unknown1025 = 1025; // Edit en lecture seule (ES_READONLY), masqué par défaut
constexpr int Messages = 1028;   // ListBox : contenu lu seulement par -test/-train (lignes ajoutées)
constexpr int Image1007 = 1007;  // Static SS_BITMAP à droite de Status (voyant probable), sans texte
constexpr int Image1026 = 1026;  // Static SS_BITMAP au-dessus de 1025 (barre probable), sans texte
} // namespace id

// Inventaire du 16/12/2026 (Zorro64 3.11, VM du demandeur) : points d'attention pour les actions.
//  - Account (1003) contient « Demo » et « Real » : source du type de compte (AccountKindFromText).
//  - Action (1023) : sélectionner un élément LANCE la commande (History, Download, Compile to Exe,
//    Launch TWS...). Ne jamais la modifier sans commande dédiée et protégée.
//  - Script (1031) : les entrées « [Change Folder] » et « [New Script] » ouvrent des dialogues ;
//    -select les refuse (IsSpecialComboItem).
//  - Period (1053) : curseur 1..19, la position 11 affiche 60 : échelle de valeurs prédéfinies.
//  - Test (1016) affiche « Stop » pendant un calcul (constat du 16/12/2026) : base de NotIdle
//    et du suivi de -test/-train (libellé hors repos = Zorro occupé).

// Rôle connu d'un contrôle enfant direct de la fenêtre principale, ou chaîne vide.
std::wstring RoleOf(int controlId);

enum class TextPolicy {
    Read,             // texte lu et exporté
    MaskCredential,   // champ d'identification : aucun message de lecture n'est envoyé
    MaskByDefault,    // zone de saisie hors liste blanche : non lue par précaution
    CountOnly         // liste : seul le nombre de lignes est lu
};

// Politique de lecture du texte d'un contrôle.
// Masquage par défaut des zones de saisie, liste blanche explicite pour les valeurs non sensibles.
// directChild : contrôle enfant direct de la fenêtre principale. Les IDs 1000/1001 ne
// désignent Login et code secret qu'à ce niveau ; ailleurs, 1001 est notamment l'ID système
// de la zone d'édition interne des ComboBox modifiables (masquée par défaut comme toute saisie).
TextPolicy TextPolicyFor(int controlId, const std::wstring& className, bool directChild);

const wchar_t* ToString(TextPolicy p);

} // namespace az::zorro
