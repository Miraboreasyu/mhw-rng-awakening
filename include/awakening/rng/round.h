#pragma once
#include <array>
#include <cstdint>

namespace awakening {
using AbilityId = std::uint16_t;
using Word = std::uint32_t;
constexpr unsigned OrdinaryIds = 136, MaxAbilities = 256, MaxEquipped = 6;
using Options = std::array<AbilityId, 3>;

struct Ability {
    Word family = 0, grade = 0;
    AbilityId upgrade = 0;
    bool promotable = false, repeat = false, related = false;
    std::uint16_t essence = 0;
    std::array<AbilityId, 5> exclusions{};
};

struct Tables {
    std::array<Ability, MaxAbilities> rows{};
    Word count = 0;

    bool valid(AbilityId id) const noexcept {
        return id < count;
    }
};

struct Equipment {
    std::array<AbilityId, MaxEquipped> installed{};
    Word slots = 0;
};

struct Round {
    Options original{};
    int previousSource = -1;
    std::uint8_t previousUpgrade = 0;
    Equipment equipment;
    std::array<bool, 6> positiveGrade{};
};
enum class Result { None, Natural, Targeted, Unavailable, Conflict };

struct Plan {
    Result result = Result::Unavailable;
    AbilityId rawAbility = 0;
    int upgradeSource = -1;
};

using Accepts = bool (*)(void*, AbilityId, Word);
Options projectPromotion(const Tables&, const Equipment&, Options, Word vanillaDraw) noexcept;
Plan planLastSlot(const Tables&, const Round&, Word vanillaDraw, AbilityId target, Accepts,
                  void*) noexcept;
} // namespace awakening
