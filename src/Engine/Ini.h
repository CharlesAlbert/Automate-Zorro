#pragma once
// Analyseur de fichiers .ini, UTF-8, sans dépendance à GetPrivateProfileString.
//
// Règles (strictes : au moindre doute, une erreur est signalée) :
//  - encodage UTF-8, BOM facultatif ; un octet invalide est une erreur ;
//  - lignes vides et commentaires (premier caractère non blanc ';' ou '#') ignorés ;
//  - [Section] : nom non vide ; une même section peut apparaître plusieurs fois ;
//  - Clé=Valeur : clé non vide, blancs autour de la clé et de la valeur retirés ;
//    ';' et '#' dans une valeur font partie de la valeur (pas de commentaire en fin de ligne) ;
//  - une clé avant toute section, ou répétée dans la même section, est une erreur ;
//  - toute autre forme de ligne est une erreur.

#include <string>
#include <vector>

namespace az {

struct IniEntry {
    std::wstring key;
    std::wstring value;
    int line = 0;
};

struct IniSection {
    std::wstring name;
    int line = 0;
    std::vector<IniEntry> entries;
};

struct IniError {
    int line = 0;          // 0 : erreur portant sur tout le fichier
    std::wstring message;
};

struct IniDocument {
    std::vector<IniSection> sections;
    std::vector<IniError> errors;
    bool ok() const { return errors.empty(); }
};

IniDocument ParseIni(const std::string& utf8Bytes);

} // namespace az
