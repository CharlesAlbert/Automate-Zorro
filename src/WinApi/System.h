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
std::filesystem::path ExecutableDirectory();

// Horodatages locaux.
std::wstring TimestampForLog();     // 2026-12-16 10:42:07.123
std::wstring TimestampIso();        // 2026-12-16T10:42:07.123+01:00
std::wstring TimestampForFile();    // 20261216-104207

// Élévation (administrateur) du processus courant / d'un autre processus.
bool IsCurrentProcessElevated();
std::optional<bool> IsProcessElevated(unsigned long pid);

std::wstring LastErrorText(unsigned long code);

} // namespace az::win
