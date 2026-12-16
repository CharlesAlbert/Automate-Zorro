#pragma once
// Journalisation console + fichier.
//
// Règle de confidentialité : le Logger ne reçoit jamais de valeur sensible.
// Les appelants masquent eux-mêmes les données (voir Redacted()) AVANT d'écrire.

#include <string>
#include <functional>
#include <fstream>
#include <filesystem>
#include <vector>

namespace az {

enum class LogLevel { Debug, Info, Warning, Error };

// Valeur de remplacement unique pour tout contenu masqué.
inline const wchar_t* Redacted() { return L"<masqué>"; }

class Logger {
public:
    using Sink = std::function<void(LogLevel, const std::wstring&)>;

    explicit Logger(Sink consoleSink);

    void SetVerbose(bool v) { verbose_ = v; }
    bool Verbose() const { return verbose_; }

    // Ouvre le fichier journal ; renvoie false (et un message) en cas d'échec.
    bool OpenFile(const std::filesystem::path& file, std::wstring& error);
    const std::filesystem::path& FilePath() const { return path_; }
    bool FileOpen() const { return file_.is_open(); }

    void Debug(const std::wstring& m) { Write(LogLevel::Debug, m); }
    void Info(const std::wstring& m) { Write(LogLevel::Info, m); }
    void Warning(const std::wstring& m) { Write(LogLevel::Warning, m); }
    void Error(const std::wstring& m) { Write(LogLevel::Error, m); }

    void Write(LogLevel level, const std::wstring& message);

    // Fonction d'horodatage injectable (tests).
    std::function<std::wstring()> clock;

private:
    Sink sink_;
    bool verbose_ = false;
    std::ofstream file_;
    std::filesystem::path path_;
    std::vector<std::string> pending_; // lignes écrites avant l'ouverture du fichier
};

} // namespace az
