#include "System.h"
#include "WinInclude.h"
#include "../Engine/Text.h"

#include <cstdio>
#include <cstdlib>
#include <cwctype>

namespace az::win {

namespace {

bool IsConsole(HANDLE h)
{
    DWORD mode = 0;
    return h != nullptr && h != INVALID_HANDLE_VALUE && GetConsoleMode(h, &mode);
}

void WriteRaw(HANDLE h, const std::wstring& text)
{
    if (IsConsole(h)) {
        DWORD written = 0;
        WriteConsoleW(h, text.c_str(), static_cast<DWORD>(text.size()), &written, nullptr);
    } else if (h != nullptr && h != INVALID_HANDLE_VALUE) {
        // Sortie redirigée vers un fichier ou un tube : UTF-8.
        std::string u = ToUtf8(text);
        DWORD written = 0;
        WriteFile(h, u.data(), static_cast<DWORD>(u.size()), &written, nullptr);
    }
}

} // namespace

void InitConsole()
{
    // Rien à régler : la console est écrite en UTF-16 (WriteConsoleW) et les sorties
    // redirigées en UTF-8. La page de code de la console n'est pas modifiée.
}

void ConsoleWrite(LogLevel level, const std::wstring& text)
{
    HANDLE h = GetStdHandle(level == LogLevel::Error ? STD_ERROR_HANDLE : STD_OUTPUT_HANDLE);
    WORD color = 0;
    if (level == LogLevel::Error) color = FOREGROUND_RED | FOREGROUND_INTENSITY;
    else if (level == LogLevel::Warning) color = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
    else if (level == LogLevel::Debug) color = FOREGROUND_INTENSITY;

    CONSOLE_SCREEN_BUFFER_INFO info{};
    bool colored = color != 0 && IsConsole(h) && GetConsoleScreenBufferInfo(h, &info);
    if (colored) SetConsoleTextAttribute(h, color);
    WriteRaw(h, text + L"\r\n");
    if (colored) SetConsoleTextAttribute(h, info.wAttributes);
}

void ConsolePrint(const std::wstring& text)
{
    std::wstring t;
    t.reserve(text.size() + 16);
    for (wchar_t c : text) {
        if (c == L'\n') t += L"\r\n"; else t += c;
    }
    WriteRaw(GetStdHandle(STD_OUTPUT_HANDLE), t);
}

wchar_t ConsolePrompt(const std::wstring& question)
{
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
    if (!IsConsole(in) || !IsConsole(GetStdHandle(STD_OUTPUT_HANDLE))) return 0;
    WriteRaw(GetStdHandle(STD_OUTPUT_HANDLE), question);
    wchar_t buffer[64] = {};
    DWORD read = 0;
    BOOL ok = ReadConsoleW(in, buffer, 63, &read, nullptr);
    // Une saisie de plus de 63 caractères ne doit pas répondre aux questions suivantes.
    FlushConsoleInputBuffer(in);
    if (!ok || read == 0) return 0;
    for (DWORD i = 0; i < read; ++i) {
        if (!iswspace(buffer[i])) return static_cast<wchar_t>(towlower(buffer[i]));
    }
    return L' ';
}

void SleepSeconds(double seconds)
{
    if (seconds <= 0) return;
    ::Sleep(static_cast<DWORD>(seconds * 1000.0 + 0.5));
}

std::wstring RawCommandLine()
{
    const wchar_t* cl = GetCommandLineW();
    return cl ? std::wstring(cl) : std::wstring();
}

std::filesystem::path ExecutablePath()
{
    std::wstring buffer(MAX_PATH, L'\0');
    while (true) {
        DWORD n = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (n == 0) return std::filesystem::path(L"AutomateZorro.exe");
        if (n < buffer.size()) { buffer.resize(n); break; }
        if (buffer.size() >= 32768) return std::filesystem::path(L"AutomateZorro.exe");
        buffer.resize(buffer.size() * 2);
    }
    return std::filesystem::path(buffer);
}

std::filesystem::path ExecutableDirectory()
{
    auto p = ExecutablePath();
    return p.has_parent_path() ? p.parent_path() : std::filesystem::current_path();
}

static std::wstring Format(const wchar_t* fmt, const SYSTEMTIME& t)
{
    wchar_t b[64];
    swprintf(b, 64, fmt, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    return b;
}

std::wstring TimestampForLog()
{
    SYSTEMTIME t; GetLocalTime(&t);
    return Format(L"%04u-%02u-%02u %02u:%02u:%02u.%03u", t);
}

std::wstring TimestampIso()
{
    SYSTEMTIME t; GetLocalTime(&t);
    std::wstring s = Format(L"%04u-%02u-%02uT%02u:%02u:%02u.%03u", t);
    TIME_ZONE_INFORMATION tz{};
    DWORD r = GetTimeZoneInformation(&tz);
    long bias = tz.Bias + (r == TIME_ZONE_ID_DAYLIGHT ? tz.DaylightBias : (r == TIME_ZONE_ID_STANDARD ? tz.StandardBias : 0));
    long offset = -bias; // minutes à ajouter à UTC
    wchar_t b[16];
    swprintf(b, 16, L"%lc%02ld:%02ld", offset >= 0 ? L'+' : L'-', labs(offset) / 60, labs(offset) % 60);
    return s + b;
}

std::wstring TimestampForFile()
{
    SYSTEMTIME t; GetLocalTime(&t);
    return Format(L"%04u%02u%02u-%02u%02u%02u-%03u", t) + L"-p" + std::to_wstring(GetCurrentProcessId());
}

static std::optional<bool> TokenElevated(HANDLE process)
{
    HANDLE token = nullptr;
    if (!OpenProcessToken(process, TOKEN_QUERY, &token)) return std::nullopt;
    TOKEN_ELEVATION elevation{};
    DWORD size = 0;
    std::optional<bool> result;
    if (GetTokenInformation(token, TokenElevation, &elevation, sizeof(elevation), &size))
        result = elevation.TokenIsElevated != 0;
    CloseHandle(token);
    return result;
}

bool IsCurrentProcessElevated()
{
    return TokenElevated(GetCurrentProcess()).value_or(false);
}

std::optional<bool> IsProcessElevated(unsigned long pid)
{
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!p) {
        // Un processus élevé refuse souvent l'ouverture depuis un processus non élevé.
        return std::nullopt;
    }
    auto r = TokenElevated(p);
    CloseHandle(p);
    return r;
}

std::filesystem::path UniquePath(const std::filesystem::path& dir, const std::wstring& base, const std::wstring& ext)
{
    std::error_code ec;
    std::filesystem::path p = dir / (base + ext);
    for (int i = 2; std::filesystem::exists(p, ec) && i < 1000; ++i)
        p = dir / (base + L"-" + std::to_wstring(i) + ext);
    return p;
}

std::optional<unsigned long> SessionOf(unsigned long pid)
{
    DWORD session = 0;
    if (!ProcessIdToSessionId(pid, &session)) return std::nullopt;
    return session;
}

std::wstring LastErrorText(unsigned long code)
{
    wchar_t* buffer = nullptr;
    DWORD n = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                             nullptr, code, 0, reinterpret_cast<LPWSTR>(&buffer), 0, nullptr);
    std::wstring msg = n && buffer ? Trim(buffer) : L"";
    if (buffer) LocalFree(buffer);
    return L"code " + std::to_wstring(code) + (msg.empty() ? L"" : L" (" + msg + L")");
}

std::optional<std::filesystem::path> ProcessImagePath(unsigned long pid)
{
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return std::nullopt;
    std::wstring buffer(32768, L'\0');
    DWORD size = static_cast<DWORD>(buffer.size());
    const BOOL ok = QueryFullProcessImageNameW(process, 0, buffer.data(), &size);
    CloseHandle(process);
    if (!ok || size == 0) return std::nullopt;
    buffer.resize(size);
    return std::filesystem::path(buffer);
}

std::optional<unsigned long> LaunchProcess(const std::filesystem::path& exe, const std::filesystem::path& workDir,
                                           std::wstring& error)
{
    std::wstring commandLine = L"\"" + exe.wstring() + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.wstring().c_str(), commandLine.data(), nullptr, nullptr, FALSE, 0, nullptr,
                        workDir.wstring().c_str(), &si, &pi)) {
        error = LastErrorText(GetLastError());
        return std::nullopt;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return static_cast<unsigned long>(pi.dwProcessId);
}

} // namespace az::win
