#pragma once
// Archivage des fichiers écrits par Zorro pendant un calcul (-archive). Sans dépendance à Windows.
//
// Après -test/-train/-action, les fichiers du dossier Log de Zorro (et Data pour -train) dont le
// nom commence par le nom du script et qui sont nouveaux ou modifiés (date ou taille) par rapport
// au relevé fait juste avant le lancement sont copiés dans
// un sous-dossier propre au calcul, avec un fichier contexte.txt (réglages et issue).

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace az::zorro {

// Partie de nom de fichier sûre sous Windows : \ / : * ? " < > | et caractères de contrôle
// remplacés par « _ », espaces et points de fin retirés, longueur bornée ; « _ » si vide.
std::wstring SafeFileNamePart(const std::wstring& text, size_t maxLength = 60);

// Nom du sous-dossier d'un calcul : 20261216-151154_test_CA_Swing_SRD_AC_P60.
// stamp : « AAAAMMJJ-HHMMSS » (les caractères au-delà sont ignorés).
std::wstring ArchiveFolderName(const std::wstring& stamp, const std::wstring& command, const std::wstring& script,
                               const std::wstring& asset, const std::wstring& period);

// Le fichier appartient-il au script ? Nom = script, ou script suivi de « . » ou « _ »
// (CA_Swing_SRD.txt, CA_Swing_SRD_pnl.csv), sans tenir compte des majuscules.
bool BelongsToScript(const std::wstring& fileName, const std::wstring& script);

// Relevé (chemin -> date et taille) des fichiers ordinaires de dir appartenant au script.
// Dossier absent ou illisible : relevé vide. Les sous-dossiers ne sont pas parcourus.
struct FileStamp {
    std::filesystem::file_time_type time{};
    std::uintmax_t size = 0;
};
using FileSnapshot = std::map<std::filesystem::path, FileStamp>;
FileSnapshot SnapshotScriptFiles(const std::filesystem::path& dir, const std::wstring& script);

// Fichiers de after nouveaux ou dont la date ou la taille diffère de before (triés par chemin).
// Pas de marge de temps : robuste aux arrondis de date et aux calculs enchaînés.
std::vector<std::filesystem::path> ChangedFiles(const FileSnapshot& before, const FileSnapshot& after);

struct ArchiveOutcome {
    std::filesystem::path folder;           // sous-dossier créé
    std::vector<std::wstring> copied;       // noms des fichiers copiés
    std::wstring error;                     // vide si tout s'est bien passé
};

// Crée base/folderName (suffixe -2, -3... s'il existe), y écrit contexte.txt (UTF-8 avec BOM),
// puis copie les fichiers. Deux fichiers de même nom (Log et Data) : le second est préfixé
// par le nom de son dossier d'origine.
ArchiveOutcome ArchiveFiles(const std::filesystem::path& base, const std::wstring& folderName,
                            const std::vector<std::filesystem::path>& files, const std::wstring& contextText);

// Dossiers où chercher Log et Data : celui de l'exécutable de Zorro, puis son parent.
// Constat VM (16/12/2026) : Zorro64.exe est dans <Zorro>\Zorro64\, qui n'a pas de dossier Log ;
// le rapport est écrit dans <Zorro>\Log.
std::vector<std::filesystem::path> ZorroRootCandidates(const std::filesystem::path& exeDir);

// Parmi des fichiers modifiés, le rapport du script : <dossier>\Log\<script>.txt.
std::optional<std::filesystem::path> FindReportFile(const std::vector<std::filesystem::path>& changed,
                                                    const std::wstring& script);

// Valeur de la colonne Archive du CSV : le dossier ; « <dossier> (incomplète) » si une copie
// a échoué ; « ÉCHEC : <motif> » si le dossier n'a pas pu être créé.
std::wstring ArchiveColumnValue(const ArchiveOutcome& outcome);

// Validation du dossier de -archive.
std::optional<std::wstring> ValidateArchivePath(const std::wstring& path);

// Dépôt git contenant dir (un « .git », dossier ou fichier, trouvé en remontant depuis dir, qui
// peut ne pas encore exister). Avec -trade, un dossier -archive dans un dépôt git est refusé :
// les journaux du mode Trade ne doivent jamais être commités.
std::optional<std::filesystem::path> GitRepositoryContaining(const std::filesystem::path& dir);

} // namespace az::zorro
