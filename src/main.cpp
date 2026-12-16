// AutomateZorro - pilotage de l'interface graphique de Zorro64 en ligne de commande.

#include "Actions/EngineActions.h"
#include "Actions/ZorroActions.h"
#include "Engine/CommandLine.h"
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

    // Le journal est ouvert après les options globales, pour respecter -log-dir.
    auto openLog = [&log](Context& c) {
        if (log.FileOpen()) return;
        std::wstring dir = c.Setting(L"log-dir");
        std::filesystem::path base = dir.empty() ? win::ExecutableDirectory() / L"Logs" : std::filesystem::path(dir);
        std::wstring error;
        if (!log.OpenFile(base / (L"AutomateZorro-" + win::TimestampForFile() + L".log"), error))
            win::ConsoleWrite(LogLevel::Warning, error + L" : journalisation à la console uniquement.");
    };
    ctx.afterGlobals = openLog;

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
        std::wstring w;
        for (const char* p = e.what(); *p; ++p) w += static_cast<wchar_t>(static_cast<unsigned char>(*p));
        log.Error(L"Erreur interne : " + w);
    } catch (...) {
        log.Error(L"Erreur interne inconnue.");
    }

    // Les erreurs de syntaxe sont aussi conservées dans un journal.
    if (!log.FileOpen()) openLog(ctx);
    if (log.FileOpen()) win::ConsoleWrite(LogLevel::Debug, L"Journal : " + log.FilePath().wstring());
    return code;
}
