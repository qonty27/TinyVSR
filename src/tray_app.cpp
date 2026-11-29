#include "tray_app.h"
#include "common.h"
#include "vsr_registry.h"
#include "vsr_watcher.h"
#include "autostart.h"
#include "hotkey.h"
#include "language.h"
#include "dialog_ui.h"
#include "about_dialog.h"
#include <shellapi.h>
#include <array>
#include <algorithm>
namespace tiny {
namespace {
constexpr UINT trayMessage = WM_APP + 1;
constexpr GUID trayGuid = {0x8eac9f35, 0x2e31, 0x4bd7, {0xa1, 0x63, 0x64, 0x12, 0x6a, 0x4d, 0x1b, 0x7a}};
enum : UINT {
    toggle = 100,
    qualityBase = 110,
    gpuBase = 120,
    indicator = 130,
    startup,
    shortcut,
    settings,
    about,
    quit,
    languageRussian = 140,
    languageEnglish
};
struct MenuCloser {
    void operator()(HMENU h) const noexcept {
        if (h)
            DestroyMenu(h);
    }
};
using Menu = std::unique_ptr<std::remove_pointer_t<HMENU>, MenuCloser>;
struct IconCloser {
    void operator()(HICON h) const noexcept {
        if (h)
            DestroyIcon(h);
    }
};
using Icon = std::unique_ptr<std::remove_pointer_t<HICON>, IconCloser>;
Icon loadIcon(bool on) {
    int size = GetSystemMetrics(SM_CXSMICON);
    auto h = static_cast<HICON>(
        LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(on ? 101 : 102), IMAGE_ICON, size, size, 0));
    if (!h)
        h = CopyIcon(LoadIconW(nullptr, on ? IDI_INFORMATION : IDI_APPLICATION));
    return Icon(h);
}
struct App {
    HWND hwnd = nullptr;
    UINT taskbar = 0;
    NOTIFYICONDATAW nid{};
    bool added = false, closing = false, menuOpen = false;
    Hotkey hotkey;
    bool hotkeyRegistered = false;
    Icon on = loadIcon(true), off = loadIcon(false);
    Handle exit;
    Handle child;
    Handle pipe;
    std::string response;
    ULONGLONG started = 0;
    std::optional<State> state;
    std::unique_ptr<Watcher> watcher;
    HMODULE theme = nullptr;
    bool menuThemeSupported = false;
    bool applyingMenuTheme = false;
    std::optional<bool> appliedMenuDark;
    ~App() {
        watcher.reset();
        if (child) {
            TerminateProcess(child.get(), 4);
            WaitForSingleObject(child.get(), 2000);
        }
        if (added)
            Shell_NotifyIconW(NIM_DELETE, &nid);
        if (hwnd && hotkeyRegistered)
            UnregisterHotKey(hwnd, 1);
        if (theme)
            FreeLibrary(theme);
    }
    void initTheme() {
        theme = LoadLibraryExW(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        // Ordinal 135 changed signature in Windows 10 1903.
        using RtlGetVersionFn = LONG(WINAPI*)(OSVERSIONINFOW*);
        auto fn = reinterpret_cast<RtlGetVersionFn>(
            GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"));
        OSVERSIONINFOW v{};
        v.dwOSVersionInfoSize = sizeof(v);
        menuThemeSupported = theme && fn && fn(&v) == 0 && v.dwBuildNumber >= 18362;
        if (menuThemeSupported) {
            using Mode = int(WINAPI*)(int);
            auto mode = reinterpret_cast<Mode>(GetProcAddress(theme, MAKEINTRESOURCEA(135)));
            if (mode)
                mode(darkApps() ? 2 : 0); // ForceDark or Default.
        }
    }
    void applyThemeToWindow(bool force = false) {
        if (!menuThemeSupported || !hwnd || applyingMenuTheme)
            return;
        const bool dark = darkApps();
        if (!force && appliedMenuDark == dark)
            return;

        // SetWindowTheme can synchronously send WM_THEMECHANGED.
        applyingMenuTheme = true;
        using Mode = int(WINAPI*)(int);
        using AllowWindow = BOOL(WINAPI*)(HWND, BOOL);
        using RefreshPolicy = void(WINAPI*)();
        auto mode = reinterpret_cast<Mode>(GetProcAddress(theme, MAKEINTRESOURCEA(135)));
        auto allow = reinterpret_cast<AllowWindow>(GetProcAddress(theme, MAKEINTRESOURCEA(133)));
        auto refreshPolicy = reinterpret_cast<RefreshPolicy>(GetProcAddress(theme, MAKEINTRESOURCEA(104)));

        // The process preference and owner HWND must agree with the app theme.
        // Use Default in light/high-contrast mode to restore system rendering.
        if (mode)
            mode(dark ? 2 : 0);
        if (refreshPolicy)
            refreshPolicy();
        if (allow)
            allow(hwnd, dark ? TRUE : FALSE);
        SetWindowTheme(hwnd, dark ? L"DarkMode_Explorer" : nullptr, nullptr);
        BOOL enabled = dark ? TRUE : FALSE;
        if (FAILED(DwmSetWindowAttribute(hwnd, 20, &enabled, sizeof(enabled))))
            DwmSetWindowAttribute(hwnd, 19, &enabled, sizeof(enabled));
        flushMenuThemes();
        appliedMenuDark = dark;
        applyingMenuTheme = false;
    }
    void flushMenuThemes() const {
        if (!menuThemeSupported)
            return;
        using Flush = void(WINAPI*)();
        auto flush = reinterpret_cast<Flush>(GetProcAddress(theme, MAKEINTRESOURCEA(136)));
        if (flush)
            flush();
    }
    void refresh() {
        try {
            state = readState();
        } catch (...) {
            state.reset();
        }
        bool enabled = state && state->quality != 0;
        std::wstring tip = L"TinyVSR: ";
        if (!state)
            tip += tr(L"NVIDIA unavailable", L"NVIDIA недоступна");
        else if (!enabled)
            tip += tr(L"OFF", L"ВЫКЛ");
        else if (state->quality == 5)
            tip += tr(L"ON (Auto)", L"ВКЛ (Авто)");
        else
            tip +=
                std::wstring(tr(L"ON (Quality ", L"ВКЛ (Качество ")) + std::to_wstring(state->quality) + L")";
        // Always refresh the menu's state, but only send changed presentation to Explorer.
        HICON icon = enabled ? on.get() : off.get();
        if (added && nid.hIcon == icon && tip == nid.szTip)
            return;
        nid.hIcon = icon;
        wcsncpy_s(nid.szTip, tip.c_str(), _TRUNCATE);
        nid.uFlags = NIF_GUID | NIF_MESSAGE | NIF_ICON | NIF_TIP;
        if (!added) {
            added = Shell_NotifyIconW(NIM_ADD, &nid) != FALSE;
        } else if (!Shell_NotifyIconW(NIM_MODIFY, &nid)) {
            added = Shell_NotifyIconW(NIM_ADD, &nid) != FALSE;
        }
    }
    void balloon(const std::wstring& text) {
        if (!added)
            return;
        auto n = nid;
        n.uFlags = NIF_GUID | NIF_INFO;
        n.dwInfoFlags = NIIF_WARNING;
        wcscpy_s(n.szInfoTitle, L"TinyVSR");
        wcsncpy_s(n.szInfo, text.c_str(), _TRUNCATE);
        Shell_NotifyIconW(NIM_MODIFY, &n);
    }
    void launch(const std::wstring& command) {
        if (child || closing)
            return;
        SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
        HANDLE r = nullptr, w = nullptr;
        if (!CreatePipe(&r, &w, &sa, 0))
            throw std::runtime_error("Cannot create worker pipe");
        Handle reader(r), writer(w);
        if (!SetHandleInformation(reader.get(), HANDLE_FLAG_INHERIT, 0))
            throw std::runtime_error("Cannot configure pipe");
        Handle input(CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING,
                                 0, nullptr));
        if (!input || input.get() == INVALID_HANDLE_VALUE)
            throw std::runtime_error("Cannot open worker stdin");
        SIZE_T bytes = 0;
        InitializeProcThreadAttributeList(nullptr, 1, 0, &bytes);
        std::vector<unsigned char> buffer(bytes);
        auto attrs = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(buffer.data());
        if (!InitializeProcThreadAttributeList(attrs, 1, 0, &bytes))
            throw std::runtime_error("Cannot initialize process attributes");
        struct AttrGuard {
            LPPROC_THREAD_ATTRIBUTE_LIST p;
            ~AttrGuard() {
                DeleteProcThreadAttributeList(p);
            }
        } guard{attrs};
        HANDLE inherited[] = {writer.get(), input.get()};
        if (!UpdateProcThreadAttribute(attrs, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherited,
                                       sizeof(inherited), nullptr, nullptr))
            throw std::runtime_error("Cannot restrict handle inheritance");
        STARTUPINFOEXW si{};
        si.StartupInfo.cb = sizeof(si);
        si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
        si.StartupInfo.hStdInput = input.get();
        si.StartupInfo.hStdOutput = writer.get();
        si.StartupInfo.hStdError = writer.get();
        si.lpAttributeList = attrs;
        PROCESS_INFORMATION pi{};
        auto exe = exePath();
        auto line = L"\"" + exe + L"\" " + command;
        if (!CreateProcessW(exe.c_str(), line.data(), nullptr, nullptr, TRUE,
                            CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT, nullptr, nullptr,
                            &si.StartupInfo, &pi))
            throw std::runtime_error("Cannot start worker: " + std::to_string(GetLastError()));
        Handle thread(pi.hThread);
        child.reset(pi.hProcess);
        pipe = std::move(reader);
        response.clear();
        started = GetTickCount64();
    }
    void drain() {
        if (!pipe)
            return;
        DWORD available = 0;
        while (PeekNamedPipe(pipe.get(), nullptr, 0, nullptr, &available, nullptr) && available) {
            char buf[1024];
            DWORD got = 0;
            if (!ReadFile(pipe.get(), buf, (std::min)(available, static_cast<DWORD>(sizeof(buf))), &got,
                          nullptr) ||
                !got)
                break;
            if (response.size() < 8192)
                response.append(buf, got);
        }
    }
    void tick() {
        if (exit && WaitForSingleObject(exit.get(), 0) == WAIT_OBJECT_0) {
            closing = true;
            if (activeDialog)
                PostMessageW(activeDialog, WM_CLOSE, 0, 0);
            else if (menuOpen)
                EndMenu();
        }
        if (child) {
            drain();
            bool timedOut = GetTickCount64() - started > 8000;
            if (timedOut)
                TerminateProcess(child.get(), 4);
            if (WaitForSingleObject(child.get(), 0) == WAIT_OBJECT_0) {
                drain();
                DWORD code = 4;
                GetExitCodeProcess(child.get(), &code);
                child.reset();
                pipe.reset();
                refresh();
                if (code && !closing)
                    balloon(timedOut ? tr(L"NVIDIA worker timed out", L"Истекло время ожидания NVIDIA")
                            : response.empty()
                                ? std::wstring(tr(L"NVIDIA worker failed", L"Ошибка операции NVIDIA"))
                                : (russian() ? std::wstring(L"Ошибка NVIDIA: ") + widen(response)
                                             : widen(response)));
            }
        }
        if (closing && !child && !menuOpen && !activeDialog)
            DestroyWindow(hwnd);
    }
    void showMenu() {
        if (closing)
            return;
        if (activeDialog) {
            SetForegroundWindow(activeDialog);
            return;
        }
        if (menuOpen)
            return;
        applyThemeToWindow();
        refresh();
        Menu menu(CreatePopupMenu()), q(CreatePopupMenu()), g(CreatePopupMenu()), lang(CreatePopupMenu());
        if (!menu || !q || !g || !lang)
            return;
        auto item = [](HMENU m, UINT id, const wchar_t* label, UINT flags = 0) {
            AppendMenuW(m, MF_STRING | flags, id, label);
        };
        UINT unavailable = (!state || child) ? MF_GRAYED : 0;
        auto label = std::wstring(L"Video Super Resolution");
        auto hot = hotkeyText(hotkey);
        if (!hot.empty())
            label += L"\t" + hot;
        item(menu.get(), toggle, label.c_str(), unavailable | (state && state->quality ? MF_CHECKED : 0));
        AppendMenuW(menu.get(), MF_SEPARATOR, 0, nullptr);
        const wchar_t* names[] = {tr(L"1 - Very low", L"1 - Очень низкое"), tr(L"2 - Low", L"2 - Низкое"),
                                  tr(L"3 - Medium", L"3 - Среднее"), tr(L"4 - High", L"4 - Высокое"),
                                  tr(L"Auto", L"Авто")};
        for (UINT i = 1; i <= 5; ++i)
            item(q.get(), qualityBase + i, names[i - 1], unavailable);
        DWORD selected = state ? state->quality : 0;
        if (!selected) {
            try {
                selected = lastQuality();
            } catch (...) {
            }
        }
        if (selected >= 1 && selected <= 5)
            CheckMenuRadioItem(q.get(), qualityBase + 1, qualityBase + 5, qualityBase + selected,
                               MF_BYCOMMAND);
        if (AppendMenuW(menu.get(), MF_POPUP | unavailable, reinterpret_cast<UINT_PTR>(q.get()),
                        tr(L"Quality", L"Качество")))
            q.release();
        const wchar_t* priorities[] = {tr(L"Low", L"Низкий"), tr(L"Medium", L"Средний"),
                                       tr(L"High", L"Высокий")};
        for (UINT i = 0; i < 3; ++i)
            item(g.get(), gpuBase + i, priorities[i], unavailable);
        if (state && state->gpu && *state->gpu <= 2)
            CheckMenuRadioItem(g.get(), gpuBase, gpuBase + 2, gpuBase + *state->gpu, MF_BYCOMMAND);
        if (AppendMenuW(menu.get(),
                        MF_POPUP | unavailable | ((!state || state->quality != 5) ? MF_GRAYED : 0),
                        reinterpret_cast<UINT_PTR>(g.get()),
                        tr(L"GPU priority (Auto only)", L"Приоритет ГП (только Авто)")))
            g.release();
        item(menu.get(), indicator,
             tr(L"Show status indicator on video", L"Показывать индикатор состояния на видео"),
             unavailable | (state && (state->flags & 0x100) ? MF_CHECKED : 0));
        AppendMenuW(menu.get(), MF_SEPARATOR, 0, nullptr);
        item(menu.get(), startup, tr(L"Start with Windows", L"Запускать вместе с Windows"),
             autostart() ? MF_CHECKED : 0);
        item(menu.get(), shortcut, tr(L"Hotkey...", L"Горячая клавиша..."));
        item(menu.get(), settings, tr(L"Tray icon settings...", L"Настройки значков панели задач..."));
        item(lang.get(), languageRussian, L"Русский");
        item(lang.get(), languageEnglish, L"English");
        CheckMenuRadioItem(lang.get(), languageRussian, languageEnglish,
                           russian() ? languageRussian : languageEnglish, MF_BYCOMMAND);
        if (AppendMenuW(menu.get(), MF_POPUP, reinterpret_cast<UINT_PTR>(lang.get()),
                        tr(L"Language", L"Язык")))
            lang.release();
        item(menu.get(), about, tr(L"About TinyVSR...", L"О программе TinyVSR..."));
        AppendMenuW(menu.get(), MF_SEPARATOR, 0, nullptr);
        item(menu.get(), quit, tr(L"Exit", L"Выход"));
        flushMenuThemes();
        POINT p{};
        GetCursorPos(&p);
        SetForegroundWindow(hwnd);
        menuOpen = true;
        UINT id = TrackPopupMenuEx(menu.get(), TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, p.x, p.y, hwnd,
                                   nullptr);
        menuOpen = false;
        PostMessageW(hwnd, WM_NULL, 0, 0);
        if (!closing)
            command(id);
    }
    void command(UINT id) {
        if (!id || closing || activeDialog)
            return;
        if (id == toggle)
            launch(L"--toggle");
        else if (id > qualityBase && id <= qualityBase + 5)
            launch(L"--quality " + std::to_wstring(id - qualityBase));
        else if (id >= gpuBase && id < gpuBase + 3)
            launch(L"--gpu-util " + std::to_wstring(id - gpuBase));
        else if (id == indicator)
            launch(L"--indicator toggle");
        else if (id == startup)
            setAutostart(!autostart());
        else if (id == shortcut)
            editHotkey(hwnd, hotkey, hotkeyRegistered);
        else if (id == settings)
            ShellExecuteW(hwnd, L"open", L"ms-settings:taskbar", nullptr, nullptr, SW_SHOWNORMAL);
        else if (id >= languageRussian && id <= languageEnglish) {
            setLanguage(id == languageRussian ? Language::Russian : Language::English);
            refresh();
        } else if (id == about)
            showAbout(hwnd);
        else if (id == quit)
            closing = true;
    }
};
LRESULT CALLBACK wndProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    auto a = reinterpret_cast<App*>(GetWindowLongPtrW(w, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        a = static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        a->hwnd = w;
        SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(a));
        return TRUE;
    }
    if (!a)
        return DefWindowProcW(w, msg, wp, lp);
    try {
        if (msg == WM_SETTINGCHANGE || msg == WM_THEMECHANGED || msg == WM_SYSCOLORCHANGE) {
            a->applyThemeToWindow(true);
            return 0;
        }
        if (msg == a->taskbar) {
            a->added = false;
            a->refresh();
            return 0;
        }
        if (msg == changedMessage) {
            a->refresh();
            return 0;
        }
        if (msg == WM_TIMER) {
            a->tick();
            return 0;
        }
        if (msg == WM_HOTKEY) {
            if (wp == 1) {
                if (activeDialog)
                    SendMessageW(activeDialog, captureRegisteredHotkey, 0, 0);
                else if (!a->menuOpen)
                    a->launch(L"--toggle");
            }
            return 0;
        }
        if (msg == trayMessage) {
            if (lp == WM_LBUTTONUP) {
                if (activeDialog)
                    SetForegroundWindow(activeDialog);
                else if (!a->menuOpen)
                    a->launch(L"--toggle");
            } else if (lp == WM_RBUTTONUP)
                a->showMenu();
            return 0;
        }
        if (msg == WM_CLOSE) {
            a->closing = true;
            if (activeDialog)
                PostMessageW(activeDialog, WM_CLOSE, 0, 0);
            return 0;
        }
        if (msg == WM_DESTROY) {
            a->watcher.reset();
            KillTimer(w, 1);
            UnregisterHotKey(w, 1);
            a->hotkeyRegistered = false;
            if (a->added) {
                Shell_NotifyIconW(NIM_DELETE, &a->nid);
                a->added = false;
            }
            a->hwnd = nullptr;
            PostQuitMessage(0);
            return 0;
        }
    } catch (const std::exception& e) {
        a->balloon(widen(e.what()));
    }
    return DefWindowProcW(w, msg, wp, lp);
}
} // namespace
int runTray() {
    Handle mutex(CreateMutexW(nullptr, TRUE, trayMutex));
    DWORD err = GetLastError();
    if (!mutex)
        throw std::runtime_error("Tray mutex failed");
    if (err == ERROR_ALREADY_EXISTS)
        return 0;
    // Release only after App and its watcher/worker have been destroyed.
    struct ReleaseOnExit {
        HANDLE handle;
        ~ReleaseOnExit() {
            ReleaseMutex(handle);
        }
    } release{mutex.get()};
    loadLanguage();
    App a;
    a.exit.reset(CreateEventW(nullptr, TRUE, FALSE, exitEvent));
    if (!a.exit)
        throw std::runtime_error("Exit event failed");
    a.initTheme();
    a.taskbar = RegisterWindowMessageW(L"TaskbarCreated");
    WNDCLASSW wc{};
    wc.lpfnWndProc = wndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"TinyVSR.Tray.Window";
    if (!RegisterClassW(&wc))
        throw std::runtime_error("Register tray window failed");
    HWND w = CreateWindowExW(WS_EX_TOOLWINDOW, wc.lpszClassName, L"TinyVSR", WS_POPUP, 0, 0, 0, 0, nullptr,
                             nullptr, wc.hInstance, &a);
    if (!w)
        throw std::runtime_error("Tray window creation failed");
    a.applyThemeToWindow(true);
    a.nid.cbSize = sizeof(a.nid);
    a.nid.hWnd = w;
    a.nid.uID = 1;
    a.nid.guidItem = trayGuid;
    a.nid.uCallbackMessage = trayMessage;
    a.refresh();
    a.hotkey = loadHotkey();
    a.hotkeyRegistered = a.hotkey.key && registerHotkey(w, a.hotkey);
    if (a.hotkey.key && !a.hotkeyRegistered)
        a.balloon(tr(L"Global hotkey is already in use.", L"Горячая клавиша уже используется."));
    a.watcher = std::make_unique<Watcher>(w);
    if (!SetTimer(w, 1, 50, nullptr))
        throw std::runtime_error("Tray timer failed");
    MSG msg{};
    int status;
    while ((status = GetMessageW(&msg, nullptr, 0, 0)) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return status < 0 ? 4 : 0;
}
int stopTray() {
    Handle mutex(OpenMutexW(SYNCHRONIZE | MUTEX_MODIFY_STATE, FALSE, trayMutex));
    if (!mutex)
        return GetLastError() == ERROR_FILE_NOT_FOUND ? 0 : 4;
    ULONGLONG deadline = GetTickCount64() + 10000;
    for (;;) {
        Handle event(OpenEventW(EVENT_MODIFY_STATE, FALSE, exitEvent));
        if (event) {
            if (!SetEvent(event.get()))
                return 4;
            break;
        }
        auto r = WaitForSingleObject(mutex.get(), 50);
        if (r == WAIT_OBJECT_0 || r == WAIT_ABANDONED) {
            ReleaseMutex(mutex.get());
            return 0;
        }
        if (r == WAIT_FAILED || GetTickCount64() >= deadline)
            return 4;
    }
    auto now = GetTickCount64();
    auto r = WaitForSingleObject(mutex.get(), now >= deadline ? 0 : static_cast<DWORD>(deadline - now));
    if (r == WAIT_OBJECT_0 || r == WAIT_ABANDONED) {
        ReleaseMutex(mutex.get());
        return 0;
    }
    return 4;
}
} // namespace tiny
