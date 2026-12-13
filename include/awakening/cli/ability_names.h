#pragma once

#include "awakening/rng/round.h"
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace awakening::cli {
struct AbilityRange {
    AbilityId first;
    AbilityId last;

    bool contains(AbilityId id) const noexcept;
};

std::optional<Word> parseNumber(std::string_view token) noexcept;
bool isSelectable(const Tables& tables, Word id) noexcept;
std::optional<AbilityId> resolveAbility(const Tables& tables, std::string_view token) noexcept;
std::optional<AbilityRange> filterRange(std::string_view keyword) noexcept;
bool containsText(std::string_view text, std::string_view keyword) noexcept;
std::string shortName(AbilityId id, bool english);
std::vector<std::string> completionNames(bool includeFilters);
} // namespace awakening::cli
