// Archivage des fichiers de Zorro (-archive), sans Windows.

#include "TestFramework.h"
#include "../src/Zorro/Archive.h"

#include <chrono>
#include <filesystem>
#include <fstream>

using namespace az::zorro;
namespace fs = std::filesystem;

namespace {
struct TempDir {
    fs::path path;
    explicit TempDir(const char* name) : path(fs::temp_directory_path() / name)
    {
        std::error_code ec;
        fs::remove_all(path, ec);
        fs::create_directories(path);
    }
    ~TempDir() { std::error_code ec; fs::remove_all(path, ec); }
};

void Write(const fs::path& p, const char* text)
{
    std::ofstream out(p, std::ios::binary);
    out << text;
}

std::string Read(const fs::path& p)
{
    std::ifstream in(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}
} // namespace

TEST(Archive_NomsSurs)
{
    CHECK(SafeFileNamePart(L"AUD/USD") == L"AUD_USD");
    CHECK(SafeFileNamePart(L" a:b*c?d\"e<f>g|h\\i ") == L"a_b_c_d_e_f_g_h_i");
    CHECK(SafeFileNamePart(L"fin. ") == L"fin");
    CHECK(SafeFileNamePart(L"") == L"_");
    CHECK(SafeFileNamePart(L"abcdef", 3) == L"abc");
    CHECK(ArchiveFolderName(L"20261216-151154-424-p7992", L"test", L"CA_Swing_SRD", L"AC", L"60") ==
          L"20261216-151154_test_CA_Swing_SRD_AC_P60");
    CHECK(ArchiveFolderName(L"20261216-151154", L"test", L"AZ_Period", L"AUD/USD", L"240") ==
          L"20261216-151154_test_AZ_Period_AUD_USD_P240");
}

TEST(Archive_FichiersDuScript)
{
    CHECK(BelongsToScript(L"CA_Swing_SRD.txt", L"CA_Swing_SRD"));
    CHECK(BelongsToScript(L"ca_swing_srd_pnl.csv", L"CA_Swing_SRD"));
    CHECK(BelongsToScript(L"CA_Swing_SRD", L"CA_Swing_SRD"));
    CHECK(!BelongsToScript(L"CA_Swing_SRDX.txt", L"CA_Swing_SRD"));
    CHECK(!BelongsToScript(L"CA_Swing.txt", L"CA_Swing_SRD"));
    CHECK(!BelongsToScript(L"Autre.txt", L"CA_Swing_SRD"));
    CHECK(!BelongsToScript(L"x.txt", L""));
}

TEST(Archive_FichiersChangesSeulement)
{
    TempDir d("az_archive_releve");
    const fs::path log = d.path / "Log";
    fs::create_directories(log);
    Write(log / "S.txt", "rapport 1");
    Write(log / "S_pnl.csv", "pnl");
    Write(log / "S.log", "journal");
    Write(log / "Autre.txt", "autre");
    Write(log / "SX.txt", "autre script");
    fs::create_directories(log / "S_dossier");
    const auto t = fs::file_time_type::clock::now() - std::chrono::hours(1);
    for (const char* f : { "S.txt", "S_pnl.csv", "S.log" }) fs::last_write_time(log / f, t);

    const FileSnapshot before = SnapshotScriptFiles(log, L"S");
    CHECK_EQ(before.size(), 3u);

    // Calcul : S.txt réécrit (même taille, date changée), S.log allongé, S_new.csv créé,
    // S_pnl.csv intact (écrit par le calcul précédent : pas archivé à tort).
    Write(log / "S.txt", "rapport 2");
    fs::last_write_time(log / "S.txt", t + std::chrono::seconds(1));
    Write(log / "S.log", "journal plus long");
    fs::last_write_time(log / "S.log", t);
    Write(log / "S_new.csv", "nouveau");
    Write(log / "Autre.txt", "modifié");

    const auto files = ChangedFiles(before, SnapshotScriptFiles(log, L"S"));
    CHECK_EQ(files.size(), 3u);
    if (files.size() == 3) {
        CHECK(files[0].filename() == "S.log");
        CHECK(files[1].filename() == "S.txt");
        CHECK(files[2].filename() == "S_new.csv");
    }
    CHECK(SnapshotScriptFiles(d.path / "absent", L"S").empty());
    CHECK(ChangedFiles(before, before).empty());
}

TEST(Archive_CopieEtContexte)
{
    TempDir d("az_archive_copie");
    fs::create_directories(d.path / "Log");
    fs::create_directories(d.path / "Data");
    Write(d.path / "Log" / "S.txt", "rapport");
    Write(d.path / "Data" / "S.txt", "data");
    Write(d.path / "Data" / "S.par", "par");
    const fs::path base = d.path / "Archives";
    const std::vector<fs::path> files = { d.path / "Log" / "S.txt", d.path / "Data" / "S.txt", d.path / "Data" / "S.par" };

    ArchiveOutcome a = ArchiveFiles(base, L"20261216-151154_test_S_AC_P60", files, L"Commande : test\r\n");
    CHECK(a.error.empty());
    CHECK(a.folder == base / "20261216-151154_test_S_AC_P60");
    CHECK_EQ(a.copied.size(), 3u);
    CHECK(Read(a.folder / "S.txt") == "rapport");
    CHECK(Read(a.folder / "Data_S.txt") == "data");
    CHECK(Read(a.folder / "S.par") == "par");
    CHECK(Read(a.folder / "contexte.txt") == "\xEF\xBB\xBF" "Commande : test\r\n");

    // Même nom dans la même seconde : suffixe -2, rien n'est écrasé.
    ArchiveOutcome b = ArchiveFiles(base, L"20261216-151154_test_S_AC_P60", {}, L"x");
    CHECK(b.error.empty());
    CHECK(b.folder == base / "20261216-151154_test_S_AC_P60-2");
    CHECK(b.copied.empty());
    CHECK(Read(a.folder / "S.txt") == "rapport");

    // Fichier source disparu : erreur signalée, les autres sont copiés.
    ArchiveOutcome c = ArchiveFiles(base, L"n", { d.path / "Log" / "absent.txt", d.path / "Data" / "S.par" }, L"x");
    CHECK(!c.error.empty());
    CHECK_EQ(c.copied.size(), 1u);
}

TEST(Archive_ValidationDuDossier)
{
    CHECK(!ValidateArchivePath(L"Archives").has_value());
    CHECK(!ValidateArchivePath(L"C:\\Essais\\Archives").has_value());
    CHECK(ValidateArchivePath(L"  ").has_value());
    CHECK(ValidateArchivePath(L"a*b").has_value());
}

TEST(Archive_ColonneDuCsv)
{
    ArchiveOutcome ok;
    ok.folder = fs::path("Archives") / "d";
    CHECK(ArchiveColumnValue(ok) == ok.folder.wstring());
    ArchiveOutcome partial = ok;
    partial.error = L"copie de x impossible.";
    CHECK(ArchiveColumnValue(partial) == ok.folder.wstring() + L" (incomplète)");
    ArchiveOutcome none;
    none.error = L"création du dossier impossible.";
    CHECK(ArchiveColumnValue(none) == L"ÉCHEC : création du dossier impossible.");
    CHECK(ArchiveColumnValue(ArchiveOutcome{}).empty());
}

TEST(Archive_DossiersDeZorroEtRapport)
{
    const fs::path exe = fs::path("C:") / "Zorro" / "Zorro64";
    const auto roots = ZorroRootCandidates(exe);
    CHECK_EQ(roots.size(), 2u);
    if (roots.size() == 2) {
        CHECK(roots[0] == exe);
        CHECK(roots[1] == exe.parent_path());
    }
    const fs::path root = fs::path("Z");
    const std::vector<fs::path> changed = { root / "Log" / "S_pnl.csv", root / "Data" / "S.txt", root / "Log" / "s.TXT" };
    auto r = FindReportFile(changed, L"S");
    CHECK(r.has_value());
    if (r) CHECK(*r == root / "Log" / "s.TXT");
    CHECK(!FindReportFile({ root / "Data" / "S.txt" }, L"S").has_value());
    CHECK(!FindReportFile({}, L"S").has_value());
}
