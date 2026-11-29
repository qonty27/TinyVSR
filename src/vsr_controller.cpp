#include "vsr_controller.h"
#include "nv_cpl.h"
#include "tinyvsr_version.h"
#include <algorithm>
#include <iostream>
namespace tiny {
static void output(const std::string& s) {
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if (!h || h == INVALID_HANDLE_VALUE)
        return;
    DWORD mode = 0;
    if (GetConsoleMode(h, &mode)) {
        auto w = widen(s);
        DWORD n = 0;
        WriteConsoleW(h, w.data(), static_cast<DWORD>(w.size()), &n, nullptr);
    } else {
        size_t offset = 0;
        while (offset < s.size()) {
            DWORD n = 0;
            if (!WriteFile(h, s.data() + offset, static_cast<DWORD>(s.size() - offset), &n, nullptr) || !n)
                break;
            offset += n;
        }
    }
}
static std::string escape(const std::string& s) {
    std::string o;
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') {
            o += '\\';
            o += c;
        } else if (c < 32)
            o += ' ';
        else
            o += c;
    }
    return o;
}
static DWORD level(const std::wstring& s, bool gpu) {
    const std::vector<std::wstring> labels =
        gpu ? std::vector<std::wstring>{L"low", L"medium", L"high"}
            : std::vector<std::wstring>{L"off", L"verylow", L"low", L"medium", L"high", L"auto"};
    for (DWORD i = 0; i < labels.size(); ++i)
        if (s == labels[i] || s == std::to_wstring(i))
            return i;
    throw std::invalid_argument("Invalid level");
}
int cli(std::vector<std::wstring> args) {
    const auto isJson = [](const std::wstring& arg) { return asciiLower(arg) == L"--json"; };
    bool json = std::any_of(args.begin(), args.end(), isJson);
    args.erase(std::remove_if(args.begin(), args.end(), isJson), args.end());
    if (!args.empty()) {
        args[0] = asciiLower(args[0]);
        const auto& cmd = args[0];
        if (args.size() > 1 &&
            (cmd == L"--quality" || cmd == L"--on" || cmd == L"--gpu-util" || cmd == L"--indicator"))
            args[1] = asciiLower(args[1]);
    }
    try {
        auto cmd = args.empty() ? L"--status" : args[0];
        if (cmd == L"--help") {
            output(json ? "{\"usage\":\"--status --doctor --toggle --on [level] --off --quality level "
                          "--gpu-util level --indicator on|off|toggle --exit\"}\n"
                        : "--status --doctor --toggle --on [level] --off --quality level --gpu-util level "
                          "--indicator on|off|toggle --exit\n");
            return 0;
        }
        if (cmd == L"--version") {
            output(json ? "{\"version\":\"" TINYVSR_VERSION_STR "\"}\n"
                        : "TinyVSR " TINYVSR_VERSION_STR "\n");
            return 0;
        }
        bool read = cmd == L"--status" || cmd == L"--doctor";
        if ((read || cmd == L"--toggle" || cmd == L"--off") && args.size() > 1)
            throw std::invalid_argument("Unexpected argument");
        if (cmd == L"--on" && args.size() > 2)
            throw std::invalid_argument("Unexpected argument");
        if ((cmd == L"--quality" || cmd == L"--gpu-util" || cmd == L"--indicator") && args.size() != 2)
            throw std::invalid_argument("Expected one argument");
        if (!read && cmd != L"--toggle" && cmd != L"--on" && cmd != L"--off" && cmd != L"--quality" &&
            cmd != L"--gpu-util" && cmd != L"--indicator")
            throw std::invalid_argument("Unknown command");
        // Validate values before touching NVIDIA hardware, including on unsupported PCs.
        if (cmd == L"--quality")
            level(args[1], false);
        if (cmd == L"--gpu-util")
            level(args[1], true);
        if (cmd == L"--on" && args.size() == 2 && !level(args[1], false))
            throw std::invalid_argument("Use --off");
        if (cmd == L"--indicator" && args[1] != L"on" && args[1] != L"off" && args[1] != L"toggle")
            throw std::invalid_argument("Expected on, off or toggle");
        // Serialize all TinyVSR workers, including CLI callers.
        Handle lock(CreateMutexW(nullptr, FALSE, L"Local\\TinyVSR.Worker"));
        if (!lock)
            throw std::runtime_error("Worker mutex unavailable");
        auto wait = WaitForSingleObject(lock.get(), 8000);
        if (wait != WAIT_OBJECT_0 && wait != WAIT_ABANDONED)
            throw std::runtime_error("Worker busy");
        struct Unlock {
            HANDLE h;
            ~Unlock() {
                ReleaseMutex(h);
            }
        } unlock{lock.get()};
        auto state = readState();
        NvCpl api;
        auto live = verify(api, state);
        if (!read) {
            DWORD id = qualityId, target = state.quality, old = state.quality;
            if (cmd == L"--toggle")
                target = old ? 0 : lastQuality();
            else if (cmd == L"--off")
                target = 0;
            else if (cmd == L"--on") {
                target = args.size() == 2 ? level(args[1], false) : lastQuality();
                if (!target)
                    throw std::invalid_argument("Use --off");
            } else if (cmd == L"--quality")
                target = level(args[1], false);
            else if (cmd == L"--gpu-util") {
                id = gpuId;
                old = live.gpu;
                target = level(args[1], true);
            } else if (cmd == L"--indicator") {
                id = flagsId;
                old = live.flags;
                auto v = args[1];
                if (v == L"toggle")
                    target = old ^ indicatorBit;
                else if (v == L"on")
                    target = old | indicatorBit;
                else if (v == L"off")
                    target = old & ~indicatorBit;
                else
                    throw std::invalid_argument("Expected on, off or toggle");
            }
            // Refuse if settings changed since the compatibility snapshot.
            auto current = verify(api, readAdapter(state.path));
            if (current.quality != live.quality || current.gpu != live.gpu || current.flags != live.flags)
                throw std::runtime_error("Concurrent NVIDIA change; retry");
            if (target != old) {
                api.set(id, target);
                if (id == qualityId && target == 0 && old)
                    rememberQuality(old);
            }
            auto q = api.get(qualityId), g = api.get(gpuId), f = api.get(flagsId);
            if (!q || !g || !f)
                throw std::runtime_error("NVIDIA readback failed; state may have changed");
            live = {*q, *g, *f};
        }
        std::string values =
            "\"quality\":" + std::to_string(live.quality) + ",\"gpu\":" + std::to_string(live.gpu) +
            ",\"flags\":" + std::to_string(live.flags) +
            ",\"compatible\":true,\"productWarning\":" + (api.expectedProduct ? "false" : "true");
        output(json ? "{" + values + "}\n"
                    : "Quality: " + std::to_string(live.quality) + "; GPU: " + std::to_string(live.gpu) +
                          "; flags: " + std::to_string(live.flags) +
                          (api.expectedProduct ? "\n" : "; warning: unexpected DLL product\n"));
        return 0;
    } catch (const std::invalid_argument& e) {
        output(json ? "{\"error\":\"" + escape(e.what()) + "\"}\n" : std::string(e.what()) + "\n");
        return 1;
    } catch (const std::exception& e) {
        output(json ? "{\"error\":\"" + escape(e.what()) + "\"}\n" : std::string(e.what()) + "\n");
        return 5;
    }
}
} // namespace tiny
