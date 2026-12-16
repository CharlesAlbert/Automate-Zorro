#include "Controls.h"
#include "System.h"
#include "WinInclude.h"

#include <algorithm>

namespace az::win {

namespace {
HWND H(std::uintptr_t v) { return reinterpret_cast<HWND>(v); }
}

MessageResult SendMessageSafe(std::uintptr_t hwnd, unsigned msg, std::uintptr_t wParam, std::intptr_t lParam, unsigned timeoutMs)
{
    MessageResult r;
    DWORD_PTR value = 0;
    SetLastError(0);
    LRESULT ok = SendMessageTimeoutW(H(hwnd), msg, static_cast<WPARAM>(wParam), static_cast<LPARAM>(lParam),
                                     SMTO_ABORTIFHUNG | SMTO_ERRORONEXIT, timeoutMs, &value);
    if (ok == 0) {
        r.error = GetLastError();
        return r;
    }
    r.ok = true;
    r.value = static_cast<std::intptr_t>(value);
    return r;
}

std::wstring DescribeFailure(const MessageResult& r)
{
    if (r.error == 0 || r.error == ERROR_TIMEOUT) return L"délai dépassé (fenêtre occupée ou figée)";
    if (r.error == ERROR_ACCESS_DENIED)
        return L"accès refusé : Zorro tourne probablement avec des privilèges supérieurs (lancer AutomateZorro au même niveau)";
    return LastErrorText(r.error);
}

std::optional<std::wstring> ReadControlText(std::uintptr_t hwnd, std::wstring* error)
{
    MessageResult len = SendMessageSafe(hwnd, WM_GETTEXTLENGTH, 0, 0);
    if (!len.ok) {
        if (error) *error = L"WM_GETTEXTLENGTH : " + DescribeFailure(len);
        return std::nullopt;
    }
    std::intptr_t n = std::clamp<std::intptr_t>(len.value, 0, 1 << 20);
    std::wstring buffer(static_cast<size_t>(n) + 1, L'\0');
    MessageResult got = SendMessageSafe(hwnd, WM_GETTEXT, buffer.size(), reinterpret_cast<std::intptr_t>(buffer.data()));
    if (!got.ok) {
        if (error) *error = L"WM_GETTEXT : " + DescribeFailure(got);
        return std::nullopt;
    }
    buffer.resize(static_cast<size_t>(std::clamp<std::intptr_t>(got.value, 0, n)));
    return buffer;
}

ComboState ReadCombo(std::uintptr_t hwnd, int maxItems)
{
    ComboState s;
    MessageResult count = SendMessageSafe(hwnd, CB_GETCOUNT, 0, 0);
    if (!count.ok) { s.error = L"CB_GETCOUNT : " + DescribeFailure(count); return s; }
    s.count = static_cast<int>(count.value);
    MessageResult sel = SendMessageSafe(hwnd, CB_GETCURSEL, 0, 0);
    s.selected = sel.ok ? static_cast<int>(sel.value) : -1;

    int toRead = std::clamp(s.count, 0, std::max(0, maxItems));
    s.truncated = s.count > toRead;
    for (int i = 0; i < toRead; ++i) {
        MessageResult len = SendMessageSafe(hwnd, CB_GETLBTEXTLEN, static_cast<std::uintptr_t>(i), 0);
        if (!len.ok || len.value < 0 || len.value > 32767) { s.items.push_back(L"<illisible>"); continue; }
        std::wstring b(static_cast<size_t>(len.value) + 1, L'\0');
        MessageResult got = SendMessageSafe(hwnd, CB_GETLBTEXT, static_cast<std::uintptr_t>(i), reinterpret_cast<std::intptr_t>(b.data()));
        if (!got.ok || got.value < 0) { s.items.push_back(L"<illisible>"); continue; }
        b.resize(static_cast<size_t>(std::min<std::intptr_t>(got.value, len.value)));
        s.items.push_back(b);
    }
    if (s.selected >= 0 && s.selected < static_cast<int>(s.items.size())) {
        s.selectedText = s.items[static_cast<size_t>(s.selected)];
    } else {
        // Combo modifiable sans sélection : le texte affiché est celui du champ d'édition.
        if (auto t = ReadControlText(hwnd)) s.selectedText = *t;
    }
    return s;
}

TrackBarState ReadTrackBar(std::uintptr_t hwnd)
{
    TrackBarState s;
    MessageResult mn = SendMessageSafe(hwnd, TBM_GETRANGEMIN, 0, 0);
    MessageResult mx = SendMessageSafe(hwnd, TBM_GETRANGEMAX, 0, 0);
    MessageResult pos = SendMessageSafe(hwnd, TBM_GETPOS, 0, 0);
    if (!mn.ok || !mx.ok || !pos.ok) {
        s.error = L"TBM_* : " + DescribeFailure(!mn.ok ? mn : !mx.ok ? mx : pos);
        return s;
    }
    s.ok = true;
    s.minimum = static_cast<long>(mn.value);
    s.maximum = static_cast<long>(mx.value);
    s.position = static_cast<long>(pos.value);
    return s;
}

ListBoxState ReadListBoxCount(std::uintptr_t hwnd)
{
    ListBoxState s;
    MessageResult c = SendMessageSafe(hwnd, LB_GETCOUNT, 0, 0);
    if (!c.ok) { s.error = L"LB_GETCOUNT : " + DescribeFailure(c); return s; }
    s.ok = true;
    s.count = static_cast<int>(c.value);
    return s;
}

ButtonState ReadButtonCheck(std::uintptr_t hwnd)
{
    ButtonState s;
    MessageResult c = SendMessageSafe(hwnd, BM_GETCHECK, 0, 0);
    if (!c.ok) return s;
    s.ok = true;
    s.check = static_cast<int>(c.value);
    return s;
}

MessageResult SetComboSelection(std::uintptr_t combo, int index)
{
    MessageResult r = SendMessageSafe(combo, CB_SETCURSEL, static_cast<std::uintptr_t>(index), 0);
    if (r.ok && r.value != index) { r.ok = false; r.error = ERROR_INVALID_INDEX; }
    return r;
}

MessageResult NotifyComboSelection(std::uintptr_t parent, int controlId, std::uintptr_t combo, unsigned timeoutMs)
{
    const auto lp = static_cast<std::intptr_t>(combo);
    const auto id = static_cast<WORD>(controlId);
    return SendMessageSafe(parent, WM_COMMAND, MAKEWPARAM(id, CBN_SELCHANGE), lp, timeoutMs);
}

MessageResult SetTrackBarPosition(std::uintptr_t trackBar, long position)
{
    return SendMessageSafe(trackBar, TBM_SETPOS, TRUE, static_cast<std::intptr_t>(position));
}

MessageResult NotifyTrackBarPosition(std::uintptr_t parent, std::uintptr_t trackBar, long position, bool vertical,
                                     unsigned timeoutMs)
{
    const unsigned msg = vertical ? WM_VSCROLL : WM_HSCROLL;
    const auto lp = static_cast<std::intptr_t>(trackBar);
    if (position < -32768 || position > 32767) { MessageResult r; r.error = ERROR_INVALID_PARAMETER; return r; }
    const auto pos = static_cast<WORD>(static_cast<short>(position));
    MessageResult r = SendMessageSafe(parent, msg, MAKEWPARAM(TB_THUMBPOSITION, pos), lp, timeoutMs);
    if (!r.ok) return r;
    return SendMessageSafe(parent, msg, MAKEWPARAM(TB_ENDTRACK, 0), lp, timeoutMs);
}

MessageResult PostMessageSafe(std::uintptr_t hwnd, unsigned msg, std::uintptr_t wParam, std::intptr_t lParam)
{
    MessageResult r;
    SetLastError(0);
    if (!PostMessageW(H(hwnd), msg, static_cast<WPARAM>(wParam), static_cast<LPARAM>(lParam))) {
        r.error = GetLastError();
        if (r.error == 0) r.error = ERROR_GEN_FAILURE;
        return r;
    }
    r.ok = true;
    return r;
}

MessageResult PostButtonClick(std::uintptr_t parent, int controlId, std::uintptr_t button)
{
    return PostMessageSafe(parent, WM_COMMAND, MAKEWPARAM(static_cast<WORD>(controlId), BN_CLICKED),
                           static_cast<std::intptr_t>(button));
}

std::optional<std::wstring> ReadListBoxLine(std::uintptr_t hwnd, int index)
{
    if (index < 0) return std::nullopt;
    MessageResult len = SendMessageSafe(hwnd, LB_GETTEXTLEN, static_cast<std::uintptr_t>(index), 0);
    if (!len.ok || len.value < 0 || len.value > 65535) return std::nullopt;
    std::wstring b(static_cast<size_t>(len.value) + 1, L'\0');
    MessageResult got = SendMessageSafe(hwnd, LB_GETTEXT, static_cast<std::uintptr_t>(index), reinterpret_cast<std::intptr_t>(b.data()));
    if (!got.ok || got.value < 0) return std::nullopt;
    b.resize(static_cast<size_t>(std::min<std::intptr_t>(got.value, len.value)));
    return b;
}

ListBoxLines ReadListBoxLines(std::uintptr_t hwnd, unsigned long style, int from, int maxLines)
{
    ListBoxLines s;
    if ((style & (LBS_OWNERDRAWFIXED | LBS_OWNERDRAWVARIABLE)) && !(style & LBS_HASSTRINGS)) {
        s.error = L"liste dessinée par Zorro sans texte (LBS_HASSTRINGS absent) : contenu illisible";
        return s;
    }
    MessageResult c = SendMessageSafe(hwnd, LB_GETCOUNT, 0, 0);
    if (!c.ok) { s.error = L"LB_GETCOUNT : " + DescribeFailure(c); return s; }
    s.ok = true;
    s.count = static_cast<int>(c.value);
    const int start = std::clamp(from, 0, s.count);
    const int end = std::min(s.count, start + std::max(0, maxLines));
    s.truncated = end < s.count;
    for (int i = start; i < end; ++i) {
        auto line = ReadListBoxLine(hwnd, i);
        s.lines.push_back(line ? *line : L"<illisible>");
    }
    return s;
}

bool IsVerticalTrackBar(unsigned long style) { return (style & TBS_VERT) != 0; }

} // namespace az::win
