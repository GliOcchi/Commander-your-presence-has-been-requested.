#include "../Source/Topics.hpp"
#include "../Source/NameColors.hpp"
#include "../Source/Location.hpp"
#include "../Source/ToastStack.hpp"

#include <cstdio>
#include <cstdlib>
#include <set>

using namespace normandy;

namespace {

struct Snapshot {
    std::set<int> flags;
    int garrusStage{};
    int kaidanStage{};

    // Existing fixtures isolate character progression with shared codex pages already awarded.
    std::set<int> missingCodex;
    bool operator()(Gate gate) const {
        const auto has = [&](int flag) { return flags.contains(flag); };
        static const std::set<int> codexPages{5088, 5726, 5733, 5766, 5781, 5793, 5806, 5820, 5927,
            6141, 6142, 6143, 6145, 6146, 6153, 6154, 6155, 6156, 6157, 6159, 6165, 6166, 6167,
            6168, 6169, 6170, 6171, 6172, 6173, 6180, 6182, 6186, 6188, 6189, 6199, 6202, 6208,
            6209, 6210, 6221, 6222, 6224};
        if (!gate.conditional && codexPages.contains(gate.id))
            return !missingCodex.contains(gate.id) == (gate.argument != 0);
        if (!gate.conditional) return has(gate.id) == (gate.argument != 0);
        switch (gate.id) {
            case 418: {
                constexpr int recruited[]{3939, 3940, 3943, 3941, 3942, 3944};
                return has(recruited[gate.argument]);
            }
            case 938: return !has(4639) && kaidanStage == 0 && has(2506);
            case 940: return !has(3960) && kaidanStage == 1 && has(4688) && has(2506);
            case 942: return !has(3960) && kaidanStage == 2 && has(4688) && ((has(2506) && (has(2507) || has(2508))) || (has(2507) && has(2508)));
            case 1084: return garrusStage == gate.argument;
            case 1085: return has(5356) && garrusStage == gate.argument;
            case 1087: return has(5241) && !has(5348);
            case 1088: return !has(5350) && !has(5361) && !has(4637) && garrusStage >= 3;
            case 1097: return has(5361) && !has(5366);
            case 1069: return has(2509) && !has(5339);
            case 1070: return has(5241) && !has(5338);
            case 1071: return has(5334) && has(5110) && !has(5111);
            case 1077: return has(5337) && has(5335) && !has(5336);
            case 1078: return !has(5337) && has(5335) && !has(5336);
            case 1209: return has(3162) && !has(5620);
            case 912: return has(3162) && !has(4521) && !has(4388);
            case 1411: return has(2509) && !has(6383);
            case 1412: return has(4464) && !has(6383);
            default: return false;
        }
    }
};

void expect(bool value, const char* description) {
    if (!value) {
        std::fprintf(stderr, "FAIL: %s\n", description);
        std::exit(1);
    }
}

} // namespace

int main() {
    expect(nameColor(Kaidan) == 0x89929B && nameColor(Garrus) == 0x6693D3, "shared companion palette");
    expect(nameColor(Joker) == 0x8192AE && nameColor(Chakwas) == 0xD9E3E8 &&
        nameColor(Pressly) == 0x7693BB && nameColor(Adams) == 0x7794B3, "named crewmates use their own palettes");
    expect(nameColor(Requisitions) == 0x5196CF, "generic crew use the ally palette");
    const std::wstring colored = L"Ready to talk: Kaidan, Garrus\nChakwas";
    std::size_t offset = 0, namesColored = 0;
    coloredParts(colored, true, [&](std::wstring_view part, unsigned color) {
        expect(colored.substr(offset, part.size()) == part, "native range offsets preserve original text");
        if (color != nativeCyan) {
            expect(part == L"Kaidan" || part == L"Garrus" || part == L"Chakwas",
                "native formatting touches character names only");
            ++namesColored;
        }
        offset += part.size();
    });
    expect(offset == colored.size() && namesColored == 3, "all name ranges in a multiline query");
    std::wstring uncolored;
    coloredParts(L"Commander, Kaidan wants to talk.", false,
        [&](std::wstring_view part, unsigned color) {
            expect(color == nativeCyan, "disabled color uses native cyan");
            uncolored += part;
        });
    expect(uncolored == L"Commander, Kaidan wants to talk.", "plain message retained");

    expect(locateShepard("BIOA_ICE00", "BIOA_NOR10_03_LAY", true, false) == Location::Normandy,
        "Noveria parent world with the live Normandy floor and trigger");
    expect(locateShepard("BIOA_ICE00", "bioa_nor10_03_lay", false, false) == Location::Normandy,
        "ship floor works without a touching volume and with mixed case");
    expect(locateShepard("BIOA_ICE00", "", true, false) == Location::Normandy,
        "ship trigger covers temporary loss of ground");
    expect(locateShepard("BIOA_ICE00", "BIOA_ICE00", true, false) == Location::Normandy,
        "ship trigger can localize a shared persistent-world floor");
    expect(locateShepard("BIOA_ICE00", "BIOA_ICE20_13_LAY", true, false) == Location::Away,
        "grounded on a planetary floor during an overlap");
    expect(locateShepard("BIOA_ICE00", "", false, true) == Location::Away,
        "planetary trigger with no ground");
    expect(locateShepard("BIOA_ICE00", "", false, false) == Location::Unknown,
        "resident ship packages alone provide no location");
    expect(locateShepard("BIOA_NOR00", "", false, false) == Location::Normandy,
        "dedicated Normandy world");
    Snapshot save{{3214, 4424, 4426, 3941, 5357, 5624, 4064}, 3};
    expect(evaluate(save).pending[Garrus] == bit(7), "standalone Saleon question at root 157 before another story");
    save.flags.insert(5356);
    const auto pendingSave = save;
    const auto pending = evaluate(save);
    expect(pending.pending[Garrus] == (bit(5) | bit(7)), "Garrus has two available topics in one conversation");
    expect(describePending(pending)[0] == L"Ready to talk: Garrus", "manual query shows one name for two topics");
    expect(describePending(Result{})[0] == L"No pending conversations on the Normandy.", "empty query is explicit");

    Notices notices;
    notices.refresh(pending, 1000);
    expect(notices.showing[Garrus] == (bit(5) | bit(7)), "one Garrus HUD line can cover two topics");
    notices.refresh(pending, 5000);
    expect(notices.expires[Garrus] == 11000, "same deck does not restart the notice");

    save.flags.insert(4637); // Transition 3703 after agreeing to look for Saleon.
    notices.refresh(evaluate(save), 6000);
    expect(notices.showing[Garrus] == bit(5), "hearing one topic leaves the other pending");
    save.flags.erase(5356); // Transition 3700 after covering the other branch.
    notices.refresh(evaluate(save), 7000);
    expect(notices.showing[Garrus] == 0, "heard topics clear the notice");
    notices.refresh(evaluate(pendingSave), 9000);
    expect(notices.showing[Garrus] == (bit(5) | bit(7)), "rollback restores both topics even in an existing HUD session");
    notices = {};
    notices.refresh(evaluate(pendingSave), 9500);
    expect(notices.expires[Garrus] == 19500, "a newly loaded HUD session announces pending topics");

    save.flags.insert(5361);
    expect(evaluate(save).pending[Garrus] == bit(1), "Saleon completion without Garrus unlocks its debrief");
    save.flags.insert(5366); // 3714.
    expect(evaluate(save).pending[Garrus] == 0, "debrief flag excludes the heard branch");

    Snapshot tali{{3944, 4591}};
    expect(!evaluate(tali).pending[Tali], "Tali before acquiring the geth data");
    tali.flags.insert(4597);
    expect(evaluate(tali).pending[Tali] == bit(17), "Tali before interacting with the data available");
    tali.flags.erase(4597); // 2851.
    expect(!evaluate(tali).pending[Tali], "Tali after delivery");
    tali.flags.insert(4597);
    tali.flags.insert(4600); // 2854.
    expect(!evaluate(tali).pending[Tali], "Tali refusal takes precedence over pending data");

    Snapshot postNoveria{{3214, 2505, 3943, 3162, 4424, 4426, 5624, 4530}};
    const auto stock = evaluate(postNoveria);
    const auto patched = evaluate(postNoveria, true);
    expect(stock.pending[Joker] == bit(38) && stock.pending[Liara] == bit(25), "separate Noveria debriefs");
    expect(describePending(stock)[0] == L"Ready to talk: Liara, Joker", "query names all pending characters");
    expect(!stock.pending[Chakwas] && patched.pending[Chakwas] == bit(40), "Community Patch enables Chakwas' first-time branch");
    postNoveria.flags.insert({5620, 4521, 5313}); // 4039, 2752 and 3643.
    expect(!evaluate(postNoveria, true).pending[Joker] && !evaluate(postNoveria, true).pending[Liara]
        && !evaluate(postNoveria, true).pending[Chakwas], "the three completion flags clear their own branches");

    Snapshot salarians{{2509, 4464}};
    expect(evaluate(salarians).pending[Kirrahe] == bit(45) && evaluate(salarians).pending[Rentola] == bit(46),
        "post-Virmire passengers may both have an update");
    salarians.flags.insert(6383);
    expect(!evaluate(salarians).pending[Kirrahe] && !evaluate(salarians).pending[Rentola], "no alert after STG disembarks");

    Snapshot armor{{3942, 5110, 5334, 5335, 5337}};
    expect(evaluate(armor).pending[Wrex] == (bit(11) | bit(15)), "armor turn-in alongside a new story");
    armor.flags.insert(5336);
    expect(evaluate(armor).pending[Wrex] == bit(11), "armor turn-in clears independently");
    armor.flags.erase(3942);
    expect(!evaluate(armor).pending[Wrex], "absent Wrex cannot be announced");

    for (bool cp : {false, true}) {
        Snapshot k{{3939, 3162}};
        expect(!evaluate(k, cp).pending[Kaidan] && evaluate(k, cp).appraisal == 2,
            "repeatable Noveria tactical report alone has unknown heard state");
        k.flags.insert(2506);
        for (int stage = 0; stage < 3; ++stage) {
            k.kaidanStage = stage;
            if (stage) k.flags.insert(4688);
            if (stage == 2) k.flags.insert(2507);
            const auto before = k;
            expect(evaluate(k, cp).pending[Kaidan] != 0, "personal input reachable from the familiar wheel");
            k.kaidanStage++;
            k.flags.erase(4688);
            expect(!evaluate(k, cp).pending[Kaidan], "consuming the personal response clears its alert");
            expect(evaluate(before, cp).pending[Kaidan] != 0, "reloading before the response restores its alert");
        }
        k.flags.insert(3161);
        expect(evaluate(k, cp).appraisal == 1, "Feros precedes Noveria in the appraisal route");
        k.flags.erase(3939);
        expect(evaluate(k, cp).appraisal < 0, "no appraisal when Kaidan is absent");
    }

    Snapshot john{{3939, 4688, 2506}, 0, 2};
    expect(!evaluate(john, true).pending[Kaidan], "John00 159 before second main mission");
    john.flags.insert({2508, 3162});
    const auto priorJohn = john;
    expect(evaluate(john, true).pending[Kaidan] != 0, "John00 160 personal input, third tier");
    john.kaidanStage = 3;
    john.flags.erase(4688);
    expect(!evaluate(john, true).pending[Kaidan] && evaluate(john, true).appraisal == 2,
        "John00 161 consumed the third tier while retaining the Noveria appraisal");
    expect(evaluate(priorJohn, true).pending[Kaidan] != 0, "John00 160 restored");
    Snapshot crew{{3214, 3942}};
    expect(!evaluate(crew, true).pending[Ferguson], "unconfirmed DLC actor");
    auto availableCrew = evaluate(crew, true, true, true);
    expect(availableCrew.pending[Ferguson] && availableCrew.pending[Requisitions], "visible crew and fresh topics");
    crew.flags.insert({5610, 8214});
    auto heardCrew = evaluate(crew, true, true, true);
    expect(!heardCrew.pending[Ferguson] && !heardCrew.pending[Requisitions], "store and repeatable DLC chatter excluded");

    AppraisalHistory appraisals;
    Result tactical;
    tactical.appraisal = 2;
    appraisals.observe(8u, 8u, false); // Therum done before starting the ASI.
    appraisals.observe(12u, 4u, true); // Noveria completed during play.
    appraisals.observe(12u, 4u, false); // Travel to the ship.
    appraisals.apply(tactical);
    expect(tactical.pending[Kaidan] == bit(62), "newly witnessed Noveria appraisal is pending");
    appraisals.hear(358);
    expect(appraisals.fresh == 4, "asking for personal input leaves the tactical report pending");
    appraisals.hear(420);
    expect(!appraisals.fresh, "hearing the Noveria report clears only that report");
    appraisals = {};
    appraisals.observe(12, 4, false);
    expect(!appraisals.fresh, "loading an old save cannot invent unheard appraisals");

    Snapshot engineering{{3214, 4426}};
    engineering.missingCodex.insert(5088);
    expect(evaluate(engineering).pending[Adams] != 0, "fresh Normandy question in the engineering wheel");
    engineering.missingCodex.clear();
    expect(!evaluate(engineering).pending[Adams], "repeatable engineering answer after the codex award");
    Result fullRoster;
    fullRoster.pending.fill(bit(0));
    const auto lines = describePending(fullRoster);
    expect(lines[0] == L"Ready to talk: Garrus, Wrex, Tali, Liara, Ashley, Kaidan"
        && lines[1] == L"Joker, Chakwas, Pressly, Adams, Kirrahe, Rentola"
        && lines[2] == L"Requisitions Officer, Ian Ferguson", "query wraps a full roster");

    PhraseOrder phrases;
    std::mt19937 generator(591);
    std::array<std::size_t, 2000> history{};
    for (std::size_t i = 0; i < history.size(); ++i) {
        history[i] = phrases.next(generator);
        for (std::size_t gap = 1; gap <= std::min(i, PhraseOrder::repeatGap); ++gap) {
            expect(history[i] != history[i - gap], "every repeated phrase has at least five between uses");
        }
    }
    expect(std::set(history.begin(), history.end()).size() == PhraseOrder::phraseCount, "the rotation still uses all eight phrases");

    ToastStack stack;
    stack.push(L"first alert", Garrus, 100);
    expect(stack.entries()[0].position(100) < 0.0f && stack.entries()[0].opacity(100) == 0.0f,
        "the first alert starts above the first row and transparent");
    expect(stack.entries()[0].position(460) == 0.0f && stack.entries()[0].opacity(460) == 1.0f,
        "the alert arrives at the top fully visible");
    stack.push(L"second alert", Liara, 500);
    expect(stack.entries().size() == 2 && stack.entries()[0].text == L"second alert", "a second character stacks at the top");
    expect(stack.entries()[1].position(500) == 0.0f && stack.entries()[1].position(860) == 1.0f,
        "the older entry moves smoothly into the second row");
    stack.push(L"campaign alert", Tali, 900);
    stack.dismiss(Tali, 1400);
    expect(stack.entries()[0].opacity(1760) == 0.5f, "a topic consumed in game begins its fade early");
    stack.advance(2120);
    expect(stack.entries().size() == 2, "the finished fade releases its row");
    const auto firstFade = 100 + Toast::fadeIn + Toast::hold;
    expect(stack.entries()[1].opacity(firstFade + Toast::fadeOut / 2) == 0.5f,
        "pushing new notices preserves the original fade schedule");
    stack.advance(firstFade + Toast::fadeOut + 400);
    expect(stack.entries().empty(), "the final alert expires");
    stack.push(L"original query", ToastStack::query, 10000);
    stack.push(L"updated query", ToastStack::query, 10100);
    expect(stack.entries().size() == 1 && stack.entries()[0].text == L"updated query", "the query updates the existing list");

    for (int key = 0; key < 24; ++key) {
        stack.push(L"queued alert", key, 10200);
        expect(stack.entries().size() <= ToastStack::capacity, "rapid alerts respect the stack capacity");
    }
    expect(stack.entries().size() == ToastStack::capacity && stack.entries().front().key == 23 &&
        stack.entries().back().key == 12, "a full stack retains the most recent notices");
    stack.advance(10200 + Toast::fadeIn + Toast::hold + Toast::fadeOut);
    expect(stack.entries().empty(), "a full stack can expire in one render update after a pause");

    std::puts("PASS: campaign replay, manual status text, phrase spacing, slide, stacking, and fades");
}
