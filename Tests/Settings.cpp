#include "../Source/AlertSettings.hpp"

#include <cassert>
#include <cwchar>

int main() {
    wchar_t temp[MAX_PATH]{};
    const auto length = GetTempPathW(ARRAYSIZE(temp), temp);
    assert(length > 0 && length < ARRAYSIZE(temp));
    wchar_t directory[MAX_PATH]{};
    assert(swprintf_s(directory, L"%lsNormandyAlertsSettings-%lu", temp, GetCurrentProcessId()) > 0);
    assert(CreateDirectoryW(directory, nullptr));

    wchar_t plugin[MAX_PATH]{}, ini[MAX_PATH]{};
    assert(swprintf_s(plugin, L"%ls\\NormandyDialogueAlerts.asi", directory) > 0);
    assert(swprintf_s(ini, L"%ls\\NormandyDialogueAlerts.ini", directory) > 0);
    normandy::AlertSettings settings;
    settings.load(plugin);
    assert(settings.automatic());
    assert(!settings.colorNames());
    assert(settings.queryKey() == VK_F10);
    assert(settings.saveQueryKey(VK_F10));
    assert(!settings.saveQueryKey(VK_F11));
    assert(!settings.saveQueryKey(VK_ESCAPE));
    assert(!settings.saveQueryKey(VK_LBUTTON));
    assert(settings.saveAutomatic(true));
    assert(GetFileAttributesW(ini) == INVALID_FILE_ATTRIBUTES);
    assert(settings.saveColorNames(true));
    assert(settings.saveAutomatic(false));
    assert(settings.saveQueryKey(VK_NUMPAD6));
    assert(!settings.automatic());
    assert(WritePrivateProfileStringW(L"Other", L"Keep", L"preserved", ini));

    normandy::AlertSettings reloaded;
    reloaded.load(plugin);
    assert(!reloaded.automatic());
    assert(reloaded.colorNames());
    assert(reloaded.saveColorNames(false));
    assert(reloaded.queryKey() == VK_NUMPAD6);
    assert(reloaded.saveQueryKey('K'));
    settings.load(plugin);
    assert(settings.queryKey() == 'K' && !settings.automatic());
    assert(reloaded.saveAutomatic(true));
    assert(reloaded.automatic());
    assert(GetPrivateProfileIntW(L"Alerts", L"Automatic", 0, ini) == 1);

    wchar_t other[16]{};
    GetPrivateProfileStringW(L"Other", L"Keep", L"", other, ARRAYSIZE(other), ini);
    assert(std::wcscmp(other, L"preserved") == 0);
    assert(WritePrivateProfileStringW(L"Alerts", L"QueryKey", L"121x", ini));
    reloaded.load(plugin);
    assert(reloaded.queryKey() == VK_F10);
    assert(WritePrivateProfileStringW(L"Alerts", L"Automatic", L"False", ini));
    assert(WritePrivateProfileStringW(L"Alerts", L"ColorNames", L"TRUE", ini));
    reloaded.load(plugin);
    assert(!reloaded.automatic() && reloaded.colorNames());
    assert(WritePrivateProfileStringW(L"Alerts", L"Automatic", L"broken", ini));
    assert(WritePrivateProfileStringW(L"Alerts", L"ColorNames", L"1partial", ini));
    reloaded.load(plugin);
    assert(reloaded.automatic() && !reloaded.colorNames());
    assert(DeleteFileW(ini));
    assert(CreateDirectoryW(ini, nullptr));
    assert(!reloaded.saveAutomatic(false));
    assert(!reloaded.saveColorNames(true));
    assert(!reloaded.saveQueryKey(VK_F9));
    assert(reloaded.queryKey() == VK_F10);
    assert(reloaded.automatic());
    assert(RemoveDirectoryW(ini));
    assert(RemoveDirectoryW(directory));
}

