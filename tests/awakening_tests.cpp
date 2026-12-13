#include "native_fixture.h"
#include <algorithm>
void runPlannerTests();

namespace awakening::test {
void testOwnedResources(NativeFixture&);
}

namespace awakening::test {
namespace {
bool contains(const Options& offered, AbilityId target) {
    return std::find(offered.begin(), offered.end(), target) != offered.end();
}

void referenceComparison(NativeFixture& game) {
    unsigned replaced = 0, natural = 0, promotionRolls = 0, seedStepped = 0;
    for (Word seed = 1; seed <= 192; ++seed) {
        const Word saved = seed * 0x345679u;
        const EquipWords equipped{1, 0, 0, 0, 0, 0};
        game.command({"off"});
        game.reset(seed, saved, equipped);
        game.generate();
        const auto originalIntermediate = game.offers();
        const auto draw = game.previewDraw();
        if (draw % 100 < 8) {
            ++promotionRolls;
        }
        if (game.currentSeed() != saved) {
            ++seedStepped;
        }
        game.finalize();
        const auto vanilla = game.offers();
        const auto vanillaWords = game.randomWords();
        const auto originalGear = game.gearBytes();
        game.reset(seed, saved, equipped);
        game.command({"next", "5"});
        game.generate();
        REQUIRE(game.offers() == originalIntermediate && game.previewDraw() == draw);
        const auto gearBefore = game.gearBytes(), menuBefore = game.menuBytes();
        REQUIRE(game.runPre() == kMhwRngActionFilterVanilla);
        REQUIRE(game.runPost(draw) == kMhwRngActionContinue);
        const auto menuAfter = game.menuBytes();
        REQUIRE(gearBefore == game.gearBytes());
        REQUIRE(std::equal(menuBefore.begin(), menuBefore.begin() + 0x334e, menuAfter.begin()));
        REQUIRE(std::equal(menuBefore.begin() + 0x3350, menuBefore.end(), menuAfter.begin() + 0x3350));
        REQUIRE(game.runPost(draw) == kMhwRngActionContinue);
        game.finalize();
        const auto actual = game.offers();
        REQUIRE(actual[0] == vanilla[0] && actual[1] == vanilla[1]);
        REQUIRE(game.randomWords() == vanillaWords);
        REQUIRE(game.gearBytes() == originalGear);
        if (actual != vanilla) {
            ++replaced;
            REQUIRE(actual[2] == 5 && !contains(vanilla, 5));
        } else if (contains(vanilla, 5)) {
            ++natural;
        }
        REQUIRE(game.runPre() == kMhwRngActionContinue);
    }
    REQUIRE(replaced > 0 && natural > 0 && promotionRolls > 0);
    std::printf("Original 15.23 generator/finalizer A/B: 192 exact gear/RNG pairs; %u replacements, %u "
                "natural targets, %u promotion rolls, %u native seed-retry changes.\n",
                replaced, natural, promotionRolls, seedStepped);
}

void retryAndAcceptance(NativeFixture& game) {
    game.configureSparseWeights(true);
    unsigned retries = 0, controlled = 0;
    for (Word seed = 1; seed <= 320; ++seed) {
        const auto saved = seed * 0x123457u;
        auto start = [&] { game.reset(seed, saved, {1, 0, 0, 0, 0, 0}); };
        game.command({"off"});
        start();
        game.generate();
        const auto rerolled = game.currentSeed();
        game.finalize();
        const auto vanilla = game.offers();
        const auto words = game.randomWords();
        game.confirm(2, 1);
        const auto after = game.currentSeed();
        REQUIRE(after != rerolled);
        start();
        game.command({"next", "5"});
        game.generate();
        REQUIRE(game.currentSeed() == rerolled);
        REQUIRE(game.runPre() == kMhwRngActionFilterVanilla);
        REQUIRE(game.runPost(game.previewDraw()) == kMhwRngActionContinue);
        game.finalize();
        const auto actual = game.offers();
        REQUIRE(actual[0] == vanilla[0] && actual[1] == vanilla[1] && game.randomWords() == words);
        game.confirm(2, 1);
        REQUIRE(game.skills()[1] == actual[2] && game.currentSeed() == after);
        if (saved != rerolled) {
            ++retries;
            if (vanilla != actual) {
                ++controlled;
            }
        }
    }
    REQUIRE(retries && controlled);
    std::printf("Sparse real B660: %u/320 paired rounds actually advanced seed during retries; %u of "
                "those also changed last offer; all post-confirm seeds equal.\n",
                retries, controlled);
    game.configureSparseWeights(false);
}

void realViUpgrade(NativeFixture& game) {
    unsigned revised = 0, natural = 0, metadataOnly = 0;
    game.upgradeChance(35);
    for (Word seed = 1; seed <= 160; ++seed) {
        const auto saved = seed * 0x19773u;
        auto start = [&] { game.reset(seed, saved, {1, 5, 0, 0, 0, 0}); };
        game.command({"off"});
        start();
        game.generate();
        game.finalize();
        const auto vanilla = game.offers();
        const auto random = game.randomWords();
        const auto beforeSave = game.currentSeed();
        game.confirm(0, 1);
        const auto vanillaSave = game.currentSeed();
        start();
        game.command({"next", "6"});
        game.generate();
        const auto menu = game.menuBytes();
        const auto beforeGear = game.gearBytes();
        REQUIRE(game.runPre() == kMhwRngActionFilterVanilla);
        REQUIRE(game.runPost(game.previewDraw()) == kMhwRngActionContinue);
        const auto after = game.menuBytes();
        REQUIRE(beforeGear == game.gearBytes());
        REQUIRE(std::equal(menu.begin(), menu.begin() + 0x334a, after.begin()));
        REQUIRE(std::equal(menu.begin() + 0x334c, menu.begin() + 0x336c, after.begin() + 0x334c));
        REQUIRE(std::equal(menu.begin() + 0x3371, menu.end(), after.begin() + 0x3371));
        game.finalize();
        auto controlled = game.offers();
        REQUIRE(controlled[1] == vanilla[1] && controlled[2] == vanilla[2] &&
                game.randomWords() == random && game.currentSeed() == beforeSave);
        if (controlled[0] == 6) {
            if (vanilla[0] == 6) {
                ++natural;
            } else {
                ++revised;
            }
            REQUIRE(get<int>(game.ui() + 0x336c) == 1 && get<unsigned char>(game.ui() + 0x3370) == 1);
            game.confirm(0, get<int>(game.ui() + 0x336c));
            REQUIRE(game.skills() == (EquipWords{1, 6, 0, 0, 0, 0}) &&
                    game.currentSeed() == vanillaSave);
        } else {
            REQUIRE(controlled == vanilla && menu == after);
            ++metadataOnly;
        }
    }
    REQUIRE(revised && natural);
    game.upgradeChance(100);
    std::printf("Real BB40 plus B660/B8C0: 160 VI pairs; %u actively offered, %u natural, %u vanilla "
                "fallback; original apply/seed and both neighbors verified.\n",
                revised, natural, metadataOnly);
    for (const auto skills : {EquipWords{1, 0, 5, 0, 0, 0}, EquipWords{1, 5, 5, 0, 0, 0},
                              EquipWords{1, 5, 6, 0, 0, 0}, EquipWords{1, 0, 0, 0, 0, 0}}) {
        game.reset(33, 42, skills);
        game.setOptions({8, 9, 10});
        game.command({"next", "6"});
        const auto menu = game.menuBytes();
        REQUIRE(game.runPre() == kMhwRngActionFilterVanilla &&
                game.runPost(41) == kMhwRngActionContinue && game.menuBytes() == menu);
    }
}

void commandHelp(NativeFixture& game) {
    game.command({"plan", "atk5"});
    game.command({"status"});
    REQUIRE(game.contains("Goal: atk5"));
    const auto originalPlan = game.chat;

    for (const auto language : {"en", "zh"}) {
        game.language = language;
        const bool english = std::strcmp(language, "en") == 0;
        game.command({});
        const auto overview = game.chat;
        game.command({"help"});
        REQUIRE(game.chat == overview && game.chat.size() <= 8);
        REQUIRE(game.contains("selective") && game.contains("$rng") && game.contains("Tab"));
        REQUIRE(game.contains(english ? "awaken next sharp5" : "awaken next 斩5"));
        REQUIRE(game.contains(english ? "awaken plan velk atk6 sharp5" : "awaken plan 冰 攻6 斩5"));
        REQUIRE(game.contains("awaken status") && game.contains("awaken off"));

        game.command({"list"});
        REQUIRE(game.chat.size() <= 8 && game.contains("awaken list 1"));
        REQUIRE(game.contains(english ? "awaken list essence 2" : "awaken list 套装 2"));
        REQUIRE(game.contains(english ? "velk = 117" : "冰 = 117"));
    }

    game.language = "en";
    game.command({"status"});
    REQUIRE(game.chat == originalPlan);
    game.command({"off"});
}

void tabCompletion(NativeFixture& game) {
    const auto includes = [](const std::vector<std::string>& values, const char* expected) {
        for (const auto& item : values) {
            if (item == expected) {
                return true;
            }
        }
        return false;
    };
    REQUIRE((game.complete({}, "pl") == std::vector<std::string>{"plan"}));
    const auto sets = game.complete({"LiSt"}, "套");
    REQUIRE(includes(sets, "套装") && includes(sets, "套裝"));
    REQUIRE((game.complete({"next"}, "冰牙") == std::vector<std::string>{"冰牙", "冰牙龙"}));
    REQUIRE(includes(game.complete({"next"}, "冰"), "冰"));
    REQUIRE(includes(game.complete({"next"}, "VE"), "velk"));
    REQUIRE(includes(game.complete({"plan", "冰", "攻6"}, "斩"), "斩5"));
    REQUIRE(includes(game.complete({"plan", "冰", "攻6", "斩5", "防5"}, "atk"), "atk5"));
    REQUIRE(includes(game.complete({"plan", "攻5"}, "攻"), "攻5"));
    REQUIRE(game.complete({"next", "冰"}, "").empty());
    REQUIRE(game.complete({"plan", "冰", "攻6", "斩5", "攻5", "属5"}, "").empty());
    REQUIRE(game.complete({"plan"}, "套装").empty());
    REQUIRE(game.complete({"status"}, "").empty());
    const auto gold = game.complete({"plan"}, "金");
    REQUIRE(includes(gold, "金") && includes(gold, "金火") && includes(gold, "金狮"));
    const auto all = game.complete({"plan"}, "");
    REQUIRE(all.size() < 512 && includes(all, "冰") && includes(all, "velk") &&
            includes(all, "炎王") && includes(all, "teo") && includes(all, "孔4"));
}

void safeModes(NativeFixture& game) {
    game.command({"off"});
    game.reset(973, 7, {1, 0, 0, 0, 0, 0});
    game.setOptions({8, 9, 10});
    game.command({"list", "1"});
    REQUIRE(game.contains("Attack Increase V"));
    game.mode = kMhwRngModeObserveOnly;
    game.command({"next", "5"});
    REQUIRE(game.contains("Selective") && game.runPre() == kMhwRngActionContinue);
    game.mode = kMhwRngModeSelective;
    game.command({"next", "5"});
    game.command({"plan", "6", "6"});
    REQUIRE(game.contains("Multiple equipped"));
    game.hookCount = 2;
    REQUIRE(game.runPre() == kMhwRngActionContinue);
    game.hookCount = 1;
    REQUIRE(game.runPre() == kMhwRngActionContinue);
    game.command({"next", "5"});
    const auto before = game.menuBytes();
    REQUIRE(game.runPre() == kMhwRngActionFilterVanilla);
    REQUIRE(game.runPost(12, true) == kMhwRngActionContinue);
    REQUIRE(game.menuBytes() == before);
    game.command({"next", "5"});
    REQUIRE(game.runPre() == kMhwRngActionFilterVanilla);
    game.command({"off"});
    REQUIRE(game.runPost(31) == kMhwRngActionContinue && game.menuBytes() == before);
}

void roll(NativeFixture& game) {
    game.setOptions({8, 9, 10});
    game.setSource(-1);
    REQUIRE(game.runPre() == kMhwRngActionFilterVanilla);
    REQUIRE(game.runPost(41) == kMhwRngActionContinue);
}

void oneShotHistory(NativeFixture& game) {
    game.reset(71, 3, {1, 0, 0, 0, 0, 0});
    game.command({"next", "5"});
    roll(game);
    REQUIRE(game.offers()[2] == 5);
    game.command({"status"});
    REQUIRE(game.contains("Last one-shot result: ID 5 (targeted)") && game.contains("finished"));
    REQUIRE(!game.contains("Offered ID") && !game.contains("Choose slot"));
    const auto history = game.chat;
    game.generate();
    REQUIRE(game.runPre() == kMhwRngActionContinue);
    game.finalize();
    game.tick();
    game.command({"status"});
    REQUIRE(game.chat == history);
    game.language = "zh";
    game.command({"status"});
    REQUIRE(game.contains("上次单次结果") && game.contains("单次目标已结束") && !game.contains("本轮候选"));
    game.language = "en";

    game.command({"next", "6"});
    roll(game); // No rank-V source is installed.
    game.command({"status"});
    REQUIRE(game.contains("Last one-shot result: left the native result unchanged") &&
            game.contains("finished") && game.runPre() == kMhwRngActionContinue);
}

void expiredPlanOffer(NativeFixture& game) {
    game.reset(5, 3, {1, 5, 0, 0, 0, 0});
    game.command({"plan", "6"});
    auto hasOffer = [&] {
        game.command({"status"});
        REQUIRE(game.contains("Offered ID 6") && game.contains("slot 2") && game.contains("0/1"));
    };
    auto isWaiting = [&] {
        game.command({"status"});
        REQUIRE(game.contains("Waiting for the next") && game.contains("0/1") &&
                !game.contains("Offered ID") && !game.contains("Choose slot"));
    };
    roll(game);
    hasOffer();
    // Native menu reset clears the candidates even when the installed abilities stay unchanged.
    game.setOptions({});
    game.tick();
    isWaiting();
    roll(game);
    hasOffer();
    game.setSource(-1); // Identical visible IDs no longer carry the recommended upgrade metadata.
    isWaiting();
    roll(game);
    hasOffer();
    game.setPotential(1); // A stored-potential change alone retires the round.
    isWaiting();
    roll(game);
    hasOffer();
    const auto sameIds = game.offers();
    REQUIRE(game.runPre() == kMhwRngActionFilterVanilla); // No new post result yet.
    REQUIRE(game.offers() == sameIds);
    isWaiting();
    REQUIRE(game.runPost(41, true) == kMhwRngActionContinue);
    game.command({"status"});
    REQUIRE(game.contains("Last roll left unchanged") && game.contains("0/1") &&
            !game.contains("Choose slot"));
}

void pendingNativePromotion(NativeFixture& game) {
    Word draw = 0;
    for (Word seed = 1; seed <= 512; ++seed) {
        game.reset(seed, 3, {1, 0, 0, 0, 0, 0});
        draw = game.previewDraw();
        if (draw % 100 < 8) {
            break;
        }
    }
    REQUIRE(draw % 100 < 8);
    game.command({"plan", "3"});
    game.setOptions({2, 9, 10});
    REQUIRE(game.runPre() == kMhwRngActionFilterVanilla);
    REQUIRE(game.runPost(draw) == kMhwRngActionContinue);
    REQUIRE(game.offers()[0] == 2);
    game.command({"status"});
    REQUIRE(game.contains("ID 3 (natural)") && game.contains("0/1"));
    game.finalize(); // Original finalizer promotes the first raw candidate from 2 to 3.
    REQUIRE(game.offers()[0] == 3);
    game.command({"status"});
    REQUIRE(game.contains("ID 3 (natural)") && game.contains("0/1"));
    game.setOptions({3, 9, 8}); // Sharing the target ID does not make a different tuple the same offer.
    game.command({"status"});
    REQUIRE(game.contains("Waiting for the next") && !game.contains("Choose slot"));
}

void confirmedPlan(NativeFixture& game) {
    game.reset(71, 3, {1, 0, 0, 0, 0, 0});
    game.command({"plan", "5", "7"});
    roll(game);
    auto first = game.offers()[2];
    REQUIRE(first == 5 || first == 7);
    const AbilityId second = first == 5 ? 7 : 5;
    game.command({"status"});
    REQUIRE(game.contains("0/2") && game.contains("slot 2"));
    // Rendering and repeated callbacks are not equipping: the same target is repeated, not advanced.
    game.tick();
    roll(game);
    REQUIRE(game.offers()[2] == first);
    game.command({"status"});
    REQUIRE(game.contains("0/2"));
    game.confirm(2, 1);
    game.tick();
    roll(game);
    REQUIRE(game.offers()[2] == second);
    game.command({"status"});
    REQUIRE(game.contains("1/2") && game.contains("slot 3"));
    game.confirm(2, 2);
    game.tick();
    game.command({"status"});
    REQUIRE(game.contains("confirmed equipped") && game.runPre() == kMhwRngActionContinue);
    // The player can decline or take another option; plan from the actual slots without crediting a
    // displayed ID.
    game.reset(71, 3, {1, 0, 0, 0, 0, 0});
    game.command({"plan", "5", "7"});
    roll(game);
    game.confirm(1, 1);
    game.tick();
    roll(game);
    game.command({"status"});
    REQUIRE(game.contains("0/2") && game.contains("slot 3"));
    // A second record with the same type and model does not inherit the binding.
    game.selectWeapon(1);
    game.setSkills({1, 0, 0, 0, 0, 0});
    game.tick();
    game.command({"status"});
    REQUIRE(game.contains("weapon changed") && game.runPre() == kMhwRngActionContinue);
    game.reset(5, 3, {1, 5, 0, 0, 0, 0});
    game.command({"plan", "6"});
    roll(game);
    game.command({"status"});
    REQUIRE(game.contains("ID 6 (targeted)") && game.offers()[0] == 6 && game.offers()[2] == 10);
    game.setOptions({6, 9, 10});
    game.setSource(1);
    REQUIRE(game.runPre() == kMhwRngActionFilterVanilla);
    REQUIRE(game.runPost(41) == kMhwRngActionContinue);
    game.command({"status"});
    REQUIRE(game.contains("ID 6 (natural)") && game.contains("slot 2"));
    game.confirm(0, 1);
    game.tick();
    game.command({"status"});
    REQUIRE(game.contains("confirmed equipped"));
}
} // namespace
} // namespace awakening::test

int main(int argc, char** argv) {
    if (argc == 2 && std::strcmp(argv[1], "--owned-tables") == 0) {
        awakening::test::NativeFixture fixture;
        awakening::test::testOwnedResources(fixture);
        return 0;
    }
    runPlannerTests();
    awakening::test::NativeFixture fixture;
    awakening::test::referenceComparison(fixture);
    awakening::test::retryAndAcceptance(fixture);
    awakening::test::realViUpgrade(fixture);
    awakening::test::safeModes(fixture);
    awakening::test::commandHelp(fixture);
    awakening::test::tabCompletion(fixture);
    awakening::test::confirmedPlan(fixture);
    awakening::test::oneShotHistory(fixture);
    awakening::test::expiredPlanOffer(fixture);
    awakening::test::pendingNativePromotion(fixture);
    std::printf("PASS %u fixture checks; real DLL, original generation and promotion, bound-weapon "
                "replanning. No game or save loaded.\n",
                awakening::test::checks);
}
