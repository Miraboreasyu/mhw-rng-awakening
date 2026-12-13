#include "awakening/plugin/runtime.h"
#include <algorithm>
#include <array>

namespace awakening {
namespace {
Slots firstFive(const Equipment& equipment) {
    Slots slots{};
    std::copy_n(equipment.installed.begin(), slots.size(), slots.begin());
    return slots;
}

bool specialFamily(Word family) {
    return family == 7 || (family >= 9 && family <= 14) || (family >= 20 && family <= 22);
}

int automaticSlot(const Tables& table, const Slots& slots, Word family) {
    auto locate = [&](Word wanted) {
        for (int i = 0; i < 5; ++i) {
            if (!slots[i]) {
                continue;
            }
            const auto& existing = table.rows[slots[i]];
            if (family == 7 ? existing.essence != 0 : existing.family == wanted) {
                return i;
            }
        }
        return -1;
    };
    if (family == 7 || (family >= 9 && family <= 14)) {
        return locate(family);
    }
    if (family >= 20 && family <= 22) {
        for (Word group : {22u, 20u, 21u}) {
            int found = locate(group);
            if (found >= 0) {
                return found;
            }
        }
    }
    return -1;
}

std::vector<unsigned> destinations(const Tables& table, const Slots& slots, AbilityId id) {
    const auto& row = table.rows[id];
    int pinned = automaticSlot(table, slots, row.family);
    if (pinned >= 0) {
        return {static_cast<unsigned>(pinned)};
    }
    if (!row.repeat) {
        std::vector<unsigned> familySlots;
        for (unsigned i = 0; i < 5; ++i) {
            if (slots[i] && table.rows[slots[i]].family == row.family) {
                familySlots.push_back(i);
            }
        }
        if (!familySlots.empty()) {
            return familySlots;
        }
    }
    auto empty = std::find(slots.begin(), slots.end(), 0);
    if (empty != slots.end()) {
        return {static_cast<unsigned>(empty - slots.begin())};
    }
    // With all five slots full, the normal selection menu exposes approved replacement destinations.
    bool sameGroup = false;
    for (auto equipped : slots) {
        if (table.rows[equipped].family == row.family) {
            sameGroup = true;
        }
    }
    std::vector<unsigned> choices;
    for (unsigned i = 0; i < slots.size(); ++i) {
        if (row.repeat || !sameGroup || table.rows[slots[i]].family == row.family) {
            choices.push_back(i);
        }
    }
    return choices;
}

bool usable(const Plan& action) {
    return action.result == Result::Natural || action.result == Result::Targeted;
}

bool dense(const Slots& slots) {
    const auto firstEmpty = std::find(slots.begin(), slots.end(), AbilityId{0});
    return std::all_of(firstEmpty, slots.end(), [](AbilityId id) { return id == 0; });
}

Plan ordinaryOffer(const game::Frame& frame, const Tables& tables, const Round& round, Word draw,
                   AbilityId target) {
    return planLastSlot(tables, round, draw, target, game::accepts, const_cast<game::Frame*>(&frame));
}

// An edge identifies both what the smithy offers and where the user would need to equip it.
// The first state uses the actual three offers. Later edges remain conditional until observed.
class SmithyTransitions {
    const game::Frame& frame_;
    const Tables& tables_;
    const Round& round_;
    const plan::Goal& goal_;
    Word draw_;
    Slots current_;
    Options final_;
    int source_;
    std::vector<AbilityId> candidates_;
    std::array<Plan, OrdinaryIds> firstActions_{};

    static void append(plan::Expansion& result, const plan::PlanState& before, AbilityId offer,
                       unsigned slot) {
        if (before.slots[slot] == offer) {
            return;
        }
        auto after = before;
        after.slots[slot] = offer;
        result.steps.push_back({offer, slot, std::move(after)});
    }

    bool stillNeeded(AbilityId ability, const Slots& installed) const {
        const auto& metadata = tables_.rows[ability];
        auto wanted = std::count(goal_.begin(), goal_.end(), ability);
        const auto have = std::count(installed.begin(), installed.end(), ability);
        if (metadata.promotable && tables_.valid(metadata.upgrade) &&
            tables_.rows[metadata.upgrade].grade == 6) {
            const auto wantedUpgrade = std::count(goal_.begin(), goal_.end(), metadata.upgrade);
            const auto haveUpgrade = std::count(installed.begin(), installed.end(), metadata.upgrade);
            if (wantedUpgrade > haveUpgrade) {
                // A second precursor would make active VI ambiguous. Refill the duplicate after the
                // promotion.
                if (have > 0) {
                    return false;
                }
                wanted += wantedUpgrade - haveUpgrade;
            }
        }
        return have < wanted;
    }

    void addUpgrade(plan::Expansion& result, const plan::PlanState& before, const Slots& slots,
                    AbilityId target, bool first) {
        if (!dense(slots)) {
            return;
        }
        const auto hasSix = [&](AbilityId id) { return id && tables_.rows[id].grade == 6; };
        if (std::any_of(slots.begin(), slots.end(), hasSix)) {
            return; // Native may demote a second slot.
        }
        if (first) {
            const auto action = game::specialOffer(frame_, tables_, round_, draw_, target);
            if (usable(action) && action.upgradeSource >= 0) {
                firstActions_[target] = action;
                append(result, before, target, unsigned(action.upgradeSource));
            }
            return;
        }
        auto isSource = [&](AbilityId id) {
            return id && tables_.rows[id].promotable && tables_.rows[id].upgrade == target;
        };
        if (std::count_if(slots.begin(), slots.end(), isSource) != 1) {
            return;
        }
        auto source = std::find_if(slots.begin(), slots.end(), isSource);
        if (game::allowedSpecial(frame_, tables_, slots, *source, target, true)) {
            append(result, before, target, unsigned(source - slots.begin()));
        }
    }

    void addOrdinary(plan::Expansion& result, const plan::PlanState& before, const Slots& slots,
                     AbilityId target, bool first) {
        if (first) {
            const auto action = ordinaryOffer(frame_, tables_, round_, draw_, target);
            if (!usable(action)) {
                return;
            }
            firstActions_[target] = action;
            if (final_[0] == target && source_ >= 0 && !specialFamily(tables_.rows[target].family)) {
                // BB40 encodes a compact source index, only equivalent to a physical slot for dense
                // equipment.
                if (dense(slots) && slots[source_] && tables_.rows[slots[source_]].upgrade == target) {
                    append(result, before, target, unsigned(source_));
                }
                return;
            }
        } else if (!game::possibleOrdinary(frame_, tables_, slots, target)) {
            return;
        }
        for (auto slot : destinations(tables_, slots, target)) {
            append(result, before, target, slot);
        }
    }

public:
    SmithyTransitions(const game::Frame& frame, const Tables& tables, const Round& round, Word draw,
                      const plan::Goal& goal)
        : frame_(frame), tables_(tables), round_(round), goal_(goal), draw_(draw),
          current_(firstFive(round.equipment)),
          final_(projectPromotion(tables, round.equipment, round.original, draw)),
          source_(game::specialSource(frame)), candidates_(goal) {
        for (auto target : goal) {
            if (tables.rows[target].grade != 6) {
                continue;
            }
            for (AbilityId id = 1; id < OrdinaryIds; ++id) {
                if (tables.rows[id].promotable && tables.rows[id].upgrade == target) {
                    candidates_.push_back(id);
                }
            }
        }
        std::sort(candidates_.begin(), candidates_.end());
        candidates_.erase(std::unique(candidates_.begin(), candidates_.end()), candidates_.end());
    }

    plan::Expansion expand(const plan::PlanState& before) {
        plan::Expansion result;
        Slots slots{};
        std::copy_n(before.slots.begin(), slots.size(), slots.begin());
        const bool first = slots == current_;
        for (auto target : candidates_) {
            if (!stillNeeded(target, slots)) {
                continue;
            }
            if (tables_.rows[target].grade == 6) {
                addUpgrade(result, before, slots, target, first);
            } else {
                addOrdinary(result, before, slots, target, first);
            }
        }
        // Omitted future edges are not proof that a goal is impossible.
        result.complete = false;
        return result;
    }

    Plan actionFor(AbilityId target) const {
        return firstActions_[target];
    }
};
} // namespace

StepProposal chooseStep(const Status& status, const game::Frame& frame, const Tables& tables,
                        const Round& round, Word draw) {
    if (status.mode == Mode::Once) {
        const auto target = status.target;
        const auto action = tables.valid(target) && tables.rows[target].grade == 6
                                ? game::specialOffer(frame, tables, round, draw, target)
                                : ordinaryOffer(frame, tables, round, draw, target);
        return {action, target};
    }
    for (auto target : status.goal) {
        if (!target || target >= OrdinaryIds || !tables.valid(target)) {
            return {};
        }
    }
    const auto slots = firstFive(round.equipment);
    const plan::PlanState initial{{slots.begin(), slots.end()}, {}};
    if (plan::satisfies(initial, status.goal)) {
        StepProposal done;
        done.complete = true;
        return done;
    }
    SmithyTransitions transitions(frame, tables, round, draw, status.goal);
    const auto route = plan::shortestRoute(
        initial, status.goal, [&](const auto& state) { return transitions.expand(state); }, {128});
    if (route.steps.empty()) {
        return {};
    }
    const auto& first = route.steps.front();
    StepProposal proposal;
    proposal.action = transitions.actionFor(first.offer);
    proposal.ability = first.offer;
    proposal.slot = static_cast<unsigned>(first.replaceSlot);
    proposal.pathLength = static_cast<unsigned>(route.steps.size());
    proposal.lowerBound = route.status == plan::Status::Shortest;
    // The hook runs before the native finalizer, so either form can be observed by status.
    proposal.raw = round.original;
    if (proposal.action.result == Result::Targeted) {
        const auto index = proposal.action.upgradeSource >= 0 ? 0 : 2;
        proposal.raw[index] = proposal.action.rawAbility;
    }
    proposal.promoted = projectPromotion(tables, round.equipment, proposal.raw, draw);
    return proposal;
}
} // namespace awakening
