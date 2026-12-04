#pragma once
#include "CommanderRussian.hpp"

#include <array>
#include <cstdint>
#include <initializer_list>
#include <string>

namespace normandy {

enum Person { Garrus, Wrex, Tali, Liara, Ashley, Kaidan, Joker, Chakwas, Pressly, Adams, Kirrahe, Rentola, Requisitions, Ferguson, PersonCount };
constexpr std::array names{L"Garrus", L"Wrex", L"Tali", L"Liara", L"Ashley", L"Kaidan",
    L"Joker", L"Chakwas", L"Pressly", L"Adams", L"Kirrahe", L"Rentola", L"Requisitions Officer", L"Ian Ferguson"};
constexpr std::array codes{"Garrus", "Wrex", "Tali", "Liara", "Ashley", "Kaidan",
    "Joker", "Chakwas", "Pressly", "Adams", "Kirrahe", "Rentola", "Requisitions Officer", "Ian Ferguson"};

inline const wchar_t* displayName(std::size_t person) { return commander_loc::text(names[person]); }

struct Gate { int id; int argument; bool conditional; };
constexpr Gate f(int id, int argument = -1) { return {id, argument, true}; }
constexpr Gate b(int id, bool expected = true) { return {id, expected, false}; }
constexpr Gate any{-1, 0, false};

struct Branch { Gate gate; int topic = -1; };
using Mask = std::uint64_t;
constexpr Mask bit(int topic) { return Mask{1} << topic; }

struct Result {
    std::array<Mask, PersonCount> pending{};
    int appraisal{-1}; // Reachable tactical response. LE1 supplies no heard flag for it.
    void add(Person person, int topic) {
        if (topic >= 0) pending[person] |= bit(topic);
    }
};

constexpr std::size_t namesPerLine = 6;
using QueryLines = std::array<std::wstring, (PersonCount + namesPerLine - 1) / namesPerLine>;

inline QueryLines describePending(const Result& result) {
    QueryLines lines;
    std::size_t count = 0;
    for (std::size_t i = 0; i < PersonCount; ++i) {
        if (!result.pending[i]) continue;
        auto& line = lines[count / namesPerLine];
        if (!line.empty()) line += L", ";
        else if (!count) line = asi_locale::with(commander_loc::text(L"Ready to talk: {names}"), L"{names}", L"");
        line += displayName(i);
        ++count;
    }
    if (!count) lines[0] = commander_loc::text(L"No pending conversations on the Normandy.");
    return lines;
}

struct WheelNode {
    Gate gate;
    unsigned short edge;
    unsigned short count;
    bool firstValid;
    int topic;
    int heardFlag;
};

#include "WheelData.inc"

template<class Read>
void readWheel(Result& result, Person person, bool patched, const Read& read) {
    const auto* nodes = wheelNodes + wheelRoots[person][patched];
    std::array<bool, wheelCapacity> visited{};
    const auto visit = [&](auto&& self, unsigned index) -> void {
        if (visited[index]) return;
        visited[index] = true;
        const auto& node = nodes[index];
        if (node.topic >= 0 && (node.heardFlag < 0 || read(b(node.heardFlag, false))))
            result.add(person, node.topic);
        if (node.topic <= -2) result.appraisal = -2 - node.topic;
        for (unsigned i = 0; i < node.count; ++i) {
            const auto child = wheelEdges[node.edge + i];
            const auto gate = nodes[child].gate;
            if (gate.id >= 0 && !read(gate)) continue;
            self(self, child);
            if (node.firstValid) break;
        }
    };
    visit(visit, 0);
}

template<class Read>
Result evaluate(const Read& read, bool communityPatch = false, bool officerPresent = false, bool ianPresent = false) {
    const auto first = [&](std::initializer_list<Branch> branches) {
        for (const auto& [gate, topic] : branches)
            if (gate.id < 0 || read(gate)) return topic;
        return -1;
    };
    Result result;

    // Kismet's recruitment test is F418. Keep the node order of each talk tree.
    if (read(f(418, 3))) {
        readWheel(result, Garrus, communityPatch, read);
        const auto opening = first({{f(1087), 0}, {f(1097), 1}, {f(1084, 0), 2},
            {f(1085, 1), 3}, {f(1085, 2), 4}, {f(1085, 3), 5}, {f(1085, 4), 6}});
        if (opening != 2 || read(b(5357, false))) result.add(Garrus, opening);
        if ((opening == 5 || opening == 6) && read(f(1088))) result.add(Garrus, 7);
    }
    if (read(f(418, 4))) {
        readWheel(result, Wrex, communityPatch, read);
        const auto opening = first({{f(1070), 8}, {f(1069), 9}, {b(5110, false), 10},
            {f(1071), 11}, {f(1072), 12}, {f(1073), 13}, {f(1074), 14}});
        result.add(Wrex, opening);
        if (opening >= 11 && (read(f(1078)) || read(f(1077)))) result.add(Wrex, 15);
    }
    if (read(f(418, 5))) {
        readWheel(result, Tali, communityPatch, read);
        result.add(Tali, first({{b(4600)}, {f(1662), 16}, {b(4597), 17}, {b(4591, false), 18},
            {f(1659), 19}, {f(1660), 20}, {f(1661), 21}}));
    }
    if (read(f(418, 2))) {
        readWheel(result, Liara, communityPatch, read);
        result.add(Liara, first({{b(4516), 22}, {b(4570), 23}, {f(913), 24}, {f(912), 25}, {f(914), 26}}));
    }
    if (read(f(418, 1))) {
        readWheel(result, Ashley, communityPatch, read);
        result.add(Ashley, first({{f(906), 27}, {f(907, 0), 28}, {f(908, 0), 29}, {f(916, 3), 30}}));
    }
    if (read(f(418, 0))) {
        readWheel(result, Kaidan, communityPatch, read);
        result.add(Kaidan, first({{b(4693)}, {f(937, 0), 31}, {f(939, 1), 32}, {f(941, 2), 33}, {f(943, 3), 34}}));
    }

    if (read(b(3214))) {
        readWheel(result, Joker, communityPatch, read);
        result.add(Joker, first({{f(1060, 1)}, {f(1211), 35}, {f(1210), 36}, {b(3163)},
            {f(1207), 37}, {f(1209), 38}, {f(1208), 39}}));
    }
    if (read(b(3214)) || (!read(f(812, 0)) && !read(b(3497))))
        readWheel(result, Chakwas, communityPatch, read);
    readWheel(result, Pressly, communityPatch, read);
    readWheel(result, Adams, communityPatch, read);
    // The stock graph tests these flags true and writes true on entry.
    // The Community Patch makes them playable as one-time branches.
    if (communityPatch && read(b(2505)) && (read(b(3214)) || (!read(f(812, 0)) && !read(b(3497))))) {
        if (!read(b(4393))) {
            if (read(b(3943))) {
                if (read(b(5313, false))) result.add(Chakwas, 40);
            } else if (read(b(3214))) {
                if (read(b(5314, false))) result.add(Chakwas, 41);
            } else if (read(b(4076)) && read(b(5315, false))) {
                result.add(Chakwas, 42);
            }
        }
    }
    if (read(b(3214)) && !read(b(4393))) {
        if (read(b(4424, false))) result.add(Pressly, 43);
        if (read(b(4426, false))) result.add(Adams, 44);
    }
    if (read(f(1411, 0))) {
        if (read(f(1412, 0)) && read(b(4285, false))) result.add(Kirrahe, 45);
        if (read(b(7101, false))) result.add(Rentola, 46);
    }
    if (officerPresent && read(b(5610, false))) result.add(Requisitions, 0);
    if (ianPresent && read(b(3214)) && read(b(3942)) && read(b(2509, false)) && read(b(8214, false)))
        result.add(Ferguson, 0);
    return result;
}

// A mission-specific tactical report can be proven new if its mission was
// completed during observation. Loading a pre-existing campaign starts unknown.
struct AppraisalHistory {
    unsigned completed{};
    unsigned lastMission{};
    unsigned fresh{};
    bool sampled{};

    void observe(unsigned now, unsigned last, bool samePlot) {
        if (sampled && (completed & ~now)) fresh = 0;
        if (sampled && samePlot && !(completed & ~now)) fresh |= now & ~completed & ~lastMission;
        completed = now;
        lastMission = last;
        sampled = true;
        fresh &= now;
    }
    void hear(int entry) {
        constexpr std::array starts{403, 409, 420, 429, 438};
        for (unsigned i = 0; i < 4; ++i)
            if (entry >= starts[i] && entry < starts[i + 1]) fresh &= ~(1u << i);
    }
    void apply(Result& result) const {
        const int route = result.appraisal;
        if (route >= 0 && route < 4 && (fresh & (1u << route)))
            result.add(Kaidan, 60 + route);
    }
};

struct Notices {
    static constexpr std::uint64_t durationMs = 10000;
    Result current;
    std::array<Mask, PersonCount> announced{};
    std::array<Mask, PersonCount> showing{};
    std::array<std::uint64_t, PersonCount> expires{};

    void refresh(const Result& next, std::uint64_t now) {
        for (std::size_t i = 0; i < PersonCount; ++i) {
            showing[i] &= next.pending[i];
            // A save rollback can restore a branch that was already consumed.
            announced[i] &= next.pending[i];
            const auto newTopics = next.pending[i] & ~announced[i];
            if (newTopics) {
                showing[i] |= newTopics;
                expires[i] = now + durationMs;
                announced[i] |= newTopics;
            }
        }
        current = next;
    }
};

} // namespace normandy
