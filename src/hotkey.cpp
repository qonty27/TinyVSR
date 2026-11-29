#include "hotkey.h"
#include "language.h"
#include "dialog_ui.h"
#include <commctrl.h>
namespace tiny {
static constexpr int hotId = 1, editId = 100, defaultId = 101, noneId = 102;
// RegisterHotKey can accept shortcuts normally used for editing. Never steal them.
static bool commonShortcut(Hotkey h) {
    if (h.modifiers != MOD_CONTROL)
        return false;
    switch (h.key) {
        case 'A':
        case 'C':
        case 'V':
        case 'X':
        case 'Z':
        case 'Y':
        case 'S':
        case 'F':
        case 'O':
        case 'N':
        case 'P':
        case 'T':
        case 'W':
        case 'R':
            return true;
        default:
            return false;
    }
}
std::wstring hotkeyText(Hotkey h) {
    if (!h.key)
        return L"";
    std::wstring s;
    if (h.modifiers & MOD_CONTROL)
        s += L"Ctrl+";
    if (h.modifiers & MOD_ALT)
        s += L"Alt+";
    if (h.modifiers & MOD_SHIFT)
        s += L"Shift+";
    if (h.modifiers & MOD_WIN)
        s += L"Win+";
    if (h.key >= 'A' && h.key <= 'Z' || h.key >= '0' && h.key <= '9')
        s += static_cast<wchar_t>(h.key);
    else if (h.key >= VK_F1 && h.key <= VK_F24)
        s += L"F" + std::to_wstring(h.key - VK_F1 + 1);
    else
        s += L"VK" + std::to_wstring(h.key);
    return s;
}
// Strict decimal parsing, with a small upper bound to avoid overflow.
static std::optional<UINT> parseNumber(const std::wstring& s, size_t start, UINT max) {
    if (start >= s.size())
        return {};
    UINT n = 0;
    for (size_t i = start; i < s.size(); ++i) {
        if (s[i] < L'0' || s[i] > L'9')
            return {};
        UINT digit = static_cast<UINT>(s[i] - L'0');
        if (n > max / 10 || (n == max / 10 && digit > max % 10))
            return {};
        n = n * 10 + digit;
    }
    if (!n)
        return {};
    return n;
}
Hotkey loadHotkey() {
    DWORD n = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, prefs, L"Hotkey", RRF_RT_REG_SZ, nullptr, nullptr, &n) !=
        ERROR_SUCCESS)
        return {};
    auto s = regString(HKEY_CURRENT_USER, prefs, L"Hotkey");
    if (s.empty())
        return {0, 0};
    Hotkey h{0, 0};
    auto take = [&](const wchar_t* prefix, UINT flag) {
        std::wstring p(prefix);
        if (s.rfind(p, 0) == 0) {
            h.modifiers |= flag;
            s.erase(0, p.size());
        }
    };
    take(L"Ctrl+", MOD_CONTROL);
    take(L"Alt+", MOD_ALT);
    take(L"Shift+", MOD_SHIFT);
    if (s.size() == 1 && ((s[0] >= L'A' && s[0] <= L'Z') || (s[0] >= L'0' && s[0] <= L'9')))
        h.key = static_cast<UINT>(s[0]);
    else if (s.rfind(L"F", 0) == 0) {
        auto number = parseNumber(s, 1, 24);
        if (!number)
            return {};
        h.key = VK_F1 + *number - 1;
    } else if (s.rfind(L"VK", 0) == 0) {
        auto number = parseNumber(s, 2, 254);
        if (!number)
            return {};
        h.key = *number;
    } else
        return {};
    if (commonShortcut(h))
        return {0, 0}; // Older builds may have saved Ctrl+V or similar.
    if (!(h.modifiers & (MOD_CONTROL | MOD_ALT)) || !h.key || h.key > 0xff || h.key == VK_F12 ||
        h.key == VK_LWIN || h.key == VK_RWIN)
        return {};
    return h;
}
bool registerHotkey(HWND hwnd, Hotkey h) {
    return !h.key || (!commonShortcut(h) && RegisterHotKey(hwnd, hotId, h.modifiers | MOD_NOREPEAT, h.key));
}
namespace {
constexpr int probeId = 2, statusId = 103;
enum class Availability { Disabled, Invalid, Reserved, Available, Busy, Error };
struct Dialog {
    HWND owner = nullptr, edit = nullptr, status = nullptr, ok = nullptr;
    Hotkey* current = nullptr;
    bool* registered = nullptr;
    DialogUi ui;
    Availability availability = Availability::Disabled;
    Hotkey candidate{0, 0};
};
bool same(Hotkey a, Hotkey b) {
    return a.key == b.key && (!a.key || a.modifiers == b.modifiers);
}
bool valid(Hotkey h) {
    return !h.key || ((h.modifiers & (MOD_CONTROL | MOD_ALT)) && !(h.modifiers & MOD_WIN) && h.key <= 0xff &&
                      h.key != VK_F12 && h.key != VK_LWIN && h.key != VK_RWIN);
}
Availability probe(Dialog& d, Hotkey h) {
    if (!h.key)
        return Availability::Disabled;
    if (!valid(h))
        return Availability::Invalid;
    if (commonShortcut(h))
        return Availability::Reserved;
    // The existing registration belongs to us, not to another application.
    if (*d.registered && same(h, *d.current))
        return Availability::Available;
    if (RegisterHotKey(d.owner, probeId, h.modifiers | MOD_NOREPEAT, h.key)) {
        UnregisterHotKey(d.owner, probeId);
        return Availability::Available;
    }
    return GetLastError() == ERROR_HOTKEY_ALREADY_REGISTERED ? Availability::Busy : Availability::Error;
}
void showStatus(Dialog& d, Availability value) {
    d.availability = value;
    const wchar_t* s = L"";
    switch (value) {
        case Availability::Disabled:
            s = tr(L"No shortcut assigned", L"Горячая клавиша не назначена");
            break;
        case Availability::Invalid:
            s = tr(L"Use Ctrl or Alt; F12 and Win are reserved",
                   L"Нужен Ctrl или Alt; F12 и Win зарезервированы");
            break;
        case Availability::Reserved:
            s = tr(L"Reserved for normal application shortcuts", L"Стандартное сочетание приложений");
            break;
        case Availability::Available:
            s = tr(L"Available", L"Доступна");
            break;
        case Availability::Busy:
            s = tr(L"In use by another application", L"Занята другой программой");
            break;
        case Availability::Error:
            s = tr(L"Cannot register this shortcut", L"Не удалось зарегистрировать сочетание");
            break;
    }
    SetWindowTextW(d.status, s);
    EnableWindow(d.ok, value == Availability::Disabled || value == Availability::Available);
    InvalidateRect(d.status, nullptr, TRUE);
}
std::wstring displayText(Hotkey h) {
    if (!h.key)
        return tr(L"Press a shortcut", L"Нажмите сочетание");
    auto s = hotkeyText(h);
    std::wstring result;
    for (auto c : s) {
        if (c == L'+')
            result += L" + ";
        else
            result += c;
    }
    return result;
}
void setCandidate(Dialog& d, Hotkey h) {
    d.candidate = h;
    auto text = displayText(h);
    SetWindowTextW(d.edit, text.c_str()); // Keep an accessible text label on the static.
    InvalidateRect(d.edit, nullptr, FALSE);
    showStatus(d, probe(d, h));
}
UINT modifiers() {
    UINT m = 0;
    if (GetKeyState(VK_CONTROL) & 0x8000)
        m |= MOD_CONTROL;
    if (GetKeyState(VK_MENU) & 0x8000)
        m |= MOD_ALT;
    if (GetKeyState(VK_SHIFT) & 0x8000)
        m |= MOD_SHIFT;
    if ((GetKeyState(VK_LWIN) | GetKeyState(VK_RWIN)) & 0x8000)
        m |= MOD_WIN;
    return m;
}
bool navigation(UINT key, UINT m) {
    return (key == VK_TAB && !(m & ~MOD_SHIFT)) || ((key == VK_RETURN || key == VK_ESCAPE) && !m);
}
bool modifierKey(UINT key) {
    return key == VK_CONTROL || key == VK_LCONTROL || key == VK_RCONTROL || key == VK_SHIFT ||
           key == VK_LSHIFT || key == VK_RSHIFT || key == VK_MENU || key == VK_LMENU || key == VK_RMENU ||
           key == VK_LWIN || key == VK_RWIN;
}
void paintField(HWND w, Dialog& d) {
    PAINTSTRUCT ps{};
    HDC dc = BeginPaint(w, &ps);
    RECT r{};
    GetClientRect(w, &r);
    UINT dpi = GetDpiForWindow(w);
    bool focus = GetFocus() == w;
    HIGHCONTRASTW hc{sizeof(hc)};
    bool contrast =
        SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0) && (hc.dwFlags & HCF_HIGHCONTRASTON);
    COLORREF bg = d.ui.dark ? RGB(42, 42, 42) : contrast ? GetSysColor(COLOR_WINDOW) : RGB(255, 255, 255);
    COLORREF border = contrast ? GetSysColor(focus ? COLOR_HIGHLIGHT : COLOR_WINDOWTEXT)
                               : (d.ui.dark ? (focus ? RGB(96, 174, 243) : RGB(90, 90, 90))
                                            : (focus ? RGB(0, 103, 192) : RGB(209, 209, 209)));
    FillRect(dc, &r, d.ui.brush());
    int penWidth = px(1, dpi);
    HPEN pen = CreatePen(PS_SOLID, penWidth, border);
    HBRUSH brush = CreateSolidBrush(bg);
    auto oldPen = SelectObject(dc, pen ? static_cast<HGDIOBJ>(pen) : GetStockObject(BLACK_PEN));
    auto oldBrush = SelectObject(dc, brush ? static_cast<HGDIOBJ>(brush) : GetStockObject(WHITE_BRUSH));
    RECT frame = r;
    InflateRect(&frame, -penWidth / 2, -penWidth / 2);
    RoundRect(dc, frame.left, frame.top, frame.right, frame.bottom, px(10, dpi), px(10, dpi));
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    if (brush)
        DeleteObject(brush);
    if (pen)
        DeleteObject(pen);
    LOGFONTW font{};
    font.lfHeight = -MulDiv(12, static_cast<int>(dpi), 72);
    font.lfWeight = FW_SEMIBOLD;
    wcscpy_s(font.lfFaceName, L"Segoe UI");
    HFONT f = CreateFontIndirectW(&font);
    auto oldFont = SelectObject(dc, f ? static_cast<HGDIOBJ>(f) : GetStockObject(DEFAULT_GUI_FONT));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, contrast    ? GetSysColor(COLOR_WINDOWTEXT)
                     : d.ui.dark ? (d.candidate.key ? RGB(245, 245, 245) : RGB(170, 170, 170))
                                 : (d.candidate.key ? RGB(27, 27, 27) : RGB(100, 100, 100)));
    auto text = displayText(d.candidate);
    InflateRect(&r, -px(8, dpi), 0);
    DrawTextW(dc, text.c_str(), -1, &r,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(dc, oldFont);
    if (f)
        DeleteObject(f);
    EndPaint(w, &ps);
}
LRESULT CALLBACK fieldProc(HWND w, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref) {
    auto& d = *reinterpret_cast<Dialog*>(ref);
    switch (msg) {
        case WM_GETDLGCODE:
            if (lp) {
                auto m = reinterpret_cast<const MSG*>(lp);
                if (m->message == WM_KEYDOWN || m->message == WM_SYSKEYDOWN) {
                    if (navigation(static_cast<UINT>(m->wParam), modifiers()))
                        return 0;
                    return DLGC_WANTMESSAGE;
                }
            }
            return DLGC_WANTARROWS | DLGC_WANTCHARS;
        case WM_LBUTTONDOWN:
            SetFocus(w);
            return 0;
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
            InvalidateRect(w, nullptr, FALSE);
            return 0;
        case WM_PAINT:
            paintField(w, d);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN: {
            UINT key = static_cast<UINT>(wp), m = modifiers();
            if (!modifierKey(key) && !navigation(key, m) && !(lp & (1LL << 30)))
                setCandidate(d, {m, key});
            return 0;
        }
        case WM_KEYUP:
        case WM_SYSKEYUP:
        case WM_CHAR:
        case WM_SYSCHAR:
            return 0;
        case WM_NCDESTROY:
            RemoveWindowSubclass(w, fieldProc, id);
            break;
    }
    return DefSubclassProc(w, msg, wp, lp);
}
bool save(Dialog& d) {
    auto h = d.candidate;
    auto availability = probe(d, h);
    showStatus(d, availability);
    if (availability != Availability::Available && availability != Availability::Disabled)
        return false;
    auto old = *d.current;
    bool wasRegistered = *d.registered;
    bool changed = !same(h, old) || (!wasRegistered && h.key);
    if (changed) {
        if (wasRegistered && old.key)
            UnregisterHotKey(d.owner, hotId);
        if (!registerHotkey(d.owner, h)) {
            DWORD error = GetLastError();
            *d.registered = wasRegistered && registerHotkey(d.owner, old);
            showStatus(d,
                       error == ERROR_HOTKEY_ALREADY_REGISTERED ? Availability::Busy : Availability::Error);
            return false;
        }
        *d.registered = h.key != 0;
    }
    try {
        putString(prefs, L"Hotkey", hotkeyText(h));
    } catch (...) {
        if (changed) {
            if (h.key)
                UnregisterHotKey(d.owner, hotId);
            *d.registered = wasRegistered && registerHotkey(d.owner, old);
        }
        showStatus(d, Availability::Error);
        return false;
    }
    *d.current = h;
    return true;
}
LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    auto d = reinterpret_cast<Dialog*>(GetWindowLongPtrW(w, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        d = static_cast<Dialog*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(d));
        return DefWindowProcW(w, msg, wp, lp);
    }
    if (!d)
        return DefWindowProcW(w, msg, wp, lp);
    switch (msg) {
        case WM_CREATE: {
            auto& ui = d->ui;
            ui.add(
                w, L"STATIC",
                tr(L"Press a shortcut (Ctrl or Alt required):", L"Нажмите сочетание (нужен Ctrl или Alt):"),
                0, 20, 20, 380, 24, 0);
            d->edit = ui.add(w, L"STATIC", L"", WS_TABSTOP | SS_NOTIFY, 20, 50, 380, 42, editId);
            d->status = ui.add(w, L"STATIC", L"", SS_LEFT, 20, 102, 380, 38, statusId);
            ui.add(w, L"BUTTON", tr(L"Default", L"По умолчанию"), WS_TABSTOP, 20, 151, 125, 32, defaultId);
            ui.add(w, L"BUTTON", tr(L"Remove", L"Убрать"), WS_TABSTOP, 153, 151, 76, 32, noneId);
            d->ok =
                ui.add(w, L"BUTTON", tr(L"OK", L"ОК"), WS_TABSTOP | BS_DEFPUSHBUTTON, 247, 151, 70, 32, IDOK);
            ui.add(w, L"BUTTON", tr(L"Cancel", L"Отмена"), WS_TABSTOP, 325, 151, 75, 32, IDCANCEL);
            if (!ui.complete(7))
                return -1;
            if (!SetWindowSubclass(d->edit, fieldProc, 1, reinterpret_cast<DWORD_PTR>(d)))
                return -1;
            ui.layout(GetDpiForWindow(w));
            setCandidate(*d, *d->current);
            ui.applyTheme(w);
            return 0;
        }
        case captureRegisteredHotkey:
            if (GetFocus() == d->edit)
                setCandidate(*d, *d->current);
            return 0;
        case WM_COMMAND:
            switch (LOWORD(wp)) {
                case defaultId:
                    setCandidate(*d, {});
                    SetFocus(d->edit);
                    return 0;
                case noneId:
                    setCandidate(*d, {0, 0});
                    SetFocus(d->edit);
                    return 0;
                case IDCANCEL:
                    DestroyWindow(w);
                    return 0;
                case IDOK:
                    if (save(*d))
                        DestroyWindow(w);
                    return 0;
            }
            break;
        case WM_NOTIFY:
            return d->ui.customDraw(reinterpret_cast<NMHDR*>(lp));
        case WM_ERASEBKGND: {
            RECT r{};
            GetClientRect(w, &r);
            FillRect(reinterpret_cast<HDC>(wp), &r, d->ui.brush());
            return 1;
        }
        case WM_SETTINGCHANGE:
        case WM_THEMECHANGED:
        case WM_SYSCOLORCHANGE:
            d->ui.applyTheme(w);
            return 0;
        case WM_CTLCOLORBTN:
            if (d->ui.dark)
                return d->ui.staticColor(reinterpret_cast<HDC>(wp), d->ui.foreground());
            break;
        case WM_CTLCOLORSTATIC:
            if (reinterpret_cast<HWND>(lp) == d->status) {
                HDC dc = reinterpret_cast<HDC>(wp);
                HIGHCONTRASTW hc{sizeof(hc)};
                bool highContrast = SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0) &&
                                    (hc.dwFlags & HCF_HIGHCONTRASTON);
                COLORREF color = d->ui.foreground();
                if (!highContrast) {
                    if (d->availability == Availability::Available)
                        color = d->ui.dark ? RGB(108, 210, 140) : RGB(0, 115, 45);
                    else if (d->availability != Availability::Disabled)
                        color = d->ui.dark ? RGB(255, 145, 145) : RGB(180, 25, 25);
                }
                return d->ui.staticColor(dc, color);
            }
            return d->ui.staticColor(reinterpret_cast<HDC>(wp), d->ui.foreground());
        case WM_DPICHANGED:
            resizeDialog(w, d->ui, wp, lp);
            return 0;
        case DM_GETDEFID:
            return MAKELRESULT(IDOK, DC_HASDEFID);
        case WM_CLOSE:
            DestroyWindow(w);
            return 0;
    }
    return DefWindowProcW(w, msg, wp, lp);
}
} // namespace
void editHotkey(HWND owner, Hotkey& h, bool& registered) {
    WNDCLASSW c{};
    c.lpfnWndProc = proc;
    c.hInstance = GetModuleHandleW(nullptr);
    c.lpszClassName = L"TinyVSR.Hotkey";
    c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    c.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
    RegisterClassW(&c);
    Dialog d;
    d.owner = owner;
    d.current = &h;
    d.registered = &registered;
    HWND w = createCenteredDialog(owner, c.lpszClassName, tr(L"Hotkey", L"Горячая клавиша"), 420, 203, &d);
    modalLoop(owner, w, d.edit);
}
} // namespace tiny
