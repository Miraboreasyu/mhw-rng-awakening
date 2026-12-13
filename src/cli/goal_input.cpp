#include "awakening/cli/goal_input.h"

namespace awakening::cli {
namespace {
Word sharedSlotFamily(const Ability& ability) noexcept {
    if (ability.family >= 9 && ability.family <= 14) {
        return ability.family;
    }
    if (ability.family >= 20 && ability.family <= 22) {
        // The three bowgun adjustment abilities all replace the same slot.
        return 20;
    }
    return 0;
}
} // namespace

GoalConflict findGoalConflict(const Tables& tables, const plan::Goal& goal) noexcept {
    unsigned rankSix = 0;
    unsigned essences = 0;
    for (const auto id : goal) {
        const auto& ability = tables.rows[id];
        rankSix += ability.grade == 6 ? 1u : 0u;
        essences += ability.essence != 0 ? 1u : 0u;
    }
    if (rankSix > 1) {
        return GoalConflict::MultipleRankSix;
    }
    if (essences > 1) {
        return GoalConflict::MultipleEssences;
    }

    for (std::size_t i = 0; i < goal.size(); ++i) {
        const auto id = goal[i];
        const auto& ability = tables.rows[id];
        const auto sharedFamily = sharedSlotFamily(ability);
        for (std::size_t earlier = 0; earlier < i; ++earlier) {
            if (id == goal[earlier] && !ability.repeat) {
                return GoalConflict::Duplicate;
            }
            if (sharedFamily != 0 && sharedFamily == sharedSlotFamily(tables.rows[goal[earlier]])) {
                return GoalConflict::SharedSlot;
            }
        }
    }
    return GoalConflict::None;
}
} // namespace awakening::cli
