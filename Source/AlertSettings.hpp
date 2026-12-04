#pragma once
#include "CommanderRussian.hpp"
#include "../Dependencies/AmbientDialogue/DialogueProfile.hpp"

#include <windows.h>
#include <atomic>
#include <cwchar>

namespace normandy {

inline constexpr unsigned defaultQueryKey = VK_F10;

constexpr bool canBindQueryKey(unsigned key) noexcept {
    return (key >= '0' && key <= '9') || (key >= 'A' && key <= 'Z')
        || (key >= VK_F1 && key <= VK_F24 && key != VK_F11)
        || (key >= VK_NUMPAD0 && key <= VK_DIVIDE)
        || (key >= VK_OEM_1 && key <= VK_OEM_3) || (key >= VK_OEM_4 && key <= VK_OEM_8)
        || key == VK_OEM_102 || key == VK_INSERT || key == VK_DELETE || key == VK_HOME || key == VK_END
        || key == VK_PRIOR || key == VK_NEXT;
}

inline void queryKeyName(unsigned key, wchar_t (&label)[32]) noexcept {
    if (key >= VK_F1 && key <= VK_F24) {
        swprintf_s(label, L"F%u", key - VK_F1 + 1);
    } else if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9) {
        swprintf_s(label, L"NumPad%u", key - VK_NUMPAD0);
    } else {
        const auto code = MapVirtualKeyW(key, MAPVK_VK_TO_VSC_EX);
        const auto nameCode = static_cast<LONG>(((code & 0xffu) << 16) | ((code & 0xff00u) ? (1u << 24) : 0u));
        if (!GetKeyNameTextW(nameCode, label, ARRAYSIZE(label))) {
            swprintf_s(label, commander_loc::text(L"Key %u"), key);
        }
    }
}

class AlertSettings {
public:
    void load(const wchar_t* pluginPath) noexcept {
        constexpr wchar_t iniName[] = L"NormandyDialogueAlerts.ini";
        path_[0] = L'\0';
        if (const auto* slash = std::wcsrchr(pluginPath, L'\\')) {
            const auto prefix = static_cast<std::size_t>(slash - pluginPath + 1);
            if (prefix + ARRAYSIZE(iniName) <= ARRAYSIZE(path_)) {
                std::wmemcpy(path_, pluginPath, prefix);
                std::wmemcpy(path_ + prefix, iniName, ARRAYSIZE(iniName));
            }
        }
        const bool enabled = !*path_ || dialogue_profile::readBool(section_, key_, true, path_);
        automatic_.store(enabled, std::memory_order_relaxed);
        colors_.store(*path_ && dialogue_profile::readBool(section_, L"ColorNames", false, path_));
        wchar_t binding[16]{};
        if (*path_) GetPrivateProfileStringW(section_, queryKey_, L"", binding, ARRAYSIZE(binding), path_);
        wchar_t* end{};
        const auto key = std::wcstoul(binding, &end, 10);
        query_.store(end != binding && *end == L'\0' && canBindQueryKey(key) ? key : defaultQueryKey,
            std::memory_order_relaxed);
    }

    bool colorNames() const noexcept { return colors_.load(std::memory_order_relaxed); }
    bool saveColorNames(bool enabled) noexcept {
        if (enabled == colorNames()) return true;
        if (!*path_ || !WritePrivateProfileStringW(section_, L"ColorNames", enabled ? L"1" : L"0", path_)) return false;
        colors_.store(enabled, std::memory_order_relaxed);
        return true;
    }
    bool automatic() const noexcept { return automatic_.load(std::memory_order_relaxed); }
    unsigned queryKey() const noexcept { return query_.load(std::memory_order_relaxed); }

    bool saveQueryKey(unsigned key) noexcept {
        if (!canBindQueryKey(key)) return false;
        if (key == queryKey()) return true;
        wchar_t value[4]{};
        swprintf_s(value, L"%u", key);
        if (!*path_ || !WritePrivateProfileStringW(section_, queryKey_, value, path_)) return false;
        query_.store(key, std::memory_order_relaxed);
        return true;
    }

    bool saveAutomatic(bool enabled) noexcept {
        if (enabled == automatic()) return true;
        if (!*path_ || !WritePrivateProfileStringW(section_, key_, enabled ? L"1" : L"0", path_)) return false;
        automatic_.store(enabled, std::memory_order_relaxed);
        return true;
    }

private:
    static constexpr wchar_t section_[] = L"Alerts";
    static constexpr wchar_t key_[] = L"Automatic";
    static constexpr wchar_t queryKey_[] = L"QueryKey";
    wchar_t path_[MAX_PATH]{};
    std::atomic_bool automatic_{true};
    std::atomic_bool colors_{};
    std::atomic_uint query_{defaultQueryKey};
};

} // namespace normandy
