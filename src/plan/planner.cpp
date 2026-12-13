#include "awakening/plan/planner.h"

#include <algorithm>
#include <deque>
#include <map>
#include <queue>
#include <tuple>
#include <utility>

namespace awakening::plan {
namespace {

using Size = std::size_t;
constexpr Size kInfinity = (std::numeric_limits<Size>::max)();

bool validGoal(const PlanState& start, const Goal& goal) {
    return goal.size() <= start.slots.size() &&
           std::find(goal.begin(), goal.end(), AbilityId{0}) == goal.end();
}

class Requirements {
public:
    explicit Requirements(Goal ids) {
        std::sort(ids.begin(), ids.end());
        for (AbilityId id : ids) {
            if (counts_.empty() || counts_.back().first != id) {
                counts_.emplace_back(id, 0);
            }
            ++counts_.back().second;
        }
    }

    // Every accepted offer can satisfy at most one missing copy.
    Size missing(const PlanState& state) const {
        Size total = 0;
        for (const auto& [id, needed] : counts_) {
            const auto have = static_cast<Size>(std::count(state.slots.begin(), state.slots.end(), id));
            if (needed > have) {
                total += needed - have;
            }
        }
        return total;
    }

private:
    std::vector<std::pair<AbilityId, Size>> counts_;
};

struct StateLess {
    bool operator()(const PlanState& left, const PlanState& right) const {
        return std::tie(left.slots, left.rulesState) < std::tie(right.slots, right.rulesState);
    }
};

bool stepLess(const Step& left, const Step& right) {
    return std::tie(left.offer, left.replaceSlot, left.after.slots, left.after.rulesState) <
           std::tie(right.offer, right.replaceSlot, right.after.slots, right.after.rulesState);
}

bool isOneRound(const PlanState& before, const Step& step) {
    const auto& slots = step.after.slots;
    if (before.slots.size() != slots.size()) {
        return false;
    }
    if (step.replaceSlot == kNoSlot) {
        return step.offer == 0 && before.slots == slots;
    }
    if (step.offer == 0 || step.replaceSlot >= slots.size()) {
        return false;
    }
    if (slots[step.replaceSlot] != step.offer) {
        return false;
    }
    for (Size i = 0; i < slots.size(); ++i) {
        if (i != step.replaceSlot && before.slots[i] != slots[i]) {
            return false;
        }
    }
    return true;
}

struct Node {
    PlanState state;
    Size distance = 0;
    Size parent = kNoSlot;
    AbilityId offer = 0;
    Size slot = kNoSlot;
};

struct Visit {
    Size estimate;
    Size distance;
    Size node;
};

struct LowerPriority {
    bool operator()(const Visit& a, const Visit& b) const {
        if (a.estimate != b.estimate) {
            return a.estimate > b.estimate;
        }
        if (a.distance != b.distance) {
            return a.distance < b.distance;
        }
        return a.node > b.node;
    }
};

class Search {
public:
    Search(const Requirements& goal, const Expand& expand, Limits limits)
        : goal_(goal), expand_(expand), limits_(limits) {}

    Route run(const PlanState& start) {
        nodes_.push_back({start, 0, kNoSlot, 0, kNoSlot});
        index_.emplace(start, 0);
        pending_.push({goal_.missing(start), 0, 0});
        while (!pending_.empty()) {
            const Visit current = pending_.top();
            pending_.pop();
            if (current.distance != nodes_[current.node].distance) {
                continue;
            }
            if (current.estimate == current.distance) {
                return found(current.node);
            }
            expandNode(current);
        }
        if (budgetBound_ != kInfinity) {
            return {Status::SearchLimit, {}, expanded_};
        }
        if (unknownBound_ != kInfinity) {
            return {Status::RulesUnknown, {}, expanded_};
        }
        return {Status::Unreachable, {}, expanded_};
    }

private:
    void expandNode(const Visit& current) {
        const auto& before = nodes_[current.node].state;
        Expansion choices = expand_(before);
        ++expanded_;
        std::sort(choices.steps.begin(), choices.steps.end(), stepLess);
        for (const Step& step : choices.steps) {
            if (!isOneRound(before, step)) {
                choices.complete = false;
                continue;
            }
            relax(current, step);
        }
        if (!choices.complete) {
            unknownBound_ = (std::min)(unknownBound_, current.estimate);
        }
    }

    void relax(const Visit& current, const Step& step) {
        const Size distance = current.distance + 1;
        auto known = index_.find(step.after);
        if (known != index_.end() && nodes_[known->second].distance <= distance) {
            return;
        }

        const Size estimate = distance + goal_.missing(step.after);
        Size id;
        if (known == index_.end()) {
            if (nodes_.size() == limits_.maxStates) {
                budgetBound_ = (std::min)(budgetBound_, estimate);
                return;
            }
            id = nodes_.size();
            index_.emplace(step.after, id);
            nodes_.push_back({step.after, distance, current.node, step.offer, step.replaceSlot});
        } else {
            id = known->second;
            Node& node = nodes_[id];
            node.distance = distance;
            node.parent = current.node;
            node.offer = step.offer;
            node.slot = step.replaceSlot;
        }
        pending_.push({estimate, distance, id});
    }

    Route found(Size id) const {
        std::vector<Step> path;
        while (nodes_[id].parent != kNoSlot) {
            const auto& node = nodes_[id];
            path.push_back({node.offer, node.slot, node.state});
            id = node.parent;
        }
        std::reverse(path.begin(), path.end());
        // An omitted branch only weakens the proof if its admissible lower bound
        // is strictly better. An equally short alternative is not a shorter route.
        const bool certified = path.size() <= (std::min)(budgetBound_, unknownBound_);
        return {certified ? Status::Shortest : Status::FeasibleUnproven, std::move(path), expanded_};
    }

    const Requirements& goal_;
    const Expand& expand_;
    Limits limits_;
    Size expanded_ = 0;
    Size unknownBound_ = kInfinity;
    Size budgetBound_ = kInfinity;
    std::deque<Node> nodes_;  // Adding records must not invalidate the state being expanded.
    std::map<PlanState, Size, StateLess> index_;
    std::priority_queue<Visit, std::vector<Visit>, LowerPriority> pending_;
};

}  // namespace

bool satisfies(const PlanState& state, const Goal& goal) {
    return validGoal(state, goal) && Requirements(goal).missing(state) == 0;
}

Route shortestRoute(const PlanState& start, const Goal& goal, const Expand& expand, Limits limits) {
    if (!validGoal(start, goal)) {
        return {Status::InvalidGoal, {}, 0};
    }
    const Requirements wanted(goal);
    if (wanted.missing(start) == 0) {
        return {Status::AlreadySatisfied, {}, 0};
    }
    if (!expand) {
        return {Status::RulesUnknown, {}, 0};
    }
    if (limits.maxStates == 0) {
        return {Status::SearchLimit, {}, 0};
    }
    return Search(wanted, expand, limits).run(start);
}

}  // namespace awakening::plan
