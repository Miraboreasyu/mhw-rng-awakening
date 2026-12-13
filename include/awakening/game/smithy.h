#pragma once
#include "awakening/rng/round.h"
#include "mhw_rng_api.h"
#include <cstdint>

namespace awakening::game {
using Address = std::uintptr_t;
constexpr Word FinalDraw = 0x52b92e;

struct Frame {
    Address base = 0, ui = 0, equipment = 0, stack = 0;
    Word weaponIndex = 0, type = 0, localId = 0;
};

// Read-only evidence about the candidate menu; the source matters only for special upgrades.
struct OfferView {
    Options candidates{};
    Word storedPotential = 0;
    int upgradeSource = -1;
};

bool readOffer(const Frame&, OfferView&) noexcept;
bool supportedImage(Address base, Address end) noexcept;
bool recognize(const MhwRngDrawContext&, Address base, Frame&) noexcept;
bool catalog(Address base, Tables&) noexcept;
bool capture(const Frame&, const Tables&, Round&) noexcept;
bool accepts(void*, AbilityId, Word grade) noexcept;
Plan specialOffer(const Frame&, const Tables&, const Round&, Word draw, AbilityId target) noexcept;
bool publish(const Frame&, const Round&, Plan) noexcept;
bool installed(const Frame&, std::array<AbilityId, 5>&) noexcept;
bool possibleOrdinary(const Frame&, const Tables&, const std::array<AbilityId, 5>&, AbilityId) noexcept;
bool allowedSpecial(const Frame&, const Tables&, const std::array<AbilityId, 5>&, AbilityId precursor,
                    AbilityId next, bool afterAcceptance = false) noexcept;
int specialSource(const Frame&) noexcept;
bool displayName(Address base, AbilityId id, char (&buffer)[160]) noexcept;
} // namespace awakening::game
