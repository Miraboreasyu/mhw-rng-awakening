#include "awakening/cli/ability_names.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <utility>

namespace awakening::cli {
namespace {
using Aliases = std::array<std::string_view, 5>;

struct NameGroup {
    AbilityRange ids;
    Aliases names; // First two entries are the canonical Chinese and English short names.
};

struct NamedAbility {
    AbilityId id;
    Aliases names; // First two entries are the canonical Chinese and English short names.
};

constexpr NamedAbility EssenceNames[]{
    {97, {"冰牙", "barioth", "冰牙龙"}},
    {98, {"火龙", "rathalos", "雄火", "火龍"}},
    {99, {"角龙", "diablos", "角龍"}},
    {100, {"风漂", "legiana", "風漂"}},
    {101, {"惨爪", "odo", "慘爪", "odogaron"}},
    {102, {"爆锤", "uragaan", "爆鎚", "爆錘"}},
    {103, {"爆鳞", "bazel", "爆鱗", "bazelgeuse"}},
    {104, {"恐暴", "jho", "deviljho"}},
    {105, {"尸套", "vaal", "屍套"}},
    {106, {"炎王", "teo", "teostra"}},
    {107, {"钢龙", "kush", "鋼龍", "kushala"}},
    {108, {"雷狼", "zin", "zinogre"}},
    {109, {"轰龙", "tigrex", "轟龍"}},
    {110, {"迅龙", "narga", "迅龍", "nargacuga"}},
    {111, {"碎龙", "brachy", "碎龍", "brachydios"}},
    {112, {"斩龙", "glav", "斬龍", "glavenus"}},
    {113, {"银火", "silver", "銀火"}},
    {114, {"金火", "gold"}},
    {115, {"天地", "shara", "地啼"}},
    {116, {"溟波", "nami", "namielle"}},
    {117, {"冰", "velk", "冰咒", "冰呪", "velkhana"}},
    {118, {"太古", "ancient"}},
    {119, {"调查团", "commission", "調查團"}},
    {120, {"蛮颚", "anja", "蠻顎", "anjanath"}},
    {121, {"雌火", "rathian"}},
    {122, {"麒麟", "kirin"}},
    {123, {"熔山", "zorah", "熔山龙", "熔山龍"}},
    {124, {"炎妃", "luna", "lunastra"}},
    {125, {"灭尽", "nergi", "滅盡", "nergigante"}},
    {126, {"金狮", "rajang", "金獅"}},
};

constexpr NameGroup RankedNames[]{
    {{1, 6}, {"攻", "atk", "攻击", "攻擊", "attack"}},
    {{7, 12}, {"防", "def", "防御", "防禦", "defense"}},
    {{13, 18}, {"会心", "aff", "會心", "affinity"}},
    {{19, 24}, {"属", "ele", "属性", "屬性", "element"}},
    {{37, 40}, {"孔", "slot", "槽"}},
    {{41, 46}, {"斩", "sharp", "斬", "斩味", "sharpness"}},
    {{130, 135}, {"异", "status", "异常", "異常", "異"}},
};

constexpr NameGroup Categories[]{
    {{47, 60}, {"旋律", "melody"}},
    {{61, 67}, {"炮击", "shell", "砲擊", "shelling"}},
    {{69, 70}, {"猎虫", "kinsect", "獵蟲"}},
    {{71, 85}, {"弹容", "ammo", "彈容", "装填数", "capacity"}},
    {{86, 96}, {"瓶", "phial", "coating"}},
    {{97, 126}, {"套装", "essence", "套裝", "set"}},
    {{127, 129}, {"弩零件", "bowgun", "mods"}},
};

// 15.23 has a fifth-grade shelling placeholder with no enabled weapon bit.
constexpr AbilityId UnusedShellingId = 65;

constexpr char lowerAscii(char value) noexcept {
    return value >= 'A' && value <= 'Z' ? static_cast<char>(value - 'A' + 'a') : value;
}

bool equalAscii(std::string_view left, std::string_view right) noexcept {
    return std::equal(left.begin(), left.end(), right.begin(), right.end(),
                      [](char a, char b) { return lowerAscii(a) == lowerAscii(b); });
}

bool matchesAlias(const Aliases& names, std::string_view token) noexcept {
    return std::any_of(names.begin(), names.end(), [token](auto name) {
        return !name.empty() && equalAscii(name, token);
    });
}

std::optional<AbilityId> rankedId(std::string_view token) noexcept {
    if (token.size() < 2 || token.back() < '1' || token.back() > '6') {
        return std::nullopt;
    }
    const unsigned tier = static_cast<unsigned>(token.back() - '1');
    token.remove_suffix(1);
    for (const auto& group : RankedNames) {
        if (matchesAlias(group.names, token) && group.ids.first + tier <= group.ids.last) {
            return static_cast<AbilityId>(group.ids.first + tier);
        }
    }
    return std::nullopt;
}

std::optional<AbilityId> namedId(std::string_view token) noexcept {
    if (const auto ranked = rankedId(token)) {
        return ranked;
    }
    for (const auto& essence : EssenceNames) {
        if (matchesAlias(essence.names, token)) {
            return essence.id;
        }
    }
    return std::nullopt;
}

template <std::size_t Size>
std::optional<AbilityRange> findGroup(const NameGroup (&groups)[Size],
                                      std::string_view keyword) noexcept {
    for (const auto& group : groups) {
        if (matchesAlias(group.names, keyword)) {
            return group.ids;
        }
    }
    return std::nullopt;
}
} // namespace

bool AbilityRange::contains(AbilityId id) const noexcept {
    return first <= id && id <= last;
}

std::optional<Word> parseNumber(std::string_view token) noexcept {
    if (token.empty()) {
        return std::nullopt;
    }
    Word value = 0;
    const auto end = token.data() + token.size();
    const auto result = std::from_chars(token.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end) {
        return std::nullopt;
    }
    return value;
}

bool isSelectable(const Tables& tables, Word id) noexcept {
    if (!id || id >= OrdinaryIds || id == UnusedShellingId ||
        !tables.valid(static_cast<AbilityId>(id))) {
        return false;
    }
    const auto grade = tables.rows[id].grade;
    return 1 <= grade && grade <= 6;
}

std::optional<AbilityId> resolveAbility(const Tables& tables, std::string_view token) noexcept {
    auto id = parseNumber(token);
    if (!id) {
        id = namedId(token);
    }
    if (!id || !isSelectable(tables, *id)) {
        return std::nullopt;
    }
    return static_cast<AbilityId>(*id);
}

std::optional<AbilityRange> filterRange(std::string_view keyword) noexcept {
    if (const auto id = namedId(keyword)) {
        return AbilityRange{*id, *id};
    }
    if (const auto group = findGroup(RankedNames, keyword)) {
        return group;
    }
    return findGroup(Categories, keyword);
}

bool containsText(std::string_view content, std::string_view keyword) noexcept {
    if (keyword.empty()) {
        return true;
    }
    return std::search(content.begin(), content.end(), keyword.begin(), keyword.end(),
                       [](char a, char b) { return lowerAscii(a) == lowerAscii(b); }) != content.end();
}

std::string shortName(AbilityId id, bool english) {
    const std::size_t language = english ? 1 : 0;
    for (const auto& essence : EssenceNames) {
        if (id == essence.id) {
            return std::string(essence.names[language]);
        }
    }
    for (const auto& group : RankedNames) {
        if (group.ids.contains(id)) {
            const auto tier = static_cast<char>('1' + id - group.ids.first);
            std::string name(group.names[language]);
            name.push_back(tier);
            return name;
        }
    }
    return {};
}

std::vector<std::string> completionNames(bool includeFilters) {
    std::vector<std::string> tokens;
    const auto append = [&tokens](std::string_view name) {
        if (!name.empty()) {
            tokens.emplace_back(name);
        }
    };
    for (const auto& group : RankedNames) {
        for (auto root : group.names) {
            if (root.empty()) {
                continue;
            }
            if (includeFilters) {
                append(root);
            }
            for (AbilityId id = group.ids.first; id <= group.ids.last; ++id) {
                std::string name(root);
                name.push_back(static_cast<char>('1' + id - group.ids.first));
                tokens.emplace_back(std::move(name));
            }
        }
    }
    for (const auto& essence : EssenceNames) {
        for (auto alias : essence.names) {
            append(alias);
        }
    }
    if (includeFilters) {
        for (const auto& group : Categories) {
            for (auto alias : group.names) {
                append(alias);
            }
        }
    }
    return tokens;
}
} // namespace awakening::cli
