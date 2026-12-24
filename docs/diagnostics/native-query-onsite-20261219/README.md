# 原生动画查询 · M2/M3 上机运行记录（2026-12-19）

补测时间：2026-12-19 21:57–22:04；构建 `v239-left-spell-arm-layer-20261219-13f5832b3b+dirty-cl94faaed0c6-20261219T064408Z`（日志 L51）。日志 [CharacterPanel-M2M3-run-20261219.log](CharacterPanel-M2M3-run-20261219.log)（6,950 行，1,889,005 B，sha256 `81ce051d850458742c878dcf169a07a41452dfbb1046a1b1822364e20f171fd6`）；实读 INI 备份 [CharacterPanel.instr.ini](CharacterPanel.instr.ini)（sha256 `b45b77ee…`，`DetailedAnimationTrace=true`、`PanelClipProjection=true`、`IndependentGraph=off`、`SourceTimeline=off`、`WorldEquipProbe=false`、`ClipActivateWatch=false`、`DisplayShadow=false`）。

**范围说明**：用户说 M2/M3 已采集。本日志为**面板侧**运行（`SourceTimeline=off`，无 `SOURCE TIMELINE`/`graph-census`/`window-closed`），**世界侧 W0/W1/W2 参照未采集**；`CharacterManager equipment` 行只显示世界侧换装发生过，但没有世界图时间线/姿态采样。以下为面板侧结果。

**最新一轮（2026-12-21）**：阶段 3A 第二轮上机已采集，结果见 **§16**（150 条 `ANIMATION NATIVE RESOURCE`：148 条 `queried=false`、2 条 `ShdEquip` `queried=true count=1`；`phase=diag` 150/150 `map-hit=true`；`phase=project-dump` 仅首 10 条；3 组合 507 次合成手型矩阵 0 命中，当时判断指向 32633 参数 filter 未含第三参数 `iWantMountedWeaponAnims:0..0`，现仅为待验证假设）。**更新状态（2026-12-23）**：后续 v241 分组复测见 [v241 归档](../native-query-onsite-v241-20261223/README.md)（仅 C 组日志留存，`phase=result` 8/8 `queried=false count=0`；A/B/D 日志已被覆盖，不能据此推断业务结果）；当前优先按 [WinDbg 指令采集](../../testing.md#windbg)获取运行时反汇编，再决定是否重采 D 组。

## 1. 运行概览

- 0 条 `[E]`；`[W]`：Studio lights 提示（L65–66）、DAC 预览规则 `unsupported`（L73–86，既有）、`SCOPY PARK diagnostic-threshold=12`（L5545）。
- 面板开/关 5 次：开 rev1 22:00:01 → 关 22:00:06；开 rev3 22:02:49 → 关 22:03:01；开 rev5 22:03:06 → 关 22:03:12；开 rev7 22:03:28 → 关 22:03:31；开 rev9 22:03:53 → 关 22:04:01。
- 请求 1–17：req1 剑+法术待机；req2 左法术待机（右手空）；req3/5 装剑；req4/6 卸剑；req7 空手待机；req8 装剑；req9 卸剑；req10 空手；req11 装弩；req12 弩待机；req13/14 卸弩+refresh；req15 再装弩；req16/17 再卸弩+refresh。

## 2. M2（左手同一法术 00043324，右手剑 560c2a4c：空 → 剑 → 空 → 剑 → 空）

| 段 | 请求/行号 | 结果 |
| --- | --- | --- |
| 剑+法术待机 | req1 QUERY L260 / TORCH L321 / HANDOFF L322 / PANEL L323 | `target=1h`、`bases=1hm_idle.hkx`、`accepted=weapon-idle index=9039 (Smooth Moveset 1hm Non-Combat idle Loop\1hm_idle.hkx)`；TORCH `outcome=composed body=…1hm_idle.hkx arm=…Loop2\mlh_Idle.hkx index=9034 mask=left-arm` |
| 左法术待机（右手空） | req2 L531 / L569–570 | `target=magic`、`bases=MLh_Idle\|MRh_Idle`，accepted `index=8974`（DAC `16031909\mlh_idle.HKX`，`reversed=false`） |
| 空手→剑（装） | req3 L640 / L671–672 / L934–936；req5 L1437 / L1469 / L1732–1734 | `transition=equip form=1h`，QUERY `target=1h bases=1HM_Equip.hkx`，HANDOFF `index=8931 1hm_equip.hkx source=weaponDraw 0.5s reversed=false`；随后 boundary `weapon-idle` 选中 `11611`/`1hm_idle.hkx`，TORCH `composed arm=…1hm Non-Combat idle Start\mlh_Idle.hkx index=11611` |
| 剑→空手（卸） | req4 L1085 / L1126–1127 / L1311 / L1325 / L1370–1371；req6 L1880 / L1921–1922 / L2106 / L2120 / L2165–2166 | QUERY `pending-action=unequip target=magic bases=1HM_Unequip.hkx source-hands=(00000000,00043324) hand-override=true override-hands=(560c2a4c,00043324) IsUnequipping=1`；HANDOFF `index=9515 Smooth Moveset 1hm\1hm Equip Base\1hm_unequip.hkx score=weaponSheathe 0.9333s reversed=false`；`IED PLACEMENT source=historical`、`cleared=unequip-complete`；boundary `weapon-idle target=magic` 选中 `8974 mlh_idle.HKX`（`handoff-seconds=1.2832 duration=2.5665`） |

**M2 面板侧结论**：两次卸剑均输出“收右手剑（`1HM_Unequip.hkx`→OAR `1hm_unequip.hkx`，`weaponSheathe`）→ 目标待机（`MLh_Idle.hkx`→DAC `16031909\mlh_idle.HKX`）”；**无左手法术 Equip**（全文 0 次 `mlh_equip`/`MLh_Equip`，`magic-equip-machine found=0`）；`IsEquipping=0` 全程；`IsUnequipping=1` 仅卸装查询。**注意**：`target=magic` 待机的 PANEL 行 `logical=…16031909\mlh_idle.HKX` 而 `bound=…16031909\1hm_idle.hkx`（L570/L1371/L2166），且剑+法术状态的左臂层来自 `Smooth Moveset - 1hm\…\mlh_Idle.hkx` 而非 DAC 的 `16031909\mlh_idle.HKX`——两者是否一致需与 W2 对照（本次未采）。SCOPY `WEAPON state=retained→hidden` 在卸剑正确发生（L1117/1138、L1912/1933、L2846/2867）。

## 3. M3（空手→弩 02000801→空手；含中途关/重开）

| 段 | 请求/行号 | 结果 |
| --- | --- | --- |
| 空手待机 | req7 L2344 / L2362–2363；req10 L3245 | `target=none`、`bases=H2H_Idle\|MT_Idle`，accepted `index=9457 h2h_idle.hkx` |
| 装弩（第一次） | req11 L3335 / L3352–3353 / L3724 | `transition=equip form=crossbow`，QUERY `target=crossbow bases=DLC01\CrossBow_Equip.hkx source-hands=(02000801,02000801)`，accepted `index=10687 Gunslicer OAR\Crossbow\dlc01\crossbow_equip.hkx`；playback `speed=1.0 flags=0 trend=increasing`；HANDOFF `source=weaponDraw 0.5333s reversed=false`；MOUNT-SWITCH `WEAPON→WeaponBow sheathed=true` |
| 弩待机 | req12 L4224 / L4240–4241 | `bases=DLC01\CrossBow_IdleHeld.hkx\|Bow_IdleHeld.hkx`，accepted `index=10691 crossbow_idleheld.hkx`（`handoff-seconds=4.25 duration=8.5 reversed=false`） |
| 卸弩（第一次） | req13 L4541 / L4525–4529 / L4559–4560 / L4637–4641；req14 L5071 / L5089–5090 | `transition=unequip form=crossbow`，QUERY `pending-action=unequip target=none bases=DLC01\CrossBow_Equip.hkx source-hands=(00000000,00000000) hand-override=true override-hands=(02000801,02000801) IsUnequipping=1`；**playback `flags=16 speed=-1.0 local=0 trend=decreasing`**（frame 4525–4528），`HANDOFF reversed=true source=weaponSheathe 0.9333s`；`refresh` req14 `accepted-same-asset`；`IED cleared=unequip-complete`（L5056）；boundary `weapon-idle target=none` 选中 `9457 h2h_idle.hkx`；`SCOPY WEAPON state=retained→hidden`（L4549/4650） |
| 再装弩 | req15 L5156 / L5173–5174 / L5546 / L5869 | 同 req11；第二次 mount `WEAPON→WeaponBow sheathed=true`（L5546）与 `WeaponBow→WEAPON sheathed=false`（L5869） |
| 再卸弩 | req16 L6397 / L6381–6385 / L6415–6416 / L6493–6497 / L6910–6912 / L6946–6947 | 同 req13：`speed=-1.0`、`reversed=true`、`IED cleared=unequip-complete`、boundary `h2h_idle.hkx` |

**M3 结论**：弩卸装方向正确（`speed=-1`、`trend=decreasing`、`reversed=true`），`weaponSheathe` 注解在 0.933s、`BeginWeaponSheathe` 在 1.467s，交接在 `handoff-seconds=0.9333`；装弩 `speed=1`/`reversed=false`、挂点 `WEAPON→WeaponBow→WEAPON` 无 `SHIELD`。弩片段映射 `identity-clamped-overflow`（`hkx-tracks=156 skeleton-bones=116 applied-tracks=116`），与既有 v235 认识一致。

## 4. 与 v239 已知问题的对照（只记录）

- 左臂层：3 条 `ANIMATION TORCH outcome=composed mask=left-arm`（L321 req1、L934 req3、L1732 req5），全部来自 `Smooth Moveset - 1hm\…\mlh_Idle.hkx`（`index=9034/11611`）；无 `body-only`/`arm-base-unavailable`。M2 左手法术待机（target=magic）期间**无** `ANIMATION TORCH`（左手法术层只在 kOneHanded 剑待机时合成；纯法术待机由 `MLh_Idle` 完整片段承担，符合 v239 设计）。
- `target=magic` 待机 PANEL 行 `logical=mlh_idle.HKX` 但 `bound=1hm_idle.hkx`（L570 等）：**这是 v239 后仍待查的既有绑定差异**（DAC 绑定路径 vs 面板逻辑名），需与 W2 世界侧左手法术稳定待机对照才能判定。
- 正文无 `Staff`/`staff`（右手杖+左装备场景本次未测）；`unequip-route-unavailable`/`unavailable`/`declined` 均 0 次；OAR `rejected` 425 次为既有候选评估拒绝（`rejected-candidate=…`）。

## 5. 缺项（未采集）

- **W0/W1/W2 世界侧参照**：日志无 `SourceTimeline`（`SOURCE TIMELINE`/`graph-census`/`window-closed` 0 次），世界侧主动收鞘/拔出、稳定待机姿态与图事件/时钟采样未记录。需要按 [ONSITE-capture-list.md](../native-query-stage1-20261219/ONSITE-capture-list.md) 用 `SourceTimeline=on` + `SourceTimelineGraph=<角色项目名>`（先 F7 读 census）重采 W1、W2，并录 W0。
- **2a–2d 指定上下文实验**：只记录探针已落地为源码构建（`NativeQueryProbe`，`src/animation/native_query_probe.cpp/.h`，见 §7）；当前部署的 v239 DLL（`12bd27be…`）尚未包含该开关，需部署新构建后采集。

## 6. 归档

- 日志：`CharacterPanel-M2M3-run-20261219.log`（sha256 `81ce051d…171fd6`）
- INI：`CharacterPanel.instr.ini`（sha256 `b45b77ee…21aa964`）
- 原始日志位置：`Documents/My Games/Skyrim Special Edition/SKSE/CharacterPanel.log`

## 7. 阶段 2 只记录探针（`NativeQueryProbe`，已部署并上机两轮：§10 首跑、§11 持出+世界时间线；阶段 3A 第一轮已采集：§13，补采：§14；阶段 3A 第二轮诊断+dump+手型矩阵探针已上机：§16）

- 开关：`[Experiment] NativeQueryProbe=false`（`src/animation/settings.cpp`，启动日志 `EXPERIMENT setting NativeQueryProbe=...`）。默认关；改后需重启游戏。
- 调用：仅 `43645`（`REL::ID(43645)`，`(TESObjectREFR*, int32_t*, BSFixedString*)`），从 `AnimationController::State::queue` 的 `ANIMATION QUERY` 处调用；不调用 `43625/13106/63468/41557/58377`，不写玩家变量/图，不派发事件，不推进图。默认对象按请求意图选择：`equip`→81、`unequip`→68、其它→67；`82`/`366` 不查询。
- 日志行（`ANIMATION NATIVE QUERY`，`phase=`）：
  - `phase=gate admitted=false reason=...`（运行时/来源/默认对象门禁拒绝）
  - `phase=default-object`：`dobj`、`object` FormID、`object-editor`、`action-index`、`resolved`、`event`、`action`、`panel-hands`、`previous-hands`、`source-drawn`、`projected-drawn`、`hand-override`
  - `phase=result outcome=unresolved`：43645 返回 false（out 字符串被丢弃，不当作事件名）
  - `phase=condition-sources`：`597-left/right`、`101-weapon-state`、`101-drawn`、`real-drawn`、`675=[...]`、`664-highprocess=unread`、`panel-old-left/right`
  - `phase=virtual-context`：`virtual-old-right/left`、`virtual-drawn`、`empty-vs-unknown`、`old-right-absent/eq-own/eq-0`
- 约束：43645 没有虚拟参数，所以 2a/2b 的“虚拟旧手型/虚拟持出”只在面板侧按 `native_query_policy.h` 求值并记录，日志中与引擎真实读值（597/101/675）分列；不得把虚拟值当作引擎已消费。
- 离线测试：`tests/native_query_probe_test.cpp`（5 约束用例，`build
un_native_query_probe_test.bat`）；既有 `native_query_policy_test` 10/10、`animation_controller_test` 13/13、`animation_repair_test` 4/4 仍通过。
- 阶段 3A 资源查询探针（`NativeQueryResourceProbe`，§12）：第一轮已采集（2026-12-20，§13）——19 条 `phase=result` 全部 `queried=false count=0`，0 条 `phase=gate`/exception；补采（§14）——182 条 `phase=result` 中 179 条 `queried=false count=0`、**3 条 `queried=true count=1`（均为 dobj=81 的 `ShdEquip`/`torchEquip`）**，0 条 `phase=gate`/exception；43625 key 路径对 dobj=81 已命中，对 dobj=67/68 仍未命中。**阶段 3A 第二轮（2026-12-20，commit `081b583`）**新增只读诊断 `phase=diag`、项目记录表 `phase=project-dump` 与合成手型矩阵 `phase=matrix*`（开关 `NativeQueryMatrixProbe=false` 默认关），已于 2026-12-21 上机（§16）：148/150 `queried=false`、2/150 `ShdEquip` 命中；`phase=diag` 150/150 `map-hit=true`，`phase=project-dump` 仅首 10 条（`truncated=true`），507 次矩阵 0 命中；根因指向 32633 参数 filter 缺少 `iWantMountedWeaponAnims`。

## 8. M2 世界侧参照运行（2026-12-19 23:13–23:16，v239 + SourceTimeline=on）

日志 [CharacterPanel-M2-world-run-20261219.log](CharacterPanel-M2-world-run-20261219.log)（3,013 行，511,183 B，sha256 `479210cb5bf37c4c7f5b64c50a6e7c227016f625c127760fcceaa38846fff122`）；INI 备份 [CharacterPanel.m2-world.ini](CharacterPanel.m2-world.ini)（sha256 `790b9d85…e002d664`，`SourceTimeline=on`、`SourceTimelineGraph=DefaultFemale`、`SourcePoseCapture=true`、`NativeQueryProbe` 不在该 v239 INI）。0 条 `[E]`，15 条 `[W]`（2 条 Studio lights 既有、13 条 DAC preview 规则既有）。

- 两个 F7 窗口都以 `selector='DefaultFemale' origin=selector chosen=0` 打开：窗口 1 L76–L1302（8 快照/106 时钟/156 行）；窗口 2 L1793–L3013（8 快照/101 时钟/149 行）；无 `window-aborted`/`source-lost`，无快照/时钟/行丢弃。
- `SourceNodeTrace=false`：本次只有 `activeNodes count` 变化行，没有 `node-delta` 的活动节点名；`SourceTransientWatch=false`：变量按 settle-3 记录。

### 8.1 第一窗口（世界侧，无面板）：W0/W1/W2

| 段 | 时间（行号） | 世界图实际片段/变量 |
| --- | --- | --- |
| 初始待机 | 23:14:25–28（L79–L104） | `MT_Idle.HKX`（SDB SVFI 替换）连续时钟；`bIsInMT=1` |
| **W1 主动拔出（拔剑）** | 23:14:28.044–29.314（L105–L379） | `IsEquipping 0->1`、`currentDefaultState 0->10`、`bIsInMT 1->0`、`iMagicEquipped/iRightHandEquipped/iLeftHandEquipped 0->1/1/9`（L234–236）；`1HM_Equip.hkx` 正向 `speed=1.0`（00.091→1.067，L224/L373），随后 `MLh_Idle.hkx`+`1HM_Idle.hkx`+`SCAR_1hmReadyDummy.hkx` 同相待机（L370–372；`1HM_Equip` 留在栈内至 1.0667）；`iState 0->9`、`currentDefaultState 10->1`（L251–252），`IsEquipping 1->0`（L379） |
| **W1 主动收鞘（收剑）** | 23:14:32.345–33.808（L405–L681） | `IsUnequipping 0->1`、`currentDefaultState 1->12`（L405–406）；`1HM_Unequip.hkx` 正向 `speed=1.0`（0.097→1.358，L526/L677），随后 `MT_Idle.HKX` 接回（L676/L684）；`iState 9->0`、`currentDefaultState 12->0`（L535/L555）；`iMagicEquipped/Hand* 1/1/9 -> 0/0/0`（L545–547）；`IsUnequipping 1->0`（L681） |
| 再拔出/再收鞘 | 23:14:34.885–36.175 / 23:14:43.365–44.818（L692–968 / L1020–L1296） | 与上两次同形：`1HM_Equip`→三待机；`1HM_Unequip`→`MT_Idle` |
| **W2 目标待机（右空+左法术）** | 23:14:43.383 之后（L1142–L1292） | 收剑后世界图停在 `MT_Idle.HKX`（+ `MLh_Idle.hkx`/`1HM_Idle.hkx`/`SCAR` 在收鞘中栈内）；收鞘完成后到窗口结束只有 `MT_Idle.HKX`（L1291–1292 快照仍并存 `1HM_Unequip@1.343`）；**未出现单独的 `MLh_Equip`/`H2H_Equip` 法术 Equip**（全文 0 次 `MLh_Equip`）；左手法术的 `MLh_Idle.hkx` 与 `1HM_Idle.hkx` 在收鞘后仍同时激活（L1143–1144） |

### 8.2 窗口之间：面板开/关（P，两次）

- 开包 1（L1318，23:15:47.669）：`hands=(560c2a4c,00043324)`、`ANIMATION QUERY request=1 target=1h bases='1hm_idle.hkx'`，接受 `index=9035`（Smooth Moveset 1hm idle）+ 左臂层 `ANIMATION TORCH composed body=…1hm_idle.hkx arm=…Loop2\mlh_Idle.hkx index=9036`；关包 23:15:51.503。
- 关包后世界侧直接卸剑（23:15:57.400 `CharacterManager equipment revision=1/2 equipped=false`）：**没有 `SOURCE TIMELINE` 覆盖此段**（窗口已关），因此 W0 的该段只有换装事件行、无世界图片段/时钟采样（缺 `pose-snapshot`/`clock-sample`）。
- 开包 2（L1564，23:16:02.360）：`hands=(00000000,00043324)`、`ANIMATION QUERY request=2 target=magic bases='MLh_Idle|MRh_Idle'`，接受 `index=9069`（DAC `16031909\mlh_idle.HKX`），bound 仍报 `16031909\1hm_idle.hkx`；`SCOPY WEAPON state=hidden`（L1571）；`ANIMATION DECISION waiting-goal` 后 handoff；关包 23:16:03.540。
- 关包后世界侧直接装剑（23:16:05.514 `revision=3/4 equipped=true`）、再卸剑（23:16:09.038 `revision=5/6 equipped=false`）：同样落在窗口外，无世界图采样。

### 8.3 第二窗口（世界侧）：真实换装操作实际走了 H2H 片段

进入窗口时 `MT_Idle.HKX` 连续（L1797–1805），`CharacterManager equipment` 在 23:16:29.683（L2667）装剑、23:16:35.045（L2845）卸剑。世界图在该窗口的实际序列：

| 时间（行号） | 操作/变量 | 片段栈（pose-snapshot clip） |
| --- | --- | --- |
| 23:16:19.489（L1808–1811） | `IsEquipping 0->1`、`currentDefaultState 0->10`、`iMagicEquipped 0->1`、`iLeftHandEquipped 0->9`（无 `iRightHandEquipped`） | `H2H_Equip.hkx`（0.091→0.833 **H2H_Equip 正向**，L1929/L2069）→ `MLh_Idle.hkx`+`1HM_Idle.hkx`+`SCAR_1hmReadyDummy.hkx`（L2066–2069） |
| 23:16:25.089（L2107–2111） | `IsUnequipping 0->1`、`currentDefaultState 1->12`、`iMagicEquipped 1->0`、`iLeftHandEquipped 9->0` | `H2H_Unequip.hkx`（0.105→1.267，L2230/L2373）→ `MT_Idle.HKX`（L2372） |
| 23:16:27.267（L2388–2391） | `IsEquipping 0->1`、`currentDefaultState 0->10`、`iMagicEquipped 0->1`、`iLeftHandEquipped 0->9` | `H2H_Equip.hkx`（0.090→0.833，L2509/L2650）→ 三待机（L2647–2650） |
| 23:16:29.752（L2669） | `iRightHandType 0->1`；23:16:29.683 equipment rev7/8 `equipped=true` | 仍 `MLh_Idle`+`1HM_Idle`+`SCAR`（L2664–2669 前后相同） |
| 23:16:31.832（L2681–2682） | `IsEquipping 0->1`、`currentDefaultState 1->10`；23:16:32.352 `iRightHandEquipped 0->1` | **`1HM_Equip.hkx`**（0.174→1.067，L2684/L2827）→ 三待机（L2824–2827） |
| 23:16:35.111（L2848） | `iRightHandType 1->0`；23:16:35.045 equipment rev9/10 `equipped=false` | 仍三待机（L2843–2848）；23:16:35.645 `IsEquipping 0->1`/`currentDefaultState 1->10`、`iRightHandEquipped 1->0`（L2852/2855）→ **`H2H_Equip.hkx`**（0.059→0.833，L2997）→ 三待机 |

**第二窗口结论**：世界图对“左手法术 + 右手剑/空”的切换，在真实换装操作中多次选到 **`H2H_Equip.hkx`/`H2H_Unequip.hkx`**（而不是 `1HM_Equip`/`1HM_Unequip`），且 `1HM_Equip` 只在 `iRightHandType=1` 之后那次出现；`H2H_Unequip` 仅在 `iMagicEquipped/iLeftHandEquipped` 拉低的那次出现。这与第一窗口“世界主动拔/收 `1HM_Equip/1HM_Unequip`”形成鲜明对照，说明世界的动作选择取决于图变量（`iRightHandType` 等）的写入时刻与真实换装事件序列，而不是仅由“目标装备”决定。

### 8.4 与 v239 面板侧 M2 的对照结论（只记录）

1. **面板侧两次卸剑**输出 `1HM_Unequip.hkx`（OAR `1hm_unequip.hkx`，`weaponSheathe`）+ 目标 `MLh_Idle.hkx`；**世界侧在第二窗口用左手法术 + 右手剑/空的真实换装操作中却看到 `H2H_Unequip.hkx` 与 `H2H_Equip.hkx`**（W2 期世界栈为 `MLh_Idle`+`1HM_Idle`+`SCAR_1hmReadyDummy`）。因此“卸剑是否应播 `1HM_Unequip` vs `H2H_Unequip`”需要按世界侧实际操作序列（而不是面板 OAR 选片）判定；面板的 `target=magic` 待机 `logical=16031909\mlh_idle.HKX`、`bound=16031909\1hm_idle.hkx` 的差异得到 W2 世界侧佐证：世界侧同一状态下确实同时挂着 `MLh_Idle` 与 `1HM_Idle`（`SCAR_1hmReadyDummy` 同在），所以面板“logical mlh / bound 1hm”并非单纯绑定错误，而是多片段栈中的两个资源名。
2. **左臂层**：面板侧剑+法术合成的是 `Smooth Moveset - 1hm\…\Loop2\mlh_Idle.hkx`（OAR）；世界侧右空+左法术栈里是原版 `MLh_Idle.hkx`（与 `1HM_Idle.hkx` 同相）——两者资源名/来源不同（OAR 替换 vs 原版），世界侧并无 `Smooth Moveset mlh_Idle.hkx` 激活；而第一窗口剑+法术（主动拔出后）世界栈也没有 `Smooth Moveset` 的 `mlh_Idle` 记录。但这只说明“面板 OAR 左臂层”与“世界侧原版栈”不同，不直接判定对错（需 OAR 项目/条件对照）。
3. **左手法术 Equip**：两窗口世界侧均**没有** `MLh_Equip`；只有 `H2H_Equip`/`1HM_Equip`，且 `iMagicEquipped` 在 23:14:28.533（第一窗口拔剑时）与 23:16:19.489（第二窗口）随 `IsEquipping` 置 1，但片段仍是 `1HM_Equip`/`H2H_Equip`。面板侧 `M2 无左手法术 Equip` 与世界侧一致。
4. **W0 缺项**：两次关包后的世界直接换装（23:15:57、23:16:05–09）落在两个 F7 窗口之外，没有被 `SourceTimeline` 采到；因此“世界直接卸剑/装剑的片段/时钟”仍缺，需在以后开着窗口时操作，或用 `WorldEquipProbe`（但按协议不与本探针同时开）。
5. **缺 `node-delta` 名字**：本次 `SourceNodeTrace=false`，只能从 `pose-snapshot clip`（最多 8 个快照）看到片段名，无法从 `activeNodes` 增量看到 `1HM_Unequip`/`H2H_Equip` 的完整激活顺序；下次若需节点级证据，需另开 `SourceNodeTrace=true`（注意其有独立 20,000 行预算）。
6. **`iRightHandType`/`bWantMountedWeaponAnims`**：本日志只记录到 `iRightHandType 0->1`（L2669）与 `1->0`（L2848），`bWantMountedWeaponAnims` 未变化（无行）；675 读值的世界侧条件证据仍有限。

## 9. M2 W0 世界直接换装运行（2026-12-19 23:53–23:56，v239 + SourceTimeline=on + SourceNodeTrace=on）

日志 [CharacterPanel-M2-W0-run-20261219.log](CharacterPanel-M2-W0-run-20261219.log)（1,542 行，279,846 B，sha256 `f76c281b72cc8db07b6e841b3a413dadf8bd0e889a5b81f125f399abfb688c6c`）；INI 备份 [CharacterPanel.m2-w0.ini](CharacterPanel.m2-w0.ini)（sha256 `08e1d400…53abcf`，`SourceTimeline=on`、`SourceTimelineGraph=DefaultFemale`、`SourcePoseCapture=true`、`SourceNodeTrace=true`、`SourceTransientWatch=false`）。0 条 `[E]`，15 条 `[W]`（2 条 Studio lights、13 条 DAC preview，均为既有）。

- 一个 F7 窗口：L335–L337 `graph-census ... selector='DefaultFemale' origin=selector chosen=0` → `window-open ... nodes=106 seconds=20 mode=settled`；L1538 `window-closed reason=expired lines=138 snapshots=6 clocks=103 capture-lines=829 snapshot-dropped=0 clock-dropped=0 line-dropped=0`。无 `window-aborted`/`source-lost`。
- 本次 `node-trace=true` 生效：`node-delta kind=added` 196 行 + `kind=summary` 39 行，节点级激活顺序可读（但 `activeNodes` 数量行仍被变量行预算影响：本窗口 `lines=138` 未触顶）。
- 注意：`SourceNodeTrace` 的 `node-delta` 行**不占**变量 800 行预算（本次 `lines=138` 仅为变量/节点计数行），`capture-lines=829` 为快照/时钟合计。

### 9.1 时间线（世界侧，无面板）

| 时间（行号） | 事件/变量 | 片段/节点（快照 + node-delta） |
| --- | --- | --- |
| 23:56:24.356（L337） | 窗口打开，初始状态：`MT_Idle.HKX`（右手已持剑？见下） | — |
| 23:56:25.161（L343–L358） | **世界直接装剑/拔剑**：`IsEquipping 0->1`（L366）、`currentDefaultState 0->10`（L367） | node-delta +`DG_1hmEquip`/`Weap_Equip_MSG`/`Weap_EquipBehavior`/`WeapEquipBehavior`/`WeapEquipRoot`/`WeapEquip.hkb`/`WeapEquipBFR`/`weaponDrawEDM`/`weaponSheatheEDM`/`WeapEquipModifierGenerator`（L343–356）；快照 L486–487：`1HM_Equip.hkx@0.0930 speed=1.0` + `MT_Idle.HKX@12.1604` |
| 23:56:25.716（L499–501） | `iMagicEquipped/iRightHandEquipped/iLeftHandEquipped` 0→1/0→1/0→9；`bIsInMT 1->0`（L492） | `1HM_Equip` 正向推进 |
| 23:56:26.217（L510–L546） | 进入待机 | node-delta +`MLh_Idle`/`MLh_Ready_MSG`/`MagicReady_*`/`1HM_Idle`/`MLh_1HM_Idle_Blend`/`MLh_1HM_IdleMSG`/`SCAR_1HM_Ready_*`；`iState 0->9`（L555）、`currentDefaultState 10->1`（L556）；快照 L674–677：`MLh_Idle.hkx@0.0760`+`1HM_Idle.hkx@0.0760`+`SCAR_1hmReadyDummy.hkx@0.0760`+`1HM_Equip.hkx@1.0667` |
| 23:56:34.763（L758–L776） | **世界直接卸剑/收剑**：`IsUnequipping 0->1`（L780）、`currentDefaultState 1->12`（L781）、`bEquipUnequip 0->1`（L782） | node-delta +`1HM_Unequip`/`1HM_UnequipMSG`/`WeapUnequipTypeBehavior`/`Weap_Unequip_Standing_Behavior`/`1HM_Unequip_ModifierGenerator`/`Weap_UnequipLowerBody`/`Weap_UnequipBlend`/`Weap_Unequip_Behavior`/`weaponDrawEDM`/`weaponSheatheEDM`/`Weap_UnequipModifierGenerator`（L758–L776）；快照 L901–904：`1HM_Unequip.hkx@0.0943 speed=1.0` + 三待机 |
| 23:56:35.678（L921–923） | `iMagicEquipped/iRightHandEquipped/iLeftHandEquipped` 1/1/9→0/0/0；`bAttached 0->1`（L925） | `1HM_Unequip` 正向推进（0.0943→1.3592，L901/L1084） |
| 23:56:36.031（L932–L958） | `currentDefaultState 12->0`（L962）、`bIsInMT 0->1`（L963）、`IsUnequipping 1->0`（L1090） | node-delta +`MT_Idle.HKX`/`MT_Idle_3rdPersonBehavior`/`IdleBehavior.hkb`/`MT_Idle_MSG`/`MT_Default_*`/`MT_Behavior*`/`MT_RootBehavior`/`MT_LeftHandOverride` 等；快照 L1083–1084：`MT_Idle.HKX@0.0745` + `1HM_Unequip.hkx@1.3592` |
| 23:56:37.227（L1101–L1115） | **窗口内第二次世界直接装剑/卸装循环**：`IsEquipping 0->1`（L1124）、`currentDefaultState 0->10`（L1125） | node-delta +`DG_1hmEquip`/`Weap_Equip_MSG`/…/`weaponDrawEDM`/`weaponSheatheEDM`；快照 L1244–1245：`1HM_Equip.hkx@0.0898` + `MT_Idle.HKX` |
| 23:56:37.773（L1258–1260） | `iMagicEquipped/iRightHandEquipped/iLeftHandEquipped` 0/0/0→1/1/9 | `1HM_Equip` 正向推进 |
| 23:56:39.231（L1271–1272） | `CharacterManager equipment revision=1/2 equipped=false`；L1273 `iRightHandType 1->0` | 窗口内**卸剑事件**选到的是 **`H2H_Equip`**（不是 `1HM_Unequip`/`H2H_Unequip`）：L1280–1281 node-delta +`H2H_Equip`/`H2HEquipMSG`；L1462–1465 快照 `MLh_Idle.hkx`+`1HM_Idle.hkx`+`SCAR_1hmReadyDummy.hkx`+`H2H_Equip.hkx@0.8333` |
| 23:56:40.882（L1298–L1336） | 再次进入待机 | node-delta +`MLh_Idle`/`1HM_Idle`/`SCAR` 同一组；`IsEquipping 1->0`（L1471）；L1462–1465 快照即此栈 |
| 23:56:43.011（L1487–1488） | `CharacterManager equipment revision=3/4 equipped=true`；L1489 `iRightHandType 0->1` | node-delta +`1HM_Equip`/`WeapRightReplace_ForceEquipMSG`/`WeapRightReplace_ForceEquipStandingBehavior`/`WeapRightReplace_ForceEquipBehavior`/`WeapEquipRoot`/…/`weaponDrawEDM`/`weaponSheatheEDM`（L1493–1513）；`IsEquipping 0->1`（L1517）、`currentDefaultState 1->10`（L1518）；`currentDefaultState 10->1`（L1538 前） |
| 23:56:44.374（L1538） | 窗口关闭 | `1HM_Equip` 尚在 0.23–0.44 推进中 |
| 23:56:48.515 / 23:56:54.018（L1539–1542） | 窗口**外**再次卸剑（rev5/6 `equipped=false`）与装剑（rev7/8 `equipped=true`） | 无世界图采样 |

### 9.2 W0 结论（世界直接换装）

1. **世界直接装剑/拔剑**（23:56:25、23:56:37、23:56:43）：node-delta 明确选中 **`DG_1hmEquip` → `Weap_Equip_MSG`/`Weap_EquipBehavior` → `WeapEquipRoot`/`WeapEquip.hkb`/`WeapEquipBFR` → `WeapEquipModifierGenerator`**，快照为 `1HM_Equip.hkx` 正向 `speed=1.0`（0.09→1.067）；随后 `MLh_Idle`+`1HM_Idle`+`SCAR_1HM_Ready_Dummy0` 栈。**这一路径与 W1 主动拔出（窗口1：`1HM_Equip.hkx` 同样正向）一致**；差异在 `Weap_Equip_MSG` vs 主动拔出时的节点序列（见 §8 W1，窗口1 未开 node-trace，无法逐节点对照）。
2. **世界直接卸剑/收剑 23:56:34（窗口内）**：node-delta 选中 **`1HM_Unequip`**（+`Weap_Unequip_*`/`weaponSheatheEDM`），快照 `1HM_Unequip.hkx` 正向 0.094→1.359；与 W1 主动收鞘（`1HM_Unequip.hkx`）一致。**但同一窗口内 23:56:39 的 `CharacterManager equipment revision=1/2 equipped=false` 之后，世界图选中的却是 `H2H_Equip` + `H2HEquipMSG`（待机栈仍 `MLh_Idle`+`1HM_Idle`+`SCAR`）**——即世界直接卸剑时，真实换装事件与先前“主动收鞘”路径并不总走同一事件：一次是 `1HM_Unequip`，另一次是 `H2H_Equip`（此时 `iRightHandType` 由 1→0，L1273）。
3. **与面板侧 M2 对照**：面板侧两次卸剑输出 `1HM_Unequip.hkx`→OAR `1hm_unequip.hkx` + `MLh_Idle.hkx` 目标待机，无左手法术 Equip；世界侧窗口内既有 `1HM_Unequip`（23:56:34 主动卸/收）也有 `H2H_Equip`（23:56:39 真实 `equipped=false` 换装事件后），且 `iMagicEquipped/iLeftHandEquipped` 始终随 `1HM_*`/`H2H_*` 同步翻转——**世界侧同样没有独立的左手法术 Equip 事件**（`MLh_Equip`/`Magic_Equip` 全文 0 次，与 §8 一致）。
4. **左手法术待机栈**：世界右空+左法术时稳定栈为 `MLh_Idle.hkx`+`1HM_Idle.hkx`+`SCAR_1hmReadyDummy.hkx`（三片段同相）；node-delta 显示进入该栈的节点是 `MLh_Idle`/`MagicReady_*`/`1HM_Idle`/`MLh_1HM_Idle_Blend`/`MLh_1HM_IdleMSG`/`SCAR_1HM_Ready_*`，无 `H2H_Idle`/`MT_Idle` 组合（`MT_Idle` 只在 `1HM_Equip`/`1HM_Unequip` 过渡栈内出现）。
5. **本次仍缺**：窗口在 23:56:44 关闭，之后 23:56:48 卸剑与 23:56:54 装剑的换装事件落在窗口外，没有世界图采样；23:56:39 的 `H2H_Equip` 是否与 `equipped=false` 事件的时刻精确绑定、还是由 `iRightHandType 1->0` 触发，需要逐事件对齐（本次 event 行与 node-delta 的时间戳相隔约 1.0s，尚不能唯一归因）。另外 `bWantMountedWeaponAnims`/`iLeftHandType` 仍未出现变化行。

## 10. 阶段 2 探针首跑（2026-12-20 00:20–00:21，v239 构建 + NativeQueryProbe=on）

日志 [CharacterPanel-M2-2a-2d-run-20261220.log](CharacterPanel-M2-2a-2d-run-20261220.log)（4,733 行，1,180,020 B，sha256 `2fbc5f9bb3fb942396bbc39999a52cedb1ee4555f877685670e204689c33510b`）；INI [CharacterPanel.2a.ini](CharacterPanel.2a.ini)（sha256 `8a53a707…719d53`，`SourceTimeline=on`、`SourceTimelineGraph=DefaultFemale`、`SourcePoseCapture=true`、`SourceNodeTrace=true`、`SourceTransientWatch=false`、`PanelClipProjection=true`、`NativeQueryProbe=true`、`IndependentGraph=off`、`DetailedAnimationTrace=true`）；前态备份 [CharacterPanel.before-2a.ini](CharacterPanel.before-2a.ini)（`08e1d400…`）。部署 DLL sha256 `524282748de705fc8c7b973bae5b535f9631547cbc75599af9d7f11d34c8d0fc`（含 `6b1738b` 探针），PDB `b206bbf37c93097f…`。0 条 `[E]`，20 条 `[W]`（2 条 Studio lights 既有、13 条 DAC preview 既有、5 条探针 `phase=result`）。

### 10.1 运行概览

- 启动 `00:12:48.707` 打印 `EXPERIMENT setting SourceTimeline=on transient=false node-trace=true graph='DefaultFemale' pose-capture=true` 与 `EXPERIMENT setting NativeQueryProbe=true`，构建身份 `CharacterPanel-scenegraph-v239-left-spell-arm-layer-20261219-f032a09d6f+dirty-cl94faaed0c6-20261219T145836Z`；`00:13:59.170` `SOURCE TIMELINE invalidated reason=world-reset`（读档后的世界重置，**无 F7 窗口**：全日志 0 条 `window-open` / `graph-census` / `node-delta` / `pose-snapshot` / `clock-sample`）。
- 面板侧两次开包：`00:20:05.252` `Panel menu opening=true revision=1` → `00:20:20.731` `Panel menu opening=false revision=2`；`00:21:16.788` `opening=true revision=3` → `00:21:35.932` `opening=false revision=4`。全程 14 个请求（request=1–14），均 `snapshot=paused-source`，**全部 `source-drawn=false`**（52 条 `source-drawn=false`，`101-drawn=false`，`real-drawn=false`；`597-left=12` 恒为左手法术，`iLeftHandType=9` 恒定，`iRightHandType` 在 0/1 间随右手切换；`bWantMountedWeaponAnims=0` 全程）。
- 探针共 73 行：`phase=default-object` 26、`phase=condition-sources` 21、`phase=virtual-context` 21、`phase=result` 5（全部为 `dobj=81` equip 未命中）；无 `phase=gate` 拒绝行。探针首行 L263，末行 L4684。

### 10.2 探针结果总表（按请求）

| 请求 | 时间 | 场景/转换 | `dobj` / object-editor / action-index | `resolved` / `event` | 597-left/right | 675 | 虚拟上下文 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | 00:20:05.297 | 开包 `panel-open`，初始（右手剑 560c2a4c + 左法术 00043324，`drawn=false`） | 67 / `ActionDraw` / 58 | true / `WeapEquip` | 12 / 1 | `iRightHandType=1` | `old-right=-1 old-left=-1`（previous-hands 0,0） |
| 2 | 00:20:10.701 | `unequip` 剑→空（rev1/2 `equipped=false`，世界快照 `hands=(0,00043324)`） | **68 / `ActionSheath` / 2** | **true / `Unequip`** | 12 / 0 | `iRightHandType=0` | `virtual-old-right=1 virtual-old-left=12`；`panel-old-right=1` |
| 2 | 00:20:12.245 | 边界 `weapon-idle target=magic` | 67 / `ActionDraw` / 58 | true / `WeapEquip` | 12 / 0 | `iRightHandType=0` | 同上 |
| 3 | 00:20:14.050 | `equip` 空→剑（rev3/4 `equipped=true`） | **81 / `ActionForceEquip` / 38** | **false / `''`（result unresolved）** | — | — | — |
| 3 | 00:20:15.177 / 15.343 | 后续 `weapon-idle target=1h`（boundary + interrupt） | 67 / `ActionDraw` / 58 | true / `WeapEquip` | 12 / 1 | `iRightHandType=1` | `old-right=-1 old-left=12`（previous-hands 0,左法） |
| 4 | 00:20:17.807 | `unequip` 剑→空（rev5/6 `equipped=false`） | 68 / `ActionSheath` / 2 | true / `Unequip` | 12 / 0 | `iRightHandType=0` | `old-right=1 old-left=12` |
| 4 | 00:20:19.470 | 边界 `weapon-idle target=magic` | 67 / `ActionDraw` / 58 | true / `WeapEquip` | 12 / 0 | `iRightHandType=0` | 同上 |
| 5 | 00:21:16.828 | 第二次开包 `panel-open`（右手剑，`drawn=false`） | 67 / `ActionDraw` / 58 | true / `WeapEquip` | 12 / 1 | `iRightHandType=1` | `old-right=-1 old-left=-1` |
| 6 | 00:21:18.279 | `unequip` | 68 / `ActionSheath` / 2 | true / `Unequip` | 12 / 0 | `iRightHandType=0` | `old-right=1 old-left=12` |
| 6 | 00:21:19.820 | 边界 `weapon-idle target=magic` | 67 / `ActionDraw` / 58 | true / `WeapEquip` | 12 / 0 | `iRightHandType=0` | 同上 |
| 7 | 00:21:21.120 | `equip` | 81 / `ActionForceEquip` / 38 | false / `''` | — | — | — |
| 7 | 00:21:22.250 / 22.417 | `weapon-idle target=1h`（boundary + interrupt） | 67 / `ActionDraw` / 58 | true / `WeapEquip` | 12 / 1 | `iRightHandType=1` | `old-right=-1 old-left=12` |
| 8 | 00:21:23.072 | `unequip` | 68 / `ActionSheath` / 2 | true / `Unequip` | 12 / 0 | `iRightHandType=0` | `old-right=1 old-left=12` |
| 9 | 00:21:24.134 | `equip` | 81 / `ActionForceEquip` / 38 | false / `''` | — | — | — |
| 9 | 00:21:25.259 / 25.407 | `weapon-idle target=1h` | 67 / `ActionDraw` / 58 | true / `WeapEquip` | 12 / 1 | `iRightHandType=1` | `old-right=-1 old-left=12` |
| 10 | 00:21:25.687 | `unequip` | 68 / `ActionSheath` / 2 | true / `Unequip` | 12 / 0 | `iRightHandType=0` | `old-right=1 old-left=12` |
| 10 | 00:21:27.366 | 边界 `weapon-idle target=magic` | 67 / `ActionDraw` / 58 | true / `WeapEquip` | 12 / 0 | `iRightHandType=0` | 同上 |
| 11 | 00:21:29.147 | `equip` | 81 / `ActionForceEquip` / 38 | false / `''` | — | — | — |
| 12 | 00:21:29.576 | `unequip` | 68 / `ActionSheath` / 2 | true / `Unequip` | 12 / 0 | `iRightHandType=0` | `old-right=1 old-left=12` |
| 12 | 00:21:31.119 | 边界 `weapon-idle target=magic` | 67 / `ActionDraw` / 58 | true / `WeapEquip` | 12 / 0 | `iRightHandType=0` | 同上 |
| 13 | 00:21:32.299 | `equip` | 81 / `ActionForceEquip` / 38 | false / `''` | — | — | — |
| 14 | 00:21:32.735 | `unequip` | 68 / `ActionSheath` / 2 | true / `Unequip` | 12 / 0 | `iRightHandType=0` | `old-right=1 old-left=12` |
| 14 | 00:21:34.279 | 边界 `weapon-idle target=magic` | 67 / `ActionDraw` / 58 | true / `WeapEquip` | 12 / 0 | `iRightHandType=0` | 同上 |

（面板实际派发事件对照：`PANEL CLIP PROJECTION ... phase=dispatch event=Unequip id=144` 7 次、`event=WeapEquip id=2` 5 次；与探针 `Unequip` / `WeapEquip` 逐字母一致。）

### 10.3 阶段 2 各项读值

- **入口 68 校准（7/7 一致）**：`dobj=68` → `object=289711`（FormID `0x46bAF`，与阶段 1 `kActionSheath` 表一致）、`object-editor='ActionSheath'`、`action-index=2`、`resolved=true`、`event='Unequip'`；每次收鞘转换（req2/4/6/8/10/12/14）均复现，且与面板实际派发 `event=Unequip id=144` 同名。`condition-sources` 给出 `597-left=12 597-right=0 101-weapon-state=0 101-drawn=false real-drawn=false`，`675=[bWantMountedWeaponAnims=0,iRightHandType=0,iLeftHandType=9]`。
- **入口 67（开包/待机）**：`dobj=67` → `object=78511`（`0x132AF` `ActionDraw`）、`action-index=58`、`resolved=true`、`event='WeapEquip'`，14/14 一致（包含右手空+左法术时的 `weapon-idle target=magic` 请求，`597-right=0` 下仍返回 `WeapEquip`）。
- **2a 旧手型（虚拟上下文与引擎真实读值分列）**：收鞘转换（req2/4/6/8/10/12/14）时引擎真实 `597-right=0`、`675.iRightHandType=0`（右手真已空），而 `phase=virtual-context` 给出 `virtual-old-right=1 virtual-old-left=12 virtual-drawn=false`，`empty-vs-unknown=false`；`phase=condition-sources` 的 `panel-old-left=12 panel-old-right=1` 与 `previous-hands=(560c2a4c,00043324)` 一致。开包初始（req1/5）`previous-hands=(0,0)` → `virtual-old-right=-1 virtual-old-left=-1`，`empty-vs-unknown=true`（-1 未知 ≠ 0 空手）。接续的 `weapon-idle target=1h`（req3/7/9）`virtual-old-right=-1`（previous-hands 右手 0 未回填）而 `virtual-old-left=12`，说明 2a 的“旧手型”只在面板侧按上一观察手型求值，未进入 43645。
- **2b 持出阶段**：全程 **无 `drawn=true` 样本**：`source-drawn=false`、`projected-drawn=true`、`101-weapon-state=0`、`101-drawn=false`、`real-drawn=false` 在 21 条 `condition-sources` 行全部出现，`101-weapon-state` 恒 0；`phase=virtual-context` 的 `virtual-drawn=false` 同样恒定。`675` 的 `bWantMountedWeaponAnims` 恒 0。**2b 的“持出=1 vs 已收鞘=0”对照未采到**。
- **2c 世界已开**：`00:20:22.880` 至 `00:21:14.327` 面板关闭期间有 5 组 `CharacterManager equipment` 世界换装（rev7/8 `equipped=true`、rev9/10 `false`、rev11/12 `true`、rev13/14 `false`、rev15/16 `true`），均落在无 F7 窗口的世界侧，**没有 `SourceTimeline` 世界图变量/节点采样**；第二次开包（req5）的快照仍是 `hands=(560c2a4c,00043324) drawn=false` 且 `source-drawn=false`。2c 未按指定上下文采到。
- **2d 目标待机**：各次 `unequip` 后的 `weapon-idle target=magic` 查询（req2/4/6/10/12/14 的 `bases='Animations\MLh_Idle.hkx|Animations\MRh_Idle.hkx'`）探针均返回 `dobj=67 resolved=true event='WeapEquip'`（`597-right=0`）；切换后 `ANIMATION PANEL` 选中 `mlh_idle.hkx`、逻辑层 `mlh_idle.hkx`；但 2d 要求观察的“下一段是否清掉旧覆盖、OAR/IED 手位状态”仍需对照面板投影行（本次 `PANEL CLIP PROJECTION` 在 req2/4/6 等均有 699 行输出，可作为后续分析材料），“目标待机事件/资源”仅获得探针层面的 `WeapEquip` 结果。
- **equip 意图（dobj=81）**：5/5 `resolved=false`（req3/7/9/11/13），`event=''` 被丢弃，转由后续 `weapon-idle` 的 `dobj=67` 查询命中 `WeapEquip`；与面板 `phase=dispatch event=WeapEquip id=2` 的派发路径不同，说明 `81 ActionForceEquip` 在当前真实状态（`597-right=1`、`iRightHandType=1` 已切换为剑）下没有匹配分支。

### 10.4 缺项与下一轮采集

1. **无世界侧时间线采样**：本日志 0 条 `window-open` / `graph-census` / `node-delta` / `pose-snapshot` / `clock-sample`；世界侧换装（00:20:22–00:21:14 五组）无图变量/节点证据。2c 需在**关面板状态**按 F7 开 20 秒窗口后做世界换装，并复制日志。
2. **2b 持出对照缺失**：全程 `source-drawn=false`，未采到持出（1）vs 已收鞘（0）两态；需在持出状态下重复请求。
3. **equip 入口 81 全 unresolved**：5/5 `ActionForceEquip` 无匹配分支，待按 2a/2c 上下文重测或作为阶段 2 结论记录（`ForceEquipRoot` 条件树全部不满足）。
4. **23:56:39 `H2H_Equip` 归因、`bWantMountedWeaponAnims` 变化行**仍缺（本轮无 `SourceNodeTrace` 世界窗口）。

### 10.5 归档

- 日志：`CharacterPanel-M2-2a-2d-run-20261220.log`（sha256 `2fbc5f9b…510b`）
- INI：`CharacterPanel.2a.ini`（sha256 `8a53a707…719d53`）、`CharacterPanel.before-2a.ini`（`08e1d400…`）
- 原始日志位置：`Documents/My Games/Skyrim Special Edition/SKSE/CharacterPanel.log`

## 11. 阶段 2 探针第二轮：持出 + 世界时间线（2026-12-20 00:32–00:35，v239 构建 + NativeQueryProbe=on + SourceTransientWatch=true）

日志 [CharacterPanel-M2-2a-round2-run-20261220.log](CharacterPanel-M2-2a-round2-run-20261220.log)（2,715 行，608,823 B，sha256 `06fa99a954f6437793006d912c253bb6a03e2da335a5e5ceea787977c7ec9a49`）；INI [CharacterPanel.2a-round2.ini](CharacterPanel.2a-round2.ini)（sha256 `53d8a92c…ddab85`，`SourceTimeline=on`、`SourceTimelineGraph=DefaultFemale`、`SourcePoseCapture=true`、`SourceNodeTrace=true`、`SourceTransientWatch=true`、`NativeQueryProbe=true`、`PanelClipProjection=true`、`IndependentGraph=off`、`DetailedAnimationTrace=true`）；DLL/PDB 同 §10（`52428274…` / `b206bbf3…`）。0 条 `[E]`，15 条 `[W]`（2 条 Studio lights 既有、13 条 DAC preview 既有；探针本轮无 `phase=result` 未命中）。

### 11.1 运行概览

- 启动 `00:31:00.260` 打印 `EXPERIMENT setting SourceTimeline=on transient=true node-trace=true graph='DefaultFemale' pose-capture=true` 与 `NativeQueryProbe=true`；`00:31:35.381` `SOURCE TIMELINE invalidated reason=world-reset`。
- **世界 F7 窗口（2c）**：`00:33:21.212` `arm-requested` → `graph-census ... selector='DefaultFemale' chosen=0`（`words=652 nodes=114`）→ `window-open ... seconds=20 mode=transient` → `00:33:41.240` `window-closed reason=expired lines=118 snapshots=0 clocks=103 capture-lines=103 dropped=0`。`node-delta` 240 added + 42 summary；`SourceTransientWatch=true` 生效，变量变化带 `name=` 行。
- 面板请求 7 次：`request=1`（00:32:14.5 panel-open，右手剑+左法术，世界**持出**：`original='Animations\MLh_Idle.hkx'`）、`request=2`（00:32:19.9 unequip → 00:32:21.4 weapon-idle）、`request=3`（00:32:22.8 equip → 00:32:23.9/24.1 weapon-idle）、`request=4/5/6/7`（00:32:44.9 / 00:34:03.5 / 00:34:41.8 / 00:34:50.4 四次 panel-open，均右手剑+左法术）。探针 30 行 = 10 `default-object` + 10 `condition-sources` + 10 `virtual-context`，无 `gate` 拒绝。
- 探针 `condition-sources` 的 `101-weapon-state` 本轮出现三态：`3`（kDrawn，8 行）、`5`（kSheathing，1 行，r5 00:34:03.555）、`0`（kSheathed，2 行，r6/r7）；**2b 的持出/已收鞘对照已采到**。

### 11.2 探针结果（按请求）

| 请求 | 时间 | 场景 | dobj/editor/index | resolved/event | 597 L/R | 101 state/drawn | virtual-old R/L / drawn |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | 00:32:14.593 | 持出开包（剑+左法术，`MLh_Idle`） | 67 / `ActionDraw` / 58 | true / `WeapEquip` | 12/1 | 3 / true | -1/-1 / **true**（`previous-hands=(0,0)`，`empty-vs-unknown=true`） |
| 2 | 00:32:19.927 | unequip 剑→空 | 68 / `ActionSheath` / 2 | true / `Unequip` | 12/0 | 3 / true | **1/12 / true**（`previous-hands=(560c2a4c,00043324)`） |
| 2 | 00:32:21.463 | 边界 `weapon-idle target=magic` | 67 / `ActionDraw` / 58 | true / `WeapEquip` | 12/0 | 3 / true | 1/12 / true |
| 3 | 00:32:22.841 | equip 空→剑 | **81 / `ActionForceEquip` / 38** | **true / `WeapOutRightReplaceForceEquip`** | 12/1 | 3 / true | -1/12 / true（`previous-hands=(0,00043324)`） |
| 3 | 00:32:23.969 / 24.122 | 后续 `weapon-idle target=1h`（boundary + interrupt） | 67 / `ActionDraw` / 58 | true / `WeapEquip` | 12/1 | 3 / true | -1/12 / true |
| 4 | 00:32:44.911 | 持出开包（剑+左法术） | 67 / `ActionDraw` / 58 | true / `WeapEquip` | 12/1 | 3 / true | -1/-1 / true（`previous-hands=(0,0)`） |
| 5 | 00:34:03.555 | 开包（`1HM_Unequip` 进行中，`kSheathing`） | 67 / `ActionDraw` / 58 | true / `WeapEquip` | 12/1 | **5 / true** | -1/-1 / true |
| 6 | 00:34:41.793 | 已收鞘开包（`MT_Idle`） | 67 / `ActionDraw` / 58 | true / `WeapEquip` | 12/1 | **0 / false** | -1/-1 / **false** |
| 7 | 00:34:50.374 | 已收鞘开包（`MT_Idle`） | 67 / `ActionDraw` / 58 | true / `WeapEquip` | 12/1 | 0 / false | -1/-1 / false |

- **入口 81 首次命中（关键）**：持出状态下 `dobj=81` → `ActionForceEquip` `action-index=38` 返回 **`WeapOutRightReplaceForceEquip`**（r3，00:32:22.841）。上一轮（均已收鞘，`101-weapon-state=0`）同一入口 5/5 为 `resolved=false`；本轮 r3 的 `597-left=12 597-right=1`、`101-weapon-state=3`（kDrawn）命中 `WeapRightReplace_ForceEquip` 分支。与面板实际派发仍为 `event=WeapEquip id=2`（r3 00:32:22.834）不同，证实“探针按真实状态解析出的 ForceEquip 事件”与“面板投影派发的事件”是两条路径。
- **入口 68 再次 7/7 命中**：r2 `dobj=68 → ActionSheath action-index=2 resolved=true event='Unequip'`，与 r2 实际派发 `event=Unequip id=144` 一致。
- **2b 持出/收鞘对照**：`101-drawn`（`AsActorState()->IsWeaponDrawn()`）在持出时 `true`（state 3/5）、收鞘后 `false`（state 0）；面板侧 `virtual-drawn` 同步给出 `true`/`false`；`675=[bWantMountedWeaponAnims=0,iRightHandType=1/0,iLeftHandType=9]` 随请求变化。
- **2a 旧手型**：r2 收鞘时真实 `597-right=0`、`iRightHandType=0`，虚拟 `virtual-old-right=1 virtual-old-left=12` 与 `previous-hands=(560c2a4c,00043324)` 一致；r1/r4/r5/r6/r7 开包首请求 `previous-hands=(0,0)` → `virtual-old-right=-1 virtual-old-left=-1`（未知），`virtual-drawn` 仍正确反映 `101` 持出位。
- **发现：`source-drawn` / `real-drawn` 字段在 AE 1.6.1170 上不可靠**：全部 10 条 `default-object` 的 `source-drawn=false`（`source.IsWeaponDrawn()`），但同一时刻 `101-weapon-state=3/5` 且 `101-drawn=true`（`AsActorState()->IsWeaponDrawn()`），持出状态下世界快照也是 `MLh_Idle`（持出）。`Actor` 静态继承 `ActorState` 的成员访问（`a_source.IsWeaponDrawn()`）在 multi-runtime 构建（`ENABLE_SKYRIM_SE=1;ENABLE_SKYRIM_AE=1`，实测无 `EXCLUSIVE_SKYRIM_*`）读到的偏移低于 AE 运行时基址（`AsActorState` 走 `RelocateMemberIfNewer(1.6.629, 0xB8, 0xC0)` 返回正确指针）；全部历史日志 `source-drawn=false`（1,902 条）印证此字段一直为假。**结论：101 状态应以 `AsActorState()->GetWeaponState()` 为准；`source-drawn`/`real-drawn`（及控制器 `source.IsWeaponDrawn()` 的同源字段）不能作为判据**——列为独立待查/修复项，不属本轮探针本身。

### 11.3 世界侧 F7 窗口（2c）时间线

`graph-census` 选中 `DefaultFemale`（652 words / 114 nodes）；窗口 20 秒（00:33:21.229–00:33:41.240）：

| 时间 | 事件 | 节点/变量证据 |
| --- | --- | --- |
| 00:33:21.229 | 窗口打开 | `probe values='iRightHandType=1 iLeftHandType=9 ...'`；初始栈 `MLh_Idle`/`1HM_Idle`/`SCAR_1hmReadyDummy`（3 片段） |
| 00:33:22.336 | **世界主动收鞘（R）** | `IsUnequipping 0->1`、`currentDefaultState 1->12`、`bEquipUnequip 0->1`；node-delta +`1HM_Unequip`/`1HM_UnequipMSG`/`StateMachine2531`/`WeapUnequipTypeBehavior`/`Weap_Unequip_Standing_Behavior`/`1HM_Unequip_ModifierGenerator`/`Weap_UnequipLowerBody`/`Weap_UnequipBlend`/`Weap_Unequip_Behavior`/`bAttachedFalseExpression`/`weaponDrawEDM`/`weaponSheatheEDM`/`Weap_UnequipModifierGenerator` 等 19 added；`IsUnequipping 1->0` 00:33:23.784；`MT_Idle.HKX` 21 added；`iMagicEquipped/iRightHandEquipped/iLeftHandEquipped 1/1/9→0/0/0`（00:33:23.188） |
| 00:33:25.874 | **世界主动拔出（R）** | `IsEquipping 0->1`、`currentDefaultState 0->10`；node-delta +`DG_1hmEquip`/`ManualSelectorGenerator418`/`StateMachine1181`/`Weap_Equip_MSG`/`Weap_EquipBehavior`/`WeapEquipBehavior`/`WeapEquipRoot`/`WeapEquip.hkb`/`WeapEquipBFR`/`WeapEquipModifierGenerator`/`weaponDrawEDM` 等 16；`currentDefaultState 10->1`（00:33:26.934）；回到 `MLh_Idle`+`1HM_Idle`+`SCAR` 栈 |
| 00:33:30.301 | 世界主动收鞘（R，第二次） | `IsUnequipping 0->1`、`1->12`；node-delta +`1HM_Unequip` 系 19 added（同 22.336） |
| 00:33:32.054 | 世界卸装（rev5/6 `equipped=false`） | `iRightHandType 1->0`（00:33:32.066） |
| 00:33:32.694 | **世界空手拔出（R）** | `IsEquipping 0->1`、`currentDefaultState 12->10`；node-delta +**`H2H_Equip`**/`H2H_Weap_Equip_MSG`/`WeapRightReplace_ForceEquipMSG`/`WeapRightReplace_ForceEquipStandingBehavior`/`WeapRightReplace_ForceEquipBehavior`/`WeapEquipRoot`/`WeapEquip.hkb`/`WeapEquipBFR`/`WeapEquipModifierGenerator`；`currentDefaultState 10->1`、`IsEquipping 1->0`（00:33:33.713）；`iRightHandEquipped 1->0`（00:33:32.714）；栈 `MLh_Idle`+`1HM_Idle`+`SCAR` |
| 00:33:35.086 | 世界装剑（rev7/8 `equipped=true`） | `iRightHandType 0->1`（00:33:35.100）；`IsEquipping 0->1`、`currentDefaultState 1->10`（00:33:35.700）；node-delta +**`1HM_Equip`**/`WeapRightReplace_ForceEquipMSG`/`WeapRightReplace_ForceEquipStandingBehavior`/`WeapRightReplace_ForceEquipBehavior`/`WeapEquipRoot`/`WeapEquip.hkb`/`WeapEquipBFR`/`WeapEquipModifierGenerator`；`currentDefaultState 10->1`（00:33:36.773） |
| 00:33:40.786–788 | 世界卸装/换装（rev9 `false`/rev10 `false`/rev11 `true`） | `iRightHandType 1->3`（00:33:40.802，3=kOneHandAxe）；窗口在 00:33:41.240 关闭，换装动画未落入窗口 |
| 00:33:51.347–348 | 窗口外换装（rev12 `false`/rev13 `true`/rev14 `true`） | 无世界采样（窗口已关）；之后 r5 开包时 `101-weapon-state=5`（kSheathing）、快照 `1HM_Unequip.hkx` |

**2c 结论**
- **`H2H_Equip` 归因落定**：本轮窗口内 00:33:32.694 的 `H2H_Equip` 紧跟在 00:33:32.066 `iRightHandType 1->0` 之后，属于**空手拔出（`IsEquipping 0->1`、`currentDefaultState 12->10`）**，**不是卸剑事件本身**。这同时解释了 §9 的 23:56:39–40：`equipped=false` 卸剑后 `iRightHandType 1->0`，随后按 R 空手拔出才选中 `H2H_Equip`（当时未见 `IsEquipping` 行是因为 v239 W0 INI `SourceTransientWatch=false`，settle-3 把一帧的 `IsEquipping 0->1` 滤掉了；本轮 transient=true 直接抓到 `IsEquipping 0->1`）。
- **世界直接装剑/拔剑两条路径**：R 键主动拔出（`IsEquipping` 无 `CharacterManager` revision）走 `DG_1hmEquip → Weap_Equip_MSG → WeapEquipRoot`；装剑（`rev7/8 equipped=true`，`iRightHandType 0->1` 后）走 `1HM_Equip → WeapRightReplace_ForceEquipMSG → WeapEquipRoot`——与探针 r3 在持出状态解析出的 `WeapOutRightReplaceForceEquip` 同名路径一致。
- `SourceTransientWatch=true` 的行均为 `mode=transient`；`bWantMountedWeaponAnims` 在 675 读数中恒 0，窗口变量变化行仍无该变量（仅 `iRightHandType` 1→0→1→3 与各 `Is*`/`currentDefaultState`/`iState` 等）。`iLeftHandType` 恒 9 无变化行。

### 11.4 本轮缺项

1. `source-drawn`/`real-drawn`（`Actor::IsWeaponDrawn()` 静态继承路径）在 AE 1.6.1170 multi-runtime 构建下疑似读错基址（恒 false），与 `AsActorState()->GetWeaponState()`（正确）矛盾；需列为待修项，修复前 2b 判定以 `101-weapon-state`/`101-drawn` 为准。
2. 窗口 00:33:41.240 关闭后 00:33:51 的换装动画无采样；00:33:40.786 三连 revision（rev9/10/11）至窗口结束只采到 `iRightHandType 1->3`，无对应 node-delta（换装动画尚未开始）。
3. 面板侧 r5 的 `kSheathing`（状态 5）开包时 `101-drawn=true`，与 `AsActorState()->IsWeaponDrawn()` 的 kSheathing→true 一致，但 `source-drawn=false` 再次印证上述字段问题。

### 11.5 归档

- 日志：`CharacterPanel-M2-2a-round2-run-20261220.log`（sha256 `06fa99a9…7ec9a49`）
- INI：`CharacterPanel.2a-round2.ini`（sha256 `53d8a92c…ddab85`）
- 原始日志位置：`Documents/My Games/Skyrim Special Edition/SKSE/CharacterPanel.log`

## 12. 阶段 3A 资源查询探针（`NativeQueryResourceProbe`，第一轮已上机，结果见 §13；补采见 §14；第二轮诊断+dump+手型矩阵已上机，结果见 §16；2026-12-20/21）

- 开关：`[Experiment] NativeQueryResourceProbe=false`（`src/animation/settings.cpp`，启动日志 `EXPERIMENT setting NativeQueryResourceProbe=...`）。默认关；改后需重启游戏。`NativeQueryProbe=true` 先通过 43645 解析事件后，才会进入 3A 探针。
- 调用：在 43645 解析成功之后，调用 `43625`（`Actor*`、project `BSFixedString*`、`int32_t*` dobj、out 容器）；43625 内部走已审计的纯内存链 `32628 → 32665 → 32633 → 32660`，产出 12 字节 `BSResource::ID`（`file u32 + ext[4] + dir u32`）。输出容器按 13106 的镜像初始化（`68160` 把 `+0x18` count 清零，`0x20` 字节零填充；base=`+0x08`、count=`+0x18`），结束后用 `68175` 释放。**不调用 `13106`/`63468`/`41557`**，不派发、不写玩家/图。
- 日志行：`ANIMATION NATIVE RESOURCE actor=... request=... phase=gate admitted=false reason=...`（运行时/来源/project 缺失）；`phase=call outcome=exception`；`phase=result project='DefaultFemale' event='...' dobj=... queried=true/false count=N ids=[file:ex:dir|...]`（最多记录 64 条）。
- 关键假设首轮核对（§13）：43625 的第二参数（project name）作为 32665 一级哈希键（`BSFixedString` 数据指针）；首轮 19 条 `phase=result` 全部 `queried=false count=0 ids=[]`（无 exception），该键类型假设**未验证成功**，下一步需复核 43625 rdx / 32628 key 类型与 32665 比较逻辑。43625 收集的是真实 Actor 的左右手图类型（`39195/39196→14220`），**不是调用方给定的虚拟手型**——3A 的“只改局部变量表手型”需要用 32628 直接调用合成 16 字节记录（`{BSFixedString name; int value}`），该记录容器 ABI 尚未上机验证，本轮先以 43625 的“完整表（真实手型）”结果作为第一步证据。
- 离线测试：`tests/native_query_probe_test.cpp` 7 约束用例（含 `admit_resource_query`），`native_query_policy_test` 10/10、`animation_controller_test` 13/13、`animation_repair_test` 4/4 通过。
- 同批（v240）：`4bfa1a4` 把全仓 `actor.IsWeaponDrawn()` 改为 `Util::actor_weapon_drawn()`（`AsActorState()->IsWeaponDrawn()`），修复 AE multi-runtime 基址错位导致的 `source-drawn`/`real-drawn`/`ANIMATION WORLD drawn` 恒 false。

## 13. 阶段 3A 第一轮上机结果（2026-12-20）

补测时间：2026-12-20 14:38:05–14:42:25；插件版本行 `CharacterPanel v1-2-1-0`，构建身份（L53）`CharacterPanel-scenegraph-v239-left-spell-arm-layer-20261219-109f41e372+dirty-cl94faaed0c6-20261220T045141Z`、`runtime=1-6-1170-0`（基于 `109f41e` 的 dirty 构建，含 v240 修复 `4bfa1a4` 与 3A 探针 `5caf005` 的改动；构建标签未改）。部署 DLL sha256 `b2cbaaa457a6e87565e8302cd5b71505fcc672f50300161a5d21ed230601d928`（与 `build/Release/CharacterPanel.dll` 一致）；部署 INI sha256 `31506165d7ddd1ef926d848acceba52b0e896480edf2abe5e5ec7f8de0df22a6`，与 [CharacterPanel.3a.ini](CharacterPanel.3a.ini) 逐字节一致（本轮另存 [CharacterPanel.3a-round1.ini](CharacterPanel.3a-round1.ini)，同哈希）。日志 [CharacterPanel-M2-3a-run-20261220.log](CharacterPanel-M2-3a-run-20261220.log)（3,465 行，912,003 B，sha256 `c4f449f3665a05ec1ce9538ccbbf7b2b21d57b5d9a9b1a599f73d19f2990e123`）；原始位置 `Documents/My Games/Skyrim Special Edition/SKSE/CharacterPanel.log`。

### 13.1 运行概览

- 启动打印 `EXPERIMENT setting SourceTimeline=on transient=true node-trace=true graph='DefaultFemale' pose-capture=true`（L15）、`NativeQueryProbe=true`（L18）、`NativeQueryResourceProbe=true`（L19）；`14:39:47.577` `SOURCE TIMELINE invalidated reason=world-reset`（L64）。
- **0 条 `[E]`、无崩溃/异常**；17 条 `[W]`＝2 条 Studio lights 既有 + 13 条 DAC preview 既有 + 2 条探针 `phase=result outcome=unresolved`（§13.3）。会话时段 14:38:05.527–14:42:25.231。
- 面板开/关 3 次（3 个开包窗口：14:40:53–14:41:06、14:41:49–14:42:01、14:42:10–14:42:22）：14:40:53.257 rev1 → 14:41:08.223 rev2；14:41:49.143 rev3 → 14:42:03.348 rev4；14:42:10.416 rev5 → 14:42:25.221 rev6。请求 1–9：req1 开包初始待机（14:40:53）、req2 unequip（14:40:57，rev1/2 `equipped=false`）+ 边界待机（14:40:58）；req3 equip（14:41:00，rev3/4 `true`）+ 3 条后续 `weapon-idle`（14:41:01–04）、req4 unequip（14:41:04，rev5/6 `false`）+ 边界待机（14:41:06）；req5 开包初始待机（14:41:49）、req6 equip（14:41:51，rev7/8 `true`）+ 3 条后续 `weapon-idle`（14:41:52–14:42:01）；req7 开包初始待机（14:42:10）、req8 unequip（14:42:15，rev9/10 `false`）+ 边界待机（14:42:16）、req9 equip（14:42:19，rev11/12 `true`）+ 3 条后续 `weapon-idle`（14:42:20–22）。
- 行数：`ANIMATION QUERY` 21、`ANIMATION WORLD` 9、`ANIMATION NATIVE QUERY` 61（default-object 21 / condition-sources 19 / virtual-context 19 / result 2）、`ANIMATION NATIVE RESOURCE` 19、`PANEL CLIP PROJECTION` 353、`OAR QUERY/CORRECTION/COND` 627/151/32、`SCOPY GEOMETRY` 1,099、`DAC TRACE/DAC OBSERVED` 108/18、`SCOPY SOURCE-NODE/SNAPSHOT/DIFF` 135/9/9；`WINDOW` 0、`SOURCE TRANSIENT` 0，`window-open`/`graph-census`/`node-delta`/`pose-snapshot`/`clock-sample`/`window-closed` 均为 0（本轮无 F7 世界图窗口，`ANIMATION WORLD` 仅面板/换装快照）。

### 13.2 资源探针 19 条结果

`ANIMATION NATIVE RESOURCE` 共 19 行，**全部 `phase=result`；0 条 `phase=gate`、0 条 `outcome=exception`**。19/19 均为 `actor=00000014 project='DefaultFemale' queried=false count=0 ids=[]`：

| event | dobj | 条数 | 时间与行号 |
| --- | --- | --- | --- |
| `WeapEquip` | 67 | 15 | 14:40:53.302 L273、14:40:58.844 L650、14:41:01.934 L986、14:41:02.098 L1063、14:41:04.499 L1156、14:41:06.371 L1546、14:41:49.177 L1763、14:41:52.399 L2088、14:41:52.563 L2165、14:42:01.108 L2257、14:42:10.453 L2518、14:42:16.883 L2891、14:42:20.241 L3214、14:42:20.405 L3291、14:42:22.802 L3383 |
| `Unequip` | 68 | 3 | 14:40:57.305 L403、14:41:04.833 L1299、14:42:15.346 L2650 |
| `WeapOutRightReplaceForceEquip` | 81 | 1 | 14:41:00.813 L759 |

（核对：15+3+1=19；无 `H2H_Equip`，无 `dobj=82`。）

**样例（req1，L273）：**

```
[14:40:53.302] [30272] [I] ANIMATION NATIVE RESOURCE actor=00000014 request=1 phase=result project='DefaultFemale' event='WeapEquip' dobj=67 queried=false count=0 ids=[]
```

**样例（req3，L759）：**

```
[14:41:00.813] [30272] [I] ANIMATION NATIVE RESOURCE actor=00000014 request=3 phase=result project='DefaultFemale' event='WeapOutRightReplaceForceEquip' dobj=81 queried=false count=0 ids=[]
```

### 13.3 前提链（default-object → condition-sources → virtual-context → result）与 unresolved 请求

探针每次请求按四条 `ANIMATION NATIVE QUERY` 行推进（以 req1 L270–L273 为例）：

```
[14:40:53.302] [30272] [I] ANIMATION NATIVE QUERY actor=00000014 request=1 source-generation=1 phase=default-object dobj=67 object=78511 object-editor='ActionDraw' action-index=58 resolved=true event='WeapEquip' action=weapon-idle target=standing bases='' panel-hands=(560c2a4c,00043324) previous-hands=(00000000,00000000) source-drawn=true projected-drawn=true hand-override=false override-hands=(00000000,00000000)
[14:40:53.302] [30272] [I] ANIMATION NATIVE QUERY actor=00000014 request=1 phase=condition-sources 597-left=12 597-right=1 101-weapon-state=3 101-drawn=true real-drawn=true 675=[bWantMountedWeaponAnims=0,iRightHandType=1,iLeftHandType=9] 664-highprocess=unread panel-old-left=0 panel-old-right=0
[14:40:53.302] [30272] [I] ANIMATION NATIVE QUERY actor=00000014 request=1 phase=virtual-context virtual-old-right=-1 virtual-old-left=-1 virtual-drawn=true empty-vs-unknown=true old-right-absent=true old-right-eq-own=true old-right-eq-0=false
[14:40:53.302] [30272] [I] ANIMATION NATIVE RESOURCE actor=00000014 request=1 phase=result project='DefaultFemale' event='WeapEquip' dobj=67 queried=false count=0 ids=[]
```

- **default-object（43645）**：21 行，19 条 `resolved=true`、2 条 `resolved=false`（req6 14:41:51.294 L1866、req9 14:42:19.116 L2992；均 `dobj=81 ActionForceEquip action-index=38`，当时 `101-weapon-state=0` 已收鞘）。19 条 `resolved=true` 产生的 `event` 分布与 RESOURCE 19 行一致（`WeapEquip` 15、`Unequip` 3、`WeapOutRightReplaceForceEquip` 1）；每次 `equip` 请求仅在持出态（req3，`101-weapon-state=3`）命中 `WeapOutRightReplaceForceEquip`，收鞘态（req6/req9，`101-weapon-state=0`）均 unresolved。
- **condition-sources**：19 行，与 19 条 `resolved=true` 的 default-object 一一配对。`597-left=12` 恒为左手法术；`597-right` 1/0 随右手剑/空切换；`101-weapon-state` 为 `3`（kDrawn，9 行，窗口 1）或 `0`（kSheathed，10 行，窗口 2/3）；`675` 中 `bWantMountedWeaponAnims=0`、`iLeftHandType=9` 恒定，`iRightHandType` 1/0 随右手剑/空。
- **virtual-context**：19 行（面板按 `native_query_policy.h` 求值，非引擎消费）；`virtual-drawn` 与 `101-drawn` 19/19 一致；开包首请求 `previous-hands=(0,0)` 时 `virtual-old-right=-1 virtual-old-left=-1`、`empty-vs-unknown=true`，其余与 `previous-hands` 一致（剑→`1/12`，右空左法术→`-1/12`）。
- **unresolved 请求（未进入 RESOURCE）**：req6 L1867 与 req9 L2993，43645 返回 false，`event=''` 被丢弃，不当作事件名：

```
[14:41:51.294] [30272] [W] ANIMATION NATIVE QUERY actor=00000014 request=6 phase=result dobj=81 outcome=unresolved event-out-discarded=true
[14:42:19.116] [30272] [W] ANIMATION NATIVE QUERY actor=00000014 request=9 phase=result dobj=81 outcome=unresolved event-out-discarded=true
```

- **result（43625→32628/32665/32633/32660）**：19 条均成功执行并返回 `queried=false count=0 ids=[]`，无异常。

### 13.4 v240 修复验证（drawn 状态字段）

§11.4 记录的 AE multi-runtime `Actor::IsWeaponDrawn()` 基址错位问题（旧日志 `source-drawn` 恒 false，1,902 条）在本轮（含 `4bfa1a4` 修复）已确认修复：

| 来源字段 | true | false | 备注 |
| --- | --- | --- | --- |
| `ANIMATION QUERY source-drawn`（21） | 9 | 12 | 窗口 1（持出）9 条全 true；窗口 2/3（已收鞘）12 条全 false |
| `default-object source-drawn`（21） | 9 | 12 | 其中 `resolved=true` 19 条（9/10）；`resolved=false` 2 条（均 false） |
| `condition-sources 101-drawn`（19） | 9 | 10 | 与 `real-drawn` 同步：9/10 |
| `condition-sources real-drawn`（19） | 9 | 10 | `AsActorState()->IsWeaponDrawn()` |
| `virtual-context virtual-drawn`（19） | 9 | 10 | 面板侧（non-engine） |
| `ANIMATION WORLD drawn`（9） | 4 | 5 | 窗口 1 快照 `MLh_Idle`×4 drawn=true；窗口 2/3 快照 `MT_Idle`×5 drawn=false |

- **配对一致性**：19 条 `resolved=true` default-object 的 `source-drawn` 与其 `condition-sources` 的 `101-drawn` **19/19 一致、0 不一致**（`101-weapon-state=3` 对应 true，`=0` 对应 false；本轮未出现 `5` kSheathing）。与旧轮次（source-drawn 恒 false）对照，v240 修复已上机确认生效。
- 其余字段：`664-highprocess=unread` 恒为 unread；`panel-old-left/right` 随 `previous-hands` 回填；`ANIMATION WORLD` 9 行与 9 个请求一一对应（reason=`panel-open` 3、`equipment` 6）。

### 13.5 结论与下一步

1. **探针机制执行正常**：19 条 `ANIMATION NATIVE RESOURCE` 全部 `phase=result`（19/19 完成 43625 调用并返回），0 条 `phase=gate`、0 条 `outcome=exception`、0 条 `[E]`/崩溃；前提链 4 个 phase 均按请求落地，配对无误。unresolved 仅 2 条（req6/req9 `dobj=81` 收鞘态），符合 §11 第二轮“入口 81（`ActionForceEquip`/`WeapOutRightReplaceForceEquip`）只在持出（kDrawn）时命中”的既有认识，不是探针故障。
2. **43625 传入的 `project` key 假设未验证成功**：19/19 `project='DefaultFemale'` 均 `queried=false count=0 ids=[]`。即 43625 rdx（`BSFixedString*` project name）直接作为 32628/32665 一级哈希键的假设未命中（未崩溃，说明指针有效、查询路径已走到未命中返回）。下一步需重新审计：
   - **43625 rdx 的实参**：调用方传入的是 `BSFixedString*` 还是别的结构（`43625` 的 `rdx` 原样传给 `32628` 的 `a2`，需复核 `32628` 内 `a2→32665 rdx` 的寄存器映射与调用约定）；
   - **32628 key 类型**：`32665` 一级哈希用 `0xCC8460` 对 `[rcx]` 取哈希、链上 `[+0x10]` 比较 key；需确认 key 是 `BSFixedString`、C 字符串指针、还是固定 8 字节/哈希结构，以及大小写/编码；
   - **32665 比较逻辑**：确认比较的是 `project name` 还是其他字段（如路径/项目 ID）；必要时用真实存档对照工具或游戏内比对确定该表接受的 key 值。
3. **3A 的“虚拟手型”仍未进入引擎**：本轮 43625 只按真实 Actor 左右手图类型采集（`39195/39196→14220`，`project='DefaultFemale'`）；32628 直接调用合成 16 字节记录（`{BSFixedString name; int value}`）及其容器 ABI 仍待上机验证，待 43625 的 key 路径查清后再推进。
4. **世界侧采样**：本轮未开 F7 窗口（`window-*`/`node-delta`/`pose-snapshot`/`clock-sample` 均 0），`ANIMATION WORLD` 9 行仅为面板开包/换装快照；与本轮 3A 结论无关，世界侧 W0/W1/W2 的既有记录仍见 §8–§9。

### 13.6 归档

- 日志：`CharacterPanel-M2-3a-run-20261220.log`（3,465 行，912,003 B，sha256 `c4f449f3665a05ec1ce9538ccbbf7b2b21d57b5d9a9b1a599f73d19f2990e123`）
- INI：`CharacterPanel.3a-round1.ini`（sha256 `31506165d7ddd1ef926d848acceba52b0e896480edf2abe5e5ec7f8de0df22a6`，与 `CharacterPanel.3a.ini` 逐字节一致）
- 部署 DLL：sha256 `b2cbaaa457a6e87565e8302cd5b71505fcc672f50300161a5d21ed230601d928`（与 `build/Release/CharacterPanel.dll` 一致）
- 原始日志位置：`Documents/My Games/Skyrim Special Edition/SKSE/CharacterPanel.log`

## 14. 阶段 3A 第一轮补采（F7 世界窗口 + 回归/事件样本扩充）— 2026-12-20

补采时间：2026-12-20 18:11:46–18:23:58（约 12 分 12 秒）；插件版本行 `CharacterPanel v1-2-1-0`，构建身份（L53）`CharacterPanel-scenegraph-v239-left-spell-arm-layer-20261219-109f41e372+dirty-cl94faaed0c6-20261220T045141Z`、`runtime=1-6-1170-0`（与 §13 同一 DLL 构建）。部署 DLL sha256 `b2cbaaa457a6e87565e8302cd5b71505fcc672f50300161a5d21ed230601d928`（与预期一致）；部署 INI sha256 `31506165d7ddd1ef926d848acceba52b0e896480edf2abe5e5ec7f8de0df22a6`，与 [CharacterPanel.3a-round1.ini](CharacterPanel.3a-round1.ini) 逐字节一致（本轮未新增 INI 副本）。日志 [CharacterPanel-M2-3a-supplement-run-20261220.log](CharacterPanel-M2-3a-supplement-run-20261220.log)（41,789 行，11,898,139 B，sha256 `414a74c27c6d4336aa5dcb3b018b17d85091decbbf6f8213ce55bec01bd154db`，mtime 2026-12-20 18:23:58 +0800）；原始位置 `Documents/My Games/Skyrim Special Edition/SKSE/CharacterPanel.log`。`skse64.log` L325：`plugin CharacterPanel.dll (00000001 CharacterPanel 01020010) loaded correctly (handle 30)`，无加载失败/错误。

启动打印：`EXPERIMENT setting SourceTimeline=on transient=true node-trace=true graph='DefaultFemale' pose-capture=true`（L15）、`NativeQueryProbe=true`（L18）、`NativeQueryResourceProbe=true`（L19）、`PanelClipProjection=true equipped-write=weapon-type`（L20）、`IndependentGraph=off`（L11）；`18:13:45.251` `SOURCE TIMELINE invalidated reason=world-reset`（L64）。

### 14.1 运行概览

- **0 条 `[E]`、无崩溃/异常**；23 条 `[W]`＝2 条 Studio lights 既有 + 13 条 DAC preview 既有 + 7 条探针 `phase=result outcome=unresolved`（§14.4）+ 1 条 `SCOPY PARK diagnostic-threshold=12`（L5541）。
- 主线程 `33388`；面板开/关 17 次（`Panel menu opening=true` 17、`false` 17）；请求 1–70。
- 行数：`ANIMATION NATIVE QUERY` 560（default-object 189 / condition-sources 182 / virtual-context 182 / result 7）、`ANIMATION NATIVE RESOURCE` 182、`ANIMATION QUERY` 189、`ANIMATION WORLD` 70、`PANEL CLIP PROJECTION` 2,457、`OAR QUERY/CORRECTION/COND` 2,250/318/209、`SCOPY GEOMETRY` 8,877、`DAC TRACE/DAC OBSERVED` 391/93、`ANIMATION DECISION/LOAD/REBIND/EFFECT-REV/HANDOFF/PANEL/TORCH` 659/702/247/96/111/114/20、`SCOPY SOURCE-NODE/SNAPSHOT/DIFF` 1,020/68/68；`WINDOW` 0、`SOURCE TRANSIENT` 0。`SOURCE TIMELINE` 1,093 行：node-delta 605（added 520 + summary 85）、variable 241（transient 182 + 值变化 59）、clock-sample 188、nodes 46、graph-census 4、window-open 2、window-closed 2、probe 2、arm-requested 2、invalidated 1；无 pose-snapshot/claim/selector-miss。
- `ANIMATION QUERY` 189：target `staff` 99、`1h` 48、`none` 16、`magic` 8、`shield` 7、`torch` 5、`bow` 4、`crossbow` 2；pending-action `weapon-idle` 149、`equip` 24、`unequip` 16；reason `boundary` 102、`request` 65、`interrupt` 17、`refresh` 5。

### 14.2 F7 世界窗口（2 次，均 `mode=transient`、`reason=expired`）

| 窗口 | arm-requested / census / window-open | 关闭 | 采样统计 | 关闭后窗口外事件 |
| --- | --- | --- | --- | --- |
| W1 | 18:16:41.026 / 18:16:41.047 `found=1 shown=1 selector='DefaultFemale' origin=selector chosen=0`；index=0 `name='DefaultFemale' words=652 nodes=106 selected=yes`；window-open `words=652 nodes=106 seconds=20 request=0` | 18:17:01.049 `reason=expired lines=158 snapshots=0 clocks=100 capture-lines=100 snapshot-dropped=0 clock-dropped=0 line-dropped=0` | node-delta added 286 行（100 个不同名）；clock-sample 100；transient 变量 93 | 关闭后 +0.468 s `CharacterManager equipment rev5/6 equipped=false`（18:17:01.517）；+1.368 s rev7 false；之后 18:17:14.104 rev8 true、18:17:22.028 rev9/10 true（均落在窗口外） |
| W2 | 18:19:27.254 / 18:19:27.270 `found=1 shown=1 selector='DefaultFemale' origin=selector chosen=0`；index=0 `name='DefaultFemale' words=652 nodes=111 selected=yes`；window-open `words=652 nodes=111 seconds=20 request=0` | 18:19:47.276 `reason=expired lines=129 snapshots=0 clocks=88 capture-lines=88 snapshot-dropped=0 clock-dropped=0 line-dropped=0` | node-delta added 234 行（96 个不同名）；clock-sample 88；transient 变量 89 | 关闭后 +0.108 s `ANIMATION QUERY request=11 reason=boundary target=shield`（18:19:47.384）；+1.230 s 面板关；+5.283 s 再次开包；+6.581 s `CharacterManager rev21/22 equipped=true`；+6.762 s req13 equip staff |

- `selector-miss-fallback` 全文 0 次（两次均 `found=1 chosen=0`，未走 fallback）。
- 两次 `probe` 初值：W1 `iRightHandType=1 iLeftHandType=9 Is1HM=0 i1HMState=0`（L344）；W2 `iRightHandType=8 iLeftHandType=10 Is1HM=0 i1HMState=0`（L2096）。
- 窗口关闭后 `dropped` 全 0（`snapshot-dropped=0 clock-dropped=0 line-dropped=0`），但 `snapshots=0`——`SourcePoseCapture=true` 未产生任何 `pose-snapshot` 行。
- **transient 变量（182 行）**：`IsEquipping` 0->1×8 / 1->0×8；`IsUnequipping` 0->1×3 / 1->0×3；`currentDefaultState` 0->10×2、0->11×3、1->10×2、1->12×1、10->1×4、11->2×4、12->0×1、13->0×2、2->11×1、2->13×2；`iRightHandType` 0->1×1、1->0×1、8->0×1；`iLeftHandType` 0->10×1、10->0×1；`iRightHandEquipped` 0->1×3、0->8×3、1->0×2、8->0×2；`iLeftHandEquipped` 0->10×3、0->9×2、10->0×2、9->0×1；`iMagicEquipped` 0->1×5、1->0×3；`iState` 0->9×8、9->0×6；`bMLh_Ready` 0->1×8、1->0×6；`bMRh_Ready` 0->1×8、1->0×6；`bVoiceReady` 0->1×8、1->0×8；`bAttached` 0->1×5、1->0×5；`bIsInMT` 0->1×3、1->0×5；`bIdleBeforeConversation` 0->1×3、1->0×5；`PitchOverride` 0->1×4、1->0×4；`IsAttackReady` 0->1×4、1->0×3；`bHeadTracking`/`PitchManualOverride`/`bEquipUnequip`/`iEquippedItemState` 各一对。**无 `bWantMountedWeaponAnims` transient 行**。
- **node-delta**：520 行 `kind=added`（143 个不同名），85 行 `kind=summary`（summary 合计 `added=520 removed=516`）；无 `kind=removed` 明细行。关键名：`H2H_Equip` 1（L696，18:16:52.343，W1）、`1HM_Equip` 1（L816，18:16:56.172，W1）、`1HM_Unequip` 1（L476，18:16:45.810，W1，另有 `1HM_UnequipMSG` 1）、`WeapEquipRoot` 4、`WeapEquip.hkb` 4、`WeapEquipBFR` 4、`WeapEquipModifierGenerator` 4、`1HM_Idle` 4、`MLh_Idle` 5、`MRh_Idle` 0、`H2H_Idle` 0；精确名 `WeapEquip` 0（以 `WeapEquipRoot`/`WeapEquip.hkb` 等出现）。W2 另含 `Magic_Equip_Behavior` 4、`StaffRightEquip` 3、`MRh_Equip_Standing_Behavior` 3、`MRhShield_Equip` 2、`MRh_Unequip` 2、`MagicForceEquipLeftOnly_EEM` 1 等。
- **clock-sample**：188 行（W1 100、W2 88），`found` 分布 1–5；`H2H_Equip.hkx` 6 条（18:16:52.422–18:16:53.412，L725/734/737/739/740/790），`1HM_Equip.hkx` 20 条、`1HM_Unequip.hkx` 10 条、`StaffRight_Idle.hkx` 145 条、`1HM_Idle.hkx` 76 条、`Shd_BlockIdle.hkx` 74 条、`MLh_Idle.hkx` 65 条。

**样例（W1 census / open / close）：**

```
[18:16:41.047] [33388] [I] SOURCE TIMELINE graph-census actor=00000014 found=1 shown=1 selector='DefaultFemale' origin=selector chosen=0
[18:16:41.047] [33388] [I] SOURCE TIMELINE graph-census index=0 name='DefaultFemale' words=652 nodes=106 selected=yes
[18:16:41.047] [33388] [I] SOURCE TIMELINE window-open actor=00000014 words=652 nodes=106 seconds=20 mode=transient request=0
[18:17:01.049] [33388] [I] SOURCE TIMELINE window-closed reason=expired lines=158 snapshots=0 clocks=100 capture-lines=100 snapshot-dropped=0 clock-dropped=0 line-dropped=0
```

**样例（W1 transient 变量 / node-delta / clock-sample）：**

```
[18:16:42.334] [33388] [I] SOURCE TIMELINE variable index=110 name='IsEquipping' 0->1 mode=transient
[18:16:42.334] [33388] [I] SOURCE TIMELINE variable index=113 name='currentDefaultState' 0->10 mode=transient
[18:16:52.343] [33388] [I] SOURCE TIMELINE node-delta kind=added tsc=94662756711247 index=0 clone=0x1f1f32b3e00 clone-id=30885 template=0x1f1b5bc7ba0 template-id=30885 copy=1 active-count=128 name='H2H_Equip' template-name='H2H_Equip'
[18:16:52.422] [33388] [I] SOURCE TIMELINE clock-sample actor=00000014 frame=590 ms=11375 found=4 entries='H2H_Equip.hkx:0.0780|MLh_Idle.hkx:0.0780|1HM_Idle.hkx:0.0780|SCAR_1hmReadyDummy.hkx:0.3302'
```

### 14.3 v239 左臂层回归与操作覆盖

- `ANIMATION TORCH` 20 行：**18 条 `outcome=composed` + 2 条 `outcome=layer-refresh`**（req43 18:21:55.225、req44 18:21:56.200，均 `dac-request=42`）；无 `body-only`/`arm-base-unavailable`；18 条 composed 全部 `mask=left-arm`。
- TORCH composed 按请求：req1/2/3/4/15/16 各 1、req21 2、req41 3、req42 1、req44 1、req45 1、req46 3、req47 1。body 分布：`1hm_idle.hkx` 12、`staffright_idle.hkx` 2、`1hm_unequip.hkx` 2、`shd_equip_1hmout.hkx` 1、`1hm_equip.hkx` 1；arm 分布：`tor_1hmpose.hkx` 10、`mlh_Idle.hkx` 6、`mlh_idle.HKX` 2。
- 可识别操作段：req1–3 剑+左法术待机（body `1hm_idle.hkx` + arm `mlh_Idle.hkx` Smooth Moveset Loop2）；req4 右手杖+左法术（`staffright_idle.hkx` + `16031907\mlh_idle.HKX`）；req5/63 杖+盾（`ShdEquip`、`shd_equip_1hmout.hkx`、TORCH 在 req41 首次以 `shd_equip_1hmout.hkx`+`tor_1hmpose.hkx` 出现）；req9/15 `MagicForceEquipLeft`、req13 `MagicForceEquipRight`、req20 `WeapOutLeftReplaceForceEquip`（`mrh_and_mlh_forceequip.hkx`）、req25/27 `WeapOutLeftReplaceForceEquip`（`mlh_equip.hkx`）、req29/31/40 `WeapOutRightReplaceForceEquip`（`1hm_equip.hkx`）；req33–39 双持法杖（`staffright_idle.hkx`）；req35 左手杖卸装 `stf_equip.hkx reversed=true`；req41–47 单手+火把（`tor_1hmpose.hkx`，`torchEquip` 命中资源探针）；req49–61 空手/弓/弩/斧/锤/匕首（`h2h_idle`/`bow_equip`/`crossbow_equip`/`Axe_equip`/`Mac_equip`/`dag_equip`，req60 弩卸装 `crossbow_equip.hkx reversed=true`）；req62–70 剑+盾（`state=5` 段）。
- `ANIMATION HANDOFF` 111：action `equip` 24、`unequip` 14、`weapon-idle` 73；`reversed=true` 仅 2（req35 `stf_equip.hkx`、req60 `crossbow_equip.hkx`），其余 109 `reversed=false`；source `duration-midpoint` 80、`weaponDraw` 17、`weaponSheathe` 13、`duration-end` 1。
- `ANIMATION DECISION` 659：pending-choice 189、accepted-handover 111、boundary 103、effect-revision 96、accepted-same-asset 78、waiting-goal-leave 41、waiting-goal-enter 41。
- `ANIMATION PANEL` 114：24 条 `logical` 与 `bound` 不同，其中 12 条 basename 不同：req19 `mlh_idle.HKX` vs `1hm_idle.hkx`（§13 已记录的 magic 绑定差异）；req33/34/36/38/39 `staffright_idle.hkx` vs `staff_idle.hkx`；req49/52/54/56/58/61 `h2h_idle.hkx` vs `1hm_turnleft60.hkx`（`Smooth Moveset - Unarmed\Unarmed Combat idle start\1hm_turnleft60.hkx`，本轮新见）；其余 12 条为同 basename 不同 OAR 候选路径（如 `1hm Equip Base` vs `1hm Base`、`1hm Non-Combat idle Loop2` vs `1hm Shield…`）。
- `PANEL CLIP PROJECTION` 中 `outcome=unavailable` 20 条（10 个请求 ×2：`unequip-route-unavailable` req7/24/26/37/49/65；`ambiguous-base` req22/33/36/38）；`declined` 0、`selector-miss` 0；无 `[E]`/崩溃。
- 新组合/异常：左手杖卸装 `stf_equip.hkx` 与弩卸装 `crossbow_equip.hkx` 出现 `reversed=true`（方向正确）；火把左臂层 `tor_1hmpose.hkx`（index 1590）为本轮新增；盾装备 `shd_equip_1hmout.hkx`（index 12862）与 `ShdEquip` 探针命中为本轮新增；`h2h_idle` 绑定到 `1hm_turnleft60.hkx` 的 PANEL 差异值得后续核对（是否 OAR 候选/子图路径）。

**样例（TORCH req41 / req46）：**

```
[18:21:44.233] [33388] [I] ANIMATION TORCH actor=00000014 request=41 outcome=composed body='data\meshes\actors\character\animations\OpenAnimationReplacer\Left hand equipment swap\Shield\shd_equip_1hmout.hkx' arm='Animations\tor_1hmpose.hkx' index=1590 mask=left-arm time=0.000
[18:22:00.776] [33388] [I] ANIMATION TORCH actor=00000014 request=46 outcome=composed body='data\meshes\actors\character\animations\OpenAnimationReplacer\Smooth Moveset - 1hm\1hm Equip Base\1hm_equip.hkx' arm='Animations\tor_1hmpose.hkx' index=1590 mask=left-arm time=0.000
```

### 14.4 扩充装备样本与 3A 资源探针

- **default-object（43645）**：189 行，`resolved=true` 182、`resolved=false` 7。`resolved=true` 事件：`Magic_Equip` 75（dobj=67/object=78511/`ActionDraw`/action-index=58）、`WeapEquip` 74（同 67/78511/58）、`Unequip` 16（dobj=68/object=289711/`ActionSheath`/2）、`WeapOutRightReplaceForceEquip` 7（dobj=81/object=175601/`ActionForceEquip`/38）、`WeapOutLeftReplaceForceEquip` 4（81）、`ShdEquip` 2（81）、`MagicForceEquipLeft` 2（81）、`MagicForceEquipRight` 1（81）、`torchEquip` 1（81）。dobj 合计：67=149、68=16、81=24（含 7 条 unresolved）。
- **`resolved=false` 7 条**（均 `dobj=81 object=175601 object-editor='ActionForceEquip' action-index=38 resolved=false event='' action=equip source-drawn=false`）：req4 L1537/1538（18:19:09.615）、req50 L24888/24889（18:22:12.756）、req53 L27156/27157（18:22:50.997）、req55 L30220/30221（18:22:59.802）、req57 L30977/30978（18:23:09.087）、req59 L31741/31742（18:23:16.798）、req62 L33582/33583（18:23:27.719）。条件一致：全部 `source-drawn=false`（收鞘态）且为 `equip`；与 §13“81 只在持出态命中”一致。
- **`ANIMATION NATIVE RESOURCE` 182 行，全部 `phase=result`；0 条 `phase=gate`、0 条 `outcome=exception`**。`queried=false count=0` 179 条；**`queried=true count=1` 3 条**（均为 `project='DefaultFemale'`、`dobj=81`）：

```
[18:19:14.038] [33388] [I] ANIMATION NATIVE RESOURCE actor=00000014 request=5 phase=result project='DefaultFemale' event='ShdEquip' dobj=81 queried=true count=1 ids=[94bf43b8:hk:b6aaba92]
[18:22:00.757] [33388] [I] ANIMATION NATIVE RESOURCE actor=00000014 request=46 phase=result project='DefaultFemale' event='torchEquip' dobj=81 queried=true count=1 ids=[542d3dbf:hk:b6aaba92]
[18:23:30.338] [33388] [I] ANIMATION NATIVE RESOURCE actor=00000014 request=63 phase=result project='DefaultFemale' event='ShdEquip' dobj=81 queried=true count=1 ids=[94bf43b8:hk:b6aaba92]
```

- 其余 179 条全部 `queried=false count=0 ids=[]`（含全部 dobj=67 的 `Magic_Equip` 75 + `WeapEquip` 74、dobj=68 的 `Unequip` 16，以及 dobj=81 的 `WeapOutRightReplaceForceEquip` 7、`WeapOutLeftReplaceForceEquip` 4、`MagicForceEquipLeft` 2、`MagicForceEquipRight` 1）。**结论：3A 资源探针不再是“全 0”——43625 key 路径对 dobj=81 的 `ShdEquip`/`torchEquip` 命中（count=1，返回 12 字节 BSResource::ID）；但 dobj=67/68 的 165 条仍全部未命中**。
- **`101-weapon-state` 分布**：`0` 53、`3` 117、**`5` 12**（kSheathing 首次出现）。12 条 `state=5` 全部在 req64–70（18:23:36.615 L35300 至 18:23:56.669 L41305），且全部 `101-drawn=true real-drawn=true`；组合：`597-left=10 597-right=1` + `iRightHandType=1,iLeftHandType=10` 7 条；`597-left=0 597-right=1` + `iRight=1,iLeft=0` 1 条；`597-left=10 597-right=0` + `iRight=0,iLeft=10` 4 条。
- **drawn 配对一致性**：182 条 condition-sources 与 default-object 顺序配对：`source-drawn` vs `101-drawn` **0 不一致**；`101-drawn` vs `real-drawn` **0 不一致**；`virtual-drawn` vs `101-drawn` **0 不一致**；配对值 129 true / 53 false（default-object 全部 189 行为 129 true / 60 false；`ANIMATION QUERY source-drawn` 129/60，`projected-drawn` 189/189 true）。`ANIMATION WORLD drawn`：70 行中 true 41 / false 29（reason `equipment` 53＝29/24，`panel-open` 17＝12/5）。`664-highprocess=unread` 182/182 恒为 unread。
- **`H2H_Equip` / `dobj=82`**：`H2H_Equip` 仅出现在世界侧 `node-delta`（L696，1 条）与 `clock-sample`（6 条，`H2H_Equip.hkx`），**探针 `ANIMATION NATIVE QUERY/RESOURCE` 中 0 次**；`dobj=82` 全文 0 次（探针按设计不查询 82）。

**样例（default-object / unresolved / state=5）：**

```
[18:19:14.038] [33388] [I] ANIMATION NATIVE QUERY actor=00000014 request=5 source-generation=1 phase=default-object dobj=81 object=175601 object-editor='ActionForceEquip' action-index=38 resolved=true event='ShdEquip' action=equip target=standing bases='' panel-hands=(00029b73,0001394b) previous-hands=(00029b73,00043324) source-drawn=false projected-drawn=true hand-override=false override-hands=(00000000,00000000)
[18:19:09.615] [33388] [W] ANIMATION NATIVE QUERY actor=00000014 request=4 phase=result dobj=81 outcome=unresolved event-out-discarded=true
[18:23:36.615] [33388] [I] ANIMATION NATIVE QUERY actor=00000014 request=64 phase=condition-sources 597-left=10 597-right=1 101-weapon-state=5 101-drawn=true real-drawn=true 675=[bWantMountedWeaponAnims=0,iRightHandType=1,iLeftHandType=10] 664-highprocess=unread panel-old-left=0 panel-old-right=0
```

### 14.5 与 §13 的差异

| 项目 | §13（3A 第一轮） | §14（补采） |
| --- | --- | --- |
| 日志/大小/时段 | 3,465 行 / 912,003 B / 14:38–14:42 | 41,789 行 / 11,898,139 B / 18:11–18:23 |
| 请求 / 面板开包 | 9 / 3 | 70 / 17 |
| F7 世界窗口 | 0 | 2（均 `expired`，20 s；DefaultFemale，106/111 nodes） |
| `ANIMATION NATIVE QUERY` | 61（DO 21 / CS 19 / VC 19 / result 2） | 560（DO 189 / CS 182 / VC 182 / result 7） |
| `ANIMATION NATIVE RESOURCE` | 19（全 count=0） | 182（179 count=0 + **3 count=1**） |
| `ANIMATION QUERY` / `WORLD` | 21 / 9 | 189 / 70 |
| `ANIMATION TORCH` | 8（全 composed） | 20（18 composed + 2 layer-refresh） |
| `101-weapon-state=5` | 0 | 12（req64–70） |
| `H2H_Equip` 世界节点 | 0 | 1（+ clock-sample 6） |
| `PANEL CLIP PROJECTION` | 353 | 2,457 |
| `OAR QUERY/CORRECTION/COND` | 627/151/32 | 2,250/318/209 |
| `SCOPY GEOMETRY` | 1,099 | 8,877 |
| `DAC TRACE/OBSERVED` | 108/18 | 391/93 |
| `SCOPY SOURCE-NODE/SNAPSHOT/DIFF` | 135/9/9 | 1,020/68/68 |

v240 修复在本轮保持有效：drawn 三源（`source-drawn`/`101-drawn`/`real-drawn`）0 不一致，`ANIMATION WORLD drawn` 有 41 true/29 false 实测值，`state=5` 时 `101-drawn=true`。

### 14.6 覆盖/未覆盖清单与是否再次上机补采

**已覆盖**：
- F7 世界窗口 2 次（DefaultFemale；node-delta/variables/clock-sample 完整；无 dropped；`H2H_Equip` 世界侧新增与时钟采样；`selector-miss-fallback` 未触发）。
- v239 左臂层回归：18 composed + 2 layer-refresh，`tor_1hmpose.hkx` 火把层、`shd_equip_1hmout.hkx` 盾、`stf_equip.hkx`/`crossbow_equip.hkx` reversed=true、双持法杖、弓/弩/斧/锤/匕首/空手；无 `[E]`/崩溃。
- 扩充装备样本：70 请求、189 default-object、182 RESOURCE；覆盖 WeapEquip/Unequip/ShdEquip/torchEquip/MagicForceEquipLeft/Right/WeapOutLeft/RightReplaceForceEquip；`dobj=81` 命中 3 次；state 5 出现。

**未覆盖/仍缺**：
- `pose-snapshot` 仍为 0（两窗口均 `snapshots=0`），`SourcePoseCapture=true` 未产出姿态快照；若需要姿态快照，仍缺。
- `selector-miss-fallback` 0（`found=1` 未触发），fallback 分支仍未验证。
- F7 窗口边界外的换装：W1 关闭后 +0.468 s 起仍有 `CharacterManager equipment` 变更；W2 关闭后 +0.108 s 有 boundary query、+6.76 s 起继续 equip。窗口内未覆盖这些操作；若需“纯窗口内换装”样本，需要重采。
- 3A key 路径仅 3/182 命中（全是 dobj=81 的 `ShdEquip`/`torchEquip`）；dobj=67/68 的 165 条全部 `queried=false count=0`，43625 对 67/68 的 key/表项原因未查清；虚拟手型仍未进入引擎（本轮仍是真实 Actor 手型）。
- `664-highprocess` 恒 unread；`bWantMountedWeaponAnims` 未出现在 transient 变量行；`dobj=82` 按设计未查。

**判断**：本轮已完成“F7 世界窗口 + v239 回归 + 装备样本扩充”的主要目标，**不需要为 3A 资源探针再盲目补采**；下一步应基于本轮 3 条 `count=1`（dobj=81 `ShdEquip`/`torchEquip`）离线复核 32628/32665 的 key/表项对 dobj=67/68 不命中的原因（已见 §15：43625/32628/32665/32633 ABI 与返回路径已离线复核，第二轮 `phase=diag` + `phase=project-dump` + 合成手型矩阵探针已构建并部署、等待上机）。仅当必须验证 `pose-snapshot`、`selector-miss-fallback` 或“纯窗口内换装”时，才需要再做一次针对性上机（建议提前确认 `SourcePoseCapture` 的触发条件并在窗口内执行目标换装）。

### 14.7 归档

- 日志：`CharacterPanel-M2-3a-supplement-run-20261220.log`（41,789 行，11,898,139 B，sha256 `414a74c27c6d4336aa5dcb3b018b17d85091decbbf6f8213ce55bec01bd154db`）
- INI：与 [CharacterPanel.3a-round1.ini](CharacterPanel.3a-round1.ini) 逐字节一致（sha256 `31506165d7ddd1ef926d848acceba52b0e896480edf2abe5e5ec7f8de0df22a6`），未新增副本
- 部署 DLL：sha256 `b2cbaaa457a6e87565e8302cd5b71505fcc672f50300161a5d21ed230601d928`
- 原始日志位置：`Documents/My Games/Skyrim Special Edition/SKSE/CharacterPanel.log`

## 15. 阶段 3A 第二轮探针（诊断 + 记录表 dump + 合成手型矩阵）— 构建与部署（2026-12-20）

实现提交：`081b583` `feat(native-query): add stage-3A round-2 diagnostic and hand-type matrix probe`（6 文件：`src/animation/settings.h`/`settings.cpp` 新增 `NativeQueryMatrixProbe`，`src/animation/native_query_policy.h`、`src/animation/native_query_probe.cpp` 诊断/dump/矩阵，`tests/native_query_probe_test.cpp` 扩到 9 用例，`config/CharacterPanel.ini` 加注释与默认 `NativeQueryMatrixProbe=false`）。本构建**只增加只读诊断与合成查询**，不改变面板换装行为；**本节记录构建/部署状态，尚无本轮上机日志**（结果回来后另起 §16 或在此补记）。

### 15.1 离线复核结论摘要（2026-12-20，AE 1.6.1170）

**ABI 与关键路径（地址库/`analysis.json` 已核对）**：

- **`43625`**：`bool f(Actor* rcx, BSFixedString* project rdx, int32_t* dobj r8, BSResourceList* out r9)`。先 `43645` 解析事件；`dobj==0x43`(67) 或 `0x51`(81) 才经 `39195/39196→14220` 取左右手图类型并用 `FixedStrings` 的 `iLeftHandType`/`iRightHandType` 构成 2 条 16B 记录（`{BSFixedString name; int32 value; pad}`），再调 `32628(rcx=table [0x3138D58], rdx=project*, r8=event*, r9=filterRecords*, stack5=out)`；`dobj==0x16E`(366) 跳过 43645 直接进 32628 空事件路径（面板不调用 366）。**`rdx=project BSFixedString*` 原样透传给 `32628` 的 `a2`，`rdx` 类型与容器用法正确**——`43625` 的 `rdx` 是 `BSFixedString*`，不是 Actor/其他结构。
- **输出容器 ABI**：0x20 字节，`allocator@+0x00 (0)` / `data@+0x08` / `cap@+0x10` / `size@+0x18`；`68160` 只把 `+0x18` size 清 0（`+0x00..+0x17` 由零初始化调用方填充），`68175` 释放 data；元素 12B（`BSResource::ID` = `file u32 @+0, ext[4] @+4, dir u32 @+8`）。探针已按此布局初始化与释放，与 `13106` 镜像一致。
- **`32628(rcx=table, rdx=project*, r8=event*, r9=filterRecords*, stack5=out)`**：调用 `32665(project, event, table+8, filter, 0, &outInt)`；返回 `32665!=null`（false 路径语义：表/项目键未命中）；命中后写 `outInt`，再 `32660(record+0x30, out)` 把 12B `BSResource::ID` 追加到调用方容器。探针 `phase=result` 即此返回值。
- **`32665`**：用 `[project]` qword（`BSFixedString::_data` interned 指针）做 **CRC32 哈希**与 **qword 指针身份比较**（`0xCC8460` 与 `RE::detail::GenerateCRC32` 一致：poly `0xEDB88320`、初值 0、无最终异或）；桶掩码 `& (bucket_count-1)`、桶数组 `table+0x30`、桶步长 `0x18`、链 next@`+0x10`、哨兵 `table+0x20`；命中后 `*outInt` = 记录总数（`[value+0x10]`），再调 `32633(valueContainer, &event, 0, filter)`。
- **`32633`**：在 `0x88` 步长记录中按 `_data` 指针比较事件名数组（`flags<0` 时名字内联于记录 `+0x08`）；`+0x28` 参数数>0 时用 `+0x18` 参数数组 `{name_ptr, lo, hi}` 做区间过滤 `lo <= value <= hi`（filter 容器：`+0x08 data`、`+0x18 size`，元素 0x10 = `{name qword, value i32}`）；返回记录 index 或 -1。
- **`32660`**：把命中记录 `+0x30` 的 12B `BSResource::ID` 列表追加到 out 容器（`0xCC6890`）；`43625` 返回值的全部 false 路径：`[0x3138D58]==0`（ID 401554）、`[0x3138E90]==0`（ID 401579；`dobj!=0x16E` 时）、`43645==false`、`32628==false`。地址库校验：ID 401554=0x3138D58、401579=0x3138E90，43625/43645/32628/32665/32633/32660/68160/68175 与 AE 1.6.1170 地址库及 `analysis.json` 一致。`BSFixedString` 仅单 `_data` 指针 8B，interned 字符串长度在 `_data-8` 低 24 位。
- **最可能 false 原因（待 §16 实测确认）**：§14 的 179 条 `queried=false` 中，`43645==false` 已由 `phase=result` 的 7 条 unresolved 区分；其余 resolved=true 的仍 false 落在 `32628/32665`：① `project='DefaultFemale'` 的 interned `_data` 指针不是 `32665` 一级 map 的 key（如 key 是项目其它字符串/路径/哈希而非项目名）；② 命中但 `32665` 的记录表 `32633` 事件名/参数过滤未匹配（事件名大小写、参数区间 `iLeftHandType/iRightHandType` 不满足）；③ 表内无该事件记录。本轮 `phase=diag` 同时给出 `map-hit`/`records`/`record-ptr`/`record-hit` 与 `slot-found/reason/buckets/sentinel`，`phase=project-dump` 给出记录表项名与参数区间，`phase=matrix` 直接绕开 43645 记录构造、按 0..12 全网格扫描 `iLeftHandType/iRightHandType` 过滤条件，可区分“表里根本没有该事件”与“参数区间不满足”。

**资源 ID 反查（离线，高置信度）**：`BSResource::ID` 的 `file` = 小写文件名去扩展名的 CRC32；`dir` = 小写、`\` 分隔、从 `meshes\` 开始、无末尾反斜杠、不含 `data\` 的目录 CRC32；`ext` 存明文 `"hkx\0"`。CRC32 为 `RE::detail::GenerateCRC32`（反射 CRC32 poly `0xEDB88320` 初值 0 无最终异或）。验证样例：`crc32("meshes\\actors\\character\\animations")=0xb6aaba92`、`crc32("shd_blockidle")=0x94bf43b8`、`crc32("tor_idle")=0x542d3dbf`。§14 的 3 条命中反查结果：

| 事件（§14） | req / dobj | 12B ID | 反查路径 | 说明 |
| --- | --- | --- | --- | --- |
| `ShdEquip` | req5/req63，dobj=81 | `94bf43b8:hk:b6aaba92` | `meshes\actors\character\animations\shd_blockidle.hkx` | 是 `Shd_BlockIdle` 待机 clip，**不是** `shd_equip_1hmout.hkx` |
| `torchEquip` | req46，dobj=81 | `542d3dbf:hk:b6aaba92` | `meshes\actors\character\animations\tor_idle.hkx` | 是 `Tor_Idle` 待机 clip，**不是** `tor_1hmpose.hkx` |

其余 179 条 `queried=false count=0`（含 dobj=67/68 的 165 条）无 ID 可反查。

### 15.2 新探针设计与日志格式（`NativeQueryMatrixProbe`，默认 false）

**以下为 round2 历史设计（commit `081b583`；1800 字节/64 条 `project-dump`、`matrix-name-ptrs`/`matrix-summary` 等）。当前 v241 探针改为逐行 `project-record`（最多 512 行）、`filter=empty` 诊断与合成 filter 2/3 项对比（`hits-two`/`hits-three`/`gained`/`lost`），见 [v241 归档](../native-query-onsite-v241-20261223/README.md)。**

- **总开关**：`[Experiment] NativeQueryMatrixProbe=false`（仍需 `NativeQueryProbe=true` + `NativeQueryResourceProbe=true`；启动日志新增 `EXPERIMENT setting NativeQueryMatrixProbe={}`）。`phase=diag` 与 `phase=project-dump` 在 `NativeQueryResourceProbe=true` 时即输出（无需矩阵开关）；`phase=matrix*` 仅 `NativeQueryMatrixProbe=true` 且 43625 `queried=false` 时运行。
- **`phase=diag`**（每条 `ANIMATION NATIVE RESOURCE` 一次，紧跟在 `phase=result`/释放 out 之后）：`project-data=0x…`、`event-data=0x…`（两个 `BSFixedString::_data`）、`db=0x…`（`[0x3138D58]` 表指针）、`data-global=0x…`（`[0x3138E90]`，判断是否为 dobj 专用表）、`map-hit=`、`records=`（`32665` 第六参数 outInt，未命中为 -1）、`record-ptr=0x…`、`record-hit=`、`slot-found=`、`reason=`、`buckets=0x…`、`bucket-count=`、`sentinel=0x…`（探针只读走 32665 的桶/链/哨兵路径，全部解引用前 `readable`）。
- **`phase=project-dump`**（每项目每会话一次，成功/未命中各一次；最多 64 条记录 / 1800 字节 items）：`project='…' dobj=… map-hit=… value=0x… records=N dumped=M truncated=… reason=… items=[evt1|evt2;param=name:lo..hi || evtN;…]`。记录步长 0x88，名字/参数都是 interned `BSFixedString`（读 `_data-8` 低 24 位长度，只显示可打印 ASCII），`flags<0` 内联名字；超出预算时 `truncated=true` 且保留已读 items；未命中项目记 `map-hit=false value=0x0 records=0 items=[] reason=…`。**dump 是只读快照，不缓存跨会话**。
- **`phase=matrix-name-ptrs`**（每会话一次）：`left=0x… right=0x…` 为 `FixedStrings` 里 `iLeftHandType`/`iRightHandType` 的 `_data` 指针，供核对 filter record 名字键。
- **`phase=matrix`**：每组合 169 次（`left/right` 0..12 全网格，`count=0` 只记命中行，**只打印命中** `hit=true count= ids=[…]`）；`phase=matrix-summary tested= hits=` 汇总；`phase=matrix skipped` 分 `reason=already-queried`（43625 已 `queried=true` 的 ShdEquip/torchEquip 等）、`duplicate`（同一 `event|dobj` 组合第二次进入只记一次 skipped）、`session-cap`（每会话最多 12 个不同 `event|dobj` 组合）；`phase=matrix gate admitted=false reason=…`（FixedStrings 缺失/表或键缺失/name 指针无效）。
- **安全约束**：全部只读；不调用 `13106/63468/41557`，不写玩家/图/变量，不派发；所有指针解引用前先 `readable()`（`VirtualQuery` 检查 MEM_COMMIT 且无 PAGE_GUARD/PAGE_NOACCESS）；`out` 容器每次 `68160` 初始化、`68175` 释放；矩阵异常被捕获并记 `phase=matrix … outcome=exception`。`matrix` 仅在 `queried==false` 时运行；`queried==true` 只记 `skipped reason=already-queried`。
- **离线测试**：`run_native_query_probe_test.bat` → `native query probe: 9 constraint cases passed`（新增 `matrix_grid_and_session_cap_are_bounded`、`resource_container_header_matches_the_engine_layout` 及 `admit_resource_query` 边界）；`run_native_query_test.bat` → `native query policy: 10 negative/context cases passed`；既有 `animation_controller_test`/`animation_repair_test` 通过。

### 15.3 构建与测试（2026-12-20 23:43:27 +0800）

| 产物 | 大小（字节） | SHA-256 |
| --- | --- | --- |
| `build/Release/CharacterPanel.dll` | 2,452,480 | `16a155b21a5bc012ab0b9c8b223f584b07a2e50f4e86fe2e35db57c473f8ce9c` |
| `build/Release/CharacterPanel.pdb` | 39,440,384 | `75cc9ad4e43c695a2ac60acd69893cd559b361891ae9916f781f94335968487c` |

- 源码提交 `081b583`（2026-12-20 23:44:04 +0800）；离线测试：`run_native_query_probe_test.bat` = `native query probe: 9 constraint cases passed`；`run_native_query_test.bat` = `native query policy: 10 negative/context cases passed`。
- 本轮未改任何游戏运行时代码路径，只在 `probe_resource_query` 的 `phase=result` 之后追加只读诊断与可选矩阵。

### 15.4 部署状态（2026-12-20 23:47–23:48 +0800）

部署位：`E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\`。

| 文件 | 部署位 SHA-256 | 大小 | 说明 |
| --- | --- | --- | --- |
| `CharacterPanel.dll` | `16a155b21a5bc012ab0b9c8b223f584b07a2e50f4e86fe2e35db57c473f8ce9c` | 2,452,480 | 与 `build/Release/CharacterPanel.dll` 一致（旧部署 `b2cbaaa457a6e87565e8302cd5b71505fcc672f50300161a5d21ed230601d928` 已替换） |
| `CharacterPanel.pdb` | `75cc9ad4e43c695a2ac60acd69893cd559b361891ae9916f781f94335968487c` | 39,440,384 | 与 `build/Release/CharacterPanel.pdb` 一致（旧部署 `d64dcaaded020ed6244108b0484099d44c913ffea677e6e250a5887a38cadec6` 已替换） |
| `CharacterPanel.ini` | `8855b3ed54724f61eae1bd6fd98329304d2eae00e33567b9d4773fe280130f41` | 21,140 | 旧部署 `31506165d7ddd1ef926d848acceba52b0e896480edf2abe5e5ec7f8de0df22a6`；仅在 `NativeQueryResourceProbe=true` 后插入矩阵注释 8 行 + `NativeQueryMatrixProbe=true` 一行，其余与 `CharacterPanel.3a-round1.ini` 逐字节一致 |

- **已归档**：新部署 INI = `docs/diagnostics/native-query-onsite-20261219/CharacterPanel.3a-round2.ini`（SHA-256 `8855b3ed54724f61eae1bd6fd98329304d2eae00e33567b9d4773fe280130f41`，21,140 B，UTF-8/CRLF 与部署位逐字节一致）。它是在 `CharacterPanel.3a-round1.ini`（3A 实验档：`NativeQueryProbe=true`、`NativeQueryResourceProbe=true`、`DetailedAnimationTrace=true`、`SourceTimeline=on`、`SourceTimelineGraph=DefaultFemale`、`SourcePoseCapture=true`、`SourceTransientWatch=true`、`SourceNodeTrace=true`、`PanelClipProjection=true`、`IndependentGraph=off`）基础上加 `NativeQueryMatrixProbe=true`；与仓库默认档 `config/CharacterPanel.ini` 的区别是该默认档所有诊断/实验开关默认关（`NativeQueryProbe/ResourceProbe/MatrixProbe=false`、`DetailedAnimationTrace=false`、`SourceTimeline=false`、`SourcePoseCapture=false`、`SourceTimelineGraph=` 空、`PanelClipProjection=false`），仅用于开箱默认行为，**部署位用的是本轮实验档而非默认档**。
- **关键键核对（部署位 INI）**：`NativeQueryProbe=true`、`NativeQueryResourceProbe=true`、`NativeQueryMatrixProbe=true`、`DetailedAnimationTrace=true`、`IndependentGraph=off`、`SourceTimeline=on`、`SourceTransientWatch=true`、`SourceNodeTrace=true`、`PanelClipProjection=true`（另 `SourceTimelineGraph=DefaultFemale`、`SourcePoseCapture=true` 保持 round1 值）。
- **备份**：旧部署（DLL `b2cbaaa4…` / PDB `d64dcaad…` / INI `31506165…`）已备份到 `E:\SkyrimTools\Proj\CharacterPanel\dist\deploy-backup-3a-round1\`（`dist/` 被 `.gitignore` `/dist/` 整体忽略，不入 git；备份副本哈希与旧部署位逐一一致）。回退时把该目录三文件拷回部署位即可。

### 15.5 上机指引与观察清单

**建议操作（一次开包会话覆盖）**：进游戏开包后，依次做 剑/斧/匕首/钉锤/弩 的装+卸（右手，尽量每类一次 equip + 一次 unequip），再换左手 盾/火把，加若干次空手与左/右手法术（让 `dobj=67/68/81` 的 `WeapEquip`/`Unequip`/`WeapOutRightReplaceForceEquip`/`ShdEquip`/`torchEquip`/`Magic_Equip` 等 event 都出现）；可按需开关面板/切换目标待机。**预计每次 `phase=result` 为 `queried=false` 的首次 event|dobj 组合**会产生：`phase=diag`（每请求一次，即使 `queried=true` 也有）、`phase=project-dump`（每项目每会话仅第一次 `map-hit` 或未命中时一条）、以及 169 行 `phase=matrix` 扫描 + 1 行 `phase=matrix-summary`（仅 `NativeQueryMatrixProbe=true`；大多数组合 `hit=false` 无 `hit=true` 行）。若 `queried=true`（如 §14 的 `ShdEquip`/`torchEquip`），只记 `phase=matrix skipped reason=already-queried`；同一 `event|dobj` 第二次起记 `reason=duplicate`；超过 12 个组合后记 `reason=session-cap`。**每会话最多 12 个组合（169 次/组合）**，超出组合只有 `skipped` 行，属设计上限；一次上机建议保持 ≤12 个不同 `event|dobj` 组合（如只覆盖代表性几类，足够判断 `32665` map 与 `matrix` 网格）。

**重点核对**：
1. `phase=diag` 的 `db=0x3138D58`、`data-global=0x3138E90` 是否非 0；`map-hit` / `records` / `record-ptr` / `record-hit` 是否一致（`map-hit=true` 而 `record-hit=false` 说明 32665 命中但 32633 事件过滤未过；`map-hit=false` 说明 project key/表问题）。
2. `slot-found`/`reason`/`buckets`/`bucket-count`/`sentinel` 是否显示桶链正常（`found=true reason=ok` 或 `reason=miss`/`empty-bucket` 给出明确层级）。
3. `phase=project-dump` 的 `items=[...]` 是否含 `WeapEquip`/`Unequip`/`WeapOutRightReplaceForceEquip`/`ShdEquip`/`torchEquip`/`Magic_Equip` 等事件名，以及 `param=iLeftHandType:…`、`param=iRightHandType:…` 的 `lo..hi` 区间（据此判断实际参数域与虚拟手型矩阵能否命中）。
4. `phase=matrix` 的命中行 `left=.. right=.. hit=true count=.. ids=[…]`（重点是 `WeapEquip`/`Unequip` 下是否有 0..12 网格命中、以及对应 `BSResource::ID` 反查路径）；`phase=matrix-summary` 的 `tested=169 hits=N`；`phase=matrix-name-ptrs` 的左右 `_data` 是否与 `FixedStrings` 一致。
5. 任何 `phase=gate admitted=false`、`outcome=exception` 或崩溃：保留完整日志与游戏现场（`Documents\My Games\Skyrim Special Edition\SKSE\CharacterPanel.log`）。

### 15.6 与 §14 的衔接 / 下一步

- **若 `phase=matrix` 在 `WeapEquip`/`Unequip` 上出现命中**：得到虚拟 `iLeftHandType`/`iRightHandType` 取值到资源 ID 的映射矩阵（可反查 clip 路径），进而与 §14 的 `phase=result`（真实手型/43625 路径）对照，判断引擎 `32628` filter 是否依赖 `iLeftHandType`/`iRightHandType` 以及它们取什么值。
- **若仍全 miss**：用 `phase=diag` 的 `map-hit/record-ptr/record-hit` 与 `phase=project-dump` 的 `items` 判断是 `32665` project key 不命中（表 key 非项目名/路径）还是命中后 `32633` 事件名/参数过滤失败；据此决定下一轮探针（如 `32665` 原生 key 枚举或 `32633` filter 语义细化）。
- **残留待办（本轮不改代码）**：F7 世界窗口 `pose-snapshot=0`（`SourcePoseCapture=true` 未产出快照）；`h2h_idle → 1hm_turnleft60` PANEL 差异（§14 新见）；`101-weapon-state=5` 的 12 条样本与抽取；以及 `bWantMountedWeaponAnims` transient 未出现等 §14.6 列项。本轮只构建部署探针，没有上机结果。


## 16. 阶段 3A 第二轮上机结果（诊断 + 记录表 dump + 手型矩阵）— 2026-12-21

采集时间：2026-12-21 22:10:41–22:18:45（约 8 分 04 秒）；插件版本行 `CharacterPanel v1-2-1-0`（L1/L3），构建身份（L54）`CharacterPanel-scenegraph-v239-left-spell-arm-layer-20261219-109f41e372+dirty-cl94faaed0c6-20261220T045141Z runtime=1-6-1170-0`（v239 源码 + v240 drawn 修复 + 3A 探针；与 §15 预期部署一致）。部署位 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\` 实测 SHA-256：`CharacterPanel.dll`=`16a155b21a5bc012ab0b9c8b223f584b07a2e50f4e86fe2e35db57c473f8ce9c`（2,452,480 B）、`CharacterPanel.pdb`=`75cc9ad4e43c695a2ac60acd69893cd559b361891ae9916f781f94335968487c`（39,440,384 B）、`CharacterPanel.ini`=`8855b3ed54724f61eae1bd6fd98329304d2eae00e33567b9d4773fe280130f41`（21,140 B）——三者与 §15.3/§15.4 记录以及仓库 `build/Release/CharacterPanel.dll`/`.pdb` 完全一致。INI 关键键核对：`DetailedAnimationTrace=true`、`IndependentGraph=off`、`SourceTimeline=on`、`SourceTransientWatch=true`、`SourceNodeTrace=true`、`PanelClipProjection=true`、`NativeQueryProbe=true`、`NativeQueryResourceProbe=true`、`NativeQueryMatrixProbe=true`；部署 INI 与已归档 [CharacterPanel.3a-round2.ini](CharacterPanel.3a-round2.ini) 逐字节一致（同 sha256 `8855b3ed…`），本轮未另存 INI 副本。`skse64.log`（mtime 2026-12-21 22:18:45，171,631 B）L36 `checking plugin CharacterPanel.dll`、L323 `loading plugin "CharacterPanel"`、L325 `plugin CharacterPanel.dll (00000001 CharacterPanel 01020010) loaded correctly (handle 30)`，无加载失败/错误行。日志 [CharacterPanel-M2-3a-round2-run-20261221.log](CharacterPanel-M2-3a-round2-run-20261221.log)（**67,447 行，21,350,743 B**，mtime 2026-12-21 22:18:45 +0800，sha256 `7369f5a86cee3e7b82772b030bf894d36133b13ab56350ac77da0e5b2c242e16`）；原始位置 `Documents/My Games/Skyrim Special Edition/SKSE/CharacterPanel.log`。

### 16.1 运行概览

- 启动打印（L9–L21）：`DIAGNOSTICS setting DetailedAnimationTrace=true`、`EXPERIMENT setting IndependentGraph=off`、`SourceTimeline=on transient=true node-trace=true graph='DefaultFemale' pose-capture=true`、`NativeQueryProbe=true`、`NativeQueryResourceProbe=true`、`NativeQueryMatrixProbe=true`、`PanelClipProjection=true equipped-write=weapon-type`。L65 `22:13:08.456 SOURCE TIMELINE invalidated reason=world-reset`。
- **0 条 `[E]`、无崩溃/异常/`outcome=exception`/`phase=gate`/`phase=matrix gate`**；39 条 `[W]`＝2 条 Studio lights 既有 + 13 条 DAC native preview 既有 + 1 条 `SCOPY PARK diagnostic-threshold=12`（L5589）+ **23 条探针 `ANIMATION NATIVE QUERY phase=result outcome=unresolved`**（全为 dobj=81，见 §16.5）。末行 L67446 `22:18:45.023 Panel menu opening=false revision=6`，紧随 L67447 `ANIMATION actor=00000014 request=64 lifetime reset`，正常关闭、无中断迹象。主线程 `32688`（67,354 行；其余短线程 15264=49、26972=23、19908=18、14664=2）。
- 面板开/关 3 次（开 22:13:55 rev1 / 关 22:16:53 rev2；开 22:16:57 rev3 / 关 22:18:00 rev4；开 22:18:03 rev5 / 关 22:18:45 rev6）。**请求 1–64 连续无缺号**（`ANIMATION NATIVE QUERY` 64 个请求全出现；`ANIMATION NATIVE RESOURCE phase=result` 64 个请求全有值）。
- 行数：`ANIMATION NATIVE RESOURCE` **313**＝`phase=result` 150 + `phase=diag` 150 + `phase=project-dump` 1 + `phase=matrix-start` 3 + `phase=matrix-name-ptrs` 1 + `phase=matrix-summary` 3 + `phase=matrix skipped` 5。**`phase=matrix`（hit=true）0 条、`phase=matrix gate admitted=false` 0 条、`outcome=exception` 0 条、`phase=gate` 0 条**。
- 其他主要 tag 行数：`ANIMATION NATIVE QUERY` 496（`default-object` 173、`condition-sources` 150、`virtual-context` 150、`result` 23）、`ANIMATION QUERY` 173、`ANIMATION WORLD` 64（全 `snapshot=paused-source`：`reason=equipment` 61、`reason=panel-open` 3）、`PANEL CLIP PROJECTION` 3,404、`OAR QUERY`/`OAR CORRECTION`/`OAR COND` 3,167/884/225、`SCOPY GEOMETRY` 7,629、`DAC TRACE`/`DAC OBSERVED` 778/136、`ANIMATION DECISION` 592、`ANIMATION LOAD` 940、`ANIMATION REBIND` 278、`ANIMATION EFFECT-REV` 129、`ANIMATION HANDOFF` 144、`ANIMATION PANEL` 144、`ANIMATION TORCH` 36、`SCOPY SOURCE-NODE`/`SOURCE-SNAPSHOT`/`SOURCE-DIFF` 960/64/64。`WINDOW` 0、`SOURCE TRANSIENT` 0、`window-open`/`graph-census`/`node-delta`/`pose-snapshot`/`clock-sample`/`window-closed` 全 0（本轮未按 F7 开世界图时间线）。

### 16.2 `phase=diag` 分析（150 条，逐请求一一对应）

`phase=diag` 字段样例（L269，req1 `WeapEquip` dobj=67）：

```
[22:13:55.294] [32688] [I] ANIMATION NATIVE RESOURCE actor=00000014 request=1 phase=diag project-data=0x000001d5f9690a18 event-data=0x000001e0c9f71d68 db=0x7ff62238ca20 data-global=0x7ff6223d9560 map-hit=true records=362 record-ptr=0x0 record-hit=false slot-found=true reason=ok buckets=0x1e0c9e30800 bucket-count=64 sentinel=0x7ff6212407d0
```

- **两个全局都不为 0**：`db=0x7ff62238ca20`（`[0x3138D58]` 资源表）与 `data-global=0x7ff6223d9560`（`[0x3138E90]`），150/150 同值；因此 43625 的 `[0x3138D58]==0`/`[0x3138E90]==0` 提前返回路径未触发。`project-data=0x000001d5f9690a18`（`DefaultFemale` 的 interned `_data`，150/150 相同）、`buckets=0x1e0c9e30800`、`bucket-count=64`、`sentinel=0x7ff6212407d0` 恒定；**自检桶链遍历 150/150 `slot-found=true reason=ok`**，与引擎 `32665` 一级 map 结果一致（探针 CRC32/桶/链遍历与 32665 同规则，`map-hit` 恒等于自检 slot 命中）。
- **分布**（150 条 diag 按事件归类，配对同请求的 `phase=result`）：

| event | dobj | diag 条数 | `map-hit` | `records` | `record-ptr` | `record-hit` | `slot-found`/`reason` | `result queried` |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `WeapEquip` | 67 | 113 | true 113 | 362 113 | `0x0` 113 | false 113 | true/ok 113 | false 113 (`count=0`) |
| `Unequip` | 68 | 24 | true 24 | 362 24 | `0x0` 24 | false 24 | true/ok 24 | false 24 (`count=0`) |
| `WeapOutRightReplaceForceEquip` | 81 | 11 | true 11 | 362 11 | `0x0` 11 | false 11 | true/ok 11 | false 11 (`count=0`) |
| `ShdEquip` | 81 | 2 | true 2 | 362 2 | `0x1e0ccb2a400` 2 | true 2 | true/ok 2 | **true 2 (`count=1`)** |

- **关键结论**：
  1. `map-hit=true records=362` 150/150：`32665` 一级 project map 对 `DefaultFemale` 全部命中，表 `value=0x1e0c9dc24e0`，记录总数 362；`record-ptr=0x0` 表示 `32633` 未选到记录（返回 -1），不是 map 未命中。
  2. 2 条 `record-hit=true` 仅 `ShdEquip`（req37 22:16:45.517，req38 22:16:49.611，L27694/L29038），`record-ptr=0x1e0ccb2a400`，`event-data=0x000001e0c9fa9768`；两者 `phase=result` 同刻 `queried=true count=1 ids=[94bf43b8:hk:b6aaba92]`（`shd_blockidle.hkx`，与 §14 相同）。
  3. 其余 148 条（113 `WeapEquip`/67、24 `Unequip`/68、11 `WeapOutRightReplaceForceEquip`/81）变化只在 `event-data`：`WeapEquip=0x1e0c9f71d68`、`Unequip=0x1d5f96ab198`、`WeapOutRightReplaceForceEquip=0x1e0c9de92d8`（各事件全部请求内恒定），均 `map-hit=true` 但 `record-hit=false record-ptr=0x0`，即 **32665 命中项目 map、362 条记录表可读，但 `32633` 事件/参数过滤返回 -1**；不是 project map miss，也不是事件记录不存在（362 条内包含 `WeapEquip`/`WeapOut*ReplaceForceEquip` 等，见 §16.3）。

### 16.3 `phase=project-dump` 内容摘要（1 条，首请求 req1）

只有一条（L270，22:13:55.295），`project='DefaultFemale' dobj=67 map-hit=true value=0x1e0c9dc24e0 records=362 dumped=10 truncated=true reason=ok`；`items` 长度 1,793 字符（`RecordsBudget=1800` 触发截断），日志中实际可见 9 个非空记录（`dumped=10` 为计数器值，末尾多一个 ` || ` 分隔符后 break，见 §16.6 备注）；`truncated=true`：**未到 64 条上限**，是 1800 字节预算先截断；只反映记录表前 10 条（按记录表顺序），不是全表枚举。

已见 `items`（`|` 分隔事件名、`;param=` 为参数区间）：

1. `MagicWeap_ForceEquip|swimForceEquip|WeapEquip|WeapOutLeftReplaceForceEquip|WeapOutRightReplaceForceEquip|WeapSoloEquip; param=iLeftHandType:2..4; iRightHandType:1..4; iWantMountedWeaponAnims:0..0`
2. 同事件集合 `MagicWeap_ForceEquip|swimForceEquip|WeapEquip|WeapOutLeftReplaceForceEquip|WeapOutRightReplaceForceEquip|WeapSoloEquip; iLeftHandType:1..4; iRightHandType:2..4; iWantMountedWeaponAnims:0..0`
3. 同事件集合 `MagicWeap_ForceEquip|swimForceEquip|WeapEquip|WeapOutLeftReplaceForceEquip|WeapOutRightReplaceForceEquip|WeapSoloEquip; iLeftHandType:1..1; iRightHandType:1..1; iWantMountedWeaponAnims:0..0`
4. `MagicWeap_ForceEquip|swimForceEquip|WeapEquip|WeapOutLeftReplaceForceEquip|WeapOutRightReplaceForceEquip; iLeftHandType:9..9; iRightHandType:1..4; iWantMountedWeaponAnims:0..0`
5. `MagicWeap_ForceEquip|swimForceEquip|WeapEquip|WeapOutLeftReplaceForceEquip|WeapOutRightReplaceForceEquip; iLeftHandType:10..10; iRightHandType:1..4; iWantMountedWeaponAnims:0..0`
6. `MagicWeap_ForceEquip|swimForceEquip|WeapEquip|WeapOutLeftReplaceForceEquip|WeapOutRightReplaceForceEquip|WeapSoloEquip; iLeftHandType:0..0; iRightHandType:1..4; iWantMountedWeaponAnims:0..0`
7. `MagicWeap_ForceEquip|swimForceEquip|WeapEquip|WeapOutLeftReplaceForceEquip|WeapOutRightReplaceForceEquip; iLeftHandType:8..8; iRightHandType:1..4; iWantMountedWeaponAnims:0..0`
8. `MagicWeap_ForceEquip|swimForceEquip|torchForceEquip|WeapEquip|WeapOutLeftReplaceForceEquip|WeapOutRightReplaceForceEquip; iLeftHandType:11..11; iRightHandType:1..4; iWantMountedWeaponAnims:0..0`
9. `MagicWeap_ForceEquip|swimForceEquip|WeapEquip|WeapOutRightReplaceForceEquip; iLeftHandType:5..5; iRightHandType:5..5; iWantMountedWeaponAnims:0..0`

**对照关键事件**：`WeapEquip` 出现在全部 9 条可见记录；`WeapOutRightReplaceForceEquip` 全部 9 条；`WeapOutLeftReplaceForceEquip` 前 8 条；`MagicWeap_ForceEquip`/`swimForceEquip` 全部 9 条；`torchForceEquip` 第 8 条；`WeapSoloEquip` 第 1/2/3/6 条。**未出现**：`Unequip`、`ShdEquip`、`torchEquip`、`Magic_Equip`、`MagicForceEquipRight/Left`、`H2H_Equip`（仅 `torchForceEquip`，无 `torchEquip`）。**每条可见记录都带第三个参数 `param=iWantMountedWeaponAnims`（区间 `lo..hi` 均为 `0..0`）**（9/9），所有 `iLeftHandType`/`iRightHandType` 区间在 0..11 内（`2..4`、`1..4`、`9..9`、`10..10`、`0..0`、`11..11`、`8..8`、`5..5`、`1..1`）——覆盖本轮实测 675 的大部分取值（实测 675 出现 `iLeftHandType=9/10/11/12`、`iRightHandType=0..4/7/12`，注意 `12` 不在可见区间内）。

**与 43625 filter 的对照（待验证假设）**：§15.1 复核 `43625` 的 filter 构造为 2 条 16B 记录（`FixedStrings` 偏移 `+0x388`/`+0x390`，即 `iLeftHandType`、`iRightHandType`，容量 2，`r8d=2`）；`32633` 对每条记录的 `+0x28` param_count 与 `+0x18` params 数组逐个匹配（`param +8 = lo`、`+0x0C = hi`，filter 的值需在 lo..hi 内；记录参数未在 filter 中给出时经 `[r14]` manager 解析或 `[rsi+0x80]` 回退，匹配失败返回 `al=0` 即不满足）。**记录有 3 个参数（含 `iWantMountedWeaponAnims`），43625 内部固定只传 2 个**；当时据此判断即便事件名命中（`WeapEquip`/`WeapOutRightReplaceForceEquip`/`WeapOutLeftReplaceForceEquip` 都在记录里），`32633` 的参数检查仍会拒绝（第三参数未在 filter 中提供），并将其视为 148 条 `queried=false` 的首要根因。**该说法目前只是待验证假设**：v241 已改为在探针合成 `run_hand_matrix` 路径里对比 2/3 项 filter，但 D 组原日志已被覆盖、没有业务结果，不能当作已证实；探针不能修改 43625 内部构造的 2 项 filter。另 `iLeftHandType=12` 的区间差异仍需全表核对，矩阵 0..12 全网格也 0 命中说明不只是取值问题。

### 16.4 `phase=matrix*` 结果（3 组合 × 169 = 507 次调用，0 命中）

`phase=matrix-name-ptrs`（L272，每会话一次）：

```
[22:13:55.295] [32688] [I] ANIMATION NATIVE RESOURCE actor=00000014 request=1 phase=matrix-name-ptrs left=0x1e0c9f73ec8 right=0x1e0c9f73e98
```

- `left=0x1e0c9f73ec8`（`iLeftHandType` 的 `_data`）、`right=0x1e0c9f73e98`（`iRightHandType` 的 `_data`），非空、互异；与 `FixedStrings+0x388/0x390` 的字段顺序一致（`iLeftHandType` 在 0x388，`iRightHandType` 在 0x390）。
- **`phase=matrix`（hit=true）0 条**；`phase=matrix-summary` 3 条：
  - L273 `request=1 event='WeapEquip' dobj=67 tested=169 hits=0`（`matrix-start` L271 `origin-queried=false grid=13x13 range=0..12 combos=12`）
  - L411 `request=2 event='Unequip' dobj=68 tested=169 hits=0`（`matrix-start` L410）
  - L32493 `request=41 event='WeapOutRightReplaceForceEquip' dobj=81 tested=169 hits=0`（`matrix-start` L32492）
- **`phase=matrix skipped` 5 条**：L654 req2 `WeapEquip|67 reason=duplicate completed=2`；L1201 req4 `Unequip|68 reason=duplicate completed=2`；L27695 req37 `ShdEquip|81 reason=already-queried`；L29039 req38 `ShdEquip|81 reason=already-queried`；L35165 req43 `WeapOutRightReplaceForceEquip|81 reason=duplicate completed=3`。无 `session-cap`（仅 3 组合 < 12），无 `matrix gate admitted=false`，无 `outcome=exception`。
- **各 `event|dobj` 组合结果清单**：

| 组合 | 43625 `result` | `phase=matrix` 覆盖 | 命中 | 备注 |
| --- | --- | --- | --- | --- |
| `WeapEquip|67` | false count=0（113 条） | 是（req1，169 次） | 0 | 后续请求均 `skipped reason=duplicate` |
| `Unequip|68` | false count=0（24 条） | 是（req2，169 次） | 0 | 后续请求均 `duplicate` |
| `ShdEquip|81` | **true count=1**（2 条，`94bf43b8:hk:b6aaba92`） | 否（`already-queried`） | — | 设计：43625 已命中不跑矩阵 |
| `WeapOutRightReplaceForceEquip|81` | false count=0（11 条） | 是（req41，169 次） | 0 | 后续 req43 `duplicate` |
| 其他事件（`WeapOutLeftReplaceForceEquip`、`torchEquip`、`Magic_Equip`、`MagicForceEquipRight/Left` 等） | 本轮未出现（0 条 result） | 未覆盖 | — | 本轮未采集到这些事件 |

- 资源 ID 反查（CRC32 规则已验证：`crc32("meshes\actors\character\animations")=0xb6aaba92`、`crc32("shd_blockidle")=0x94bf43b8`、`crc32("tor_idle")=0x542d3dbf`）：2 条 `ShdEquip` `queried=true count=1` 的 `94bf43b8:hk:b6aaba92` 仍是 `meshes\actors\character\animations\shd_blockidle.hkx`（待机 clip，非装备片段，与 §14 一致）。矩阵 0 命中，无新 ID 可反查。

### 16.5 其他回归指标

- **drawn 三源一致性**：150 条 resolved 请求（default-object 与 condition-sources 按请求顺序配对）中 `source-drawn` vs `101-drawn` **0 不一致**、`101-drawn` vs `real-drawn` **0 不一致**、`virtual-drawn` vs `101-drawn` **0 不一致**；150 条 `source-drawn`=false 83 / true 67，`101-drawn` 同，`virtual-drawn` 同。`ANIMATION QUERY` 173 条：`source-drawn` false 106 / true 67，`projected-drawn` true 173/173。**`ANIMATION WORLD`** 64 条全 `snapshot=paused-source`：`drawn=true` 26、`drawn=false` 38（`reason=equipment` 61 中 true 24/false 37；`reason=panel-open` 3 中 true 2/false 1）。
- **`101-weapon-state`**：`0` 83、`3` 67；无 `5`（本轮未出现收鞘中状态）。
- **`unresolved`**：23 条，全为 `ANIMATION NATIVE QUERY phase=result dobj=81 outcome=unresolved event-out-discarded=true`（`resolved=false event=''`），请求号 3/5/7/9/11/13/15/17/19/21/23/25/26/27/28/29/30/31/32/33/34/35/36；对应 default-object 全部 `dobj=81 object=175601 object-editor='ActionForceEquip' action-index=38 resolved=false action=equip`、全部 `source-drawn=false`（收鞘态 81 未解析），与 §14 同模式。
- **`H2H_Equip` / `dobj=82`**：`H2H_Equip` 全文 **0 次**（`ANIMATION NATIVE QUERY`/`RESOURCE` 与任何节点/日志均无）；`dobj=82` **0 次**（按设计不查询 82）。
- **F7 / WINDOW**：`WINDOW` 0、`SOURCE TRANSIENT` 0、`window-open`/`graph-census`/`node-delta`/`pose-snapshot`/`clock-sample`/`window-closed` 全 0；仅 L65 一条 `SOURCE TIMELINE invalidated reason=world-reset`。本轮**未开 F7 世界窗口**（符合预期）。
- **v239 左臂层（回归）**：`ANIMATION TORCH` 36 条全 `outcome=composed`、`mask=left-arm`（body：`1hm_idle.hkx` 28，其余 `1hm_equip`/`1hm_unequip`/`Mac_equip`/`Mac_unequip`/`dag_equip`/`dag_unequip`/`Axe_equip`/`Axe_unequip` 各 1；arm：`mlh_Idle.hkx` 22、`tor_1hmpose.hkx` 14）。无异常/`[E]`。
- **其他回归**：`ANIMATION HANDOFF` 144 全 `reversed=false`（action weapon-idle 84 / equip 36 / unequip 24）；`ANIMATION PANEL` 144 中 logical vs bound 不同 75（同 basename 不同 OAR 路径为主，如 `16031909\mlh_idle.HKX` → `16031909\1hm_idle.hkx` 18 条、空 logical 9 条等，属既有 OAR 绑定差异）；`PANEL CLIP PROJECTION` 中 `outcome=unavailable` 1 条（`reason=no-standing-equip-activation` 1 条；其余为常规 recorded/matched/complete/stable 等）；`OAR QUERY` 3,167（`native-false` 2,369、`unsupported-or-metadata` 608、`accepted` 190）；无 `selector-miss`/`[E]`。

### 16.6 结论与下一步

**明确回答**：
1. **43625 对 67/68（148/150）`queried=false` 不是 project map miss，也不是事件记录不存在**：`phase=diag` 150/150 `map-hit=true`、`records=362`、`slot-found=true reason=ok`，桶链/哨兵自检与引擎 32665 一致；`record-hit=false` 仅落在 `32633` 过滤层（返回 -1），且 `phase=project-dump` 显示记录表前 9 条里含 `WeapEquip`/`WeapOut*ReplaceForceEquip` 事件、但每条都带第三参数 **`param=iWantMountedWeaponAnims:0..0`**，而 43625 的 filter 只有 `iLeftHandType`/`iRightHandType` 两项（容量 2，`r8d=2`）。**`32633` 参数过滤因缺少第三参数而拒绝目前只是待验证假设**，未获 D 组证实；另有 `iLeftHandType` 实测出现 `12`（dump 前 9 条最大 11）的区间差异待全表核对。
2. **手型矩阵没有找到可命中的手型组合**：3 个 `queried=false` 组合（`WeapEquip|67`、`Unequip|68`、`WeapOutRightReplaceForceEquip|81`）各 169 次全网格调用 `hits=0`（合计 507 次 0 命中、0 exception、0 gate 拒绝）；`ShdEquip|81` 因 43625 已命中 `queried=true` 被 `already-queried` 跳过（设计如此）。0..12 网格本身非瓶颈——即使覆盖所有手型值，`32633` 的 filter 语义/第三参数缺失仍使查询返回 -1。
3. **3A 是否可收尾/下一步**：**3A 探针不能收尾，尚不能进入 3B**；3B gate-only 仍未实现。**v241 后续事实（2026-12-23）**：[v241 归档](../native-query-onsite-v241-20261223/README.md) 仅 C 组日志原件留存（A/B/D 已覆盖，只有完整性摘要，不推断业务结果）；C 组 `phase=result` 8/8 `queried=false count=0`；`project-record` 全表 362 条中仅 row=0 `truncated=true`（`events=[?]`、`names=1 params=0 flag80=4`，`project-dump partial=1 truncated=true reason=partial-row`）；表中 `Unequip` 0 次，`WeapEquip` 23、`WeapOutLeftReplaceForceEquip` 13、`WeapOutRightReplaceForceEquip` 18、`ShdEquip` 2、`torchEquip` 1、`H2H_Equip` 0、`Magic_Equip` 19；42 条 3 参数记录中 `iWantMountedWeaponAnims` 分布 0..0 30 条、1..1 5 条、2..2 7 条。当前优先按 [WinDbg 指令采集](../../testing.md#windbg)获取八个函数的运行时反汇编，再决定是否重采 D 组；D 组以 C 组 INI 为底、仅 `NativeQueryMatrixProbe=true`，不要沿用归档 D INI 的 `SourceTimeline=on` 等设置。
   - **§16 当时的历史建议（不可直接执行）**：曾建议把 `43625` 合成 filter 从 2 项扩展为 3 项，再上机复核 `WeapEquip`/`Unequip`/`WeapOut*ReplaceForceEquip` 是否转为 `record-hit=true`；同时给 `project-dump` 增加预算/分页（1800 字节只能看前 9 条，需枚举 64 条或至少包含 `Unequip`/`ShdEquip`/`torchEquip` 记录）。43625 内部固定构造 2 项 filter，探针不能修改其内部 filter；v241 已改为在探针 `run_hand_matrix` 合成路径对比 2/3 项，并把 `project-dump` 改为逐行 `project-record` 最多 512 行。
   - 若第三参数对照后仍 `record-hit=false`，再做 `32633` filter/字段语义细化（`+0x80` 标志、`r14` manager 解析路径），并补采 `WeapOutLeftReplaceForceEquip`/`torchEquip`/`Magic_Equip` 等事件样本（本轮未出现）。
   - 另留意（round2 日志）：`phase=project-dump` 行 `dumped=10` 但 `items` 仅 9 条非空（`... || ` 尾随空项），是当时预算检查在追加分隔符后 break 的小瑕疵，不影响当时结论；v241 逐行 `project-record` 已无此预算路径。
   - 3A 完全命中前不建议做 3B（B 路径 `32693/32696` 只读实验）与 3A 的联动结论；drawn 三源、v239 左臂层、unresolved 与 §14 一致，回归无新增退化。

### 16.7 归档与提交

- 日志：`docs/diagnostics/native-query-onsite-20261219/CharacterPanel-M2-3a-round2-run-20261221.log`（67,447 行，21,350,743 B，sha256 `7369f5a86cee3e7b82772b030bf894d36133b13ab56350ac77da0e5b2c242e16`，mtime 2026-12-21 22:18:45 +0800）。
- INI：与 [CharacterPanel.3a-round2.ini](CharacterPanel.3a-round2.ini) 逐字节一致（sha256 `8855b3ed54724f61eae1bd6fd98329304d2eae00e33567b9d4773fe280130f41`，21,140 B），未新增副本。
- 部署 DLL：`16a155b21a5bc012ab0b9c8b223f584b07a2e50f4e86fe2e35db57c473f8ce9c`；PDB：`75cc9ad4e43c695a2ac60acd69893cd559b361891ae9916f781f94335968487c`。
- 原始日志位置：`Documents/My Games/Skyrim Special Edition/SKSE/CharacterPanel.log`；`skse64.log` L325 加载确认。
- 提交：见本次 `docs(native-query): archive the stage-3A round-2 run and results` 提交。
