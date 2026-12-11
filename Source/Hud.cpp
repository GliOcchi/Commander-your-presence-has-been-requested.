#include "Hud.hpp"
#include "NameColors.hpp"
#include "NativeTextFormat.hpp"

#include <cmath>

using namespace nda_sdk;

namespace normandy {
namespace {

bool named(const UObject* object, const char* name) {
    if (!object) return false;
    const auto* entry = object->Name.GetEntry();
    return entry && !entry->IsUnicode() && _stricmp(entry->AnsiName, name) == 0;
}

template<class Value>
void borrowProcessEventArgument(Value& destination, const Value& original) {
    // The SDK's event parameter fields borrow the storage until ProcessEvent returns.
    // Assigning the wrapper could transfer ownership of the strings or array.
    std::memcpy(&destination, &original, sizeof(Value));
}

struct NormandyAlertClipPaths {
    std::wstring name, clip, field, y, alpha, width;
};

const auto& normandyAlertClipPaths() {
    static const auto values = [] {
        std::array<NormandyAlertClipPaths, ToastStack::capacity> result;
        for (std::size_t i = 0; i < result.size(); ++i) {
            const auto name = L"normandyAlertLabel_" + std::to_wstring(i);
            const auto clip = L"_root." + name;
            const auto field = clip + L".nameText";
            result[i] = {name, clip, field, clip + L"._y", clip + L"._alpha", field + L".textWidth"};
        }
        return result;
    }();
    return values;
}

} // namespace

bool detail::hasReadableFont(float narrowWidth, float wideWidth) {
    return std::isfinite(narrowWidth) && std::isfinite(wideWidth) && narrowWidth > 2.0f && wideWidth > narrowWidth * 1.3f;
}

nda_sdk::TArray<nda_sdk::FASValue> detail::duplicateLabelArguments(const std::wstring& name, std::size_t index) {
    TArray<FASValue> args;
    // Resize constructs each string-bearing element before it can be assigned.
    args.Resize(2);
    args(0).Type = 3; // AS_String
    args(0).S = FString(name.c_str());
    args(1).Type = 2; // AS_Number
    args(1).N = static_cast<float>(42000 + index);
    return args;
}

bool ScaleformHud::resolve() {
    for (auto* object : *UObject::GObjObjects) {
        if (!object || !object->Outer) continue;
        const auto* owner = object->Outer;
        if (named(object->Class, "Class") && named(owner, "GFxUI") && named(object, "GFxValue"))
            valueClass = static_cast<UClass*>(object);
        if (!named(object->Class, "Function")) continue;
        auto* fn = static_cast<UFunction*>(object);
        if (named(owner->Outer, "SFXGame") && named(owner, "BioSFHandler_HUD")
            && named(fn, "GetVariableObject") && fn->ParmsSize == sizeof(UBioSFHandler_HUD_execGetVariableObject_Parms))
            getObject = fn;
        if (named(owner->Outer, "GFxUI") && named(owner, "GFxValue")) {
            if (named(fn, "Invoke") && fn->ParmsSize == sizeof(UGFxValue_execInvoke_Parms)) invoke = fn;
        }
        if (!named(owner->Outer, "Engine") || !named(owner, "BioSFPanel")) continue;
        if (named(fn, "SetVariableFloat") && fn->ParmsSize == sizeof(UBioSFPanel_execSetVariableFloat_Parms)) setFloat = fn;
        if (named(fn, "SetVariableBool") && fn->ParmsSize == sizeof(UBioSFPanel_execSetVariableBool_Parms)) setBool = fn;
        if (named(fn, "SetVariableString") && fn->ParmsSize == sizeof(UBioSFPanel_execSetVariableString_Parms)) setString = fn;
        if (named(fn, "SetTextFieldText") && fn->ParmsSize == sizeof(UBioSFPanel_execSetTextFieldText_Parms)) setText = fn;
        if (named(fn, "GetVariableFloat") && fn->ParmsSize == sizeof(UBioSFPanel_execGetVariableFloat_Parms)) getFloat = fn;
    }
    return getObject && invoke && setFloat && setBool && setString && setText && getFloat && valueClass;
}

void ScaleformHud::number(UBioSFPanel& panel, const std::wstring& path, float value) {
    const FString name(path.c_str());
    UBioSFPanel_execSetVariableFloat_Parms params;
    borrowProcessEventArgument(params.sPath, name);
    params.fVar = value;
    panel.ProcessEvent(setFloat, &params);
}

void ScaleformHud::boolean(UBioSFPanel& panel, const std::wstring& path, bool value) {
    const FString name(path.c_str());
    UBioSFPanel_execSetVariableBool_Parms params;
    borrowProcessEventArgument(params.sPath, name);
    params.bVar = value;
    panel.ProcessEvent(setBool, &params);
}

void ScaleformHud::string(UBioSFPanel& panel, const std::wstring& path, const wchar_t* value) {
    const FString destination(path.c_str()), content(value);
    UBioSFPanel_execSetVariableString_Parms params;
    borrowProcessEventArgument(params.sPath, destination);
    borrowProcessEventArgument(params.sVar, content);
    panel.ProcessEvent(setString, &params);
}

void ScaleformHud::text(UBioSFPanel& panel, const std::wstring& path, const wchar_t* value) {
    const FString destination(path.c_str()), content(value);
    UBioSFPanel_execSetTextFieldText_Parms params;
    borrowProcessEventArgument(params.sPath, destination);
    borrowProcessEventArgument(params.sText, content);
    panel.ProcessEvent(setText, &params);
}

float ScaleformHud::measure(UBioSFPanel& panel, const std::wstring& path) {
    const FString destination(path.c_str());
    UBioSFPanel_execGetVariableFloat_Parms params;
    borrowProcessEventArgument(params.sPath, destination);
    panel.ProcessEvent(getFloat, &params);
    return params.ReturnValue;
}

UGFxValue* ScaleformHud::object(UBioSFHandler_HUD& handler, const wchar_t* path) {
    const FString objectPath(path);
    UBioSFHandler_HUD_execGetVariableObject_Parms rootParams;
    borrowProcessEventArgument(rootParams.Path, objectPath);
    rootParams.Type = valueClass;
    handler.ProcessEvent(getObject, &rootParams);
    auto* value = rootParams.ReturnValue;
    return value && named(value->Class, "GFxValue") ? value : nullptr;
}

bool ScaleformHud::create(UBioSFHandler_HUD& handler, UBioSFPanel& panel, std::size_t needed) {
    if (!(getObject && invoke && setFloat && setBool && setString && setText && getFloat && valueClass) && !resolve())
        return false;
    auto* target = object(handler, L"_root.targetMC");
    if (!target) return false;
    const FString functionName(L"duplicateMovieClip");
    for (; created < needed; ++created) {
        const auto& row = normandyAlertClipPaths()[created];
        auto args = detail::duplicateLabelArguments(row.name, created);
        UGFxValue_execInvoke_Parms params;
        borrowProcessEventArgument(params.member, functionName);
        borrowProcessEventArgument(params.Args, args);
        target->ProcessEvent(invoke, &params);
        // Adopt and release a string result if the engine returned one.
        FString returned(std::move(params.ReturnValue.S));

        number(panel, row.alpha, 0.0f);
        // Reuse the native interaction label's font and styling. Hide the
        // targeting, health and shield graphics inherited from targetMC.
        boolean(panel, row.clip + L".onEnterFrame", false);
        for (const auto* child : {L"targetMCBG", L"healthFlash", L"shieldFlash", L"actionMC"})
            boolean(panel, row.clip + L"." + child + L"._visible", false);
        number(panel, row.clip + L"._x", hudLeft);
        number(panel, row.clip + L"._xscale", 100.0f);
        number(panel, row.clip + L"._yscale", 100.0f);
        number(panel, row.field + L"._xscale", 112.5f);
        number(panel, row.field + L"._yscale", 112.5f);
        number(panel, row.field + L"._alpha", 100.0f);
        number(panel, row.field + L".textColor", static_cast<float>(interactionCyan));
        boolean(panel, row.field + L".wordWrap", false);
        boolean(panel, row.field + L".multiline", true);
        string(panel, row.field + L".autoSize", L"left");
        number(panel, row.field + L"._x", 0.0f);
        number(panel, row.field + L"._y", 0.0f);
        // A missing or unusable movie font can return similar widths for both
        // samples. Let the Canvas fallback draw the alert in that case.
        text(panel, row.field, L"iiiiii");
        const float narrowWidth = measure(panel, row.width);
        text(panel, row.field, L"WWWWWW");
        if (!detail::hasReadableFont(narrowWidth, measure(panel, row.width))) {
            fontRejected = true;
            return false;
        }
        boolean(panel, row.clip + L"._visible", true);
    }
    return true;
}

ScaleformHud::DrawResult ScaleformHud::draw(APlayerController& player, const ToastStack& stack, Time now, bool visible, bool colorNames) {
    const auto count = visible ? stack.entries().size() : 0;
    auto* manager = player.m_oCachedScaleFormManager;
    auto* handler = named(manager ? manager->Class : nullptr, "MassEffectGuiManager")
        ? static_cast<UMassEffectGuiManager*>(manager)->m_oSFHudHandler : nullptr;
    auto* panel = handler ? handler->oPanel : nullptr;
    if (!panel || !panel->MovieRef || !panel->bInitialized || panel->bToBeRemoved)
        return count ? DrawResult::Fallback : DrawResult::Idle;
    if (panel != lastPanel || panel->MovieRef != lastMovie) {
        lastPanel = panel;
        lastMovie = panel->MovieRef;
        rows = {};
        created = 0;
        retryAt = 0;
        fontRejected = false;
    }

    const auto hide = [&](std::size_t start) {
        for (std::size_t i = start; i < created; ++i) {
            if (rows[i].alpha == 0.0f) continue;
            number(*panel, normandyAlertClipPaths()[i].alpha, 0.0f);
            rows[i].alpha = 0.0f;
        }
    };
    if (!count || !panel->IsVisible) {
        hide(0);
        return count ? DrawResult::Fallback : DrawResult::Idle;
    }
    if (fontRejected) return DrawResult::Fallback;
    if (now < retryAt || (created < count && !create(*handler, *panel, count))) {
        if (now >= retryAt) retryAt = now + 5000;
        hide(0);
        return DrawResult::Fallback;
    }

    for (std::size_t i = 0; i < count; ++i) {
        const auto& toast = stack.entries()[i];
        const auto& path = normandyAlertClipPaths()[i];
        auto& row = rows[i];
        if (row.serial != toast.serial || row.colored != colorNames) {
            // A fresh plain write restores inherited formatting before applying
            // the requested ranges. Keep font and antialiasing on the authored field.
            text(*panel, path.field, toast.text.c_str());
            number(*panel, path.field + L".textColor", static_cast<float>(interactionCyan));
            colorStatus = 0;
            if (colorNames) {
                const native_text::SubtitleMovie movie(*panel);
                std::string field;
                for (wchar_t c : path.field) field += static_cast<char>(c);
                const auto getFormat = field + ".getTextFormat";
                const auto setFormat = field + ".setTextFormat";
                std::size_t offset = 0;
                coloredParts(toast.text, true, [&](std::wstring_view part, unsigned color) {
                    if (color != nativeCyan) {
                        const auto previous = movie.spanColor(getFormat, setFormat, offset, part.size());
                        if (previous) {
                            movie.spanColor(getFormat, setFormat, offset, part.size(), color);
                            if (movie.spanColor(getFormat, setFormat, offset, part.size()) != color) {
                                movie.spanColor(getFormat, setFormat, offset, part.size(), *previous);
                                colorStatus = -1;
                            } else if (colorStatus >= 0) {
                                colorStatus = 1;
                            }
                        } else {
                            colorStatus = -1;
                        }
                    }
                    offset += part.size();
                });
            }
            row.colored = colorNames;
            row.serial = toast.serial;
        }
        const float y = hudTop + rowHeight * toast.position(now);
        const float alpha = toast.opacity(now) * 100.0f;
        if (row.y != y) number(*panel, path.y, y);
        if (row.alpha != alpha) number(*panel, path.alpha, alpha);
        row.y = y;
        row.alpha = alpha;
    }
    hide(count);
    return DrawResult::Native;
}

} // namespace normandy
