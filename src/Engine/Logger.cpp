#include "Logger.h"
#include "Text.h"

namespace az {

static const wchar_t* LevelTag(LogLevel l)
{
    switch (l) {
    case LogLevel::Debug: return L"DEBUG";
    case LogLevel::Info: return L"INFO ";
    case LogLevel::Warning: return L"WARN ";
    case LogLevel::Error: return L"ERROR";
    }
    return L"?";
}

Logger::Logger(Sink consoleSink) : sink_(std::move(consoleSink)) {}

bool Logger::OpenFile(const std::filesystem::path& file, std::wstring& error)
{
    std::error_code ec;
    std::filesystem::create_directories(file.parent_path(), ec);
    file_.open(file, std::ios::out | std::ios::binary | std::ios::trunc);
    if (!file_) {
        error = L"Impossible de créer le journal " + file.wstring();
        return false;
    }
    file_ << "\xEF\xBB\xBF"; // BOM UTF-8 : lisible tel quel par le Bloc-notes et PowerShell 5.1
    path_ = file;
    for (const auto& line : pending_) file_ << line;
    pending_.clear();
    file_.flush();
    return true;
}

void Logger::Write(LogLevel level, const std::wstring& message)
{
    // Le fichier reçoit tout, y compris le niveau Debug, pour faciliter l'analyse a posteriori.
    {
        std::wstring stamp = clock ? clock() : L"";
        std::wstring body;
        for (wchar_t c : message) {
            if (c == L'\n') body += L"\r\n"; else if (c != L'\r') body += c;
        }
        std::string line = ToUtf8(stamp + L" " + LevelTag(level) + L" " + body) + "\r\n";
        if (file_.is_open()) {
            file_ << line;
            file_.flush();
        } else {
            pending_.push_back(std::move(line));
        }
    }
    if (level == LogLevel::Debug && !verbose_) return;
    if (sink_) sink_(level, message);
}

} // namespace az
