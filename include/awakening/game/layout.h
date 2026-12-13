#pragma once
#include "awakening/game/smithy.h"
#include <cstring>
#include <windows.h>

// In-process ABI details of the supported 15.23 smithy only; not a public extension interface.
namespace awakening::game::detail {
inline constexpr Address AbilityTable = 0x5012ac0, GradeTable = 0x5012ae0, Names = 0x5013418,
                         SaveManager = 0x5013950;
inline constexpr Address OptionOffset = 0x334a, PrivateRandom = 0x3350, WeaponIndex = 0x3178,
                         EquippedIds = 0x8a;
inline constexpr Word EditableSlots = 5, SlotCountRva = 0x3e93278;

inline bool userAddress(Address address) noexcept {
    return address >= 0x10000 && address < 0x00007fffffff0000ull;
}

template <class T> bool read(Address address, T& value) noexcept {
    if (!userAddress(address)) {
        return false;
    }
    __try {
        std::memcpy(&value, reinterpret_cast<const void*>(address), sizeof(value));
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool selectedEquipment(const Frame&) noexcept;
bool positiveGrades(const Frame&, const Tables&, const std::array<AbilityId, 6>&,
                    std::array<bool, 6>&) noexcept;
} // namespace awakening::game::detail
