#pragma once
#include "SDK.hpp"
#include <optional>
#include <string>
#include <array>
#include <utility>

// LE1 native Movie access adapted from Ambient Dialogue Overlap 0.0.9.
// These helpers run only after the owning ASI validates the host executable.
namespace normandy::native_text {
using namespace nda_sdk;
inline auto* const base = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
constexpr DWORD subtitleMovieVtableRva = 0x144d808;
constexpr DWORD setMovieVariableRva = 0xe1d800;
constexpr DWORD getMovieVariableRva = 0xe153d0;
constexpr DWORD invokeMovieRva = 0xe17400;
constexpr DWORD releaseMovieValueRva = 0xdb81e0;
constexpr unsigned gfxManaged = 0x40;
constexpr unsigned gfxObject = 6;
constexpr unsigned gfxNumber = 3;
// Check the expected function entries before calling the movie directly.
inline bool nativeFormatReady() {
    static const bool ready = [] {
        constexpr std::array entries{
            std::pair{setMovieVariableRva, std::array<unsigned char, 8>{0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x6c}},
            std::pair{getMovieVariableRva, std::array<unsigned char, 8>{0x48,0x89,0x5c,0x24,0x18,0x48,0x89,0x6c}},
            std::pair{invokeMovieRva, std::array<unsigned char, 8>{0x48,0x83,0xec,0x38,0x8b,0x44,0x24,0x60}},
            std::pair{releaseMovieValueRva, std::array<unsigned char, 8>{0x40,0x53,0x48,0x83,0xec,0x20,0x8b,0x42}}
        };
        for (const auto& [rva, prefix] : entries) {
            DWORD64 image{};
            const auto* function = RtlLookupFunctionEntry(reinterpret_cast<DWORD64>(base + rva), &image, nullptr);
            if (!function || image != reinterpret_cast<DWORD64>(base) || function->BeginAddress != rva
                || std::memcmp(base + rva, prefix.data(), prefix.size())) return false;
        }
        return true;
    }();
    return ready;
}

struct GfxValue {
    void* objectInterface{};
    unsigned type{};
    union {
        void* object{};
        double number;
    };

    GfxValue() = default;
    GfxValue(const GfxValue&) = delete;
    GfxValue& operator=(const GfxValue&) = delete;
    ~GfxValue() {
        if ((type & gfxManaged) && objectInterface) {
            using Release = void (*)(void*, const GfxValue*, void*);
            reinterpret_cast<Release>(base + releaseMovieValueRva)(objectInterface, this, object);
        }
    }
    void setNumber(double value) {
        type = gfxNumber;
        number = value;
    }
};
static_assert(sizeof(GfxValue) == 24 && offsetof(GfxValue, object) == 16);

class SubtitleMovie {
public:
    explicit SubtitleMovie(UBioSFPanel& panel) {
        if (!nativeFormatReady()) return;
        static_assert(offsetof(UBioSFPanel, MovieResource) + offsetof(FBioScaleformResource, Dummy2) == 0x68);
        void* candidate{};
        std::memcpy(&candidate, &panel.MovieResource.Dummy2, sizeof(candidate));
        if (!candidate) return;
        const BYTE* vtable{};
        std::memcpy(&vtable, candidate, sizeof(vtable));
        if (vtable != base + subtitleMovieVtableRva) return;
        movie = candidate;
    }

    // If newColor is absent, read the current name color without touching the field.
    std::optional<uint32_t> spanColor(const std::string& getFormat, const std::string& setFormat,
                                      std::size_t start, std::size_t length,
                                      std::optional<uint32_t> newColor = {}) const {
        if (!movie) return {};
        using Invoke = bool (*)(void*, const char*, GfxValue*, const GfxValue*, unsigned);
        using Set = bool (*)(void*, const char*, const GfxValue*, unsigned);
        using Get = bool (*)(void*, GfxValue*, const char*);
        const auto invoke = reinterpret_cast<Invoke>(base + invokeMovieRva);
        const auto set = reinterpret_cast<Set>(base + setMovieVariableRva);
        const auto get = reinterpret_cast<Get>(base + getMovieVariableRva);
        constexpr char scratch[] = "_root.__NormandyAlertNameFormat";
        constexpr char color[] = "_root.__NormandyAlertNameFormat.color";
        constexpr unsigned normal = 0; // SV_Normal, which never queues a write.

        GfxValue previous;
        get(movie, &previous, scratch);
        GfxValue format;
        GfxValue args[3];
        args[0].setNumber(static_cast<double>(start));
        args[1].setNumber(static_cast<double>(start + length));
        if (!invoke(movie, getFormat.c_str(), &format, args, 2) || format.type != (gfxManaged | gfxObject))
            return {};
        if (!set(movie, scratch, &format, normal)) return {};
        GfxValue current;
        const bool numeric = get(movie, &current, color) && current.type == gfxNumber &&
                             current.number >= 0.0 && current.number <= 0xffffff;
        bool changed = !newColor.has_value();
        if (numeric && newColor) {
            GfxValue tint;
            tint.setNumber(*newColor);
            if (set(movie, color, &tint, normal)) {
                // Borrow the TextFormat object for this synchronous invoke.
                args[2].objectInterface = format.objectInterface;
                args[2].type = format.type;
                args[2].object = format.object;
                GfxValue result;
                changed = invoke(movie, setFormat.c_str(), &result, args, 3);
                args[2].type = 0;
            }
        }
        set(movie, scratch, &previous, normal);
        if (!numeric || !changed) return {};
        return static_cast<uint32_t>(current.number);
    }

private:
    void* movie{};
};

}
