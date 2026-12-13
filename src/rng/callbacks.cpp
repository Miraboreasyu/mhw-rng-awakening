#include "awakening/plugin/runtime.h"
#include <cstdio>

namespace awakening {
namespace {
struct Ticket {
    std::uint64_t revision = 0;
    game::Frame frame{};
};

thread_local Ticket pending;

bool selective(const Runtime& runtime) {
    return runtime.host && runtime.host->GetEngineMode &&
           runtime.host->GetEngineMode() == kMhwRngModeSelective;
}

bool soleFilter(const Runtime& runtime) {
    MhwRngSlotSnapshot slot{};
    return runtime.host->GetCondSlotInfo && runtime.host->GetCondSlotInfo(game::FinalDraw, 0, &slot) &&
           slot.hasPluginHook == 1 && !slot.activeCondId &&
           (slot.mode == kMhwRngSlotMasterDerived || slot.mode == kMhwRngSlotBypass);
}

void guidance(Runtime& runtime) {
    if (!runtime.host->ChatPrintAsync) {
        return;
    }
    auto state = runtime.rules.snapshot();
    if (state.mode != Mode::Goal || state.phase != Phase::Offered) {
        return;
    }
    char text[220]{};
    std::snprintf(
        text, sizeof(text),
        MhwRng_Tr(runtime.host, "觉醒规划：选能力 ID %u，装到第 %u 槽。确认后才计入目标。",
                  "Awakening plan: choose ID %u for slot %u. Only the confirmed equipment counts."),
        unsigned(state.last), state.slot + 1);
    runtime.host->ChatPrintAsync(text);
}
} // namespace

void __fastcall beforeDraw(const MhwRngDrawContext* draw, MhwRngHookDecision* decision, void* data) {
    if (!decision) {
        return;
    }
    decision->action = kMhwRngActionContinue;
    pending = {};
    auto& runtime = *static_cast<Runtime*>(data);
    const auto revision = runtime.rules.active();
    if (!revision || !draw || !selective(runtime)) {
        return;
    }
    game::Frame frame;
    if (!game::recognize(*draw, runtime.host->exeBase, frame) || !runtime.rules.bind(revision, frame)) {
        return;
    }
    if (draw->activeCondId || !soleFilter(runtime)) {
        StepProposal conflict;
        conflict.action.result = Result::Conflict;
        runtime.rules.finish(revision, frame, Round{}, conflict);
        return;
    }
    pending = {revision, frame};
    decision->action = kMhwRngActionFilterVanilla;
}

void __fastcall afterDraw(const MhwRngDrawContext* draw, MhwRngHookDecision* decision, void* data) {
    if (!decision) {
        return;
    }
    decision->action = kMhwRngActionContinue;
    const auto ticket = pending;
    pending = {};
    auto& runtime = *static_cast<Runtime*>(data);
    constexpr Word flags =
        kMhwRngDrawFlagPostDraw | kMhwRngDrawFlagHasVanilla | kMhwRngDrawFlagCanModify;
    if (!ticket.revision || !draw || (draw->callFlags & flags) != flags || !selective(runtime) ||
        draw->activeCondId || runtime.rules.active() != ticket.revision) {
        return;
    }
    game::Frame frame;
    if (!game::recognize(*draw, runtime.host->exeBase, frame) || frame.stack != ticket.frame.stack ||
        frame.ui != ticket.frame.ui || frame.equipment != ticket.frame.equipment) {
        return;
    }
    try {
        auto status = runtime.rules.snapshot();
        if (status.epoch != ticket.revision) {
            return;
        }
        Round round;
        StepProposal proposal;
        proposal.ability = status.target;
        if (!soleFilter(runtime) || draw->vanillaValue0 != draw->finalValue0 ||
            (draw->callFlags & kMhwRngDrawFlagOverridden)) {
            proposal.action.result = Result::Conflict;
        } else {
            Tables tables;
            if (game::catalog(frame.base, tables) && game::capture(frame, tables, round)) {
                proposal = chooseStep(status, frame, tables, round, draw->vanillaValue0);
            }
        }
        if (selective(runtime)) {
            runtime.rules.finish(ticket.revision, frame, round, proposal);
            guidance(runtime);
        }
    } catch (...) { /* Never change a return value or allow a C++ exception to cross the host ABI. */
    }
}

void __fastcall lifecycle(const MhwRngEventInfo* event, void* data) {
    if (!event) {
        return;
    }
    const auto kind = event->eventKind;
    if (kind == kMhwRngEventClearAllRules || kind == kMhwRngEventEpochReset ||
        kind == kMhwRngEventStateRestored || kind == kMhwRngEventMasterSeed ||
        (kind == kMhwRngEventEngineMode && event->engineMode != kMhwRngModeSelective)) {
        static_cast<Runtime*>(data)->rules.clear();
    }
}

void __fastcall tick(std::uint64_t, void* data) {
    try {
        static_cast<Runtime*>(data)->rules.refresh();
    } catch (...) {
    }
}
} // namespace awakening
