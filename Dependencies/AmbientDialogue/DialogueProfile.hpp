#pragma once

#include <windows.h>
#include <cerrno>
#include <cwchar>

namespace dialogue_profile {
inline bool readBool(const wchar_t* section, const wchar_t* key, bool fallback, const wchar_t* path) noexcept {
    wchar_t value[32]{};
    const auto length = GetPrivateProfileStringW(section, key, L"", value, ARRAYSIZE(value), path);
    if (!length || length == ARRAYSIZE(value) - 1) return fallback;
    if (!_wcsicmp(value, L"true")) return true;
    if (!_wcsicmp(value, L"false")) return false;

    // Older INIs use numbers. Accept complete integers and reject partial reads.
    wchar_t* end{};
    const auto* digits = value + (*value == L'-' || *value == L'+');
    const bool hex = digits[0] == L'0' && (digits[1] == L'x' || digits[1] == L'X');
    errno = 0;
    const auto number = std::wcstol(value, &end, hex ? 16 : 10);
    return errno != ERANGE && end != value && !*end ? number != 0 : fallback;
}
}
