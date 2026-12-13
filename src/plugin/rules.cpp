#include "awakening/plugin/runtime.h"
#include <algorithm>

namespace awakening {
namespace {
bool sameWeapon(const game::Frame& left, const game::Frame& right) noexcept {
    return left.ui == right.ui && left.equipment == right.equipment &&
           left.weaponIndex == right.weaponIndex && left.type == right.type &&
           left.localId == right.localId;
}

unsigned matchCount(const Slots& slots, const plan::Goal& goal) {
    auto remaining = slots;
    unsigned count = 0;
    for (auto id : goal) {
        auto slot = std::find(remaining.begin(), remaining.end(), id);
        if (slot != remaining.end()) {
            *slot = 0;
            ++count;
        }
    }
    return count;
}
} // namespace

Status Rule::snapshot() {
    std::lock_guard<std::mutex> lock(mutex_);
    return state_;
}

void Rule::set(Mode mode, plan::Goal goal) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto epoch = state_.epoch + 1;
    if (!epoch) {
        ++epoch;
    }
    state_ = {};
    state_.epoch = epoch;
    state_.mode = mode;
    state_.phase = Phase::Armed;
    state_.goal = std::move(goal);
    if (mode == Mode::Once) {
        state_.target = state_.goal.front();
    }
    active_.store(epoch, std::memory_order_release);
}

void Rule::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto revision = state_.epoch + 1;
    state_ = {};
    state_.epoch = revision;
    active_.store(0, std::memory_order_release);
}

bool Rule::bind(std::uint64_t revision, const game::Frame& frame) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!revision || state_.epoch != revision || !active_.load()) {
        return false;
    }
    if (!state_.bound.ui) {
        state_.bound = frame;
        return true;
    }
    if (sameWeapon(frame, state_.bound)) {
        if (state_.phase == Phase::Offered) {
            // A new native generation retires even an identical-looking previous menu.
            state_.phase = Phase::Armed;
        }
        return true;
    }
    state_.phase = Phase::WeaponChanged;
    state_.mode = Mode::Off;
    active_.store(0, std::memory_order_release);
    return false;
}

void Rule::refresh() {
    const auto revision = active();
    if (!revision) {
        return;
    }
    // Serialize the short memory reads with finish(): a retiring menu must not erase a newer offer.
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_.epoch != revision || state_.mode != Mode::Goal || !state_.bound.ui) {
        return;
    }
    Slots installed{};
    if (!game::installed(state_.bound, installed)) {
        state_.phase = Phase::WeaponChanged;
        state_.mode = Mode::Off;
        active_.store(0, std::memory_order_release);
        return;
    }
    if (state_.phase == Phase::Offered) {
        game::OfferView current;
        if (installed != state_.observed || !game::readOffer(state_.bound, current) ||
            current.storedPotential != offer_.storedPotential ||
            current.upgradeSource != offer_.upgradeSource ||
            (current.candidates != offer_.candidates && current.candidates != promoted_)) {
            state_.phase = Phase::Armed;
        }
    }
    state_.observed = installed;
    state_.matched = matchCount(installed, state_.goal);
    if (state_.matched == state_.goal.size()) {
        state_.phase = Phase::Completed;
        state_.mode = Mode::Off;
        active_.store(0, std::memory_order_release);
    }
}

void Rule::finish(std::uint64_t revision, const game::Frame& frame, const Round& round,
                  const StepProposal& proposal) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!revision || state_.epoch != revision || !active_.load()) {
        return;
    }
    auto result = proposal.action.result;
    if (result == Result::Targeted && !game::publish(frame, round, proposal.action)) {
        result = Result::Unavailable;
    }
    state_.result = result;
    state_.last = proposal.ability;
    state_.lastPath = proposal.pathLength;
    state_.lowerBound = proposal.lowerBound;
    state_.slot = proposal.slot;
    if (round.equipment.slots == 5) {
        std::copy_n(round.equipment.installed.begin(), 5, state_.observed.begin());
        state_.matched = matchCount(state_.observed, state_.goal);
    }
    if (state_.mode == Mode::Once || proposal.complete) {
        state_.phase = proposal.complete ? Phase::Completed : Phase::OnceFinished;
        state_.mode = Mode::Off;
        active_.store(0, std::memory_order_release);
        return;
    }
    if (result != Result::Targeted && result != Result::Natural) {
        state_.phase = Phase::Waiting;
        return;
    }
    if (!game::readOffer(frame, offer_) || offer_.candidates != proposal.raw) {
        state_.phase = Phase::Armed;
        return;
    }
    promoted_ = proposal.promoted;
    state_.phase = Phase::Offered;
}
} // namespace awakening
