#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <optional>
#include <stdexcept>
#include <memory>
#include <utility>
namespace tiny {
// Normalize only CLI keywords, never arbitrary argument payloads.
inline std::wstring asciiLower(std::wstring value) {
    for (auto& c : value)
        if (c >= L'A' && c <= L'Z')
            c = static_cast<wchar_t>(c - L'A' + L'a');
    return value;
}

struct HandleCloser {
    void operator()(void* h) const noexcept {
        if (h && h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
    }
};
using Handle = std::unique_ptr<void, HandleCloser>;
struct KeyCloser {
    void operator()(HKEY h) const noexcept {
        if (h)
            RegCloseKey(h);
    }
};
using Key = std::unique_ptr<std::remove_pointer_t<HKEY>, KeyCloser>;
inline constexpr wchar_t prefs[] = L"Software\\TinyVSR";
inline constexpr wchar_t trayMutex[] = L"Local\\TinyVSR.Tray";
inline constexpr wchar_t exitEvent[] = L"Local\\TinyVSR.Tray.Exit";
inline std::wstring exePath() {
    std::wstring s(32768, L'\0');
    DWORD n = GetModuleFileNameW(nullptr, s.data(), static_cast<DWORD>(s.size()));
    if (!n || n >= s.size())
        throw std::runtime_error("Cannot locate executable");
    s.resize(n);
    return s;
}
inline Key openKey(HKEY root, const wchar_t* path, REGSAM access = KEY_READ) {
    HKEY h = nullptr;
    if (RegOpenKeyExW(root, path, 0, access, &h) != ERROR_SUCCESS)
        return {};
    return Key(h);
}
inline std::optional<DWORD> dword(HKEY root, const wchar_t* path, const wchar_t* name) {
    DWORD v = 0, n = sizeof(v);
    auto e = RegGetValueW(root, path, name, RRF_RT_REG_DWORD, nullptr, &v, &n);
    if (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND)
        return {};
    if (e != ERROR_SUCCESS)
        throw std::runtime_error("Registry DWORD read failed: " + std::to_string(e));
    return v;
}
inline std::wstring regString(HKEY root, const wchar_t* path, const wchar_t* name) {
    DWORD n = 0;
    if (RegGetValueW(root, path, name, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, nullptr, nullptr, &n) !=
        ERROR_SUCCESS)
        return {};
    std::wstring s(n / sizeof(wchar_t) + 1, L'\0');
    if (RegGetValueW(root, path, name, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, nullptr, s.data(), &n) !=
        ERROR_SUCCESS)
        return {};
    s.resize(wcslen(s.c_str()));
    return s;
}
inline void put(HKEY root, const wchar_t* path, const wchar_t* name, DWORD type, const void* data,
                DWORD bytes) {
    HKEY h = nullptr;
    auto e = RegCreateKeyExW(root, path, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &h, nullptr);
    Key k(h);
    if (e == ERROR_SUCCESS)
        e = RegSetValueExW(k.get(), name, 0, type, static_cast<const BYTE*>(data), bytes);
    if (e != ERROR_SUCCESS)
        throw std::runtime_error("Registry write failed: " + std::to_string(e));
}
inline void putString(const wchar_t* path, const wchar_t* name, const std::wstring& s) {
    put(HKEY_CURRENT_USER, path, name, REG_SZ, s.c_str(),
        static_cast<DWORD>((s.size() + 1) * sizeof(wchar_t)));
}
inline std::wstring widen(const std::string& s) {
    if (s.empty())
        return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(n, L'\0');
    if (n)
        MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}
} // namespace tiny
