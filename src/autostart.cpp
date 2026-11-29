#include "autostart.h"
#include "common.h"
namespace tiny {
static constexpr wchar_t run[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                         approved[] =
                             L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
static void remove(const wchar_t* path) {
    auto k = openKey(HKEY_CURRENT_USER, path, KEY_SET_VALUE);
    if (!k)
        return;
    auto rc = RegDeleteValueW(k.get(), L"TinyVSR");
    if (rc != ERROR_SUCCESS && rc != ERROR_FILE_NOT_FOUND)
        throw std::runtime_error("Autostart delete failed");
}
bool autostart() {
    auto command = regString(HKEY_CURRENT_USER, run, L"TinyVSR");
    auto expected = L"\"" + exePath() + L"\"";
    if (_wcsicmp(command.c_str(), expected.c_str()) != 0)
        return false;
    BYTE state[12]{};
    DWORD n = sizeof(state);
    return RegGetValueW(HKEY_CURRENT_USER, approved, L"TinyVSR", RRF_RT_REG_BINARY, nullptr, state, &n) !=
               ERROR_SUCCESS ||
           !n || !(state[0] & 1);
}
void setAutostart(bool on) {
    if (on)
        putString(run, L"TinyVSR", L"\"" + exePath() + L"\"");
    else
        remove(run);
    remove(approved);
}
} // namespace tiny
