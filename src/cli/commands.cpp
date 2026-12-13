#include "awakening/cli/commands.h"
#include "awakening/cli/ability_names.h"
#include "awakening/cli/goal_input.h"
#include "awakening/plugin/runtime.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>

namespace awakening {
namespace {
class Console {
    Runtime& runtime_;

    const char* text(const char* zh, const char* en) const {
        return MhwRng_Tr(runtime_.host, zh, en);
    }

    void say(const char* zh, const char* en) const {
        runtime_.host->ChatPrint(text(zh, en));
    }

    template <class... Args> void line(const char* zh, const char* en, Args... args) const {
        char buffer[420]{};
        std::snprintf(buffer, sizeof(buffer), text(zh, en), args...);
        runtime_.host->ChatPrint(buffer);
    }

    bool english() const {
        return MhwRng_HostIsEnglish(runtime_.host);
    }

    void help() const {
        say("冥赤龙觉醒  |  在 MIRA 控制台先输入 selective。聊天框默认前缀：$rng",
            "Safi Awakening  |  Run selective in the MIRA console. Default chat prefix: $rng");
        say("awaken list  |  查看分类。用 awaken list 1 从第一页查短名和 ID。",
            "awaken list  |  Show categories. Use awaken list 1 to browse aliases and IDs.");
        say("awaken next 斩5  |  只在下一轮尝试给出锐利度强化 V。",
            "awaken next sharp5  |  Try for Sharpness V on the next roll only.");
        say("awaken plan 冰 攻6 斩5  |  指定最终要装的 1-5 个词条，不限顺序。",
            "awaken plan velk atk6 sharp5  |  Set 1-5 abilities to equip, in any order.");
        say("awaken status  |  查看目标进度和本轮建议槽位。",
            "awaken status  |  Check your progress and the suggested slot.");
        say("awaken off  |  取消目标，不撤销已有候选。",
            "awaken off  |  Cancel the target. Current offers stay as shown.");
        say("填短名（控制台按 Tab 补全）或 ID。VI 要从对应的 V 升级；条件不符则保留原版。",
            "Use aliases (Tab) or IDs. VI needs a matching V. No valid offer? No change.");
        say("下一轮觉醒时绑定武器。龙光石照常消耗，候选和槽位由你确认。",
            "The next Smithy roll binds the weapon. Spend Dracolite and confirm as usual.");
    }

    void listHelp() const {
        say("awaken list 1  |  浏览全部词条。这里的数字是页码，不是 ID。",
            "awaken list 1  |  Browse all abilities. A number here is a page, not an ID.");
        say("awaken list 攻  |  查全部攻击等级。只查五级用 awaken list 攻5。",
            "awaken list atk  |  All attack ranks. Use awaken list atk5 for rank V only.");
        say("awaken list 套装 2  |  查看套装词条第 2 页。省略页码从第 1 页开始。",
            "awaken list essence 2  |  Page 2 of set bonuses. Omit the page to start at 1.");
        say("其他强化：会心、斩、属、异、防、孔。",
            "Other upgrades: aff, sharp, ele, status, def, slot.");
        say("武器专属：旋律、炮击、猎虫、弹容、瓶、弩零件。",
            "Weapon groups: melody, shell, kinsect, ammo, phial, bowgun.");
        say("也可按游戏内名称片段查。查到词条不代表当前武器能出。",
            "You can search by part of a name. Results are not filtered by weapon.");
        say("next 和 plan 可填短名或 ID：攻5 = 5，冰 = 117。套装短名不加等级。",
            "For next and plan, use aliases or IDs: atk5 = 5, velk = 117. Sets take no rank.");
    }

    bool matches(AbilityId id, std::string_view filter,
                 const std::optional<cli::AbilityRange>& range) const {
        if (filter.empty()) {
            return true;
        }
        if (range) {
            return range->contains(id);
        }
        char nativeName[160]{};
        return game::displayName(runtime_.host->exeBase, id, nativeName) &&
               cli::containsText(nativeName, filter);
    }

    void listEntry(const Tables& tables, AbilityId id) {
        char nativeName[160]{};
        if (!game::displayName(runtime_.host->exeBase, id, nativeName)) {
            nativeName[0] = 0;
        }
        const auto alias = cli::shortName(id, english());
        const auto grade = tables.rows[id].grade;
        const auto suffix = grade == 6 ? text("；需升级来源", "; upgrade source needed") : "";
        if (alias.empty()) {
            line("%u  %s  [%u%s]", "%u  %s  [%u%s]", unsigned(id), nativeName, grade, suffix);
        } else {
            line("%u  %s  %s  [%u%s]", "%u  %s  %s  [%u%s]", unsigned(id), alias.c_str(),
                 nativeName, grade, suffix);
        }
    }

    void list(int argc, const char* const* argv) {
        if (argc == 1) {
            listHelp();
            return;
        }
        const std::string_view first = argv[1];
        const auto firstPage = cli::parseNumber(first);
        const std::optional<Word> page =
            argc == 3 ? cli::parseNumber(argv[2]) : std::optional<Word>{firstPage.value_or(1)};
        if (argc > 3 || (argc == 3 && firstPage) || !page || !*page) {
            say("用 awaken list <页码> 或 awaken list <关键词> [页码]，从 1 开始。",
                "Use awaken list <page> or awaken list <filter> [page]. Pages start at 1.");
            return;
        }
        Tables tables;
        if (!game::catalog(runtime_.host->exeBase, tables)) {
            say("能力表未加载。请先进入铁匠铺。", "Ability table unavailable; open the smithy first.");
            return;
        }
        const auto filter = firstPage ? std::string_view{} : first;
        const auto range = cli::filterRange(filter);
        std::array<AbilityId, OrdinaryIds> ids{};
        Word count = 0;
        for (AbilityId id = 1; id < OrdinaryIds; ++id) {
            if (cli::isSelectable(tables, id) && matches(id, filter, range)) {
                ids[count++] = id;
            }
        }
        if (!count) {
            say("没有匹配的觉醒词条。用 awaken list 查看分类。",
                "No matching awakening abilities. Use awaken list to see groups.");
            return;
        }
        constexpr Word pageSize = 7;
        const Word pages = (count + pageSize - 1) / pageSize;
        if (*page > pages) {
            line("范围为 1–%u 页。", "Pages: 1-%u.", pages);
            return;
        }
        line("觉醒 | %u/%u 页，共 %u 项（不代表当前武器可出）",
             "Awakening | %u/%u pages, %u entries (weapon eligibility checked at roll)", *page,
             pages, count);
        const Word end = std::min(*page * pageSize, count);
        for (Word index = (*page - 1) * pageSize; index < end; ++index) {
            listEntry(tables, ids[index]);
        }
    }

    void arm(Mode mode, int argc, const char* const* argv) {
        if (argc < 2 || argc > 6 || (mode == Mode::Once && argc != 2)) {
            say("next 填一个短名或 ID；plan 填 1-5 个，用空格分隔。",
                "next takes one alias or ID; plan takes 1-5, separated by spaces.");
            return;
        }
        if (runtime_.host->GetEngineMode() != kMhwRngModeSelective) {
            say("请先在 MIRA 控制台输入 selective，再设置目标。",
                "Selective mode required. Run selective in the MIRA console, then try again.");
            return;
        }
        Tables tables;
        if (!game::catalog(runtime_.host->exeBase, tables)) {
            say("请先进入铁匠铺再试。能力表未加载，原设置不变。",
                "Ability table unavailable. Open the Smithy first. Settings unchanged.");
            return;
        }
        plan::Goal goal;
        for (int i = 1; i < argc; ++i) {
            const auto id = cli::resolveAbility(tables, argv[i]);
            if (!id) {
                line("未知觉醒词条「%s」，原设置不变。用 awaken list 1 查看短名和 ID。",
                     "Unknown awakening ability '%s'; settings unchanged. See awaken list 1.",
                     argv[i]);
                return;
            }
            goal.push_back(*id);
        }
        switch (cli::findGoalConflict(tables, goal)) {
        case cli::GoalConflict::MultipleRankSix:
            say("此版不规划同时装备多个六级能力；原设置不变。",
                "Multiple equipped rank-VI abilities are outside this planner; existing settings "
                "unchanged.");
            return;
        case cli::GoalConflict::MultipleEssences:
            say("同一把武器只能同时装备一个套装词条；原设置不变。",
                "This weapon can use only one set ability at a time; settings unchanged.");
            return;
        case cli::GoalConflict::Duplicate:
            say("目标中有不能重复装备的词条；原设置不变。",
                "A requested ability cannot be equipped more than once; settings unchanged.");
            return;
        case cli::GoalConflict::SharedSlot:
            say("目标中有占用同一装备槽的词条；原设置不变。",
                "Some requested abilities require the same equipment slot; settings unchanged.");
            return;
        case cli::GoalConflict::None:
            break;
        }
        runtime_.rules.set(mode, std::move(goal));
        if (mode == Mode::Once) {
            say("只针对下一轮；武器不适用或无法保持另外两项时，照常出货。",
                "Armed for one round. Ineligible or unsafe to preserve the other two offers: vanilla.");
        } else {
            say("规划已启用，绑定下一轮的武器。请用 status 看步骤；选别项会按实装重算。",
                "Plan armed for the weapon in the next roll. Check status; other choices replan from "
                "equipped abilities.");
        }
    }

    void status() {
        runtime_.rules.refresh();
        auto state = runtime_.rules.snapshot();
        if (state.phase == Phase::Idle) {
            say("当前无目标。", "No active target.");
            return;
        }
        if (state.phase == Phase::WeaponChanged) {
            say("绑定的武器已切换或不可读；已停止。", "Bound weapon changed or unavailable; stopped.");
            return;
        }
        if (state.phase == Phase::OnceFinished) {
            if (state.result == Result::Targeted || state.result == Result::Natural) {
                const auto result = state.result == Result::Natural ? text("自然出货", "natural")
                                                                    : text("已定向", "targeted");
                const auto alias = cli::shortName(state.target, english());
                line("上次单次结果：ID %u（%s）%s%s。", "Last one-shot result: ID %u (%s)%s%s.",
                     unsigned(state.target), result, alias.empty() ? "" : ": ", alias.c_str());
            } else {
                say("上次单次结果：保留原版，未定向提供目标。",
                    "Last one-shot result: left the native result unchanged.");
            }
            say("单次目标已结束，不会控制后续生成。", "One-shot finished; later rolls are not controlled.");
            return;
        }
        if (!state.goal.empty()) {
            std::string names;
            for (auto id : state.goal) {
                const auto alias = cli::shortName(id, english());
                if (!names.empty()) {
                    names += ", ";
                }
                names += alias.empty() ? std::to_string(id) : alias;
            }
            line("目标：%s", "Goal: %s", names.c_str());
        }
        if (state.phase == Phase::Completed) {
            say("已核实所需能力均已装备，规划结束。",
                "All requested abilities are confirmed equipped; plan finished.");
            return;
        }
        if (state.mode == Mode::Goal) {
            line("实际已装备 %u/%u。", "Confirmed equipped: %u/%u.", state.matched,
                 unsigned(state.goal.size()));
        }
        if (state.phase == Phase::Armed) {
            say("等待下一次原版生成。", "Waiting for the next native generation.");
            return;
        }
        if (state.phase == Phase::Offered) {
            const auto result = state.result == Result::Natural ? text("自然出货", "natural")
                                                                : text("已定向", "targeted");
            const auto alias = cli::shortName(state.last, english());
            if (alias.empty()) {
                line("本轮候选：ID %u（%s）。", "Offered ID %u (%s).", unsigned(state.last), result);
            } else {
                line("本轮候选：ID %u（%s）：%s。", "Offered ID %u (%s): %s.", unsigned(state.last),
                     result, alias.c_str());
            }
            if (state.mode == Mode::Goal) {
                line("选择装备槽 %u；规划 %u 次采用（%s，等待自然升级不计）。",
                     "Choose slot %u; planned accepts: %u (%s, waits not counted).", state.slot + 1,
                     state.lastPath,
                     state.lowerBound ? text("达到下界", "meets lower bound")
                                      : text("条件路径", "conditional route"));
            }
        } else {
            say("上轮保留原版；等待下一次生成。",
                "Last roll left unchanged; waiting for the next native generation.");
        }
    }

public:
    explicit Console(Runtime& runtime) : runtime_(runtime) {}

    void dispatch(int argc, const char* const* argv) {
        if (!argc) {
            help();
            return;
        }
        if (!argv || !argv[0]) {
            return;
        }
        const auto eq = [&](const char* word) { return !_stricmp(word, argv[0]); };
        if (eq("list")) {
            list(argc, argv);
        } else if (eq("next")) {
            arm(Mode::Once, argc, argv);
        } else if (eq("plan")) {
            arm(Mode::Goal, argc, argv);
        } else if (eq("status") && argc == 1) {
            status();
        } else if (eq("off") && argc == 1) {
            runtime_.rules.clear();
            say("觉醒规划与单次目标已取消。", "Awakening plan and one-shot target cleared.");
        } else if (eq("help") && argc == 1) {
            help();
        } else {
            say("用 $rng awaken help 查看语法。", "Use $rng awaken help for syntax.");
        }
    }
};
} // namespace

void __fastcall command(int argc, const char* const* argv, const char*, void* data) {
    try {
        Console(*static_cast<Runtime*>(data)).dispatch(argc, argv);
    } catch (...) {
    }
}
} // namespace awakening
