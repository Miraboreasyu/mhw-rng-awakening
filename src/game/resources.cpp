#include "awakening/game/layout.h"
#include <algorithm>

namespace awakening::game {
using namespace detail;

namespace {
struct Rows {
    Word count = 0;
    Address entries = 0;
};

bool readRows(Address base, Address global, Word limit, Rows& rows) noexcept {
    Address resource = 0;
    return read(base + global, resource) && userAddress(resource) &&
           read(resource + 0xb8, rows.count) && rows.count && rows.count <= limit &&
           read(resource + 0xc8, rows.entries) && userAddress(rows.entries);
}
} // namespace

bool detail::positiveGrades(const Frame& frame, const Tables& abilities,
                            const std::array<AbilityId, 6>& allIds,
                            std::array<bool, 6>& positive) noexcept {
    Word stored = 0;
    Rows grades;
    if (!read(frame.equipment + 0x2c, stored) || !readRows(frame.base, GradeTable, 256, grades)) {
        return false;
    }
    Word index = (stored / 1000000u) * 3;
    for (auto id : allIds) {
        if (!abilities.valid(id)) {
            return false;
        }
        if (id) {
            index += abilities.rows[id].grade;
        }
    }
    Address row = 0;
    index = std::min(index, grades.count - 1);
    if (!read(grades.entries + sizeof(Address) * index, row) || !userAddress(row)) {
        return false;
    }
    // B660 uses signed table cells but compares unsigned cumulative thresholds. A -1 sentinel
    // must wrap exactly like the native dword add; normalizing or rejecting such rows loses real tiers.
    std::array<std::int16_t, 6> weights{};
    for (int grade = 1; grade <= 5; ++grade) {
        if (!read(row + 8 + 2 * (grade - 1), weights[grade]) || weights[grade] < -1 ||
            weights[grade] > 100) {
            return false;
        }
    }
    positive.fill(false);
    for (Word residue = 0; residue < 100; ++residue) {
        Word boundary = 0;
        for (int grade = 5; grade >= 1; --grade) {
            boundary += static_cast<Word>(static_cast<std::int32_t>(weights[grade]));
            if (residue < boundary) {
                positive[grade] = true;
                break;
            }
        }
    }
    return std::any_of(positive.begin() + 1, positive.end(), [](bool reachable) { return reachable; });
}

bool catalog(Address base, Tables& table) noexcept {
    Rows rows;
    if (!readRows(base, AbilityTable, MaxAbilities, rows) || rows.count < OrdinaryIds) {
        return false;
    }
    table.count = rows.count;
    for (Word id = 0; id < rows.count; ++id) {
        Address row = 0;
        unsigned char repeat = 0, related = 0;
        auto& entry = table.rows[id];
        unsigned char promotable = 0;
        if (!read(rows.entries + 8 * id, row) || !userAddress(row) || !read(row + 8, entry.essence) ||
            !read(row + 0x14, promotable) || !read(row + 0xc, entry.family) ||
            !read(row + 0x10, entry.grade) || !read(row + 0x16, entry.upgrade) ||
            entry.upgrade >= rows.count || !read(row + 0x18, repeat) || !read(row + 0x19, related) ||
            !read(row + 0x1a, entry.exclusions)) {
            return false;
        }
        entry.promotable = promotable != 0;
        entry.repeat = repeat != 0;
        entry.related = related != 0;
    }
    return true;
}

bool possibleOrdinary(const Frame& frame, const Tables& tables, const std::array<AbilityId, 5>& slots,
                      AbilityId ability) noexcept {
    if (!ability || ability >= OrdinaryIds || !tables.valid(ability)) {
        return false;
    }
    const Word grade = tables.rows[ability].grade;
    if (!grade || grade > 5) {
        return false;
    }
    // A private copy models an equipped state; only the native read-only rejection predicate runs on
    // it.
    std::array<unsigned char, 0x98> record{};
    if (!read(frame.equipment, record)) {
        return false;
    }
    std::memcpy(record.data() + EquippedIds, slots.data(), sizeof(slots));
    // The original accepted-choice path resets stored potential with FUN_140B1C630.
    const Word resetPotential = 0;
    std::memcpy(record.data() + 0x2c, &resetPotential, sizeof(resetPotential));
    std::array<AbilityId, 6> allIds{};
    std::memcpy(allIds.data(), record.data() + EquippedIds, sizeof(allIds));
    Frame scratch = frame;
    scratch.equipment = reinterpret_cast<Address>(record.data());
    std::array<bool, 6> positive{};
    if (!positiveGrades(scratch, tables, allIds, positive) || !positive[grade]) {
        return false;
    }
    using Reject = bool(__fastcall*)(void*, void*, AbilityId, Word, int, bool);
    __try {
        return !reinterpret_cast<Reject>(frame.base + 0x52b2f0)(
            reinterpret_cast<void*>(frame.ui), record.data(), ability, grade, 0, false);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool allowedSpecial(const Frame& frame, const Tables& tables, const std::array<AbilityId, 5>& slots,
                    AbilityId precursor, AbilityId next, bool afterAcceptance) noexcept {
    if (!precursor || !tables.valid(precursor) || !tables.valid(next) ||
        !tables.rows[precursor].promotable || tables.rows[precursor].upgrade != next) {
        return false;
    }
    const Word grade = tables.rows[next].grade;
    if (grade < 2 || grade > 6) {
        return false;
    }
    if (!tables.rows[next].repeat && std::find(slots.begin(), slots.end(), next) != slots.end()) {
        return false;
    }
    if (std::find(slots.begin(), slots.end(), precursor) == slots.end()) {
        return false;
    }
    Rows rows;
    Word potential = 0;
    AbilityId extra = 0;
    if (!readRows(frame.base, 0x5012ad8, 256, rows) || !read(frame.equipment + 0x2c, potential) ||
        !read(frame.equipment + EquippedIds + 10, extra) || !tables.valid(extra)) {
        return false;
    }
    Word index = afterAcceptance ? 0 : (potential / 1000000u) * 3;
    for (auto id : slots) {
        if (!tables.valid(id)) {
            return false;
        }
        if (id) {
            index += tables.rows[id].grade;
        }
    }
    if (extra) {
        index += tables.rows[extra].grade;
    }
    Address row = 0;
    std::int16_t chance = 0;
    return read(rows.entries + 8 * std::min(index, rows.count - 1), row) && userAddress(row) &&
           read(row + 8 + 2 * (grade - 2), chance) && chance > 0 && chance <= 100;
}

bool displayName(Address base, AbilityId id, char (&buffer)[160]) noexcept {
    buffer[0] = 0;
    Address book = 0, text = 0, entries = 0;
    Word count = 0;
    const auto index = Word(id) * 2;
    if (!read(base + Names, book) || !userAddress(book) || !read(book + 0xd8, count) ||
        index >= count || count > 1000000 || !read(book + 0xf8, entries) || !userAddress(entries) ||
        !read(entries + index * 8, text) || !userAddress(text)) {
        return false;
    }
    for (std::size_t pos = 0; pos < sizeof(buffer); ++pos) {
        char ch = 0;
        if (!read(text + pos, ch)) {
            return false;
        }
        if (!ch) {
            if (!pos) {
                return false;
            }
            buffer[pos] = 0;
            return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, buffer, static_cast<int>(pos),
                                       nullptr, 0) > 0;
        }
        if (static_cast<unsigned char>(ch) < 0x20 || ch == 0x7f) {
            return false;
        }
        buffer[pos] = ch;
    }
    buffer[0] = 0;
    return false;
}
} // namespace awakening::game
