#pragma once
// Analyse de la ligne de commande d'AutomateZorro.
//
// La ligne brute est obtenue par GetCommandLineW() : aucun découpage préalable
// (argv, PowerShell...) ne vient altérer l'ordre, les virgules ou les guillemets.
// La grammaire est décrite dans docs/Syntaxe.md.

#include <string>
#include <vector>
#include <optional>

namespace az {

struct ParsedCommand {
    std::wstring name;               // nom normalisé en minuscules, sans le tiret initial
    std::wstring spelledName;        // nom tel que saisi (avec tiret), pour les messages
    std::vector<std::wstring> args;  // paramètres, guillemets retirés
    size_t index = 0;                // rang de la commande dans la séquence (à partir de 1)
    size_t offset = 0;               // position (0-based) du tiret dans le texte analysé
    size_t argsBegin = 0;            // étendue [argsBegin, argsEnd) de la zone des paramètres
    size_t argsEnd = 0;
};

struct ParseError {
    size_t offset = 0;               // position (0-based) de l'erreur dans le texte analysé
    std::wstring message;
    // Commande en cours d'analyse au moment de l'erreur (vide si l'erreur précède toute commande).
    std::wstring commandName;        // normalisé en minuscules
    size_t commandOffset = 0;
};

struct ParseResult {
    std::vector<ParsedCommand> commands;
    std::optional<ParseError> error;
    bool ok() const { return !error.has_value(); }
};

// Retire le nom du programme d'une ligne de commande Windows brute
// (règles de argv[0] : guillemets ou premier blanc), ainsi que les blancs qui suivent.
// Hypothèse : la ligne commence par le nom du programme, ce que font cmd.exe,
// PowerShell, CreateProcess avec lpApplicationName nul et l'Explorateur. Un lanceur
// qui passerait une ligne sans nom de programme ferait perdre la première commande.
std::wstring StripProgramName(const std::wstring& rawCommandLine);

// Analyse une séquence "-cmd p1, p2 -cmd2 ...".
ParseResult ParseCommandSequence(const std::wstring& text);

// Plage de texte à masquer dans les messages (paramètres sensibles).
struct MaskRange { size_t begin = 0, end = 0; };

// Construit un rappel visuel de la position d'une erreur :
//   -select "abc -wait
//           ^
// Les plages masks sont remplacées par <masqué> ; rien n'est affiché au-delà de limit
// (texte non analysé, potentiellement sensible).
std::wstring FormatErrorPointer(const std::wstring& text, size_t offset,
                                const std::vector<MaskRange>& masks = {},
                                size_t limit = std::wstring::npos);

} // namespace az
