#pragma once
#include "common.h"
#include <commctrl.h>
#include <array>
#include <dwmapi.h>
#include <uxtheme.h>
namespace tiny {
// Dialog windows are owned by the tray and run on its UI thread.
inline HWND activeDialog = nullptr;
inline constexpr DWORD dialogStyle = WS_POPUP | WS_CAPTION | WS_SYSMENU;
inline constexpr DWORD dialogExStyle = WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT;
inline int px(int n, UINT dpi) {
    return MulDiv(n, static_cast<int>(dpi), 96);
}
inline bool highContrast() {
    HIGHCONTRASTW hc{sizeof(hc)};
    return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0) &&
           (hc.dwFlags & HCF_HIGHCONTRASTON);
}
inline bool darkApps() {
    if (highContrast())
        return false;
    DWORD light = 1, n = sizeof(light);
    return RegGetValueW(HKEY_CURRENT_USER,
                        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                        L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &n) == ERROR_SUCCESS &&
           !light;
}
struct DialogUi {
    struct Control {
        HWND hwnd;
        int x, y, w, h;
        bool bold;
    };
    std::array<Control, 12> controls{};
    size_t count = 0;
    HFONT normal = nullptr, title = nullptr;
    bool dark = false, applyingTheme = false;
    HBRUSH darkBrush = nullptr;
    ~DialogUi() {
        if (normal)
            DeleteObject(normal);
        if (title)
            DeleteObject(title);
        if (darkBrush)
            DeleteObject(darkBrush);
    }
    COLORREF background() const {
        return dark ? RGB(32, 32, 32) : GetSysColor(COLOR_WINDOW);
    }
    COLORREF foreground() const {
        return dark ? RGB(240, 240, 240) : GetSysColor(COLOR_WINDOWTEXT);
    }
    HBRUSH brush() const {
        return dark && darkBrush ? darkBrush : GetSysColorBrush(COLOR_WINDOW);
    }
    LRESULT staticColor(HDC dc, COLORREF color) const {
        SetTextColor(dc, color);
        SetBkColor(dc, background());
        SetBkMode(dc, TRANSPARENT);
        return reinterpret_cast<LRESULT>(brush());
    }
    void applyTheme(HWND w) {
        if (applyingTheme)
            return;
        applyingTheme = true;
        if (!darkBrush)
            darkBrush = CreateSolidBrush(RGB(32, 32, 32));
        dark = darkBrush && darkApps();
        BOOL enabled = dark ? TRUE : FALSE;
        // 20 is DWMWA_USE_IMMERSIVE_DARK_MODE. Older Windows 10 builds used 19.
        if (FAILED(DwmSetWindowAttribute(w, 20, &enabled, sizeof(enabled))))
            DwmSetWindowAttribute(w, 19, &enabled, sizeof(enabled));
        for (size_t i = 0; i < count; ++i) {
            wchar_t cls[32]{};
            GetClassNameW(controls[i].hwnd, cls, 32);
            if (_wcsicmp(cls, L"Button") == 0 || _wcsicmp(cls, WC_LINK) == 0)
                SetWindowTheme(controls[i].hwnd, dark ? L"DarkMode_Explorer" : nullptr, nullptr);
        }
        RedrawWindow(w, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
        applyingTheme = false;
    }
    // Keep native buttons and their keyboard semantics. Draw only their dark
    // appearance, rather than depending on undocumented theme colors.
    LRESULT customDraw(NMHDR* n) {
        if (!dark || !n || n->code != NM_CUSTOMDRAW)
            return CDRF_DODEFAULT;
        wchar_t cls[32]{};
        GetClassNameW(n->hwndFrom, cls, 32);
        auto cd = reinterpret_cast<NMCUSTOMDRAW*>(n);
        if (_wcsicmp(cls, WC_LINK) == 0) {
            if (cd->dwDrawStage == CDDS_PREPAINT)
                return CDRF_NOTIFYITEMDRAW;
            if (cd->dwDrawStage == CDDS_ITEMPREPAINT)
                SetTextColor(cd->hdc, RGB(117, 190, 255));
            return CDRF_DODEFAULT;
        }
        if (_wcsicmp(cls, L"Button") != 0 || cd->dwDrawStage != CDDS_PREPAINT)
            return CDRF_DODEFAULT;
        HDC dc = cd->hdc;
        RECT r = cd->rc;
        const bool disabled = !IsWindowEnabled(n->hwndFrom);
        const bool focus = GetFocus() == n->hwndFrom;
        const bool pressed = (cd->uItemState & CDIS_SELECTED) != 0;
        const bool hot = (cd->uItemState & CDIS_HOT) != 0;
        const bool primary = GetDlgCtrlID(n->hwndFrom) == IDOK;
        COLORREF fill = disabled  ? RGB(42, 42, 42)
                        : pressed ? RGB(70, 70, 70)
                        : hot     ? RGB(59, 59, 59)
                                  : RGB(46, 46, 46);
        COLORREF edge = (focus || primary) && !disabled ? RGB(96, 174, 243) : RGB(83, 83, 83);
        FillRect(dc, &r, brush());
        HBRUSH b = CreateSolidBrush(fill);
        HPEN p = CreatePen(PS_SOLID, 1, edge);
        auto ob = SelectObject(dc, b ? static_cast<HGDIOBJ>(b) : GetStockObject(BLACK_BRUSH));
        auto op = SelectObject(dc, p ? static_cast<HGDIOBJ>(p) : GetStockObject(WHITE_PEN));
        UINT dpi = GetDpiForWindow(n->hwndFrom);
        RoundRect(dc, r.left, r.top, r.right, r.bottom, px(8, dpi), px(8, dpi));
        SelectObject(dc, op);
        SelectObject(dc, ob);
        if (p)
            DeleteObject(p);
        if (b)
            DeleteObject(b);
        wchar_t text[128]{};
        GetWindowTextW(n->hwndFrom, text, 128);
        auto font = reinterpret_cast<HFONT>(SendMessageW(n->hwndFrom, WM_GETFONT, 0, 0));
        auto of = SelectObject(dc, font ? static_cast<HGDIOBJ>(font) : GetStockObject(DEFAULT_GUI_FONT));
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, disabled ? RGB(145, 145, 145) : foreground());
        DrawTextW(dc, text, -1, &r, DT_SINGLELINE | DT_CENTER | DT_VCENTER);
        SelectObject(dc, of);
        if (focus) {
            InflateRect(&r, -px(4, dpi), -px(4, dpi));
            DrawFocusRect(dc, &r);
        }
        return CDRF_SKIPDEFAULT;
    }
    HWND add(HWND parent, const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int width,
             int height, int id, bool bold = false) {
        if (count == controls.size())
            return nullptr;
        auto c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, parent,
                                 reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr),
                                 nullptr);
        if (c)
            controls[count++] = {c, x, y, width, height, bold};
        return c;
    }
    bool complete(size_t expected) const {
        return count == expected;
    }
    void layout(UINT dpi) {
        NONCLIENTMETRICSW metrics{};
        metrics.cbSize = sizeof(metrics);
        LOGFONTW font{};
        if (SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, dpi)) {
            font = metrics.lfMessageFont;
        } else if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0)) {
            font = metrics.lfMessageFont;
            font.lfHeight = MulDiv(font.lfHeight, static_cast<int>(dpi), static_cast<int>(GetDpiForSystem()));
            font.lfWidth = MulDiv(font.lfWidth, static_cast<int>(dpi), static_cast<int>(GetDpiForSystem()));
        } else {
            font.lfHeight = -px(12, dpi);
            wcscpy_s(font.lfFaceName, L"Segoe UI");
        }
        HFONT next = CreateFontIndirectW(&font);
        font.lfWeight = FW_BOLD;
        font.lfHeight = -px(23, dpi);
        HFONT nextTitle = CreateFontIndirectW(&font);
        for (size_t i = 0; i < count; ++i) {
            auto c = controls[i];
            HFONT f = c.bold ? nextTitle : next;
            SendMessageW(c.hwnd, WM_SETFONT,
                         f ? reinterpret_cast<WPARAM>(f)
                           : reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),
                         TRUE);
            SetWindowPos(c.hwnd, nullptr, px(c.x, dpi), px(c.y, dpi), px(c.w, dpi), px(c.h, dpi),
                         SWP_NOZORDER | SWP_NOACTIVATE);
        }
        if (normal)
            DeleteObject(normal);
        if (title)
            DeleteObject(title);
        normal = next;
        title = nextTitle;
    }
};
inline RECT dialogMonitor() {
    POINT p{};
    GetCursorPos(&p);
    MONITORINFO info{sizeof(info)};
    if (GetMonitorInfoW(MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST), &info))
        return info.rcWork;
    RECT r{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &r, 0);
    return r;
}
inline HWND createCenteredDialog(HWND owner, const wchar_t* cls, const wchar_t* caption, int width,
                                 int height, void* data) {
    RECT work = dialogMonitor();
    // Start on the intended monitor so GetDpiForWindow gives that monitor's DPI.
    HWND w = CreateWindowExW(dialogExStyle, cls, caption, dialogStyle, work.left, work.top, 1, 1, owner,
                             nullptr, GetModuleHandleW(nullptr), data);
    if (!w)
        return nullptr;
    UINT dpi = GetDpiForWindow(w);
    RECT r{0, 0, px(width, dpi), px(height, dpi)};
    AdjustWindowRectExForDpi(&r, dialogStyle, FALSE, dialogExStyle, dpi);
    int ww = r.right - r.left, hh = r.bottom - r.top;
    SetWindowPos(w, nullptr, work.left + (work.right - work.left - ww) / 2,
                 work.top + (work.bottom - work.top - hh) / 2, ww, hh, SWP_NOZORDER | SWP_NOACTIVATE);
    return w;
}
inline void resizeDialog(HWND w, DialogUi& ui, WPARAM wp, LPARAM lp) {
    auto r = reinterpret_cast<const RECT*>(lp);
    SetWindowPos(w, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    ui.layout(LOWORD(wp));
}
inline void modalLoop(HWND owner, HWND w, HWND focus) {
    if (!w)
        return;
    activeDialog = w;
    EnableWindow(owner, FALSE);
    ShowWindow(w, SW_SHOW);
    SetForegroundWindow(w);
    if (focus)
        SetFocus(focus);
    MSG msg{};
    while (IsWindow(w)) {
        int r = GetMessageW(&msg, nullptr, 0, 0);
        if (r <= 0) {
            if (r == 0)
                PostQuitMessage(static_cast<int>(msg.wParam));
            break;
        }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE && !(GetKeyState(VK_CONTROL) & 0x8000) &&
            !(GetKeyState(VK_SHIFT) & 0x8000) && !(GetKeyState(VK_MENU) & 0x8000) &&
            (msg.hwnd == w || IsChild(w, msg.hwnd))) {
            DestroyWindow(w);
            continue;
        }
        if (!IsDialogMessageW(w, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    if (IsWindow(w))
        DestroyWindow(w);
    activeDialog = nullptr;
    EnableWindow(owner, TRUE);
}
} // namespace tiny
