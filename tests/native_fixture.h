#pragma once
#include "awakening/game/smithy.h"
#include <array>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <initializer_list>
#include <string>
#include <vector>
#include <windows.h>

namespace awakening::test {
extern unsigned checks;
#define REQUIRE(expr)                                                                                  \
    do {                                                                                               \
        ++::awakening::test::checks;                                                                   \
        if (!(expr)) {                                                                                 \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr);                       \
            std::exit(1);                                                                              \
        }                                                                                              \
    } while (false)
using Bytes = std::vector<unsigned char>;
using Address = game::Address;
using RandomWords = std::array<Word, 4>;
using EquipWords = std::array<AbilityId, 6>;

template <class T> void put(Address address, const T& value) {
    std::memcpy(reinterpret_cast<void*>(address), &value, sizeof(value));
}

template <class T> T get(Address address) {
    T value{};
    std::memcpy(&value, reinterpret_cast<const void*>(address), sizeof(value));
    return value;
}

struct Resource {
    Bytes object = Bytes(0xd0);
    std::vector<Bytes> rows;
    std::vector<Address> pointers;
    Resource(size_t count, size_t stride);
    Address address() const;
};

class NativeFixture {
    Address image_ = 0;
    MhwRngHostApi api_{};
    HMODULE module_ = nullptr;
    void (*shutdown_)() = nullptr;
    Bytes manager_ = Bytes(0xb0), save_ = Bytes(0x43000), ui_ = Bytes(0x3500), stack_ = Bytes(0x100);
    Word index_ = 0;
    Bytes resident_ = Bytes(0x11800), melee_ = Bytes(0x70);
    Resource abilities_{184, 0x60}, weights_{60, 0x30}, upgrades_{60, 0x30};
    Bytes book_ = Bytes(0x108);
    std::vector<Address> messages_ = std::vector<Address>(370);
    std::string name_ = "Attack Increase V";
    MhwRngCallerRegs regs_{};
    MhwRngDrawContext draw_{};
    MhwRngHookDesc hooks_{};
    MhwRngSubcommandFn command_ = nullptr;
    MhwRngSubcommandCompleteFn complete_ = nullptr;
    MhwRngLifecycleFn life_ = nullptr;
    MhwRngMainThreadTickFn tick_ = nullptr;
    void *commandData_ = nullptr, *lifeData_ = nullptr, *tickData_ = nullptr;
    static NativeFixture* mock_;
    void mapOriginalText();
    void setupResources();
    void setupHost();

public:
    void loadOwnedTables();

    void greatSword() {
        put(equip() + 0x20, Word(0));
        put(equip() + 0x24, Word(251));
    }

    void setPotential(Word stored) {
        put(equip() + 0x2c, stored);
    }

    Word mode = kMhwRngModeSelective, hookCount = 1;
    const char* language = "en";
    std::vector<std::string> chat;
    NativeFixture();
    ~NativeFixture();

    Address ui() const {
        return reinterpret_cast<Address>(ui_.data());
    }

    Address equip() const {
        return reinterpret_cast<Address>(save_.data()) + 0x41068 + 0x98 * index_;
    }

    Address ability(AbilityId id) const {
        return abilities_.pointers.at(id);
    }

    void selectWeapon(Word index);
    void reset(Word privateSeed, Word savedSeed, const EquipWords& skills);
    void command(std::initializer_list<const char*>);
    std::vector<std::string> complete(std::initializer_list<const char*> prior, const char* prefix);
    bool contains(const char*) const;
    void tick();

    Word currentSeed() const {
        return get<Word>(equip() + 0x28);
    }

    RandomWords randomWords() const {
        return get<RandomWords>(ui() + 0x3350);
    }

    Options offers() const {
        return get<Options>(ui() + 0x334a);
    }

    void setOptions(Options options) {
        put(ui() + 0x334a, options);
    }

    void setSkills(const EquipWords& slots) {
        put(equip() + 0x8a, slots);
    }

    EquipWords skills() const {
        return get<EquipWords>(equip() + 0x8a);
    }

    void setSource(int i) {
        put(ui() + 0x336c, i);
        put(ui() + 0x3370, static_cast<unsigned char>(i >= 0));
    }

    void configureSparseWeights(bool sparse);
    void upgradeChance(std::int16_t percent);
    void confirm(unsigned candidate, int destination);
    void generate();
    Word previewDraw() const;
    void finalize();
    unsigned runPre();
    unsigned runPost(Word vanilla, bool conflict = false);
    Word nativeDraw(RandomWords& rng) const;
    Bytes gearBytes() const;

    Bytes menuBytes() const {
        return ui_;
    }

    std::size_t savedSeedChanges = 0;
};
} // namespace awakening::test
