#include "awakening/rng/round.h"
#include <algorithm>

namespace awakening {
namespace {
bool eligiblePromotion(const Tables& tables, const Equipment& equipment, const Options& options,
                       AbilityId next) noexcept {
    if (!next || !tables.valid(next)) {
        return false;
    }
    const auto& upgrade = tables.rows[next];
    for (const auto offered : options) {
        if (offered == next || (!upgrade.related && tables.rows[offered].family == upgrade.family)) {
            return false;
        }
    }
    unsigned repeats = 0;
    for (unsigned i = 0; i < equipment.slots; ++i) {
        const auto installed = equipment.installed[i];
        const auto& existing = tables.rows[installed];
        if (installed == next && (!upgrade.repeat || ++repeats >= equipment.slots)) {
            return false;
        }
        if (!upgrade.related && existing.family == upgrade.family) {
            return false;
        }
        if (std::find(existing.exclusions.begin(), existing.exclusions.end(), next) !=
            existing.exclusions.end()) {
            return false;
        }
    }
    return true;
}

bool contains(const Options& options, AbilityId id) {
    return std::find(options.begin(), options.end(), id) != options.end();
}
} // namespace

Options projectPromotion(const Tables& tables, const Equipment& equipment, Options options,
                         Word vanillaDraw) noexcept {
    if (vanillaDraw % 100 >= 8) {
        return options;
    }
    // Native finalizer accepts at most the first upgrade in menu order.
    for (auto& offered : options) {
        const auto& row = tables.rows[offered];
        if (row.grade < 5 && eligiblePromotion(tables, equipment, options, row.upgrade)) {
            offered = row.upgrade;
            break;
        }
    }
    return options;
}

Plan planLastSlot(const Tables& tables, const Round& round, Word draw, AbilityId target,
                  Accepts accepts, void* context) noexcept {
    const auto original = projectPromotion(tables, round.equipment, round.original, draw);
    if (contains(original, target)) {
        return {Result::Natural, round.original.back()};
    }
    if (!target || target >= OrdinaryIds || !tables.valid(target)) {
        return {};
    }
    auto test = [&](AbilityId raw) {
        if (!raw || raw >= OrdinaryIds || !tables.valid(raw)) {
            return false;
        }
        const auto grade = tables.rows[raw].grade;
        if (!grade || grade > 5 || !round.positiveGrade[grade] || !accepts(context, raw, grade)) {
            return false;
        }
        auto trial = round.original;
        trial.back() = raw;
        const auto result = projectPromotion(tables, round.equipment, trial, draw);
        return result[0] == original[0] && result[1] == original[1] && result[2] == target;
    };
    if (test(target)) {
        return {Result::Targeted, target};
    }
    if (draw % 100 < 8) {
        for (AbilityId raw = 1; raw < OrdinaryIds && raw < tables.count; ++raw) {
            if (raw != target && tables.rows[raw].grade < 5 && tables.rows[raw].upgrade == target &&
                test(raw)) {
                return {Result::Targeted, raw};
            }
        }
    }
    return {};
}
} // namespace awakening
