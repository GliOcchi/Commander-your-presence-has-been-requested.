#pragma once

#include <string_view>

namespace normandy {

constexpr char upperAscii(char value) {
    return value >= 'a' && value <= 'z' ? static_cast<char>(value - 'a' + 'A') : value;
}

constexpr bool startsWith(std::string_view text, std::string_view prefix) {
    if (text.size() < prefix.size()) return false;
    for (std::size_t i = 0; i < prefix.size(); ++i)
        if (upperAscii(text[i]) != upperAscii(prefix[i])) return false;
    return true;
}

constexpr bool samePackage(std::string_view first, std::string_view second) {
    return first.size() == second.size() && startsWith(first, second);
}

constexpr bool isShipSection(std::string_view package) {
    constexpr std::string_view prefix = "BIOA_NOR10_";
    if (!startsWith(package, prefix) || package.size() < prefix.size() + 2) return false;
    const auto digit = [](char value) { return value >= '0' && value <= '9'; };
    return digit(package[prefix.size()]) && digit(package[prefix.size() + 1]);
}

enum class Location { Unknown, Normandy, Away };

constexpr Location locateShepard(std::string_view world, std::string_view floor,
    bool touchingShipSection, bool touchingOtherSection) {
    if (isShipSection(floor)) return Location::Normandy;
    if (!floor.empty() && !samePackage(world, floor) && startsWith(floor, "BIOA_"))
        return Location::Away;
    if (touchingShipSection) return Location::Normandy;
    if (touchingOtherSection) return Location::Away;
    if (samePackage(world, "BIOA_NOR00")) return Location::Normandy;
    return floor.empty() ? Location::Unknown : Location::Away;
}

} // namespace normandy
