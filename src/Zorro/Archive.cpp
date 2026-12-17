#include "Archive.h"
#include "../Engine/Text.h"

#include <algorithm>
#include <fstream>
#include <set>

namespace az::zorro {

namespace fs = std::filesystem;

std::wstring SafeFileNamePart(const std::wstring& text, size_t maxLength)
{
    std::wstring r;
    for (wchar_t c : Trim(text)) {
        if (c < 32 || c == L'\\' || c == L'/' || c == L':' || c == L'*' || c == L'?' || c == L'"' || c == L'<' ||
            c == L'>' || c == L'|')
            r += L'_';
        else
            r += c;
    }
    if (r.size() > maxLength) r.resize(maxLength);
    while (!r.empty() && (r.back() == L' ' || r.back() == L'.')) r.pop_back();
    return r.empty() ? std::wstring(L"_") : r;
}

std::wstring ArchiveFolderName(const std::wstring& stamp, const std::wstring& command, const std::wstring& script,
                               const std::wstring& asset, const std::wstring& period)
{
    return SafeFileNamePart(stamp.substr(0, 15), 15) + L"_" + SafeFileNamePart(command, 20) + L"_" +
           SafeFileNamePart(script) + L"_" + SafeFileNamePart(asset, 30) + L"_P" + SafeFileNamePart(period, 10);
}

bool BelongsToScript(const std::wstring& fileName, const std::wstring& script)
{
    const std::wstring s = Trim(script);
    if (s.empty() || fileName.size() < s.size()) return false;
    if (!IEquals(fileName.substr(0, s.size()), s)) return false;
    if (fileName.size() == s.size()) return true;
    const wchar_t next = fileName[s.size()];
    return next == L'.' || next == L'_';
}

FileSnapshot SnapshotScriptFiles(const fs::path& dir, const std::wstring& script)
{
    FileSnapshot r;
    std::error_code ec;
    fs::directory_iterator it(dir, ec), end;
    for (; !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        if (!it->is_regular_file(e2) || e2) continue;
        if (!BelongsToScript(it->path().filename().wstring(), script)) continue;
        FileStamp st;
        st.time = it->last_write_time(e2);
        if (e2) continue;
        st.size = it->file_size(e2);
        if (e2) continue;
        r[it->path()] = st;
    }
    return r;
}

std::vector<fs::path> ChangedFiles(const FileSnapshot& before, const FileSnapshot& after)
{
    std::vector<fs::path> r;
    for (const auto& [path, st] : after) {
        auto it = before.find(path);
        if (it == before.end() || it->second.time != st.time || it->second.size != st.size) r.push_back(path);
    }
    return r; // std::map : déjà trié par chemin
}

ArchiveOutcome ArchiveFiles(const fs::path& base, const std::wstring& folderName, const std::vector<fs::path>& files,
                            const std::wstring& contextText)
{
    ArchiveOutcome out;
    std::error_code ec;
    fs::path folder = base / folderName;
    for (int n = 2; fs::exists(folder, ec) && n < 1000; ++n) folder = base / (folderName + L"-" + std::to_wstring(n));
    if (!fs::create_directories(folder, ec) || ec) {
        out.error = L"création du dossier " + folder.wstring() + L" impossible" + (ec ? L" : " + FromUtf8(ec.message()) : L"") + L".";
        return out;
    }
    out.folder = folder;
    {
        std::ofstream ctx(folder / L"contexte.txt", std::ios::binary);
        ctx << "\xEF\xBB\xBF" << ToUtf8(contextText);
        if (!ctx) { out.error = L"écriture de contexte.txt impossible dans " + folder.wstring() + L"."; return out; }
    }
    std::set<std::wstring> used = { L"contexte.txt" };
    for (const auto& f : files) {
        std::wstring name = f.filename().wstring();
        if (used.count(ToLower(name))) name = f.parent_path().filename().wstring() + L"_" + name;
        used.insert(ToLower(name));
        std::error_code e2;
        fs::copy_file(f, folder / name, fs::copy_options::overwrite_existing, e2);
        if (e2) {
            if (out.error.empty()) out.error = L"copie de " + f.wstring() + L" impossible : " + FromUtf8(e2.message()) + L".";
            continue;
        }
        out.copied.push_back(name);
    }
    return out;
}

std::vector<fs::path> ZorroRootCandidates(const fs::path& exeDir)
{
    std::vector<fs::path> r = { exeDir };
    const fs::path parent = exeDir.parent_path();
    if (!parent.empty() && parent != exeDir) r.push_back(parent);
    return r;
}

std::optional<fs::path> FindReportFile(const std::vector<fs::path>& changed, const std::wstring& script)
{
    const std::wstring name = Trim(script) + L".txt";
    for (const auto& f : changed)
        if (IEquals(f.filename().wstring(), name) && IEquals(f.parent_path().filename().wstring(), L"Log")) return f;
    return std::nullopt;
}

std::wstring ArchiveColumnValue(const ArchiveOutcome& o)
{
    if (o.folder.empty()) return o.error.empty() ? std::wstring() : L"ÉCHEC : " + o.error;
    return o.folder.wstring() + (o.error.empty() ? L"" : L" (incomplète)");
}

std::optional<std::wstring> ValidateArchivePath(const std::wstring& path)
{
    const std::wstring t = Trim(path);
    if (t.empty()) return L"nom de dossier vide.";
    if (t.find_first_of(L"*?\"<>|") != std::wstring::npos) return L"'" + t + L"' : caractère interdit dans un nom de dossier.";
    return std::nullopt;
}

std::optional<std::filesystem::path> GitRepositoryContaining(const std::filesystem::path& dir)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    // weakly_canonical résout liens symboliques et jonctions de la partie existante du chemin.
    fs::path p = fs::weakly_canonical(fs::absolute(dir, ec), ec);
    if (ec) { ec.clear(); p = fs::absolute(dir, ec); }
    if (ec) p = dir;
    p = p.lexically_normal();
    while (true) {
        if (!p.empty() && fs::exists(p / L".git", ec)) return p;
        if (!p.has_parent_path() || p.parent_path() == p) return std::nullopt;
        p = p.parent_path();
    }
}

} // namespace az::zorro
