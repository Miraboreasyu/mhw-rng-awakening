#include "awakening/game/layout.h"
#include <algorithm>

namespace awakening::game {
using namespace detail;

namespace {
struct Signature {
    Word rva, bytes, hash;
};

constexpr Signature Signatures[] = {
    {0x52b660, 0x25e, 0x659bae0a},  {0x52b8c0, 0x27c, 0x75b31aa6}, {0x52bb40, 0x34a, 0x4d1b7035},
    {0x52be90, 0x494, 0xe2d8f6ae},  {0x52b2f0, 0x365, 0x37f672b3}, {0x52b210, 0x2a, 0x2888dd54},
    {0x52cbd0, 0x287, 0x9fd35470},  {0x52d800, 0x620, 0xf9889729}, {0xb1c210, 0x5a, 0xada6da29},
    {0xb1bd60, 0xb, 0x7ba9edb4},    {0xb1bf30, 0x14, 0x48c48ad0},  {0xb1bf50, 0x14, 0x74c2a81d},
    {0x197f310, 0x2d1, 0x62d4e343}, {0x2244930, 0x2d, 0x6d5922e8}, {0x462700, 0x1d, 0x19074eba},
    {0x526ce0, 0x2d0, 0x40771499},  {0x5276a0, 0x161, 0x20e11b0f}, {0xb1c860, 0x35, 0xc7bbd1c},
    {0xb1c630, 0x8, 0x67fa44c8},    {0x529030, 0x3ab, 0x9784e3bd}, {0xb1bcb0, 0x5e, 0x39d06282},
    {0xb1bc40, 0x66, 0x2d012488},   {0xb1bd70, 0x2c, 0x2ff195b3},  {0xb1ba90, 0x1b, 0x25c88452},
    {0xb1ba00, 0x56, 0xc8359619},   {0xb1c480, 0x33, 0x37c18008}};
} // namespace

bool detail::selectedEquipment(const Frame& frame) noexcept {
    Address manager = 0, saves = 0;
    Word selected = 0, index = 0;
    return read(frame.base + SaveManager, manager) && userAddress(manager) &&
           read(manager + 0xa0, selected) && selected < 3 && read(manager + 0xa8, saves) &&
           userAddress(saves) && read(frame.ui + WeaponIndex, index) && index < 0x2000 &&
           index == frame.weaponIndex &&
           frame.equipment == saves + selected * 0x26cc00ull + 0x41068 + index * 0x98ull;
}

bool supportedImage(Address base, Address end) noexcept {
    if (!userAddress(base) || end <= base || end - base < Names + sizeof(Address)) {
        return false;
    }
    for (const auto& signature : Signatures) {
        Word hash = 2166136261u;
        for (Word index = 0; index < signature.bytes; ++index) {
            unsigned char byte = 0;
            if (!read(base + signature.rva + index, byte)) {
                return false;
            }
            hash = (hash ^ byte) * 16777619u;
        }
        if (hash != signature.hash) {
            return false;
        }
    }
    return true;
}

bool recognize(const MhwRngDrawContext& draw, Address base, Frame& frame) noexcept {
    if (draw.structSize < offsetof(MhwRngDrawContext, vanillaValue0) + sizeof(Word) ||
        draw.exeBase != base || draw.callSiteRva != FinalDraw || draw.origReturnRva != FinalDraw ||
        draw.sourceKind != kMhwRngSrcMtNrandPrivate || draw.needTwoValues ||
        !(draw.callFlags & kMhwRngDrawFlagHasRegs) || !draw.callerRegs) {
        return false;
    }
    const auto& regs = *draw.callerRegs;
    const Address ui = regs.rdi, stack = regs.callerRsp;
    Address parent = 0, savedUi = 0, equipment = 0;
    Word filled = 0, index = 0;
    if (regs.callerRip != base + FinalDraw || !userAddress(ui) || !userAddress(stack) ||
        draw.rngInstance != ui + PrivateRandom || !read(stack + 0x80, parent) ||
        parent != base + 0x52bf80 || !read(stack + 0x88, savedUi) || savedUi != ui ||
        !read(stack + 0x30, equipment) || !userAddress(equipment) || !read(stack + 0xc8, filled) ||
        filled != 3 || !read(ui + WeaponIndex, index)) {
        return false;
    }
    frame = {base, ui, equipment, stack, index};
    return selectedEquipment(frame) && read(equipment + 0x20, frame.type) && frame.type < 14 &&
           read(equipment + 0x24, frame.localId);
}

bool capture(const Frame& frame, const Tables& abilities, Round& round) noexcept {
    Word slots = 0;
    std::array<AbilityId, 6> allIds{};
    if (!selectedEquipment(frame) || !read(frame.base + SlotCountRva, slots) ||
        slots != EditableSlots || !read(frame.ui + OptionOffset, round.original) ||
        !read(frame.equipment + EquippedIds, allIds)) {
        return false;
    }
    for (auto id : round.original) {
        if (!id || !abilities.valid(id)) {
            return false;
        }
    }
    if (!read(frame.ui + 0x336c, round.previousSource) ||
        !read(frame.ui + 0x3370, round.previousUpgrade) || round.previousUpgrade > 1) {
        return false;
    }
    round.equipment.slots = slots;
    round.equipment.installed = allIds;
    return positiveGrades(frame, abilities, allIds, round.positiveGrade);
}

bool installed(const Frame& frame, std::array<AbilityId, 5>& slots) noexcept {
    Word type = 0, id = 0;
    return selectedEquipment(frame) && read(frame.equipment + 0x20, type) && type == frame.type &&
           read(frame.equipment + 0x24, id) && id == frame.localId &&
           read(frame.equipment + EquippedIds, slots);
}

bool readOffer(const Frame& frame, OfferView& view) noexcept {
    unsigned char marked = 0;
    view.upgradeSource = -1;
    return read(frame.ui + OptionOffset, view.candidates) &&
           read(frame.equipment + 0x2c, view.storedPotential) &&
           read(frame.ui + 0x3370, marked) && marked <= 1 &&
           (!marked || read(frame.ui + 0x336c, view.upgradeSource));
}

int specialSource(const Frame& frame) noexcept {
    unsigned char special = 0;
    int source = -1;
    return read(frame.ui + 0x3370, special) && special == 1 && read(frame.ui + 0x336c, source) &&
                   source >= 0 && source < 5
               ? source
               : -1;
}
} // namespace awakening::game
