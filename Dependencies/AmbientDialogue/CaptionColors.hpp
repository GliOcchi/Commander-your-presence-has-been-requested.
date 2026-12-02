#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace overlap {

enum class SpeakerRole : uint8_t {
    Neutral, Ally, Hostile, Ashley, Kaidan, Liara, Wrex, Garrus, Tali, Shepard,
    Anderson, Joker, Chakwas, Pressly, Adams, Jenkins, Hackett, HannahShepard,
    Nihlus, Udina, Tevos, Sparatus, Valern, Saren, Benezia, Sovereign, Lidanya, Count
};

struct SpeakerPalette {
    uint32_t principal, secondary, accent;
    uint32_t subtitlePrincipal{}, subtitleAccent{};
};

inline SpeakerRole companionRole(std::string_view tag) {
    constexpr std::array companions{
        "hench_humanfemale", "hench_humanmale", "hench_asari",
        "hench_krogan", "hench_turian", "hench_quarian"
    };
    for (size_t i = 0; i < companions.size(); ++i) {
        if (tag == companions[i]) return static_cast<SpeakerRole>(static_cast<size_t>(SpeakerRole::Ashley) + i);
    }
    return SpeakerRole::Neutral;
}

// A face-only subtitle may be available without the originating actor.
inline SpeakerRole namedSpeakerRole(std::wstring_view name) {
    using enum SpeakerRole;
    struct Alias { std::wstring_view name; SpeakerRole role; };
    constexpr Alias aliases[]{
        {L"Ashley", Ashley}, {L"Ashley Williams", Ashley},
        {L"Kaidan", Kaidan}, {L"Kaidan Alenko", Kaidan},
        {L"Liara", Liara}, {L"Liara T'Soni", Liara},
        {L"Wrex", Wrex}, {L"Urdnot Wrex", Wrex},
        {L"Garrus", Garrus}, {L"Garrus Vakarian", Garrus},
        {L"Tali", Tali}, {L"Tali'Zorah", Tali}, {L"Tali'Zorah nar Rayya", Tali},
        {L"Shepard", Shepard}, {L"Commander Shepard", Shepard},
        {L"Anderson", Anderson}, {L"David Anderson", Anderson},
        {L"Captain Anderson", Anderson}, {L"Councilor Anderson", Anderson},
        {L"Joker", Joker}, {L"Jeff Moreau", Joker}, {L"Jeff \"Joker\" Moreau", Joker},
        {L"Chakwas", Chakwas}, {L"Karin Chakwas", Chakwas},
        {L"Dr. Chakwas", Chakwas}, {L"Doctor Chakwas", Chakwas}, {L"Dra. Karin Chakwas", Chakwas},
        {L"Dr. Karin Chakwas", Chakwas}, {L"Doctor Karin Chakwas", Chakwas},
        {L"Pressly", Pressly}, {L"Charles Pressly", Pressly}, {L"Navigator Pressly", Pressly},
        {L"Adams", Adams}, {L"Greg Adams", Adams}, {L"Engineer Adams", Adams},
        {L"Jenkins", Jenkins}, {L"Richard Jenkins", Jenkins}, {L"Richard L. Jenkins", Jenkins},
        {L"Corporal Jenkins", Jenkins},
        {L"Hackett", Hackett}, {L"Steven Hackett", Hackett}, {L"Admiral Hackett", Hackett},
        {L"Hannah Shepard", HannahShepard}, {L"Captain Hannah Shepard", HannahShepard},
        {L"Nihlus", Nihlus}, {L"Nihlus Kryik", Nihlus},
        {L"Udina", Udina}, {L"Donnel Udina", Udina},
        {L"Ambassador Udina", Udina}, {L"Councilor Udina", Udina},
        {L"Tevos", Tevos}, {L"Councilor Tevos", Tevos}, {L"Asari Councilor", Tevos},
        {L"Sparatus", Sparatus}, {L"Councilor Sparatus", Sparatus}, {L"Turian Councilor", Sparatus},
        {L"Valern", Valern}, {L"Councilor Valern", Valern}, {L"Salarian Councilor", Valern},
        {L"Saren", Saren}, {L"Saren Arterius", Saren},
        {L"Benezia", Benezia}, {L"Matriarch Benezia", Benezia}, {L"Matriarca Benezia", Benezia},
        {L"Sovereign", Sovereign}, {L"Nazara", Sovereign}, {L"Sovereign / Nazara", Sovereign},
        {L"Lidanya", Lidanya}, {L"Matriarch Lidanya", Lidanya}, {L"Matriarca Lidanya", Lidanya},
    };
    const auto normalize = [](wchar_t ch) {
        if (ch == L'\u2018' || ch == L'\u2019') return L'\'';
        if (ch == L'\u201c' || ch == L'\u201d') return L'"';
        if (ch >= L'A' && ch <= L'Z') return static_cast<wchar_t>(ch + (L'a' - L'A'));
        return ch;
    };
    for (const auto& alias : aliases) {
        if (std::ranges::equal(name, alias.name, {}, normalize, normalize)) return alias.role;
    }
    return Neutral;
}

inline SpeakerRole factionRole(uint8_t relationship) {
    switch (relationship) {
    case 0: return SpeakerRole::Ally;
    case 2: return SpeakerRole::Hostile;
    default: return SpeakerRole::Neutral;
    }
}

constexpr bool isFactionRole(SpeakerRole role) {
    return role <= SpeakerRole::Hostile;
}

inline SpeakerRole displayedSpeakerRole(std::wstring_view name, bool speakerIsPlayer,
                                       std::optional<SpeakerRole> held = {}) {
    const auto named = namedSpeakerRole(name);
    if (!isFactionRole(named)) return named;
    return held.value_or(speakerIsPlayer ? SpeakerRole::Shepard : SpeakerRole::Neutral);
}

constexpr SpeakerPalette speakerPalette(SpeakerRole role) {
    // Keep the palette swatches and use a lighter name tint where the
    // original swatch falls below the tested subtitle contrast.
    constexpr std::array palettes{
        SpeakerPalette{0x858E9B, 0x353D48, 0xBAC2CD, 0x89929F}, // Neutral
        SpeakerPalette{0x387DB5, 0x1D3955, 0x8AB9DF, 0x5196CF}, // Ally
        SpeakerPalette{0xB52B32, 0x581D24, 0xDA6468, 0xEF6361, 0xFF888A}, // Hostile
        SpeakerPalette{0xC86B8C, 0xECE7E4, 0x4A4D56, 0xD27495}, // Ashley
        SpeakerPalette{0x626A73, 0x252A31, 0xBAC1C8, 0x89929B}, // Kaidan
        SpeakerPalette{0x6496D0, 0x466D60, 0xDDE3E4}, // Liara
        SpeakerPalette{0x96363D, 0x2D3036, 0x9D9473, 0xD97275}, // Wrex
        SpeakerPalette{0x345E9A, 0x272D37, 0x8AA9DD, 0x6693D3}, // Garrus
        SpeakerPalette{0x794D9B, 0x252632, 0xACB0BC, 0xAB7ED0}, // Tali
        SpeakerPalette{0x83E4EE, 0x83E4EE, 0x83E4EE}, // Shepard
        SpeakerPalette{0x263F65, 0x202733, 0xC1AD7D, 0x7592BE}, // Anderson
        SpeakerPalette{0x45546E, 0x222A36, 0xA5A68F, 0x8192AE}, // Joker
        SpeakerPalette{0xD9E3E8, 0x303641, 0xE77726}, // Chakwas
        SpeakerPalette{0x2D466A, 0x252D3A, 0xB9B08D, 0x7693BB}, // Pressly
        SpeakerPalette{0x3B5672, 0x242D36, 0x8B969E, 0x7794B3}, // Adams
        SpeakerPalette{0x27364D, 0x141C2B, 0x78838E, 0x8092AD}, // Jenkins
        SpeakerPalette{0x25466A, 0xAFB9C3, 0xB69A62, 0x7094BC}, // Hackett
        SpeakerPalette{0x4D6783, 0xD4DBE2, 0xB49C75, 0x7894B2}, // HannahShepard
        SpeakerPalette{0xB1424B, 0x242A30, 0xD6D0C3, 0xE16D73}, // Nihlus
        SpeakerPalette{0xD7D3C8, 0x52566B, 0x96918C}, // Udina
        SpeakerPalette{0xAD354E, 0xE5DFDC, 0x8D7AC1, 0xE6697D}, // Tevos
        SpeakerPalette{0x2D436B, 0x913640, 0xDCD6CB, 0x7892BF}, // Sparatus
        SpeakerPalette{0x28253B, 0x903B32, 0xB49A5F, 0x908EA9}, // Valern
        SpeakerPalette{0x505C66, 0x242A31, 0x7FB4DD, 0x86939D}, // Saren
        SpeakerPalette{0x242A31, 0x7BA7BD, 0x777B66, 0x8A929A}, // Benezia
        SpeakerPalette{0xD52B4C, 0x20252D, 0xF2A0B5, 0xFC546B}, // Sovereign
        SpeakerPalette{0x536FA5, 0x303746, 0xC4CCDA, 0x7391C9}, // Lidanya
    };
    static_assert(palettes.size() == static_cast<size_t>(SpeakerRole::Count));
    const auto index = static_cast<size_t>(role);
    return palettes[index < palettes.size() ? index : 0];
}

constexpr uint32_t speakerColor(SpeakerRole role, bool alternate = false) {
    const auto palette = speakerPalette(role);
    if (alternate && isFactionRole(role))
        return palette.subtitleAccent ? palette.subtitleAccent : palette.accent;
    return palette.subtitlePrincipal ? palette.subtitlePrincipal : palette.principal;
}

inline uint32_t shepardColor(int paragon, int renegade) {
    // Preserve Shepard's existing ally blue for neutral starts and ties.
    return renegade > paragon ? 0xFF7070 : speakerColor(SpeakerRole::Shepard);
}

inline size_t speakerNameLength(std::wstring_view line, std::wstring_view spoken = {}) {
    const auto separator = line.find_first_of(L":\uFF1A");
    if (!separator || separator == line.npos || separator > 78 || separator + 1 >= line.size()) return 0;
    const auto name = line.substr(0, separator);
    if (name.front() == L' ' || name.back() == L' ' ||
        name.find_first_of(L"\r\n\t!?\u2026") != name.npos) return 0;
    const auto space = line[separator + 1];
    if (line[separator] != L'\uFF1A' && space != L' ' && space != L'\u00a0') return 0;
    const auto body = line.find_first_not_of(L" \u00a0", separator + 1);
    if (body == line.npos) return 0;
    if (!spoken.empty() && spoken != line && line.substr(body) != spoken) return 0;
    return separator;
}

struct NameTint {
    size_t start{}, length{};
    uint32_t rgb{};
};

} // namespace overlap
