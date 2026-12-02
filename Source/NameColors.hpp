#pragma once
#include "Topics.hpp"
#include "../Dependencies/AmbientDialogue/CaptionColors.hpp"
#include <string_view>

namespace normandy {
constexpr unsigned nativeCyan = 0x8cdbdc;
inline unsigned nameColor(Person person) {
    using overlap::SpeakerRole;
    constexpr std::array roles{
        SpeakerRole::Garrus, SpeakerRole::Wrex, SpeakerRole::Tali,
        SpeakerRole::Liara, SpeakerRole::Ashley, SpeakerRole::Kaidan,
        SpeakerRole::Joker, SpeakerRole::Chakwas, SpeakerRole::Pressly, SpeakerRole::Adams,
        SpeakerRole::Ally, SpeakerRole::Ally, SpeakerRole::Ally, SpeakerRole::Ally
    };
    static_assert(roles.size() == PersonCount);
    return overlap::speakerColor(roles[person]);
}

// Emit names and surrounding text as separate color ranges.
template<class Emit>
void coloredParts(std::wstring_view text, bool enabled, Emit emit) {
    std::size_t offset = 0;
    while (offset < text.size()) {
        auto next = text.size();
        int person = -1;
        if (enabled) {
            for (int i = 0; i < PersonCount; ++i) {
                const auto position = text.find(names[i], offset);
                if (position < next) { next = position; person = i; }
            }
        }
        if (next > offset) emit(text.substr(offset, next - offset), nativeCyan);
        if (person < 0) break;
        const std::wstring_view name = names[person];
        emit(name, nameColor(static_cast<Person>(person)));
        offset = next + name.size();
    }
}

}
