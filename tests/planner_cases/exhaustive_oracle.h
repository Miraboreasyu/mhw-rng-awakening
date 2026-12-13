#pragma once

#include "awakening/plan/planner.h"

#include <algorithm>
#include <array>
#include <queue>
#include <stdexcept>

namespace planner_oracle {
namespace p = awakening::plan;

// Synthetic graph, not a claim about which Safi rows the game can offer.
// 3 slots, 4 values each: 0=empty; 1 => 2 => 3; only one new 3 can be equipped.
using Slots = std::array<p::AbilityId, 3>;

inline bool allowed(const Slots& slots, std::size_t i, p::AbilityId offer) {
    if (slots[i] == offer) {
        return false;
    }
    if (offer == 1) {
        return true;
    }
    if (offer == 2) {
        return slots[i] == 1;
    }
    return offer == 3 && slots[i] == 2 && std::count(slots.begin(), slots.end(), 3) == 0;
}

inline Slots unpack(unsigned state) {
    Slots slots{};
    for (auto& slot : slots) {
        slot = static_cast<p::AbilityId>(state % 4);
        state /= 4;
    }
    return slots;
}

inline unsigned pack(const Slots& slots) {
    return static_cast<unsigned>(slots[0] + 4 * slots[1] + 16 * slots[2]);
}

inline p::PlanState asState(const Slots& slots) {
    return {{slots.begin(), slots.end()}, {}};
}

inline std::array<int, 64> bfsDistances(unsigned start) {
    std::array<int, 64> distances;
    distances.fill(-1);
    distances[start] = 0;
    std::queue<unsigned> queue;
    queue.push(start);
    while (!queue.empty()) {
        const unsigned from = queue.front();
        queue.pop();
        const Slots before = unpack(from);
        for (std::size_t i = 0; i < before.size(); ++i) {
            for (p::AbilityId id = 1; id <= 3; ++id) {
                if (!allowed(before, i, id)) {
                    continue;
                }
                Slots after = before;
                after[i] = id;
                const unsigned to = pack(after);
                if (distances[to] != -1) {
                    continue;
                }
                distances[to] = distances[from] + 1;
                queue.push(to);
            }
        }
    }
    return distances;
}

inline int distanceToGoal(const std::array<int, 64>& distances, const p::Goal& goal) {
    std::array<int, 4> required{};
    for (auto id : goal) {
        ++required[id];
    }
    int best = -1;
    for (unsigned id = 0; id < distances.size(); ++id) {
        if (distances[id] < 0) {
            continue;
        }
        std::array<int, 4> present{};
        for (auto equipped : unpack(id)) {
            ++present[equipped];
        }
        bool matches = true;
        for (std::size_t i = 1; i < present.size(); ++i) {
            if (present[i] < required[i]) {
                matches = false;
            }
        }
        if (matches && (best < 0 || distances[id] < best)) {
            best = distances[id];
        }
    }
    return best;
}

inline p::Expansion expand(const p::PlanState& state) {
    const Slots before{state.slots[0], state.slots[1], state.slots[2]};
    p::Expansion result{true, {}};
    for (std::size_t i = 0; i < before.size(); ++i) {
        for (p::AbilityId id = 1; id <= 3; ++id) {
            if (!allowed(before, i, id)) {
                continue;
            }
            Slots after = before;
            after[i] = id;
            result.steps.push_back({id, i, asState(after)});
        }
    }
    return result;
}

inline void compare(const Slots& start, const p::Goal& wanted, int expected) {
    const auto route = p::shortestRoute(asState(start), wanted, expand);
    const auto status = expected == -1 ? p::Status::Unreachable
                      : expected == 0  ? p::Status::AlreadySatisfied
                                       : p::Status::Shortest;
    if (route.status != status || static_cast<int>(route.steps.size()) != (std::max)(0, expected)) {
        throw std::runtime_error("shortest route disagrees with exhaustive reference BFS");
    }
    Slots slots = start;
    for (const auto& step : route.steps) {
        if (step.replaceSlot >= slots.size() || !allowed(slots, step.replaceSlot, step.offer)) {
            throw std::runtime_error("returned route contains an unavailable offer");
        }
        slots[step.replaceSlot] = step.offer;
        if (step.after.slots != asState(slots).slots || !step.after.rulesState.empty()) {
            throw std::runtime_error("route reconstructs the wrong post-acceptance state");
        }
    }
    if (expected >= 0 && !p::satisfies(asState(slots), wanted)) {
        throw std::runtime_error("route stops before the goal");
    }
}

inline std::size_t checkAll() {
    std::size_t checks = 0;
    for (unsigned id = 0; id < 64; ++id) {
        const auto distances = bfsDistances(id);
        for (unsigned a = 0; a <= 3; ++a) {
            for (unsigned b = 0; b <= 3 - a; ++b) {
                for (unsigned c = 0; c <= 3 - a - b; ++c) {
                    p::Goal wanted(a, 1);
                    wanted.insert(wanted.end(), b, 2);
                    wanted.insert(wanted.end(), c, 3);
                    compare(unpack(id), wanted, distanceToGoal(distances, wanted));
                    ++checks;
                }
            }
        }
    }
    return checks;
}

}  // namespace planner_oracle
