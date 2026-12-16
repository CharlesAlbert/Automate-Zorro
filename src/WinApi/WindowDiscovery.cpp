#include "WindowDiscovery.h"
#include "WinInclude.h"
#include "../Engine/Text.h"

#include <tlhelp32.h>
#include <algorithm>
#include <map>

namespace az::win {

namespace {

HWND H(std::uintptr_t v) { return reinterpret_cast<HWND>(v); }
std::uintptr_t U(HWND h) { return reinterpret_cast<std::uintptr_t>(h); }

std::wstring ClassOf(HWND h)
{
    wchar_t b[256] = {};
    GetClassNameW(h, b, 256);
    return b;
}

std::wstring TitleOf(HWND h)
{
    // GetWindowTextW n'envoie pas de message à une fenêtre d'un autre processus :
    // il lit le titre mis en cache par le système et ne peut pas bloquer.
    wchar_t b[1024] = {};
    GetWindowTextW(h, b, 1024);
    return b;
}

struct EnumState {
    const std::vector<unsigned long>* pids = nullptr;
    std::vector<WindowInfo>* out = nullptr;
};

BOOL CALLBACK TopLevelProc(HWND h, LPARAM lp)
{
    auto* st = reinterpret_cast<EnumState*>(lp);
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (std::find(st->pids->begin(), st->pids->end(), pid) != st->pids->end()) {
        WindowInfo w = DescribeWindow(U(h));
        w.title = TitleOf(h);
        st->out->push_back(std::move(w));
    }
    return TRUE;
}

BOOL CALLBACK ChildProc(HWND h, LPARAM lp)
{
    reinterpret_cast<std::vector<WindowInfo>*>(lp)->push_back(DescribeWindow(U(h)));
    return TRUE;
}

} // namespace

std::vector<ProcessInfo> FindProcesses(const std::wstring& name)
{
    std::vector<ProcessInfo> result;
    std::wstring wanted = ToLower(name);
    std::wstring wantedExe = wanted.size() > 4 && wanted.substr(wanted.size() - 4) == L".exe" ? wanted : wanted + L".exe";

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return result;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            std::wstring exe = ToLower(pe.szExeFile);
            if (exe == wantedExe || exe == wanted) result.push_back({ pe.th32ProcessID, pe.szExeFile });
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return result;
}

std::vector<WindowInfo> TopLevelWindows(const std::vector<unsigned long>& pids)
{
    std::vector<WindowInfo> out;
    EnumState st{ &pids, &out };
    EnumWindows(TopLevelProc, reinterpret_cast<LPARAM>(&st));
    return out;
}

std::vector<WindowInfo> ChildWindows(std::uintptr_t root)
{
    std::vector<WindowInfo> out;
    EnumChildWindows(H(root), ChildProc, reinterpret_cast<LPARAM>(&out));

    // Profondeur : nombre de parents jusqu'à la racine.
    std::map<std::uintptr_t, int> depth;
    depth[root] = 0;
    for (auto& w : out) {
        int d = 1;
        std::uintptr_t p = w.parent;
        for (int guard = 0; guard < 64 && p != 0 && p != root; ++guard) {
            auto it = depth.find(p);
            if (it != depth.end()) { d = it->second + 1; p = 0; break; }
            ++d;
            p = U(GetParent(H(p)));
        }
        w.depth = d;
        depth[w.handle] = d;
    }
    return out;
}

WindowInfo DescribeWindow(std::uintptr_t handle)
{
    HWND h = H(handle);
    WindowInfo w;
    w.handle = handle;
    w.parent = U(GetParent(h));
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    w.pid = pid;
    w.controlId = GetDlgCtrlID(h);
    w.className = ClassOf(h);
    w.visible = IsWindowVisible(h) != FALSE;
    w.enabled = IsWindowEnabled(h) != FALSE;
    w.style = static_cast<unsigned long>(GetWindowLongPtrW(h, GWL_STYLE));
    w.exStyle = static_cast<unsigned long>(GetWindowLongPtrW(h, GWL_EXSTYLE));
    RECT r{};
    if (GetWindowRect(h, &r)) w.rect = { r.left, r.top, r.right - r.left, r.bottom - r.top };
    return w;
}

bool IsWindowAlive(std::uintptr_t handle)
{
    return IsWindow(H(handle)) != FALSE;
}

std::wstring HandleText(std::uintptr_t handle)
{
    wchar_t b[32];
    swprintf(b, 32, L"0x%llX", static_cast<unsigned long long>(handle));
    return b;
}

} // namespace az::win
