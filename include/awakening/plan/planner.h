#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <vector>

namespace awakening::plan {

using AbilityId = std::uint16_t;
using Goal = std::vector<AbilityId>;  // A multiset: duplicates request multiple equipped copies.
inline constexpr auto kNoSlot = (std::numeric_limits<std::size_t>::max)();

struct PlanState {
    std::vector<AbilityId> slots;            // Editable slots in display order; zero means empty.
    std::vector<std::uint32_t> rulesState;   // Provider-defined state that affects future offers.
};

struct Step {
    AbilityId offer = 0;                 // Final displayed/accepted ability, not the RNG row.
    std::size_t replaceSlot = kNoSlot;   // Zero-based slot the player must select.
    PlanState after;                    // Expected state after acceptance, never written to game.
};

struct Expansion {
    // True only if every legal one-round transition from this exact state is included.
    bool complete = false;
    std::vector<Step> steps;
};

using Expand = std::function<Expansion(const PlanState&)>;

enum class Status {
    AlreadySatisfied,
    Shortest,
    FeasibleUnproven,
    Unreachable,
    RulesUnknown,
    SearchLimit,
    InvalidGoal
};

struct Limits {
    std::size_t maxStates = 30000;  // Includes the initial state.
};

struct Route {
    Status status = Status::RulesUnknown;
    std::vector<Step> steps;
    std::size_t expanded = 0;       // Number of calls made to the rule provider.
};

[[nodiscard]] bool satisfies(const PlanState& state, const Goal& goal);

// Unit cost: a paid round accepts one displayed offer into one slot. An explicit
// store/skip edge (offer == 0 and replaceSlot == kNoSlot) may change rulesState only.
// Providers must be deterministic for a given state and include only feasible edges
// under their declared model. Incomplete/conditional models cannot certify actual
// future availability. Limits or unknown transitions never prove unreachability.
[[nodiscard]] Route shortestRoute(const PlanState& start, const Goal& goal,
                                  const Expand& expand, Limits limits = {});

}  // namespace awakening::plan
