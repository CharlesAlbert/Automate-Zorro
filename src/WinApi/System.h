#pragma once
// Services système : console, temps, chemins, privilèges.

#include "../Engine/Logger.h"

#include <filesystem>
#include <optional>
#include <string>

namespace az::win {

void InitConsole();
void ConsoleWrite(LogLevel level, const std::wstring& text);
void ConsolePrint(const std::wstring& text);
// Pose une question ; renvoie le premier caractère (minuscule), ou 0 sans console interactive.
wchar_t ConsolePrompt(const std::wstring& question);

void SleepSeconds(double seconds);

std::wstring RawCommandLine();
std::filesystem::path ExecutablePath();      // GetModuleFileNameW
std::filesystem::path ExecutableDirectory();

// Horodatages locaux.
std::wstring TimestampForLog();     // 2026-12-16 10:42:07.123
std::wstring TimestampIso();        // 2026-12-16T10:42:07.123+01:00
std::wstring TimestampForFile();    // 20261216-104207-123-p4321 (millisecondes et PID : unique par exécution)

// Élévation (administrateur) du processus courant / d'un autre processus.
bool IsCurrentProcessElevated();
std::optional<bool> IsProcessElevated(unsigned long pid);

std::wstring LastErrorText(unsigned long code);

// Chemin inexistant : base + extension, ou base-2 + extension, base-3...
std::filesystem::path UniquePath(const std::filesystem::path& dir, const std::wstring& base, const std::wstring& ext);

// Chemin complet de l'exécutable d'un processus (QueryFullProcessImageNameW), nullopt si illisible.
std::optional<std::filesystem::path> ProcessImagePath(unsigned long pid);

// Lance un exécutable sans aucun paramètre (ligne de commande = chemin entre guillemets),
// dans le dossier de travail indiqué. Renvoie le PID, ou nullopt et le motif.
std::optional<unsigned long> LaunchProcess(const std::filesystem::path& exe, const std::filesystem::path& workDir,
                                           std::wstring& error);

// Session Windows du processus courant / d'un processus (nullopt si inconnue).
std::optional<unsigned long> SessionOf(unsigned long pid);

} // namespace az::win
