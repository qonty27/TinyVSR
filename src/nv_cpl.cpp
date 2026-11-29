#include "nv_cpl.h"
#include <filesystem>
#include <array>
#include <cstring>
namespace tiny {
static std::wstring env(const wchar_t* name) {
    DWORD n = GetEnvironmentVariableW(name, nullptr, 0);
    if (!n)
        return {};
    std::wstring s(n, L'\0');
    DWORD count = GetEnvironmentVariableW(name, s.data(), n);
    if (!count || count >= n)
        return {};
    s.resize(count);
    return s;
}
static std::wstring resolve() {
    namespace fs = std::filesystem;
    for (auto name : {L"TINYVSR_NVCPL", L"VSRSWITCH_NVCPL"}) {
        auto value = env(name);
        if (!value.empty()) {
            fs::path p(value);
            if (!p.is_absolute() || !fs::is_regular_file(p))
                throw std::runtime_error("Invalid explicit NvCpl path");
            return p.wstring();
        }
    }
    auto app = regString(HKEY_LOCAL_MACHINE, L"SOFTWARE\\NVIDIA Corporation\\Global\\NvApp", L"FullPath");
    if (!app.empty()) {
        auto p = fs::path(app).parent_path().parent_path() / L"NvCpl" / L"NvCpl.dll";
        if (p.is_absolute() && fs::is_regular_file(p))
            return p.wstring();
    }
    auto pf = env(L"ProgramFiles");
    if (!pf.empty()) {
        auto p = fs::path(pf) / L"NVIDIA Corporation" / L"NVIDIA App" / L"NvCpl" / L"NvCpl.dll";
        if (p.is_absolute() && fs::is_regular_file(p))
            return p.wstring();
    }
    throw std::runtime_error("NVIDIA App NvCpl.dll not found");
}
static bool product(const std::wstring& path) {
    DWORD unused = 0, n = GetFileVersionInfoSizeW(path.c_str(), &unused);
    if (!n)
        return false;
    std::vector<BYTE> data(n);
    if (!GetFileVersionInfoW(path.c_str(), 0, n, data.data()))
        return false;
    struct Translation {
        WORD lang, code;
    };
    Translation* t = nullptr;
    UINT bytes = 0;
    if (!VerQueryValueW(data.data(), L"\\VarFileInfo\\Translation", reinterpret_cast<void**>(&t), &bytes))
        return false;
    for (UINT i = 0; i < bytes / sizeof(Translation); ++i) {
        wchar_t key[80];
        swprintf_s(key, L"\\StringFileInfo\\%04x%04x\\ProductName", t[i].lang, t[i].code);
        wchar_t* p = nullptr;
        UINT len = 0;
        if (VerQueryValueW(data.data(), key, reinterpret_cast<void**>(&p), &len) && p &&
            _wcsicmp(p, L"NVIDIA App") == 0)
            return true;
    }
    return false;
}
NvCpl::NvCpl() {
    path = resolve();
    expectedProduct = product(path);
    HMODULE m = LoadLibraryExW(path.c_str(), nullptr,
                               LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if (!m)
        throw std::runtime_error("NvCpl load failed: " + std::to_string(GetLastError()));
    auto init = reinterpret_cast<Init>(GetProcAddress(m, "NvCplApiInit"));
    get_ = reinterpret_cast<Call>(GetProcAddress(m, "NvCplApiGetSetting"));
    set_ = reinterpret_cast<Call>(GetProcAddress(m, "NvCplApiSetSetting"));
    if (!init || !get_ || !set_) {
        FreeLibrary(m);
        throw std::runtime_error("NvCpl exports missing");
    }
    // After Init the library owns an unjoinable thread. Only the short-lived worker may reach here.
    int rc = init(nullptr, nullptr, nullptr, nullptr);
    if (rc)
        throw std::runtime_error("NvCpl init failed: " + std::to_string(rc));
}
std::optional<DWORD> NvCpl::get(DWORD id) const {
    alignas(16) std::array<unsigned char, 128> target{}, value{};
    if (get_(1, target.data(), id, value.data()) != 0)
        return {};
    DWORD v;
    std::memcpy(&v, value.data(), sizeof(v));
    return v;
}
void NvCpl::set(DWORD id, DWORD v) const {
    alignas(16) std::array<unsigned char, 128> target{}, value{};
    std::memcpy(value.data(), &v, sizeof(v));
    if (set_(1, target.data(), id, value.data()) != 0 || get(id) != v)
        throw std::runtime_error("NVIDIA write not confirmed; state may have changed");
}
Live verify(const NvCpl& api, const State& s) {
    if (api.get(0xFFFF))
        throw std::runtime_error("Invalid NVIDIA setting ID accepted");
    auto q = api.get(qualityId), g = api.get(gpuId), f = api.get(flagsId);
    if (!q || !g || !f || *q != s.quality || *f != s.flags || (s.gpu && *g != *s.gpu) || *q > 5 || *g > 2)
        throw std::runtime_error("NVIDIA API and registry mismatch; write refused");
    return {*q, *g, *f};
}
} // namespace tiny
