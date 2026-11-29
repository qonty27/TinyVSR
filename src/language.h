#pragma once
#include "common.h"
namespace tiny {
// A missing preference (or legacy "system") selects the Windows UI language.
enum class Language { Russian, English };
inline Language language = Language::English;
inline bool russian() noexcept {
    return language == Language::Russian;
}
inline const wchar_t* tr(const wchar_t* en, const wchar_t* ru) noexcept {
    return russian() ? ru : en;
}
inline void loadLanguage() {
    auto s = regString(HKEY_CURRENT_USER, prefs, L"Language");
    language = s == L"ru"                                                  ? Language::Russian
               : s == L"en"                                                ? Language::English
               : PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_RUSSIAN ? Language::Russian
                                                                           : Language::English;
}
inline void setLanguage(Language value) {
    putString(prefs, L"Language", value == Language::Russian ? L"ru" : L"en");
    language = value;
}
} // namespace tiny
