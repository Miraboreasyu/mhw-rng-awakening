#include "awakening/game/layout.h"
#include <algorithm>

namespace awakening::game {
using namespace detail;

bool accepts(void* data, AbilityId id, Word grade) noexcept {
    using Reject = bool(__fastcall*)(void*, void*, AbilityId, Word, int, bool);
    const auto& frame = *static_cast<const Frame*>(data);
    // Vanilla sees the two surviving offers, exactly as when it validates a newly drawn third offer.
    __try {
        return !reinterpret_cast<Reject>(frame.base + 0x52b2f0)(
            reinterpret_cast<void*>(frame.ui), reinterpret_cast<void*>(frame.equipment), id, grade, 2,
            false);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

namespace {
bool menuFieldsWritable(Address first, Address last) noexcept {
    MEMORY_BASIC_INFORMATION protection{};
    if (!VirtualQuery(reinterpret_cast<const void*>(first), &protection, sizeof(protection))) {
        return false;
    }
    const auto start = reinterpret_cast<Address>(protection.BaseAddress);
    return protection.State == MEM_COMMIT &&
           (protection.Protect == PAGE_READWRITE || protection.Protect == PAGE_WRITECOPY) &&
           first >= start && last < start + protection.RegionSize;
}

bool prefixAllows(const Frame& frame, const Tables& tables, const Round& round,
                  AbilityId target) noexcept {
    // Reject reads only the offered prefix and the special-slot flag on the UI; it never writes either.
    std::array<unsigned char, 0x3372> shadow{};
    auto options = round.original;
    options[0] = target;
    std::memcpy(shadow.data() + OptionOffset, options.data(), sizeof(options));
    shadow[0x3370] = 1;
    using Reject = bool(__fastcall*)(void*, void*, AbilityId, Word, int, bool);
    auto reject = reinterpret_cast<Reject>(frame.base + 0x52b2f0);
    __try {
        for (int slot = 1; slot < 3; ++slot) {
            const auto id = options[slot];
            const auto grade = tables.rows[id].grade;
            if (!grade || grade > 5 ||
                reject(shadow.data(), reinterpret_cast<void*>(frame.equipment), id, grade, slot,
                       false)) {
                return false;
            }
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
} // namespace

Plan specialOffer(const Frame& frame, const Tables& tables, const Round& round, Word draw,
                  AbilityId target) noexcept {
    if (!tables.valid(target) || tables.rows[target].grade != 6) {
        return {};
    }
    const auto baseline = projectPromotion(tables, round.equipment, round.original, draw);
    std::array<AbilityId, 5> slots{};
    std::copy_n(round.equipment.installed.begin(), slots.size(), slots.begin());
    // Another installed VI can make vanilla downgrade a second equipped slot. That is outside this
    // model.
    if (std::any_of(slots.begin(), slots.end(),
                    [&](AbilityId id) { return id && tables.rows[id].grade == 6; })) {
        return {};
    }
    bool sawEmpty = false;
    for (const auto id : slots) {
        if (!id) {
            sawEmpty = true;
        } else if (sawEmpty) {
            return {};
        }
    }
    if (baseline[0] == target && round.previousUpgrade && round.previousSource >= 0 &&
        round.previousSource < 5) {
        const int source = round.previousSource;
        const auto pre = slots[source];
        if (pre && tables.rows[pre].upgrade == target) {
            return {Result::Natural, target, source};
        }
    }
    // BB40's source is an index in the compact nonzero list. Admit only dense slots and a unique
    // source.
    int source = -1;
    for (int i = 0; i < 5; ++i) {
        const auto id = slots[i];
        if (!id) {
            continue;
        }
        if (tables.rows[id].promotable && tables.rows[id].upgrade == target) {
            if (source >= 0) {
                return {};
            }
            source = i;
        }
    }
    if (source < 0 || !allowedSpecial(frame, tables, slots, slots[source], target) ||
        !prefixAllows(frame, tables, round, target)) {
        return {};
    }
    auto trial = round.original;
    trial[0] = target;
    const auto projected = projectPromotion(tables, round.equipment, trial, draw);
    if (projected[0] != target || projected[1] != baseline[1] || projected[2] != baseline[2]) {
        return {};
    }
    return {Result::Targeted, target, source};
}

bool publish(const Frame& frame, const Round& round, Plan plan) noexcept {
    Options current{};
    int source = -1;
    unsigned char marked = 0;
    std::array<AbilityId, 5> actual{};
    if (!installed(frame, actual) ||
        !std::equal(actual.begin(), actual.end(), round.equipment.installed.begin())) {
        return false;
    }
    if (!selectedEquipment(frame) || !read(frame.ui + OptionOffset, current) ||
        current != round.original || !plan.rawAbility || plan.rawAbility >= OrdinaryIds) {
        return false;
    }
    if (plan.upgradeSource < 0) {
        __try {
            return InterlockedCompareExchange16(
                       reinterpret_cast<volatile SHORT*>(frame.ui + OptionOffset + 4),
                       static_cast<SHORT>(plan.rawAbility),
                       static_cast<SHORT>(current[2])) == current[2];
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            return false;
        }
    }
    if (plan.upgradeSource >= 5 || !menuFieldsWritable(frame.ui + OptionOffset, frame.ui + 0x3370) ||
        !read(frame.ui + 0x336c, source) || !read(frame.ui + 0x3370, marked) ||
        source != round.previousSource || marked != round.previousUpgrade) {
        return false;
    }
    // These are three distinct fields, not a hardware-atomic block. The synchronous producer callback
    // completes before this same UI thread can render or accept. The commit checks the original tuple.
    auto* sourceField = reinterpret_cast<volatile LONG*>(frame.ui + 0x336c);
    auto* marker = reinterpret_cast<volatile char*>(frame.ui + 0x3370);
    if (InterlockedCompareExchange(sourceField, plan.upgradeSource, source) != source) {
        return false;
    }
    if (_InterlockedCompareExchange8(marker, 1, static_cast<char>(marked)) != marked) {
        InterlockedCompareExchange(sourceField, source, plan.upgradeSource);
        return false;
    }
    if (InterlockedCompareExchange16(reinterpret_cast<volatile SHORT*>(frame.ui + OptionOffset),
                                     static_cast<SHORT>(plan.rawAbility),
                                     static_cast<SHORT>(current[0])) == current[0]) {
        return true;
    }
    _InterlockedCompareExchange8(marker, static_cast<char>(marked), 1);
    InterlockedCompareExchange(sourceField, source, plan.upgradeSource);
    return false;
}
} // namespace awakening::game
