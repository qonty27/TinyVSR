#include "common.h"
#include "tray_app.h"
#include "vsr_controller.h"
#include <shellapi.h>
#include <commctrl.h>
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    int count = 0;
    auto raw = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!raw)
        return 1;
    std::vector<std::wstring> args;
    for (int i = 1; i < count; ++i)
        args.emplace_back(raw[i]);
    LocalFree(raw);
    try {
        if (args.empty()) {
            INITCOMMONCONTROLSEX c{sizeof(c), ICC_WIN95_CLASSES | ICC_LINK_CLASS};
            InitCommonControlsEx(&c);
            return tiny::runTray();
        }
        if (args.size() == 1 && tiny::asciiLower(args[0]) == L"--exit")
            return tiny::stopTray();
        // Preserve inherited pipes/files (including the tray worker's stdout).
        // Only attach/open CONOUT$ when no usable standard output is present.
        auto usable = [](HANDLE h) {
            if (!h || h == INVALID_HANDLE_VALUE)
                return false;
            SetLastError(ERROR_SUCCESS);
            return GetFileType(h) != FILE_TYPE_UNKNOWN || GetLastError() == ERROR_SUCCESS;
        };
        tiny::Handle console;
        if (!usable(GetStdHandle(STD_OUTPUT_HANDLE))) {
            AttachConsole(ATTACH_PARENT_PROCESS);
            if (!usable(GetStdHandle(STD_OUTPUT_HANDLE))) {
                console.reset(CreateFileW(L"CONOUT$", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                          nullptr, OPEN_EXISTING, 0, nullptr));
                if (console && console.get() != INVALID_HANDLE_VALUE)
                    SetStdHandle(STD_OUTPUT_HANDLE, console.get());
            }
        }
        return tiny::cli(std::move(args));
    } catch (const std::exception& e) {
        if (args.empty())
            MessageBoxW(nullptr, tiny::widen(e.what()).c_str(), L"TinyVSR", MB_ICONERROR);
        return 4;
    }
}
