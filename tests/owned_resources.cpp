#include "native_fixture.h"
#include <algorithm>
#include <fcntl.h>
#include <io.h>
#include <iterator>

namespace awakening::test {
namespace {
Bytes readResource(Word expectedCount, Word stride) {
    Bytes bytes(10 + expectedCount * stride);
    REQUIRE(std::fread(bytes.data(), 1, bytes.size(), stdin) == bytes.size());
    REQUIRE(get<Word>(reinterpret_cast<Address>(bytes.data()) + 6) == expectedCount);
    return bytes;
}
void checkCatalog(NativeFixture& game) {
    constexpr std::array<unsigned, 17> placeholders{
        25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 65, 68, 74, 78, 82,
    };
    std::vector<unsigned> listed;
    for (unsigned page = 1; page <= 17; ++page) {
        const auto token = std::to_string(page);
        game.command({"list", token.c_str()});
        REQUIRE(game.contains("17 pages, 118 entries") && game.chat.size() <= 8);
        for (const auto& line : game.chat) {
            unsigned id = 0;
            if (sscanf_s(line.c_str(), "%u ", &id) == 1) {
                listed.push_back(id);
            }
        }
    }
    REQUIRE(listed.size() == 118 && std::is_sorted(listed.begin(), listed.end()));
    REQUIRE(std::adjacent_find(listed.begin(), listed.end()) == listed.end());
    for (unsigned id = 1; id <= 135; ++id) {
        const auto placeholder = std::find(placeholders.begin(), placeholders.end(), id);
        REQUIRE(std::binary_search(listed.begin(), listed.end(), id) ==
                (placeholder == placeholders.end()));
    }
    game.command({"list"});
    REQUIRE(game.contains("list atk") && game.contains("list 1"));
    game.command({"list", "攻"});
    REQUIRE(game.contains("6 entries") && game.contains("5  atk5") && !game.contains("7  def1"));
    game.command({"list", "SHARP5"});
    REQUIRE(game.contains("1 entries") && game.contains("45  sharp5") && game.chat.size() == 2);
    game.command({"list", "孔"});
    REQUIRE(game.contains("39  slot3") && game.contains("40  slot4") && game.chat.size() == 5);
    game.command({"list", "套装", "2"});
    REQUIRE(game.contains("2/5 pages, 30 entries") && game.chat[1].find("104  ") == 0);
    game.command({"list", "INCREASE"});
    REQUIRE(game.chat.size() == 2 && game.contains("Attack Increase V"));
    game.command({"list", "18"});
    REQUIRE(game.contains("Pages: 1-17."));
    game.command({"list", "sharp", "0"});
    REQUIRE(game.contains("Pages start at 1."));
    game.command({"list", "not-a-skill"});
    REQUIRE(game.contains("No matching"));
    game.command({"plan", "攻5", "孔3", "异5"});
    game.command({"status"});
    REQUIRE(game.contains("Goal: atk5, slot3, status5"));
    for (const auto invalid : {"65", "25", "slot5", "atk0", "atk7", "4294967301"}) {
        game.command({"next", invalid});
        REQUIRE(game.contains("Unknown awakening ability"));
        game.command({"status"});
        REQUIRE(game.contains("Goal: atk5, slot3, status5"));
    }
    game.command({"off"});
}

void checkEssenceAliases(NativeFixture& game) {
    constexpr unsigned first = 97;
    constexpr unsigned last = 126;
    constexpr unsigned pageSize = 7;
    constexpr unsigned pages = (last - first + pageSize) / pageSize;
    for (const auto language : {"zh", "en"}) {
        game.language = language;
        const bool chinese = std::strcmp(language, "zh") == 0;
        unsigned expectedId = first;
        for (unsigned page = 1; page <= pages; ++page) {
            const auto token = std::to_string(page);
            game.command({"list", "套装", token.c_str()});
            const auto entries = game.chat;
            REQUIRE(entries.size() == 1 + std::min(pageSize, last - expectedId + 1));
            for (size_t row = 1; row < entries.size(); ++row, ++expectedId) {
                const auto idPrefix = std::to_string(expectedId) + "  ";
                const auto& entry = entries[row];
                REQUIRE(entry.find(idPrefix) == 0);
                const auto end = entry.find("  ", idPrefix.size());
                REQUIRE(end != std::string::npos && end > idPrefix.size());
                const auto name = entry.substr(idPrefix.size(), end - idPrefix.size());
                const auto matches = game.complete({"plan"}, name.c_str());
                REQUIRE(std::find(matches.begin(), matches.end(), name) != matches.end());
                game.command({"list", name.c_str()});
                REQUIRE(game.chat.size() == 2 && game.chat[1].find(idPrefix) == 0);
                game.command({"plan", name.c_str()});
                game.command({"status"});
                const std::string goal = (chinese ? "目标：" : "Goal: ") + name;
                REQUIRE(std::find(game.chat.begin(), game.chat.end(), goal) != game.chat.end());
            }
        }
        REQUIRE(expectedId == last + 1);
    }

    game.language = "zh";
    game.command({"list", "冰"});
    REQUIRE(game.chat.size() == 2 && game.chat[1].find("117  冰  ") == 0);
    game.command({"plan", "冰", "攻6", "斩5"});
    game.command({"status"});
    REQUIRE(game.contains("目标：冰, 攻6, 斩5"));
    const auto shortNameGoal = game.chat;
    game.command({"plan", "117", "6", "45"});
    game.command({"status"});
    REQUIRE(game.chat == shortNameGoal);
    game.command({"next", "冰5"});
    REQUIRE(game.contains("未知觉醒词条"));
    game.command({"list", "冰牙"});
    REQUIRE(game.chat.size() == 2 && game.chat[1].find("97  冰牙  ") == 0);

    game.language = "en";
    game.command({"list", "VELK"});
    REQUIRE(game.chat.size() == 2 && game.chat[1].find("117  velk  ") == 0);
    game.command({"off"});
}

void checkGoalConflicts(NativeFixture& game) {
    game.command({"plan", "冰", "攻6", "攻5", "攻5"});
    game.command({"status"});
    REQUIRE(game.contains("Goal: velk, atk6, atk5, atk5"));
    const auto original = game.chat;
    const auto rejectAndKeep = [&](std::initializer_list<const char*> args, const char* message) {
        game.command(args);
        REQUIRE(game.contains(message) && game.contains("settings unchanged"));
        game.command({"status"});
        REQUIRE(game.chat == original);
    };
    rejectAndKeep({"plan", "冰", "炎王"}, "only one set ability");
    rejectAndKeep({"plan", "117", "ice"}, "Unknown awakening ability");
    rejectAndKeep({"plan", "117", "冰"}, "only one set ability");
    rejectAndKeep({"plan", "孔3", "39"}, "cannot be equipped more than once");
    rejectAndKeep({"plan", "47", "49"}, "same equipment slot");
    rejectAndKeep({"plan", "127", "128"}, "same equipment slot");
    rejectAndKeep({"plan", "攻6", "斩6"}, "Multiple equipped rank-VI");
    game.language = "zh";
    game.command({"plan", "炎王", "冰"});
    REQUIRE(game.contains("只能同时装备一个套装词条") && game.contains("原设置不变"));
    game.language = "en";
    game.command({"status"});
    REQUIRE(game.chat == original);
    game.command({"off"});
}

} // namespace

void NativeFixture::loadOwnedTables() {
    _setmode(_fileno(stdin), _O_BINARY);
    auto definitions = readResource(184, 49);
    auto grades = readResource(60, 10);
    auto upgrades = readResource(60, 10);
    REQUIRE(std::fgetc(stdin) == EOF);
    for (Word id = 0; id < 184; ++id) {
        const auto disk = reinterpret_cast<Address>(definitions.data() + 10 + 49 * id),
                   row = ability(AbilityId(id));
        auto copy = [&](unsigned runtimeOffset, unsigned fileOffset, size_t bytes) {
            std::memcpy(reinterpret_cast<void*>(row + runtimeOffset),
                        reinterpret_cast<const void*>(disk + fileOffset), bytes);
        };
        copy(8, 0, 2);
        copy(0xc, 6, 4);
        copy(0x10, 10, 4);
        copy(0x14, 14, 1);
        copy(0x38, 15, 2);
        copy(0x16, 17, 2);
        copy(0x18, 19, 2);
        copy(0x1a, 21, 10);
        copy(0x24, 31, 14);
    }
    for (Word i = 0; i < 60; ++i) {
        std::memcpy(reinterpret_cast<void*>(weights_.pointers[i] + 8), grades.data() + 10 + 10 * i, 10);
        std::memcpy(reinterpret_cast<void*>(upgrades_.pointers[i] + 8), upgrades.data() + 10 + 10 * i,
                    10);
    }
    const auto thresholds = get<std::array<std::int16_t, 5>>(weights_.pointers[50] + 8);
    REQUIRE((thresholds == std::array<std::int16_t, 5>{-1, -1, 76, 15, 9}));
    REQUIRE(get<Word>(ability(5) + 0x10) == 5 && get<AbilityId>(ability(5) + 0x16) == 6 &&
            get<unsigned char>(ability(5) + 0x14));
    REQUIRE(get<Word>(ability(45) + 0x10) == 5 && get<AbilityId>(ability(45) + 0x16) == 46);
    put(image_ + 0x5011f00, reinterpret_cast<Address>(resident_.data()));
    put(reinterpret_cast<Address>(resident_.data()) + 0x58 + 8 + 8 * 251,
        reinterpret_cast<Address>(melee_.data()));
    put(reinterpret_cast<Address>(melee_.data()) + 0x25, static_cast<unsigned char>(9));
}

void testOwnedResources(NativeFixture& game) {
    game.loadOwnedTables();
    checkCatalog(game);
    checkEssenceAliases(game);
    checkGoalConflicts(game);
    unsigned changed[4]{}, natural[4]{};
    const char* labels[] = {"攻5", "SHARP5", "atk6", "冰"};
    const AbilityId ids[] = {5, 45, 6, 117};
    for (unsigned action = 0; action < std::size(ids); ++action) {
        for (Word seed = 1; seed <= 32; ++seed) {
            const auto saved = 0x151u + seed * 0x541u;
            const EquipWords equipped{5, 11, 17, 23, 0, 0};
            auto start = [&] {
                game.reset(seed, saved, equipped);
                game.greatSword();
                game.setPotential(12000000);
            };
            game.command({"off"});
            start();
            game.generate();
            const auto raw = game.previewDraw();
            game.finalize();
            const auto vanilla = game.offers();
            const auto words = game.randomWords();
            const auto before = game.gearBytes();
            const unsigned chosen = action == 2 ? 0 : 2;
            const int dest = action == 2 ? 0 : 4;
            game.confirm(chosen, dest);
            const auto confirmSeed = game.currentSeed();
            start();
            game.command({"next", labels[action]});
            game.generate();
            REQUIRE(game.previewDraw() == raw && game.runPre() == kMhwRngActionFilterVanilla);
            REQUIRE(game.runPost(raw) == kMhwRngActionContinue);
            game.finalize();
            const auto offered = game.offers();
            REQUIRE(game.randomWords() == words && game.gearBytes() == before);
            for (unsigned i = 0; i < 3; ++i) {
                if (i != chosen) {
                    REQUIRE(offered[i] == vanilla[i]);
                }
            }
            if (std::find(offered.begin(), offered.end(), ids[action]) != offered.end()) {
                if (vanilla != offered) {
                    ++changed[action];
                } else {
                    ++natural[action];
                }
            }
            game.confirm(chosen, dest);
            REQUIRE(game.currentSeed() == confirmSeed && game.skills()[dest] == offered[chosen]);
        }
        REQUIRE(changed[action] > 0);
    }
    std::printf("Owned chunk ability + both grade tables, original BB40/B660/B8C0/accept/seed, fixture "
                "great sword: 128 A/B rounds; active/natural ID5 %u/%u, ID45 %u/%u, ID6 %u/%u, "
                "ID117 %u/%u.\n",
                changed[0], natural[0], changed[1], natural[1], changed[2], natural[2], changed[3],
                natural[3]);
    // Start with V installed and ask for VI plus another V and sharpness V. Only real accepts count.
    game.reset(313, 1111, {5, 11, 0, 0, 0, 0});
    game.greatSword();
    game.setPotential(6000000);
    game.command({"plan", "攻6", "5", "斩5"});
    unsigned accepted = 0, rolls = 0;
    std::array<unsigned, 3> observed{};
    for (; rolls < 64 && accepted < 3; ++rolls) {
        game.setSource(-1);
        game.setOptions({});
        game.generate();
        const auto raw = game.previewDraw();
        game.chat.clear();
        REQUIRE(game.runPre() == kMhwRngActionFilterVanilla &&
                game.runPost(raw) == kMhwRngActionContinue);
        game.finalize();
        unsigned target = 0, destination = 0;
        for (const auto& line : game.chat) {
            if (sscanf_s(line.c_str(), "Awakening plan: choose ID %u for slot %u", &target,
                         &destination) == 2) {
                break;
            }
        }
        if (!target) {
            continue;
        }
        REQUIRE(destination >= 1 && destination <= 5);
        const auto offers = game.offers();
        const auto it = std::find(offers.begin(), offers.end(), target);
        REQUIRE(it != offers.end());
        observed[accepted++] = target;
        game.confirm(unsigned(it - offers.begin()), int(destination) - 1);
        game.tick();
    }
    game.command({"status"});
    REQUIRE(accepted == 3 && game.contains("confirmed equipped"));
    REQUIRE(std::find(observed.begin(), observed.end(), 6u) <
            std::find(observed.begin(), observed.end(), 5u));
    std::printf("Owned tables goal [6,5,45]: accepted %u -> %u -> %u over %u openings; native "
                "installed words complete, not just displayed options. %u checks PASS.\n",
                observed[0], observed[1], observed[2], rolls, checks);
}
} // namespace awakening::test
