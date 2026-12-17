#pragma once
// Règles des commandes qui modifient l'interface de Zorro, sans dépendance à Windows
// (testées hors Windows). Le principe : refuser au moindre doute.

#include <optional>
#include <string>
#include <vector>

namespace az::zorro {

// Entrée spéciale d'une liste (« [Change Folder] », « [New Script] »...) : elle ouvre un
// dialogue ou lance une commande au lieu de choisir une valeur. Jamais sélectionnée.
bool IsSpecialComboItem(const std::wstring& item);

struct ItemMatch {
    int index = -1;        // indice dans la liste, ou -1 en cas d'erreur
    std::wstring error;    // message à afficher si index < 0
};

// Cherche wanted dans items : comparaison exacte, insensible à la casse, espaces de bord ignorés.
// Échoue si le nom est absent (avec suggestion proche), ambigu ou désigne une entrée spéciale.
// what : nom de la liste pour les messages (« script », « actif »).
ItemMatch MatchComboItem(const std::vector<std::wstring>& items, const std::wstring& wanted, const std::wstring& what);

// Validation préalable du nom passé à -select / -asset.
std::optional<std::wstring> ValidateItemName(const std::wstring& name, const std::wstring& what);

struct SliderRequest {
    int number = 0;        // 1, 2 ou 3
    long position = 0;     // position du curseur, en unités du TrackBar
};

// Analyse « -slider <n>, <position> ». Renvoie std::nullopt et un message en cas d'erreur.
// La position doit tenir sur 16 bits signés (TB_THUMBPOSITION la transmet sur 16 bits).
std::optional<SliderRequest> ParseSliderArgs(const std::vector<std::wstring>& args, std::wstring& error);

// Zorro est considéré occupé si un bouton de lancement n'affiche pas son libellé de repos
// (par exemple « Stop » pendant un test). Renvoie la raison, ou rien si le bouton est au repos.
std::optional<std::wstring> BusyReason(const std::wstring& idleLabel, const std::wstring& displayed);

// Version de Zorro lue dans le titre de la fenêtre principale (« Zorro64 3.11 - script »
// donne « Zorro64 3.11 »). std::nullopt si le titre n'a pas cette forme.
std::optional<std::wstring> ZorroVersionFromTitle(const std::wstring& title);

// Versions dont la cartographie des contrôles a été validée sur la VM (ControlMap.h).
const std::vector<std::wstring>& ValidatedZorroVersions();

// Les écritures ne sont autorisées que sur une version validée : une autre version peut avoir
// renuméroté ses contrôles, et une écriture pourrait viser la liste Action, qui lance une
// commande dès la sélection. Renvoie la raison du refus, ou rien si l'écriture est permise.
std::optional<std::wstring> WriteRefusalForTitle(const std::wstring& title);

// ---------------------------------------------------------------------------
// Curseur Period (1053) : ses positions désignent des valeurs prédéfinies (position 11 -> 60
// sur Zorro64 3.11). La table est relevée sur la VM par -period-scale, puis inscrite ici.

struct PeriodScale {
    long firstPosition = 0;              // position du curseur de la première valeur
    std::vector<std::wstring> values;    // valeur affichée pour chaque position, dans l'ordre
};

// Échelle validée pour les versions de ValidatedZorroVersions() (relevé VM du 16/12/2026).
const PeriodScale& ValidatedPeriodScale();

// Deux valeurs affichées identiques ? Comparaison numérique si les deux sont des nombres
// (« 60 » = « 60.0 »), sinon textuelle insensible à la casse.
bool SameDisplayedValue(const std::wstring& a, const std::wstring& b);

// Validation préalable de -period : nombre strictement positif.
std::optional<std::wstring> ValidatePeriodValue(const std::wstring& value);

// Défaut d'une échelle : deux positions affichant la même valeur rendent la conversion ambiguë.
// Renvoie le problème, ou rien si l'échelle est utilisable (une échelle vide n'a pas de doublon).
std::optional<std::wstring> ScaleProblem(const std::vector<std::wstring>& values);

struct PeriodLookup {
    bool ok = false;
    long position = 0;
    std::wstring error;
};

// Position du curseur pour une valeur, d'après l'échelle. Refuse si l'échelle est vide ou ambiguë,
// si la plage réelle du curseur ne correspond pas à l'échelle, ou si la valeur est absente.
PeriodLookup PositionForPeriod(const PeriodScale& scale, long trackMin, long trackMax, const std::wstring& wanted);

// « 1, 2, 5... » : échelle lisible, prête à être recopiée dans ValidatedPeriodScale().
std::wstring FormatPeriodScale(const std::vector<std::wstring>& values);

// -launch : seuls ces exécutables peuvent être lancés (liste fixe, indépendante de -process).
const std::vector<std::wstring>& LaunchableExecutables();

// Refus de -launch : nom de fichier hors de la liste fixe, ou réglage -process changé vers un
// autre processus (l'outil ne pilote que Zorro64). nullopt : lancement permis.
std::optional<std::wstring> LaunchRefusal(const std::wstring& exeFileName, const std::wstring& processSetting);

// État relu autour d'un -broker : contenu et sélection de la liste Account, script affiché.
struct BrokerSideView {
    std::vector<std::wstring> accountItems;
    std::wstring account, script;
    bool readable = true;
};

// Effet de bord d'un changement de broker : description de ce qui a changé (Account : contenu ou
// sélection ; Script), ou rien. Un état illisible est un effet de bord (refus au moindre doute).
std::optional<std::wstring> BrokerSideEffect(const BrokerSideView& before, const BrokerSideView& after);

} // namespace az::zorro
