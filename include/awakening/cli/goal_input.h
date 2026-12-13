#pragma once

#include "awakening/plan/planner.h"
#include "awakening/rng/round.h"

namespace awakening::cli {
enum class GoalConflict { None, MultipleRankSix, MultipleEssences, Duplicate, SharedSlot };

// Called only after each individual ability ID has been validated against the loaded catalogue.
[[nodiscard]] GoalConflict findGoalConflict(const Tables& tables, const plan::Goal& goal) noexcept;
} // namespace awakening::cli
