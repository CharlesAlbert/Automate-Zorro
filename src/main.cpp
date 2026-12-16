// AutomateZorro - pilotage de l'interface graphique de Zorro64 en ligne de commande.

#include "Actions/EngineActions.h"
#include "Actions/ZorroActions.h"
#include "Engine/CommandLine.h"
#include "Engine/ConfigLoader.h"
#include "Engine/Executor.h"
#include "Engine/Text.h"
#include "Version.h"
#include "WinApi/System.h"

#include <exception>
#include <filesystem>

using namespace az;

int wmain()
{
    win::InitConsole();

    Logger log([](LogLevel level, const std::wstring& m) { win::ConsoleWrite(level, m); });
    log.clock = win::TimestampForLog;

    Context ctx(log);
    ctx.prompt = win::ConsolePrompt;
    ctx.sleep = win::SleepSeconds;
    ctx.print = win::ConsolePrint;

    // Le journal est ouvert après les options globales et la configuration, pour respecter LogDir.
    auto openLog = [&log](Context& c) {
        if (log.FileOpen()) return;
        std::wstring dir = c.Setting(L"log-dir");
        std::filesystem::path base = dir.empty() ? win::ExecutableDirectory() / L"Logs" : std::filesystem::path(dir);
        std::wstring error;
        if (!log.OpenFile(win::UniquePath(base, L"AutomateZorro-" + win::TimestampForFile(), L".log"), error))
            win::ConsoleWrite(LogLevel::Warning, error + L" : journalisation à la console uniquement.");
    };
    ctx.afterGlobals = [&](Context& c) -> std::optional<std::wstring> {
        std::error_code ec;
        const auto workingDir = std::filesystem::current_path(ec);
        auto problem = LoadConfiguration(c, workingDir, win::ExecutablePath().stem().wstring());
        openLog(c);
        if (problem) return problem;
        if (c.config.fileFound) log.Info(L"Configuration : " + c.config.path);
        else log.Info(L"Configuration : aucun fichier (" + c.configExpectedPath + L") : ordres refusés.");
        for (const auto& line : DescribeConfiguration(c)) {
            if (c.dryRun) log.Info(line); else log.Debug(line);
        }
        return std::nullopt;
    };

    Registry registry;
    RegisterEngineActions(registry);
    RegisterZorroActions(registry);

    const std::wstring sequence = StripProgramName(win::RawCommandLine());
    if (Trim(sequence).empty()) {
        win::ConsolePrint(HelpText(registry));
        return ExitSuccess;
    }

    log.Debug(std::wstring(AUTOMATEZORRO_NAME) + L" " + AUTOMATEZORRO_VERSION);
    int code = ExitInternalError;
    try {
        Executor executor(registry, ctx);
        code = executor.Run(sequence);
    } catch (const std::exception& e) {
        log.Error(L"Erreur interne : " + FromUtf8(e.what()));
    } catch (...) {
        log.Error(L"Erreur interne inconnue.");
    }

    // Les erreurs de syntaxe sont aussi conservées dans un journal.
    if (!log.FileOpen()) openLog(ctx);
    if (log.FileOpen()) win::ConsoleWrite(LogLevel::Debug, L"Journal : " + log.FilePath().wstring());
    return code;
}
