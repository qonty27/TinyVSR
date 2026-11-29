#include "about_dialog.h"
#include "dialog_ui.h"
#include "language.h"
#include "tinyvsr_version.h"
#include <shellapi.h>
namespace tiny {
namespace {
constexpr int linkId = 201;
struct About {
    DialogUi ui;
    HWND iconControl = nullptr, ok = nullptr;
    HICON icon = nullptr;
    ~About() {
        if (icon)
            DestroyIcon(icon);
    }
    void updateIcon(UINT dpi) {
        int size = px(64, dpi);
        HICON next = static_cast<HICON>(
            LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101), IMAGE_ICON, size, size, 0));
        if (!next)
            next = CopyIcon(LoadIconW(nullptr, IDI_APPLICATION));
        SendMessageW(iconControl, STM_SETICON, reinterpret_cast<WPARAM>(next), 0);
        if (icon)
            DestroyIcon(icon);
        icon = next;
    }
};
LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    auto d = reinterpret_cast<About*>(GetWindowLongPtrW(w, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        d = static_cast<About*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(d));
        return DefWindowProcW(w, msg, wp, lp);
    }
    if (!d)
        return DefWindowProcW(w, msg, wp, lp);
    switch (msg) {
        case WM_CREATE: {
            auto& ui = d->ui;
            d->iconControl =
                ui.add(w, L"STATIC", L"", SS_ICON | SS_REALSIZECONTROL | SS_CENTERIMAGE, 20, 24, 64, 64, 0);
            ui.add(w, L"STATIC", L"TinyVSR", 0, 104, 20, 296, 35, 0, true);
            ui.add(w, L"STATIC", tr(L"Version " TINYVSR_VERSION_WSTR, L"Версия " TINYVSR_VERSION_WSTR), 0,
                   104, 58, 296, 24, 0);
            ui.add(w, L"STATIC",
                   tr(L"Native utility for controlling NVIDIA RTX Video Super Resolution.",
                      L"Нативная утилита управления NVIDIA RTX Video Super Resolution."),
                   SS_LEFT, 104, 90, 296, 56, 0);
            ui.add(w, WC_LINK,
                   L"<a href=\"https://github.com/qonty27/TinyVSR\">github.com/qonty27/TinyVSR</a>",
                   WS_TABSTOP, 104, 150, 296, 26, linkId);
            ui.add(w, L"STATIC",
                   tr(L"Thanks to Alex-D-Green / VsrSwitcher (MIT).",
                      L"Благодарность Alex-D-Green / VsrSwitcher (MIT)."),
                   SS_LEFT, 104, 187, 296, 46, 0);
            ui.add(
                w, L"STATIC",
                tr(L"MIT License · Copyright (c) 2026 qonty27", L"Лицензия MIT · Copyright (c) 2026 qonty27"),
                SS_LEFT, 104, 239, 296, 35, 0);
            d->ok = ui.add(w, L"BUTTON", tr(L"Close", L"Закрыть"), WS_TABSTOP | BS_DEFPUSHBUTTON, 310, 285,
                           90, 32, IDOK);
            if (!ui.complete(8))
                return -1;
            auto dpi = GetDpiForWindow(w);
            ui.layout(dpi);
            d->updateIcon(dpi);
            ui.applyTheme(w);
            return 0;
        }
        case WM_NOTIFY: {
            auto n = reinterpret_cast<NMHDR*>(lp);
            if (n && n->idFrom == linkId && (n->code == NM_CLICK || n->code == NM_RETURN)) {
                ShellExecuteW(w, L"open", L"https://github.com/qonty27/TinyVSR", nullptr, nullptr,
                              SW_SHOWNORMAL);
                return 0;
            }
            return d->ui.customDraw(n);
        }
        case WM_COMMAND:
            if (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL) {
                DestroyWindow(w);
                return 0;
            }
            break;
        case WM_CTLCOLORBTN:
            if (d->ui.dark)
                return d->ui.staticColor(reinterpret_cast<HDC>(wp), d->ui.foreground());
            break;
        case WM_CTLCOLORSTATIC:
            return d->ui.staticColor(reinterpret_cast<HDC>(wp), d->ui.foreground());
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
        case WM_DPICHANGED:
            resizeDialog(w, d->ui, wp, lp);
            d->updateIcon(LOWORD(wp));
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
void showAbout(HWND owner) {
    WNDCLASSW c{};
    c.lpfnWndProc = proc;
    c.hInstance = GetModuleHandleW(nullptr);
    c.lpszClassName = L"TinyVSR.About";
    c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    c.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
    RegisterClassW(&c);
    About d;
    HWND w = createCenteredDialog(owner, c.lpszClassName, tr(L"About TinyVSR", L"О программе TinyVSR"), 420,
                                  337, &d);
    modalLoop(owner, w, d.ok);
}
} // namespace tiny
