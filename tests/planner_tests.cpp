#include "awakening/plan/planner.h"
#include "planner_cases/exhaustive_oracle.h"

#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <utility>

namespace {
namespace p = awakening::plan;

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

p::Step choose(p::PlanState from, std::size_t slot, p::AbilityId id) {
    from.slots.at(slot) = id;
    return {id, slot, std::move(from)};
}

void testGoals() {
    const p::PlanState equipped{{8, 5, 0, 5, 0}, {}};
    const p::Expand mustNotExpand = [](const p::PlanState&) -> p::Expansion {
        throw std::runtime_error("unnecessary expansion");
    };
    require(p::shortestRoute(equipped, {}, mustNotExpand).status == p::Status::AlreadySatisfied,
            "empty goal costs zero rounds");
    require(p::shortestRoute(equipped, {5, 8, 5}, mustNotExpand).status == p::Status::AlreadySatisfied,
            "goals are unordered multisets that can preserve other equipped skills");
    require(!p::satisfies(equipped, {5, 5, 5}), "duplicate targets consume distinct slots");
    require(p::shortestRoute(equipped, {0}, mustNotExpand).status == p::Status::InvalidGoal,
            "id zero means empty, not a desired ability");
    const auto tooMany = p::shortestRoute(equipped, {1, 1, 1, 2, 2, 2}, mustNotExpand);
    require(tooMany.status == p::Status::InvalidGoal,
            "goal cannot exceed editable capacity");
}

void testGatedUpgradeAndReplan() {
    // Illustrative rules only: the high ability is unlocked by equipping its prerequisite.
    const p::Expand rules = [](const p::PlanState& state) {
        p::Expansion out{true, {}};
        for (std::size_t i = 0; i < state.slots.size(); ++i) {
            out.steps.push_back(choose(state, i, 5));
            if (state.slots[i] == 5) {
                out.steps.push_back(choose(state, i, 6));
            }
        }
        return out;
    };
    const p::PlanState initial{{0, 0}, {}};
    const p::Goal goal{6, 5};
    const auto planned = p::shortestRoute(initial, goal, rules);
    require(planned.status == p::Status::Shortest && planned.steps.size() == 3,
            "a gated upgrade is not a direct high-rank offer");
    require(planned.steps.front().offer == 5 && initial.slots[0] == 0,
            "planning must not edit the equipped state");
    const p::PlanState alternate{{0, 5}, {}};
    const auto replanned = p::shortestRoute(alternate, goal, rules);
    require(replanned.steps.size() == 2 && replanned.status == p::Status::Shortest,
            "replan from the player's accepted slots instead of a previous prediction");
    require(p::shortestRoute(replanned.steps.back().after, goal, rules).steps.empty(),
            "confirmed final equipment stops the route");
}

void testRuleKnowledgeAndLimits() {
    const p::PlanState initial{{0}, {}};
    const p::Expand closed = [](const p::PlanState&) { return p::Expansion{true, {}}; };
    const p::Expand unknown = [](const p::PlanState&) { return p::Expansion{}; };
    require(p::shortestRoute(initial, {6}, closed).status == p::Status::Unreachable,
            "complete dead end is provably unreachable");
    require(p::shortestRoute(initial, {6}, unknown).status == p::Status::RulesUnknown,
            "incomplete dead end is not unreachable");
    require(p::shortestRoute(initial, {6}, {}).status == p::Status::RulesUnknown,
            "no provider is an unknown graph");
    const p::Expand partial = [](const p::PlanState& s) {
        return p::Expansion{false, {choose(s, 0, s.slots[0] == 5 ? 6 : 5)}};
    };
    const auto direct = p::shortestRoute(initial, {5}, partial);
    require(direct.status == p::Status::Shortest && direct.steps.size() == 1,
            "no omitted path can beat a one-missing, one-round solution");
    const p::Expand knownFirst = [](const p::PlanState& s) {
        const bool firstRound = s.slots[0] == 0;
        return p::Expansion{firstRound, {choose(s, 0, firstRound ? 5 : 6)}};
    };
    const auto forced = p::shortestRoute(initial, {6}, knownFirst);
    require(forced.status == p::Status::Shortest && forced.steps.size() == 2,
            "missing future edges do not invalidate a proved mandatory prerequisite");
    const auto possible = p::shortestRoute(initial, {6}, partial);
    require(possible.status == p::Status::FeasibleUnproven && possible.steps.size() == 2,
            "unknown moves can beat a longer path");
    require(p::shortestRoute(initial, {6}, partial, {1}).status == p::Status::SearchLimit,
            "a memory cut does not establish absence");
    const auto none = p::shortestRoute(initial, {6}, partial, {0});
    require(none.status == p::Status::SearchLimit && none.expanded == 0,
            "zero budget does not call provider");
}

void testOpaqueStateAndCycles() {
    const p::PlanState initial{{0}, {0}};
    const p::Expand potential = [](const p::PlanState& s) {
        p::Expansion out{true, {}};
        auto toggled = s;
        toggled.rulesState[0] ^= 1;
        out.steps.push_back({0, p::kNoSlot, toggled});
        if (s.rulesState[0]) {
            out.steps.push_back(choose(s, 0, 9));
        }
        return out;
    };
    const auto path = p::shortestRoute(initial, {9}, potential);
    require(path.status == p::Status::Shortest && path.steps.size() == 2,
            "a scoped one-round store may enable future offers");
    const p::Step& store = path.steps.front();
    require(store.replaceSlot == p::kNoSlot && store.after.slots == initial.slots,
            "store must not change any slot");
    const auto impossible = p::shortestRoute(initial, {13}, potential);
    require(impossible.status == p::Status::Unreachable && impossible.expanded == 4,
            "cycles and equal-slot states with different metadata are correctly distinguished");
}

void testInvalidEdges() {
    const p::PlanState initial{{0, 0}, {}};
    const p::Expand malformed = [](const p::PlanState&) {
        return p::Expansion{true, {
            {1, 0, {{1, 2}, {}}},           // Two slots in one round.
            {1, 2, {{0, 1}, {}}},           // Out of bounds.
            {1, 0, {{2, 0}, {}}},           // Displayed and equipped differ.
            {0, p::kNoSlot, {{0, 1}, {}}},  // Store changes a slot.
            {1, 0, {{1}, {}}}               // Weapon capacity changed.
        }};
    };
    require(p::shortestRoute(initial, {1}, malformed).status == p::Status::RulesUnknown,
            "malformed transition cannot produce a route or certify absence");
}

void testTieBreak() {
    const p::PlanState initial{{0, 0}, {}};
    const auto makeRules = [](bool reverse) -> p::Expand {
        return [reverse](const p::PlanState& s) {
            p::Expansion choices{true, {choose(s, 1, 7), choose(s, 0, 7)}};
            if (reverse) {
                std::reverse(choices.steps.begin(), choices.steps.end());
            }
            return choices;
        };
    };
    const auto a = p::shortestRoute(initial, {7, 7}, makeRules(false));
    const auto b = p::shortestRoute(initial, {7, 7}, makeRules(true));
    require(a.steps.size() == 2 && b.steps.size() == 2, "two copies need two rounds");
    for (std::size_t i = 0; i < a.steps.size(); ++i) {
        require(a.steps[i].replaceSlot == b.steps[i].replaceSlot &&
                a.steps[i].after.slots == b.steps[i].after.slots, "ties must be reproducible");
    }
}

}  // namespace

void runPlannerTests() {
    testGoals();
    testGatedUpgradeAndReplan();
    testRuleKnowledgeAndLimits();
    testOpaqueStateAndCycles();
    testInvalidEdges();
    testTieBreak();
    const auto cases = planner_oracle::checkAll();
    require(cases == 1280, "exhaustive oracle count changed unexpectedly");
    std::cout << "Planner: 6 focused suites and " << cases << " BFS comparisons passed.\n";
}

#ifdef AWAKENING_PLANNER_TEST_MAIN
int main() {
    try {
        runPlannerTests();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Planner test failure: " << error.what() << '\n';
        return 1;
    }
}
#endif
