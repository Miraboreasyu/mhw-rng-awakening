# 冥赤龙觉醒 / Safi Awakening 0.1.4

**适用：Monster Hunter: World: Iceborne 15.23，MIRA Selective 模式。** 这个独立插件只在铁匠铺的冥赤龙武器觉醒候选生成时工作。你照常支付龙光石、选择候选与替换槽、亲自确认。默认关闭；没有另一个核心插件依赖，不包含游戏资源。

## 使用

| 输入 | 作用 |
| --- | --- |
| `$rng awaken list` | 查看短名和分类入口。 |
| `$rng awaken list 斩` | 只列斩味强化；也可查 `斩5`、`炮击`、`套装` 或游戏当前语言的名称片段，必要时附页码。 |
| `$rng awaken list 1` | 看完整清单，每页七条。跳过占位项，不重排原版 ID，不代表当前武器可出。 |
| `$rng awaken next 斩5` | 仅尝试下一轮提供锐利度强化 5。条件不满足则用原版。 |
| `$rng awaken plan 攻6 攻5 斩5` | 最终同时装备攻击力强化 6、攻击力强化 5、锐利度强化 5。不是要求按输入顺序出现。 |
| `$rng awaken status` | 看实际装备进度，候选仍有效时才给本轮建议；单次指令的结果标作历史。只展示、取消或储存潜力，不算装备进度。 |
| `$rng awaken off` | 取消目标，不会撤销已生成或已装备的结果。 |

常用短名：`攻/atk`、`防/def`、`会心/aff`、`属/ele`、`孔/slot`、`斩/sharp`、`异/status`，后接游戏名称中的级别，如 `攻5` 或 `atk5`。`孔3` 是「镶嵌槽强化 3」（ID 39，内部等级 5），不要用内部等级命名。中英文短名总能混用；未设短名的能力按列表显示的数字 ID 输入。`plan 5 5` 是两份攻击 5，已装备的部分计入。

套装词条也有短名，不接等级。例如：`冰/velk`（冰呪龙的神秘，原版 ID 117）、`冰牙/barioth`、`炎王/teo`、`银火/silver`。`$rng awaken list 套装` 可查所有 30 个短名；`$rng awaken list 冰` 只查冰呪龙；`$rng awaken plan 冰 攻6 斩5` 可混用套装与普通词条。

在 MIRA 游戏内控制台（不是原版聊天框）可按 Tab 补全子命令、`list` 的分类或短名、`next` 的目标以及 `plan` 的每一项。先输入几个字或字母，例如 `next 冰`、`plan ve`，多项匹配时继续按 Tab 循环。中英文短名都支持；同一个短名可作为计划的多个目标。

下一次生成时绑定该武器。选择不同能力或槽位会按实装重算；换成不同槽位的同型号武器也会停止旧规划。再次输入 plan 可改目标。多个套装词条、已确认共用同一槽的词条及不能重复装备的同一词条会在启用前被拒绝，原计划不变。切出 Selective 或重置规则会停用。

**如何理解最短：** 每次接受一个原版允许的单槽改动成本为一。路径达到“尚缺目标个数”的下界时，才称为最少有效采用次数；否则只给有依据的条件路径。它不是最少龙光石、最少开盘次数或每轮必出的承诺。未来可用权重和两个不能碰的候选要逐轮复核；不确定就等待/保留原版，不会跳过费用、自动确认、主动储存潜力或捏造候选。搜索最多保留 128 个状态，只探索目标和已证实的升级前置；没找到不表示游戏本身不可达。

### 能力边界

* I–V：原版可用等级、武器/当前装备、前两项冲突和最终晋级结果都必须允许；只尝试第三个候选。若自然已有目标，不改候选。
* VI：不是普通抽取。只有原版允许当前已装词条晋级、晋级权重非零、来源槽可证且没有另一个已装备 VI 时才可能出现。在这条路径可主动给第一项和对应的晋级来源标记，另外两个最终候选不变。不在原版没有 V 的武器上直接插入 VI；规划可先给对应 V，待你真正装备后再尝试 VI。
* 已有可升 V 的来源不唯一时不强行指定，只有原版自然出现且能确认来源才提示；装备槽中间有空洞时不推断压缩索引。另一条 VI 被游戏自动降级会改动两个装备槽，这条路径不在本版范围内；不支持同时指定两个 VI。
* 无联网、会话或玩家判定，没有网络 API。不会改 MIRA 核心、武器炼金、配置或存档文件。原游戏在确认后正常保存装备和种子。其他规则与该 MIRA 槽冲突时本轮不介入。

## 维护导览

| 路径（含同名头文件目录） | 唯一职责 |
| --- | --- |
| `src/cli/commands.cpp` | 双语命令与显示；不直接写游戏内存。 |
| `src/cli/ability_names.cpp` | 词条短名、分类与实际 ID 映射；不依赖宿主。 |
| `src/cli/goal_input.cpp` | 检查已知互斥的最终组合；不读取玩家或会话状态。 |
| `src/cli/completion.cpp` | 把同一个短名目录接到 MIRA 控制台 Tab 补全；不读装备或改规则。 |
| `src/plugin/entry.cpp`、`rules.cpp` | SDK 生命周期、规则所有权/版本、绑定、确认与取消。唯一插件运行时及受锁保护的规则状态。 |
| `src/rng/callbacks.cpp` | Pre/Post 配对，拒绝冲突；插件总是把原版 RNG 返回值原样交回。 |
| `src/rng/round.cpp` | 无地址的单轮候选与原版 8% 晋级投影。 |
| `src/rng/goal_adapter.cpp` | 将真实本轮、装备和原版能力规则转为单槽规划边；首步用当前实际候选验证。 |
| `src/plan/planner.cpp` | 独立单步成本搜索、多重集目标与最短性界；不读宿主、装备地址或 UI。 |
| `src/game/smithy.cpp`、`resources.cpp`、`offers.cpp` | 分别负责版本/界面识别、资源/可行性读取、单个临时候选发布与晋级来源验证。 |
| `include/awakening/{cli,game,plan,plugin,rng}/` | 本插件内部接口。根 `include/mhw_rng_api.h` 是同步的官方宿主 SDK，不手改。 |
| `tests/` | 实际 DLL 的模拟宿主、原版机器码对照、可选自有原表输入、与独立 BFS 预言机。 |

### 验证依据（15.23）

原版 `0x14052BE90` 依次运行 BB40 创建来源、B660 生成普通项、B8C0 最后晋级，再交给 D800 显示。B660 的拒绝重试本来就可能推进装备种子，本插件不拦它。唯一使用的 MIRA 槽是最后 B8C0 内私有 draw 的返回 RVA `0x52B92E`；不变更原始 RNG 的四个字或返回值。

* 原版 `0x14052B2F0` 返回 true 表示拒绝。普通候选保留前两项并按 prefix=2 校验，升级候选用影子 UI 验证剩余前缀。普通表有合法的 -1 权值，按原指令倒序、32 位无符号累计检查所有 100 桶，绝不归一化。
* 菜单三项在 `ui+0x334A`。普通只写第三个短字；特殊晋级只发布第一项与这项的来源/标记（`+0x336C/+0x3370`）。后三个是分开的字段，在同步 UI 回调内先核对旧值再发布，并非硬件多字原子操作。不写装备记录。
* `0x14052D800`、`0x14052B210`、`0x14052CBD0` 读取同一已生成数组。原确认 `0x140526CE0`／`0x1405276A0` 根据玩家选择调用 `0x140B1C860` 装备到指定槽、`0x140B1C480` 正常推进种子，`0x140B1C630` 清除已用潜力。另一个已装 VI 可能触发原版额外降级写入，所以本模型主动排除它。

## 从独立仓库编译 / Standalone build

Open an **x64 Native Tools Command Prompt for VS 2022** with the MSVC C++ toolchain and Windows SDK. Run the following in the repository root. The vendored MIRA SDK header is sufficient for compilation; no game files, parent workspace or MIRA checkout are needed.

```bat
build_standalone.bat
build_standalone.bat --test
```

The first command builds `build\standalone\rng_awakening.dll`. The second rebuilds it and runs the standalone planner tests. If `MHW_TEXT_BIN` points to a trusted, locally obtained 15.23 executable code section, it runs the full offline fixture, including the planner, instead. The fixture **executes** that code in its own process. Never use an untrusted file. Neither command installs anything.

独立仓库在 VS 2022 的 **x64 Native Tools 命令提示符** 下编译，需 MSVC C++ 工具链和 Windows SDK。项目已附 MIRA SDK 头文件，编译不依赖游戏文件或上级工作区。插件和测试程序均输出至 `build/standalone/`，不会覆盖原工作区的发布文件。运行插件时需要 [Stracker's Loader](https://www.nexusmods.com/monsterhunterworld/mods/1982) 和 [MIRA](https://www.nexusmods.com/monsterhunterworld/mods/8997?tab=files)。手动安装时，将编译出的 DLL 放入游戏目录的 `nativePC\plugins\mhw_rng\`。建议单人使用并事先备份存档。

* `build_standalone.bat --test` 默认运行无需游戏数据的规划器测试。若设置了 `MHW_TEXT_BIN`，则运行包含规划器、DLL 命令和生成流程的完整离线夹具。它会在测试进程中执行该文件中的原版指令，只能使用自己从可信的 15.23 本地副本取得的 `.text` 段（48,304,640 字节）。本仓库不提供游戏数据。
* 随附的 `include/mhw_rng_api.h` 许可见 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。该声明仅适用于此头文件。

## 完整工作区编译与可选验证

`build.bat` 和 `sync_sdk.bat` 供原多项目工作区使用，依赖相邻的 MIRA SDK 和上级工作区的构建工具、`tools/build_manifests/mhw_rng_awakening.json`。单独克隆本仓库请用上面的独立脚本。完整工作区可执行 `build.bat --test` 跑离线宿主和规划器，指令镜像默认位于工作区的 `mhw_semantic/index_final/text_1523.bin`。测试不会启动游戏、连接服务器或打开玩家存档。

可选的真实资源验收脚本仅适用完整工作区；它需要 Python、由 `build.bat --test` 编译的 `build/test_awakening.exe`、工作区额外提供的 `mhw_chunk` 读取模块及其依赖，以及本机正版游戏。该脚本不使用独立构建目录中的夹具。请预先把 `MHW_DIR` 设为本机游戏根目录：

```powershell
python -B tests/run_owned_tables.py (Join-Path $env:MHW_DIR 'chunk')
```

该命令只从 chunk 在内存中读原能力表及普通/晋级权重，不临时导出或打包资产。本版离线验证结果如下：

* 原版代码 + 合成小表：192 组 A/B 中 152 次定向、40 次自然出货；320 组强制重试中 37 组确实推进了持久种子；160 组 VI 晋级中 103 次定向、57 次原生。两侧使用相同起点和同一份原代码，比较最终其他两项、局部随机状态及相同点击后的存档种子。合计 8,056 条夹具断言通过。
* 本机原版 184 项能力、两套各 60 行权重 + 模拟大剑：128 组 A/B 分别验证 ID 5、45、6、117 均能主动提供且其余两个最终候选不变。另一条完整模拟轨迹，已有攻击 V，目标 6/5/45，三次原版确认按 **45 → 6 → 5** 装上，装备字实读达标。同一夹具还逐条验证 30 个套装词条的中英文短名、列表和规划输入，合计 1,831 条断言。不是对所有武器和所有状态的穷举。
* 独立规划器通过 6 组专项与 1,280 个 BFS 比对。界面刷新不累计、玩家选别的会重算、换同型号不同装备记录会停以及 off 竞态另有宿主回归。
* 测的是真实发布 DLL、原版生成/拒绝/最后晋级、装备/推进/局部 RNG 重置叶；宿主、UI 内存与装备记录是隔离进程构造的。没有启动真实游戏、显示完整渲染 UI、驱动整个收费/确认界面或修改真实存档。首次实机需在铁匠铺核对显示、点击后装备、材料正常扣除。

