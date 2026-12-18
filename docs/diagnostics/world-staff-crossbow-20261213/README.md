# 法杖选片与 Scrap 崩溃隔离

## 法杖

v217 世界侧报告记录右手法杖进入魔法域，装备 0→11→2、卸装 13→0。v219 将杖从普通武器分离，v221 提前写入手型。后续发现过渡期间活动子节点可能是混合过渡，不能只比较状态生成器指针。

| 文件 | 版本 | sha256 | 结论 |
| --- | --- | --- | --- |
| [CharacterPanel-v230-selected-branch-20261213-2239.log](CharacterPanel-v230-selected-branch-20261213-2239.log) | v230 | `3663d206…a18f` | 14 请求（7 `Magic_Equip`、6 `Unequip`、1 `MagicForceEquipRight`）全失败；行里没有片段的链，无法判定是哪一项拒绝 |
| [CharacterPanel-v231-selected-path-20261213-2355.log](CharacterPanel-v231-selected-path-20261213-2355.log) | v231 | `1b240869…f06` | 7 请求（4 `Magic_Equip`、3 `Unequip`）全失败；23 行 `not-selected` 全部 `active=1`、`parents=1`、`blocked-by='Default_Behavior'` |
| [v232 日志](CharacterPanel-v232-transition-edge-20261214-0023.log) | v232 | 见[日志索引](../log-index.tsv) | 匹配真实目标过渡、选最浅合法链，3 次 StaffRight_Equip 和 2 次 MRh_and_MLh_Unequip 命中。三步内 held 不能证明完整退出 |

## v232 稳定性

[CrashLogger](crash-2026-12-14-00-23-29-v232.log) 中的事故与同次选片分别判断。

| 项 | 读数 |
| --- | --- |
| 异常 | `EXCEPTION_ACCESS_VIOLATION`，读 `0x0`（`rbx=0`，`mov rbp,[rbx]`） |
| 故障地址 | `SkyrimSE.exe+02F77A6` = `REL::ID(20122)+0x76`（PDB 里该函数只有匿名名 `TESObjectREFR::sub`，CrashLogger 按地址拼成 `sub_2F77A6`；`SkyrimSE.pdb` 随 CrashLogger 附带，符号可直接核对） |
| 线程 | 25220，`BSJobs::JobThread`（作业线程，非主线程/渲染线程） |
| 调用链 | `TESObjectREFR::sub_2F7730` ← `RunOneActorAnimationUpdateJob+0x6e`（41453）← `FUN_140cf7af0` ← `FUN_140cf76b0` ← `FUN_140cf77b0` ← `Job_Actor_animation` ← `FUN_140cf6150` ← `StartAddress_0` ← KERNEL32/ntdll |
| 对象 | `RSP+68` = `Character*` "Scrap" `[FF00715A]`（`HLIORemi.esp`），父 cell `Folgunthur01`（`0x00015280`） |
| 面板帧 | **无**。整条栈上没有 `CharacterPanel.dll` |
| 进程运行时长 | 1:41（本会话），崩溃于面板关闭（00:23:26.690）后约 2.5 秒（00:23:29） |

### 优先检验新增探针是否引入崩溃

**待验证假设 H1**　启用 `ClipActivateWatch`、`WorldEquipProbe` 中的一项或两项，会使关面板后同签名崩溃更易发生。两者都能观察玩家以外的行为图。记录器只做观察也可能改变线程时序或竞争共享内存。先隔离探针，再判断投影和第三方插件的影响。

- [v232 启动日志](CharacterPanel-v232-transition-edge-20261214-0023.log#L40)确认两项均开启。00:23:26.697 关面板触发 6000 ms 窗口，最后一条采样在 2519 ms，未见该窗口的关闭摘要。[崩溃日志](crash-2026-12-14-00-23-29-v232.log#L52)显示引擎作业线程在更新角色动画。栈上没有面板帧、对象为 Scrap，只限制当时的直接调用链，无法排除之前或其他线程上的影响。
- 此前记录的 12-13 02:08:18 事故同为 Scrap、Folgunthur、`RunOneActorAnimationUpdateJob`、同一函数内的 `+02F77A9`，早于 v232 选片改动。该次原始日志及同进程构建身份未随本目录归档，不能仅由 DLL 版本号或相邻会话确定其精确构建和开关。12-13 00:47 在片段记录器内的 `c0000374` 堆损坏另计，v217 为片段容器加了锁。
- [事件记录器](../../../src/animation/behavior_graph/world_equip_probe.cpp#L438)的 `armed/count/rows` 由全局派发回调及开窗、关窗代码共享，未见同步保护。若调用重叠，存在竞争风险。尚未证明这次事故发生过并发写入或越界。
- [片段采样](../../../src/animation/behavior_graph/world_equip_probe.cpp#L593)每帧读取[整份快照](../../../src/animation/oar/clip_activate.cpp#L470)，只跳过开窗前的序号。关面板后的 828 条 `channel=clips t=` 记录仅有 8 种 `(ring-index, graph, name, clip)` 组合，另有 95 条 `status=truncated`。重复打印会增加负载、遮住后续事件。行数不能当作激活次数，截断也不能证明内存损坏。

<a id="probe-isolation"></a>

## 上机测试条例（新增探针与崩溃隔离）

每次加入或扩大探针后，若出现新的崩溃，先保留故障进程的日志、INI 和构建身份。把新增记录路径列为待检验因素。功能验收与稳定性分开记账，探针开启时的功能通过不能替代关闭探针的稳定性回归。

**固定条件**　沿用同一份 v232 DLL、同一存档、模组顺序、Scrap 在场的 Folgunthur 场景，保持 `PanelAnimationMode=equipment`、`PanelClipProjectionShell=separate`、`PanelClipProjectionModeGate=looping` 和 `DetailedAnimationTrace=true`。每次完全退出并重启游戏，按启动日志核对 `SCENEGRAPH BUILD`、三个开关和安装结果。仓库默认 INI 关闭投影，不可直接代替本次配置。

**复现步骤**　左手保留法术，右手从剑换至法杖，卸下、装回、再卸下、再装回。每步等面板回到待机。最后持杖关面板，立即转身、后退并走动至少 10 秒，覆盖原 6 秒窗口。每轮重新从相同存档起步，不覆盖原档。不要把弩用例混入本轮。

| 组别 | PanelClipProjection | ClipActivateWatch | WorldEquipProbe | 目的 |
| --- | --- | --- | --- | --- |
| A 首测 | true | false | false | 保留投影，关闭两项记录。用本轮启动日志确认 |
| B | true | true | false | 对比 A，单独观察全局片段记录 |
| C | true | false | true | 对比 A，观察世界采样和派发事件记录，片段记录关闭 |
| D | true | true | true | 原事故配置，检查两项同时运行时的影响 |
| E | false | false | false | 若 A 复现，对比 A 隔离投影及其钩子 |
| F | 插件禁用 | — | — | 若 E 仍复现，用原生背包完成相同换装，记录没有面板预览这一差异 |

[安装顺序](../../../src/main.cpp#L52)决定 A 和 C 仍有投影用的 Activate 钩子。`ClipActivateWatch=false` 只停止常规激活后的 [record](../../../src/animation/oar/clip_activate.cpp#L306)。C 可能报告钩子已安装，不能据此认为有片段记录。A 和 B 应有 `WORLD EQUIP probe=off`，C 和 D 需确认 `event-channel=dispatch-58377`。F 通过模块清单确认 DLL 未加载。

**执行与判读**

1. 先跑 A。计划每个启用的组做 3 次独立冷启动，记实测分母。若某组崩溃，立即保存该轮日志并暂停该组，避免启动覆盖现场。原 D 会话单列为历史样本。配置不符、场景缺失或观察未完成且无崩溃的轮次标为无效。
2. 若 A 未复现，只报“本组 0/N”。有必要且能安全复测时，再做 B、C，最后视需要做 D，每次与 A 比较。只在 B 或 C 复现时优先审查对应路径，仅 D 复现时检查组合时序。修复或更换 DLL 后另建批次，重新跑 A。日常回归结束恢复 A，勿常开全局探针。
3. 若 A 同签名复现，说明关闭两项记录仍可触发，按 E、F 继续隔离。若 F 仍复现，再逐个隔离第三方因素。任一组单次成败都不能独立归因或排除整个插件。
4. 同签名要求同一运行时、同一动画作业调用链、同一函数内 `+02F77A6` 或 `+02F77A9`，并核对 Scrap 身份和场景。其他崩溃单独记录。保留每轮构建标识、开关实值、组号、关面板与故障时间、窗口状态、观察秒数、结果及对应 CharacterPanel 和 CrashLogger 日志。无转储时将内存损坏来源保留为未知。

- **崩溃现场约束**：`CrashLogger.ini` 里 `Crash Log Write Minidump = false`，本次事故无转储可做对象级取证；若下一步仍需内存证据，开启该项后复现一次（转储 500 MB–2 GB，需用户同意）。

<a id="crossbow-playback"></a>
<a id="crossbow-draw"></a>
<a id="private-clip-clock"></a>

## 弩的结论已更新

v217 的同名片段证据只确认资源名。状态进入包含 BeginWeaponSheathe 与 bowReset，片段内 weaponSheathe 位于绝对时间 0.533 秒，Unequip_Out 在 0。v233b 的换手混合已由 v235 取消。[v235 判读](../world-crossbow-v235-20261217/README.md)保留反向时钟和模型证据。原有 F7 操作见[世界参考步骤](../game-tests-20261214/CHECKLIST.md#L29)。
