#pragma once
#include "common.h"
namespace tiny {
inline constexpr UINT captureRegisteredHotkey = WM_APP + 10;
struct Hotkey {
    UINT modifiers = MOD_CONTROL | MOD_ALT | MOD_SHIFT, key = 'V';
};
Hotkey loadHotkey();
std::wstring hotkeyText(Hotkey);
bool registerHotkey(HWND, Hotkey);
void editHotkey(HWND, Hotkey&, bool&);
} // namespace tiny
