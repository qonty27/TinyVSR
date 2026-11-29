#pragma once
#include "common.h"
namespace tiny {
inline constexpr wchar_t displayClass[] =
    L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e968-e325-11ce-bfc1-08002be10318}";
struct State {
    std::wstring path;
    DWORD quality = 0;
    std::optional<DWORD> gpu;
    DWORD flags = 0;
    bool supported = false;
};
State readState();
State readAdapter(const std::wstring& path);
DWORD lastQuality();
void rememberQuality(DWORD value);
} // namespace tiny
