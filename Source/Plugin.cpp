#include "CommanderRussian.hpp"
#include "SDK.hpp"
#include "Hud.hpp"
#include "NameColors.hpp"
#include "Location.hpp"
#include "Topics.hpp"
#include "AlertSettings.hpp"
#include "AsiModMenu.hpp"
#include "EmbeddedMenu.hpp"
#include "../Dependencies/AmbientDialogue/Le1LoaderCompatibility.hpp"

#include <SPI.h>
#include <bcrypt.h>
#include <cstdio>
#include <deque>
#include <random>
#include <string_view>
#include <utility>

using namespace nda_sdk;

namespace {

constexpr char hookName[] = "NormandyDialogueAlerts.ProcessEvent";
constexpr DWORD processEventRva = 0x12dd20;
constexpr DWORD objectsRva = 0x1770670;
constexpr DWORD namesRva = 0x16a2090;
constexpr DWORD allocatorRva = 0x16b6700;
constexpr std::array<unsigned char, 13> dispatchPrefix{0x40, 0x55, 0x41, 0x56, 0x41, 0x57,
    0x48, 0x81, 0xec, 0x90, 0x00, 0x00, 0x00};

static_assert(sizeof(ABioWorldInfo_execCheckConditional_Parms) == 12);
static_assert(sizeof(UBioGlobalVariableTable_execGetBool_Parms) == 8);
static_assert(sizeof(UCanvas_execDrawText_Parms) == 0x44);

using ProcessEvent = void (*)(UObject*, UFunction*, void*, void*);
void* originalAddress{};
std::atomic_bool installed{};
normandy::AlertSettings alertSettings;
wchar_t logPath[MAX_PATH]{};

void log(const char* message, bool replace = false) {
    if (!*logPath) return;
    FILE* file{};
    if (_wfopen_s(&file, logPath, replace ? L"w" : L"a") == 0) {
        std::fprintf(file, "%llu %s\n", GetTickCount64(), message);
        std::fclose(file);
    }
}

void findLogPath() {
    HMODULE self{};
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<const wchar_t*>(&findLogPath), &self);
    const auto length = self ? GetModuleFileNameW(self, logPath, MAX_PATH) : 0;
    if (length >= 4 && length < MAX_PATH) {
        alertSettings.load(logPath);
        wcscpy_s(logPath + length - 4, MAX_PATH - length + 4, L".log");
    } else {
        logPath[0] = L'\0';
    }
}

bool supportedExecutable() {
    constexpr std::array<unsigned char, 32> expected{0x13, 0xbe, 0x26, 0xec, 0xc2, 0x92, 0xeb, 0x62,
        0xb9, 0xf3, 0xcb, 0xee, 0x7e, 0xdb, 0x27, 0x43, 0xf1, 0xe6, 0x4e, 0xfe, 0x88, 0xae,
        0xa0, 0x9d, 0x7e, 0x12, 0x89, 0xa1, 0xc3, 0x3c, 0x10, 0x31};
    wchar_t path[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (!length || length >= MAX_PATH) return false;
    const auto* fileName = wcsrchr(path, L'\\');
    if (!fileName || _wcsicmp(fileName + 1, L"MassEffect1.exe") != 0) return false;
    FILE* file{};
    if (_wfopen_s(&file, path, L"rb") != 0) return false;
    BCRYPT_ALG_HANDLE algorithm{};
    BCRYPT_HASH_HANDLE hash{};
    bool ok = BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0 &&
        BCryptCreateHash(algorithm, &hash, nullptr, 0, nullptr, 0, 0) == 0;
    std::array<unsigned char, 65536> buffer{};
    while (ok) {
        const auto count = std::fread(buffer.data(), 1, buffer.size(), file);
        if (!count) break;
        ok = BCryptHashData(hash, buffer.data(), static_cast<ULONG>(count), 0) == 0;
    }
    std::array<unsigned char, expected.size()> actual{};
    ok = ok && !std::ferror(file) && BCryptFinishHash(hash, actual.data(), static_cast<ULONG>(actual.size()), 0) == 0;
    if (hash) BCryptDestroyHash(hash);
    if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
    std::fclose(file);
    return ok && actual == expected;
}

std::string_view nameOf(const SFXName& name) {
    const auto* entry = name.GetEntry();
    if (!entry || entry->IsUnicode()) return {};
    return entry->AnsiName;
}

std::string_view nameOf(const UObject* object) {
    return object ? nameOf(object->Name) : std::string_view{};
}

bool isNamed(const UObject* object, const char* name) {
    const auto current = nameOf(object);
    return !current.empty() && _stricmp(current.data(), name) == 0;
}

std::string_view levelPackage(const AActor* actor) {
    const auto* level = actor ? actor->Outer : nullptr;
    const auto* map = level ? level->Outer : nullptr;
    return isNamed(map, "TheWorld") ? nameOf(map->Outer) : std::string_view{};
}

struct LocationReading {
    std::string_view world;
    std::string_view floor;
    std::string_view section;
    normandy::Location location{};
};

LocationReading readLocation(const ABioWorldInfo& world, const APawn* pawn) {
    LocationReading reading{levelPackage(&world), levelPackage(pawn ? pawn->Base : nullptr)};
    bool touchingShip = false, touchingOther = false;
    if (pawn) {
        // InChunkName describes where Shepard is. Visible/load lists also cover nearby areas.
        long bestPriority = LONG_MIN;
        for (const auto* actor : pawn->Touching) {
            if (!actor || !isNamed(actor->Class, "BioTriggerStream")) continue;
            const auto* trigger = static_cast<const ABioTriggerStream*>(actor);
            const auto index = trigger->m_StoredStateIndex;
            if (index < 0 || static_cast<unsigned>(index) >= trigger->StreamingStates.Count()) continue;
            const auto section = nameOf(trigger->StreamingStates(index).InChunkName);
            if (!normandy::startsWith(section, "BIOA_")) continue;
            const auto priority = trigger->m_nPriorityLevel;
            if (priority < bestPriority) continue;
            if (priority > bestPriority) {
                touchingShip = touchingOther = false;
                bestPriority = priority;
            }
            if (normandy::isShipSection(section)) {
                touchingShip = true;
                reading.section = section;
            } else {
                touchingOther = true;
                if (!touchingShip) reading.section = section;
            }
        }
    }
    reading.location = normandy::locateShepard(reading.world, reading.floor, touchingShip, touchingOther);
    return reading;
}

void logLocation(const LocationReading& reading) {
    std::string message = "Conversation query location: world=";
    message += reading.world.empty() ? "?" : reading.world;
    message += " floor=";
    message += reading.floor.empty() ? "?" : reading.floor;
    message += " section=";
    message += reading.section.empty() ? "?" : reading.section;
    log(message.c_str());
}

struct Functions {
    UFunction* check{};
    UFunction* getBool{};
    UFunction* drawText{};
    UFunction* measureText{};
    UFont* largeFont{};
    int largeFontIndex{-1};
    bool communityPatch{};
    bool diversification{};

    bool canReadPlot() const { return check && getBool; }
    bool ready() const { return canReadPlot() && drawText; }

    void resolve() {
        for (auto* object : *UObject::GObjObjects) {
            if (!object || !object->Class) continue;
            if (isNamed(object->Class, "Package")) {
                if (isNamed(object, "PlotManagerDLC_LE1CP")) communityPatch = true;
                if (isNamed(object, "PlotManagerDLC_DiversityLE1")) diversification = true;
            }
            if (isNamed(object->Class, "Font") && isNamed(object->Outer, "EngineFonts")
                && isNamed(object, "LargeFont")) {
                largeFont = static_cast<UFont*>(object);
                largeFontIndex = object->ObjectInternalInteger;
            }
            if (!isNamed(object->Class, "Function")) continue;
            auto* fn = static_cast<UFunction*>(object);
            const auto* owner = fn->Outer;
            if (!owner) continue;
            if (isNamed(owner, "BioWorldInfo") && isNamed(owner->Outer, "SFXGame")
                && isNamed(fn, "CheckConditional") && fn->ParmsSize == 12) check = fn;
            if (isNamed(owner, "BioGlobalVariableTable") && isNamed(owner->Outer, "SFXGame")
                && isNamed(fn, "GetBool") && fn->ParmsSize == 8) getBool = fn;
            if (isNamed(owner, "Canvas") && isNamed(owner->Outer, "Engine")
                && isNamed(fn, "StrLen") && fn->ParmsSize == 0x18) measureText = fn;
            if (isNamed(owner, "Canvas") && isNamed(owner->Outer, "Engine")
                && isNamed(fn, "DrawText") && fn->ParmsSize == 0x44) drawText = fn;
        }
    }
};

Functions functions;

constexpr std::array templates{
    L"Commander, %ls is looking for you.",
    L"Commander, %ls mentioned wanting to speak with you.",
    L"Commander, I think you'll want to talk to %ls.",
    L"%ls would like to talk with you, Commander.",
    L"%ls wants to speak with you, Commander.",
    L"Commander, %ls would like to see you.",
    L"Commander, %ls wants to talk with you.",
    L"%ls wants to see you, Commander."
};

normandy::PhraseOrder phraseOrder;
static_assert(templates.size() == normandy::PhraseOrder::phraseCount);

std::wstring formatNotice(normandy::Person person) {
    static std::mt19937 generator(static_cast<unsigned>(GetTickCount64()));
    wchar_t line[112]{};
    swprintf_s(line, commander_loc::text(templates[phraseOrder.next(generator)]), normandy::displayName(person));
    return line;
}

struct Session {
    ABioWorldInfo* world{};
    UBioGlobalVariableTable* variables{};
    UBioConversation* conversation{};
    ULONGLONG refreshAfter{};
    ULONGLONG nextAutoAt{};
    ULONGLONG lastAboardAt{};
    bool checkedPackages{};
    bool officerPresent{};
    bool ianPresent{};
    bool automaticWasEnabled{true};
    normandy::Notices notices;
    std::deque<normandy::Person> queued;
};

Session session;
normandy::AppraisalHistory appraisalHistory;
UBioGlobalVariableTable* lastAppraisalPlot{};
ABioWorldInfo* lastAppraisalWorld{};
ULONGLONG nextAppraisalSample{};
UFunction* hudRenderFunction{};
ULONGLONG resolveAfter{};

normandy::ToastStack alerts;
normandy::ScaleformHud hudRenderer;
normandy::ScaleformHud::DrawResult lastRenderer{};

struct Shortcut {
    unsigned binding{normandy::defaultQueryKey};
    bool wasDown{};

    bool pressed(unsigned key, bool inForeground) {
        const bool down = (GetAsyncKeyState(key) & 0x8000) != 0;
        if (key != binding) {
            binding = key;
            wasDown = down;
            return false;
        }
        return !std::exchange(wasDown, down) && down && inForeground;
    }
};

Shortcut queryKey;
std::atomic_bool bindRequested{};
normandy::Time bindUntil{}, keysReleasedAt{};

bool handleKeyBinding(normandy::Time now, bool focused) {
    constexpr auto capturePeriod = 15000;
    if (focused && bindRequested.exchange(false, std::memory_order_acq_rel)) {
        bindUntil = now + capturePeriod;
        keysReleasedAt = 0;
        alerts.push(commander_loc::text(L"Press a key for the conversation list. Esc cancels."), normandy::ToastStack::query,
            now, 1, capturePeriod);
        return true;
    }
    if (!bindUntil) return false;
    if (now >= bindUntil) {
        bindUntil = 0;
        alerts.dismiss(normandy::ToastStack::query, now);
        return true;
    }
    if (!focused) {
        keysReleasedAt = 0;
        return true;
    }

    const auto down = [](unsigned key) { return (GetAsyncKeyState(key) & 0x8000) != 0; };
    unsigned selected = 0;
    if (down(VK_ESCAPE)) {
        selected = VK_ESCAPE;
    } else {
        for (unsigned key = 1; key <= 254; ++key) {
            if (normandy::canBindQueryKey(key) && down(key)) {
                selected = key;
                break;
            }
        }
    }
    if (!keysReleasedAt) {
        if (!selected && !down(VK_F11) && !down(VK_RETURN) && !down(VK_SPACE)) keysReleasedAt = now;
        return true;
    }
    if (now - keysReleasedAt < 175) {
        if (selected) keysReleasedAt = 0;
        return true;
    }
    if (!selected) return true;
    bindUntil = 0;
    if (selected == VK_ESCAPE) {
        alerts.push(commander_loc::text(L"Conversation list key unchanged."), normandy::ToastStack::query, now);
    } else if (alertSettings.saveQueryKey(selected)) {
        queryKey = {selected, true};
        wchar_t name[32]{};
        normandy::queryKeyName(selected, name);
        alerts.push(asi_locale::with(commander_loc::text(L"Conversation list key: {key}"), L"{key}", name), normandy::ToastStack::query, now);
    } else {
        alerts.push(commander_loc::text(L"Could not save the conversation list key."), normandy::ToastStack::query, now);
    }
    return true;
}

bool readGate(ABioWorldInfo& world, const normandy::Gate& gate) {
    if (gate.conditional) {
        ABioWorldInfo_execCheckConditional_Parms params;
        params.nConditional = gate.id;
        params.nParam = gate.argument;
        world.ProcessEvent(functions.check, &params);
        return params.ReturnValue != 0;
    }
    UBioGlobalVariableTable_execGetBool_Parms params;
    params.nIndex = gate.id;
    world.m_oGlobalVariables->ProcessEvent(functions.getBool, &params);
    return (params.ReturnValue != 0) == (gate.argument != 0);
}

normandy::Result readPending(ABioWorldInfo& ship) {
    // Retain confirmed presence across streamed decks within this visit. A hidden
    // actor or a new world/plot table clears it. Quest gates still run each time.
    for (auto* pawn = ship.PawnList; pawn; pawn = pawn->NextPawn) {
        const auto tag = nameOf(pawn->Tag);
        if (tag.empty()) continue;
        if (_stricmp(tag.data(), "nor20_req_officer") == 0)
            session.officerPresent = !pawn->bHidden && !pawn->bDeleteMe;
        else if (_stricmp(tag.data(), "nor20_ianferguson") == 0)
            session.ianPresent = !pawn->bHidden && !pawn->bDeleteMe;
    }
    auto pending = normandy::evaluate([&](const auto& gate) { return readGate(ship, gate); },
        functions.communityPatch, session.officerPresent, session.ianPresent);
    appraisalHistory.apply(pending);
    return pending;
}

void draw(UCanvas& canvas, ULONGLONG now) {
    if (!canvas.Font || canvas.SizeX <= 0 || canvas.SizeY <= 0) return;
    const auto savedColor = canvas.DrawColor;
    const auto savedX = canvas.CurX;
    const auto savedY = canvas.CurY;
    const auto savedYL = canvas.CurYL;
    const auto savedCenter = canvas.bCenter;
    const auto savedNoSmooth = canvas.bNoSmooth;
    auto* const savedFont = canvas.Font;
    const auto stageScale = static_cast<float>(canvas.SizeY) / 720.0f;
    auto scale = std::clamp(static_cast<float>(canvas.SizeY) / 520.0f, 1.05f, 5.0f);
    const auto index = functions.largeFontIndex;
    const auto& objects = *UObject::GObjObjects;
    if (index >= 0 && static_cast<unsigned>(index) < objects.Count() && objects(index) == functions.largeFont) {
        const auto& heights = functions.largeFont->MaxCharHeight;
        if (heights.Count() && heights(0) > 0) {
            canvas.Font = functions.largeFont;
            scale = 19.0f * stageScale / static_cast<float>(heights(0));
        }
    }
    canvas.bNoSmooth = false;
    const float x = static_cast<float>(canvas.SizeX) * 0.04f;
    for (const auto& toast : alerts.entries()) {
        const auto opacity = toast.opacity(now);
        if (opacity <= 0.0f) continue;
        float lineX = x;
        float lineY = stageScale * (normandy::hudTop + normandy::rowHeight * toast.position(now));
        normandy::coloredParts(toast.text, alertSettings.colorNames() && functions.measureText,
            [&](std::wstring_view part, unsigned color) {
                std::size_t offset = 0;
                while (offset < part.size()) {
                    const auto end = part.find(L'\n', offset);
                    const auto fragment = part.substr(offset, end == part.npos ? end : end - offset);
                    FString text(std::wstring(fragment).c_str());
                    UCanvas_execDrawText_Parms params;
                    std::memcpy(&params.Text, &text, sizeof(text));
                    params.XScale = params.YScale = scale;
                    params.RenderInfo.bEnableShadow = true;
                    canvas.DrawColor.R = (color >> 16) & 255;
                    canvas.DrawColor.G = (color >> 8) & 255;
                    canvas.DrawColor.B = color & 255;
                    canvas.DrawColor.A = static_cast<unsigned char>(opacity * 255.0f);
                    canvas.bCenter = false;
                    canvas.CurX = lineX;
                    canvas.CurY = lineY;
                    canvas.CurYL = 0;
                    canvas.ProcessEvent(functions.drawText, &params);
                    if (functions.measureText) {
                        UCanvas_execStrLen_Parms measure;
                        std::memcpy(&measure.String, &text, sizeof(text));
                        canvas.ProcessEvent(functions.measureText, &measure);
                        lineX += measure.XL * scale;
                    }
                    if (end == part.npos) break;
                    lineX = x;
                    lineY += normandy::rowHeight * stageScale;
                    offset = end + 1;
                }
            });
    }
    canvas.DrawColor = savedColor;
    canvas.CurX = savedX;
    canvas.CurY = savedY;
    canvas.CurYL = savedYL;
    canvas.bCenter = savedCenter;
    canvas.bNoSmooth = savedNoSmooth;
    canvas.Font = savedFont;
}

void onHud(ABioHUD& hud) {
    auto* world = hud.WorldInfo;
    if (!world || !isNamed(world->Class, "BioWorldInfo")) return;
    auto* currentWorld = static_cast<ABioWorldInfo*>(world);
    auto* controller = currentWorld->LocalPlayerController;
    if (!controller || !hud.Canvas || hud.PlayerOwner != controller) return;
    const auto now = GetTickCount64();
    const auto reading = readLocation(*currentWorld, controller->Pawn);
    const bool aboard = reading.location == normandy::Location::Normandy;
    // Brief loss of the floor during traversal must not restart an existing visit.
    const bool visitContinues = reading.location == normandy::Location::Unknown
        && session.world == currentWorld && session.variables == currentWorld->m_oGlobalVariables
        && now - session.lastAboardAt <= 750;
    auto* ship = aboard || visitContinues ? currentWorld : nullptr;
    if (session.world != ship || (ship && session.variables != ship->m_oGlobalVariables)) {
        session = {};
        alerts.clear();
        session.world = ship;
        if (ship) {
            session.variables = ship->m_oGlobalVariables;
            session.refreshAfter = now + 1250;
            log("Normandy HUD detected.");
        } else {
            log("Left the Normandy HUD.");
        }
    }
    if (aboard) session.lastAboardAt = now;
    if (ship && ship->m_oCurrentConversation != session.conversation) {
        session.conversation = ship->m_oCurrentConversation;
        if (session.conversation) {
            const auto name = nameOf(session.conversation);
            char message[240]{};
            std::snprintf(message, sizeof(message), "Active conversation: %.*s",
                static_cast<int>(name.size()), name.empty() ? "" : name.data());
            log(message);
        } else {
            session.refreshAfter = now;
            log("Conversation ended.");
        }
    }
    DWORD foregroundProcess{};
    GetWindowThreadProcessId(GetForegroundWindow(), &foregroundProcess);
    const bool focused = foregroundProcess == GetCurrentProcessId();
    const bool queryPressed = queryKey.pressed(alertSettings.queryKey(), focused);
    // Sample through mission gameplay as well as on the ship. Establish the
    // baseline again on travel and only credit completion within one plot table.
    const bool samePlot = lastAppraisalPlot == currentWorld->m_oGlobalVariables && lastAppraisalWorld == currentWorld;
    if (functions.getBool && currentWorld->m_oGlobalVariables && (!samePlot || now >= nextAppraisalSample)) {
        constexpr std::array missions{2509, 2507, 2508, 2506};
        constexpr std::array lastMissionFlags{3163, 3161, 3162, 3160};
        unsigned completed = 0, last = 0;
        for (unsigned i = 0; i < missions.size(); ++i) {
            if (readGate(*currentWorld, normandy::b(missions[i]))) completed |= 1u << i;
            if (readGate(*currentWorld, normandy::b(lastMissionFlags[i]))) last |= 1u << i;
        }
        appraisalHistory.observe(completed, last, samePlot);
        lastAppraisalPlot = currentWorld->m_oGlobalVariables;
        lastAppraisalWorld = currentWorld;
        nextAppraisalSample = now + 500;
    }
    auto* active = currentWorld->m_oCurrentConversation;
    if (active && appraisalHistory.fresh && isNamed(active, "cha00_humanmale_kaidan_dlg"))
        appraisalHistory.hear(active->m_nCurrentEntry);
    if (currentWorld->m_oCurrentConversation || !hud.bShowHUD || controller->bCinematicMode) {
        hudRenderer.draw(*controller, alerts, now, false);
        return;
    }
    alerts.advance(now);

    const bool automatic = alertSettings.automatic();
    if (!automatic && session.automaticWasEnabled) {
        session.queued.clear();
        session.notices = {};
        session.refreshAfter = now;
        for (std::size_t i = 0; i < normandy::PersonCount; ++i)
            alerts.dismiss(static_cast<int>(i), now);
    }
    session.automaticWasEnabled = automatic;
    const bool choosingKey = focused && bindRequested.load(std::memory_order_acquire);
    const bool showQuery = !handleKeyBinding(now, focused) && queryPressed;
    const bool autoRefresh = automatic && aboard && session.variables && now >= session.refreshAfter;
    if ((!functions.ready() || (aboard && !session.checkedPackages)) && now >= resolveAfter && (currentWorld->m_oGlobalVariables || showQuery || choosingKey)) {
        resolveAfter = now + 5000;
        functions.resolve();
        session.checkedPackages = aboard && functions.ready();
        if (functions.ready()) {
            log("Resolved campaign and HUD functions.");
            if (functions.communityPatch) log("LE1 Community Patch plot package detected.");
            if (functions.diversification) log("LE1 Diversification Project plot package detected.");
        } else {
            log("A required engine function could not be resolved.");
        }
    }

    const bool hasPendingSnapshot = aboard && session.variables && functions.canReadPlot() && (autoRefresh || showQuery);
    const auto next = hasPendingSnapshot ? readPending(*ship) : normandy::Result{};
    if (hasPendingSnapshot && autoRefresh) {
        session.refreshAfter = now + 500;
        for (std::size_t i = 0; i < normandy::PersonCount; ++i) {
            const auto pending = next.pending[i];
            if (pending == session.notices.current.pending[i]) continue;
            char message[150]{};
            std::snprintf(message, sizeof(message), "%s: pending topic mask 0x%llx -> 0x%llx",
                normandy::codes[i], session.notices.current.pending[i], pending);
            log(message);
            const auto person = static_cast<normandy::Person>(i);
            if (pending & ~session.notices.announced[i]) {
                if (std::find(session.queued.begin(), session.queued.end(), person) == session.queued.end())
                    session.queued.push_back(person);
            } else if (!pending) {
                std::erase(session.queued, person);
                alerts.dismiss(person, now);
            }
        }
        session.notices.refresh(next, now);
    }
    if (aboard && !session.queued.empty() && now >= session.nextAutoAt) {
        const auto person = session.queued.front();
        session.queued.pop_front();
        alerts.push(formatNotice(person), person, now);
        session.nextAutoAt = now + 420;
    }
    if (showQuery) {
        logLocation(reading);
        if (hasPendingSnapshot) {
            if (next.appraisal >= 0) {
                constexpr const char* appraisalLines[]{"Virmire", "Feros", "Noveria", "Therum", "Eden Prime"};
                char message[120]{};
                std::snprintf(message, sizeof(message), "Kaidan tactical appraisal available: %s (%s).",
                    appraisalLines[next.appraisal], (next.pending[normandy::Kaidan] >> 60) ?
                    "new mission observed" : "no confirmed new report");
                log(message);
            }
            auto lines = normandy::describePending(next);
            int lineCount = 1;
            for (std::size_t i = 1; i < lines.size() && !lines[i].empty(); ++i) {
                lines[0] += L'\n';
                lines[0] += lines[i];
                ++lineCount;
            }
            alerts.push(std::move(lines[0]), normandy::ToastStack::query, now, lineCount);
            std::string message = "Conversation query pending:";
            for (std::size_t i = 0; i < normandy::PersonCount; ++i) {
                if (next.pending[i]) {
                    message += ' ';
                    message += normandy::codes[i];
                }
            }
            log(message == "Conversation query pending:" ? "Conversation query: no pending conversations." : message.c_str());
        } else {
            const bool outside = reading.location == normandy::Location::Away;
            log(outside ? "Conversation query: outside the Normandy." : "Conversation query: location or campaign state unavailable.");
            alerts.push(outside ? commander_loc::text(L"Board the Normandy to check for conversations.") : commander_loc::text(L"Normandy conversation status is unavailable."),
                normandy::ToastStack::query, now);
        }
    }
    const auto renderer = hudRenderer.draw(*controller, alerts, now, true, alertSettings.colorNames());
    static int lastColorStatus{};
    const int colorStatus = hudRenderer.nameColorStatus();
    if (colorStatus != lastColorStatus) {
        if (colorStatus > 0) log("HUD name colors: native text format verified.");
        if (colorStatus < 0) log("HUD name colors: native format unavailable or readback rejected.");
        lastColorStatus = colorStatus;
    }
    if (renderer != lastRenderer) {
        if (renderer == normandy::ScaleformHud::DrawResult::Native) log("HUD renderer: native interaction label.");
        if (renderer == normandy::ScaleformHud::DrawResult::Fallback) log("HUD renderer: Canvas fallback.");
        lastRenderer = renderer;
    }
    if (functions.drawText && renderer == normandy::ScaleformHud::DrawResult::Fallback) draw(*hud.Canvas, now);
}

void processEvent(UObject* context, UFunction* function, void* params, void* result) {
    // This entry also sees script events generated by the read-only plot and canvas calls.
    const auto original = reinterpret_cast<ProcessEvent>(originalAddress);
    original(context, function, params, result);
    if (!context || !function) return;
    if (function == hudRenderFunction || (!hudRenderFunction && isNamed(function, "PostRender")
        && isNamed(function->Outer, "BioHUD") && isNamed(function->Outer->Outer, "SFXGame"))) {
        hudRenderFunction = function;
        if (isNamed(context->Class, "BioHUD")) onHud(*static_cast<ABioHUD*>(context));
    } else if ((isNamed(function, "BioLoadGame") && function->Outer
        && (isNamed(function->Outer, "BioWorldInfo") || isNamed(function->Outer, "BioPlayerController")))
        || (isNamed(function, "LoadSaveGame") && isNamed(function->Outer, "SFXEngine"))) {
        appraisalHistory = {};
        lastAppraisalPlot = nullptr;
        lastAppraisalWorld = nullptr;
        session = {};
        alerts.clear();
        log("Campaign load requested.");
    }
}

} // namespace

extern "C" __declspec(dllexport) int AssortedAsiMenuDescribeV1(asi_menu::ProviderV1* result) noexcept {
    if (!result || result->size != sizeof(*result) || !installed.load(std::memory_order_acquire)) return 0;
    *result = {};
    result->size = sizeof(*result);
    result->count = 3;
    result->values = (alertSettings.automatic() ? 1u : 0u) | (alertSettings.colorNames() ? 2u : 0u);
    result->priority = 100;
    wcscpy_s(result->id, L"normandy-dialogue-alerts");
    wcscpy_s(result->title, commander_loc::text(L"Commander, your presence has been requested."));
    wcscpy_s(result->labels[0], commander_loc::text(L"Show automatic dialogue alerts"));
    wcscpy_s(result->labels[1], commander_loc::text(L"Color character names"));
    wchar_t key[32]{};
    normandy::queryKeyName(alertSettings.queryKey(), key);
    swprintf_s(result->labels[2], commander_loc::text(L"Change list key (%ls)"), key);
    return 1;
}

extern "C" __declspec(dllexport) unsigned AssortedAsiMenuActionsV1() noexcept {
    return 1u << 2;
}

extern "C" __declspec(dllexport) const wchar_t* AssortedAsiMenuDescribeOptionV1(uint32_t index) noexcept {
    if (index == asi_menu::providerDescription) return commander_loc::text(L"Configure alerts for new crew conversations on the Normandy.");
    constexpr const wchar_t* descriptions[]{
        L"Show an alert when new crew dialogue is available aboard the Normandy.",
        L"Use character colors for the names in Normandy alerts.",
        L"Choose the key that lists crew with unheard dialogue aboard the Normandy."
    };
    return index < std::size(descriptions) ? commander_loc::text(descriptions[index]) : nullptr;
}

extern "C" __declspec(dllexport) int AssortedAsiMenuSaveV1(
    uint32_t changedMask, uint32_t values, uint32_t) noexcept {
    if (!installed.load(std::memory_order_acquire)) return 0;
    if ((changedMask & 1u) && !alertSettings.saveAutomatic((values & 1u) != 0)) return 0;
    if ((changedMask & 2u) && !alertSettings.saveColorNames((values & 2u) != 0)) return 0;
    if ((changedMask & 4u) && (values & 4u)) bindRequested.store(true, std::memory_order_release);
    return 1;
}

SPI_PLUGINSIDE_SUPPORT(L"Commander, your presence has been requested.", L"Normandy Dialogue Alerts project", L"1.0.15",
    SPI_GAME_LE1, SPI_VERSION_ANY)
SPI_PLUGINSIDE_POSTLOAD
SPI_PLUGINSIDE_SEQATTACH

SPI_IMPLEMENT_ATTACH {
    if (!InterfacePtr || installed) return false;
    findLogPath();
    log("Commander, your presence has been requested.", true);
    SPIGameVersion game{};
    const auto status = InterfacePtr->GetHostGame(&game);
    if (!overlap::acceptsLe1SpiHost(status, game)) {
        log("The SPI loader did not identify LE1. The plugin was not attached.");
        return false;
    }
    if (!supportedExecutable()) {
        log("Unsupported host executable. The plugin was not attached.");
        return false;
    }

    auto* base = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
    auto* target = base + processEventRva;
    DWORD64 image{};
    const auto* entry = RtlLookupFunctionEntry(reinterpret_cast<DWORD64>(target), &image, nullptr);
    if (!entry || image != reinterpret_cast<DWORD64>(base) || entry->BeginAddress != processEventRva
        || std::memcmp(target, dispatchPrefix.data(), dispatchPrefix.size()) != 0) {
        log("Could not match the engine dispatch entry point.");
        return false;
    }

    GMalloc = reinterpret_cast<FMallocLike**>(base + allocatorRva);
    SFXName::GBioNamePools = reinterpret_cast<const SFXNameEntry**>(base + namesRva);
    UObject::GObjObjects = reinterpret_cast<TArray<UObject*>*>(base + objectsRva);
    installed = InterfacePtr->InstallHook(hookName, target, reinterpret_cast<void*>(&processEvent), &originalAddress)
        == SPIReturn::Success;
    log(installed ? "Attached. Waiting for the Normandy HUD." : "The loader could not attach the dispatch hook.");
    if (installed) asi_menu::start(*InterfacePtr, nullptr, game);
    return installed;
}

SPI_IMPLEMENT_DETACH {
    if (!installed) return true;
    if (!asi_menu::stop()) return false;
    if (!InterfacePtr || InterfacePtr->UninstallHook(hookName) != SPIReturn::Success) return false;
    installed = false;
    session = {};
    alerts.clear();
    hudRenderer = {};
    lastRenderer = {};
    phraseOrder = {};
    resolveAfter = 0;
    queryKey = {};
    bindRequested = false;
    bindUntil = keysReleasedAt = 0;
    functions = {};
    hudRenderFunction = nullptr;
    return true;
}
