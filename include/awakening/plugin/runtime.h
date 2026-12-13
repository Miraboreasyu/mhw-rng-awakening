#pragma once
#include "awakening/game/smithy.h"
#include "awakening/plan/planner.h"
#include <atomic>
#include <mutex>

namespace awakening {
using Slots = std::array<AbilityId, 5>;
enum class Mode { Off, Once, Goal };
enum class Phase { Idle, Armed, Offered, Waiting, OnceFinished, Completed, WeaponChanged };

struct Status {
    std::uint64_t epoch = 0;
    Mode mode = Mode::Off;
    Phase phase = Phase::Idle;
    AbilityId target = 0, last = 0;
    Result result = Result::None;
    plan::Goal goal;
    game::Frame bound{};
    Slots observed{};
    unsigned slot = 0, matched = 0, lastPath = 0;
    bool lowerBound = false;
};

struct StepProposal {
    Plan action{};
    AbilityId ability = 0;
    unsigned slot = 0, pathLength = 0;
    bool lowerBound = false, complete = false;
    Options raw{}, promoted{};
};

class Rule {
    std::mutex mutex_;
    Status state_{};
    game::OfferView offer_{};
    Options promoted_{};
    std::atomic<std::uint64_t> active_{0};

public:
    Status snapshot();

    std::uint64_t active() const noexcept {
        return active_.load(std::memory_order_acquire);
    }

    void set(Mode mode, plan::Goal goal);
    void clear();
    void refresh();
    bool bind(std::uint64_t revision, const game::Frame& frame);
    void finish(std::uint64_t revision, const game::Frame&, const Round&, const StepProposal&);
};

struct Runtime {
    const MhwRngHostApi* host = nullptr;
    Rule rules;
};

StepProposal chooseStep(const Status&, const game::Frame&, const Tables&, const Round&, Word draw);
void __fastcall beforeDraw(const MhwRngDrawContext*, MhwRngHookDecision*, void*);
void __fastcall afterDraw(const MhwRngDrawContext*, MhwRngHookDecision*, void*);
void __fastcall lifecycle(const MhwRngEventInfo*, void*);
void __fastcall tick(std::uint64_t, void*);
} // namespace awakening
