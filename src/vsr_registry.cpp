#include "vsr_registry.h"
#include <algorithm>
#include <cwctype>
namespace tiny {
static constexpr wchar_t qualityName[] = L"_User_Global_VAL_SuperResolution",
                         gpuName[] = L"_User_Global_VAL_SuperResolution_Auto",
                         flagsName[] = L"_User_Global_VAL_RTXVideoFlags";
static std::wstring lower(std::wstring s) {
    for (auto& c : s)
        c = static_cast<wchar_t>(towlower(c));
    return s;
}
static bool exists(HKEY k, const wchar_t* name) {
    return RegQueryValueExW(k, name, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS;
}
State readAdapter(const std::wstring& path) {
    auto k = openKey(HKEY_LOCAL_MACHINE, path.c_str());
    if (!k)
        throw std::runtime_error("NVIDIA adapter unavailable");
    auto q = dword(k.get(), nullptr, qualityName), g = dword(k.get(), nullptr, gpuName),
         f = dword(k.get(), nullptr, flagsName);
    return {path, q.value_or(0), g, f.value_or(0),
            q.has_value() || f.has_value() || exists(k.get(), L"_User_Global_DAT_SuperResolution")};
}
State readState() {
    auto root = openKey(HKEY_LOCAL_MACHINE, displayClass);
    if (!root)
        throw std::runtime_error("Display adapter class unavailable");
    std::wstring fallback;
    for (DWORD i = 0;; ++i) {
        wchar_t name[256];
        DWORD len = 256;
        auto e = RegEnumKeyExW(root.get(), i, name, &len, nullptr, nullptr, nullptr, nullptr);
        if (e == ERROR_NO_MORE_ITEMS)
            break;
        if (e != ERROR_SUCCESS)
            throw std::runtime_error("Adapter enumeration failed");
        if (len != 4 || !std::all_of(name, name + len, [](wchar_t c) { return c >= L'0' && c <= L'9'; }))
            continue;
        auto k = openKey(root.get(), name);
        if (!k)
            continue;
        auto id = lower(regString(k.get(), nullptr, L"MatchingDeviceId"));
        auto provider = lower(regString(k.get(), nullptr, L"ProviderName"));
        if (id.rfind(L"pci\\ven_10de", 0) != 0 && provider.find(L"nvidia") == std::wstring::npos)
            continue;
        std::wstring path = std::wstring(displayClass) + L"\\" + name;
        if (exists(k.get(), qualityName) || exists(k.get(), L"_User_Global_DAT_SuperResolution"))
            return readAdapter(path);
        if (fallback.empty())
            fallback = path;
    }
    if (fallback.empty())
        throw std::runtime_error("No NVIDIA adapter found");
    return readAdapter(fallback);
}
DWORD lastQuality() {
    auto q = dword(HKEY_CURRENT_USER, prefs, L"LastQuality").value_or(5);
    return q >= 1 && q <= 5 ? q : 5;
}
void rememberQuality(DWORD q) {
    put(HKEY_CURRENT_USER, prefs, L"LastQuality", REG_DWORD, &q, sizeof(q));
}
} // namespace tiny
