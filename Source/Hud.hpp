#pragma once

#include "SDK.hpp"
#include "ToastStack.hpp"

namespace normandy {

// Target-name color shared by the stock and Myriad Pro Begone PC HUD.
constexpr unsigned interactionCyan = 0x8cdbdc;
constexpr float hudLeft = 50.0f;
constexpr float hudTop = 76.0f;
constexpr float rowHeight = 27.0f;

namespace detail {
nda_sdk::TArray<nda_sdk::FASValue> duplicateLabelArguments(const std::wstring& name, std::size_t index);
bool hasReadableFont(float narrowWidth, float wideWidth);
}

class ScaleformHud {
public:
    enum class DrawResult { Idle, Native, Fallback };
    DrawResult draw(nda_sdk::APlayerController& player, const ToastStack& stack, Time now, bool visible, bool colorNames = false);

    int nameColorStatus() const { return colorStatus; }

private:
    int colorStatus{};
    struct Row {
        std::uint64_t serial{};
        bool colored{};
        float alpha{-1.0f};
        float y{-1.0f};
    };

    nda_sdk::UFunction* getObject{};
    nda_sdk::UFunction* invoke{};
    nda_sdk::UFunction* setFloat{};
    nda_sdk::UFunction* setBool{};
    nda_sdk::UFunction* setString{};
    nda_sdk::UFunction* setText{};
    nda_sdk::UFunction* getFloat{};
    nda_sdk::UClass* valueClass{};
    nda_sdk::UBioSFPanel* lastPanel{};
    nda_sdk::UObject* lastMovie{};
    Time retryAt{};
    std::size_t created{};
    bool fontRejected{};
    std::array<Row, ToastStack::capacity> rows{};

    bool resolve();
    bool create(nda_sdk::UBioSFHandler_HUD& handler, nda_sdk::UBioSFPanel& panel, std::size_t needed);
    void number(nda_sdk::UBioSFPanel& panel, const std::wstring& path, float value);
    void boolean(nda_sdk::UBioSFPanel& panel, const std::wstring& path, bool value);
    nda_sdk::UGFxValue* object(nda_sdk::UBioSFHandler_HUD& handler, const wchar_t* path);
    void string(nda_sdk::UBioSFPanel& panel, const std::wstring& path, const wchar_t* value);
    void text(nda_sdk::UBioSFPanel& panel, const std::wstring& path, const wchar_t* value);
    float measure(nda_sdk::UBioSFPanel& panel, const std::wstring& path);
};

} // namespace normandy
