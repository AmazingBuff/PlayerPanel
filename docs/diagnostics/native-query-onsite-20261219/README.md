# 原生动画查询 · M2/M3 上机运行记录（2026-12-19）

补测时间：2026-12-19 21:57–22:04；构建 `v239-left-spell-arm-layer-20261219-13f5832b3b+dirty-cl94faaed0c6-20261219T064408Z`（日志 L51）。日志 [CharacterPanel-M2M3-run-20261219.log](CharacterPanel-M2M3-run-20261219.log)（6,950 行，1,889,005 B，sha256 `81ce051d850458742c878dcf169a07a41452dfbb1046a1b1822364e20f171fd6`）；实读 INI 备份 [CharacterPanel.instr.ini](CharacterPanel.instr.ini)（sha256 `b45b77ee…`，`DetailedAnimationTrace=true`、`PanelClipProjection=true`、`IndependentGraph=off`、`SourceTimeline=off`、`WorldEquipProbe=false`、`ClipActivateWatch=false`、`DisplayShadow=false`）。

**范围说明**：用户说 M2/M3 已采集。本日志为**面板侧**运行（`SourceTimeline=off`，无 `SOURCE TIMELINE`/`graph-census`/`window-closed`），**世界侧 W0/W1/W2 参照未采集**；`CharacterManager equipment` 行只显示世界侧换装发生过，但没有世界图时间线/姿态采样。以下为面板侧结果。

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

## 7. 阶段 2 只记录探针（`NativeQueryProbe`，源码已落地，未部署）

- 开关：`[Experiment] NativeQueryProbe=false`（`src/animation/settings.cpp`，启动日志 `EXPERIMENT setting NativeQueryProbe=...`）。默认关；改后需重启游戏。
- 调用：仅 `43645`（`REL::ID(43645)`，`(TESObjectREFR*, int32_t*, BSFixedString*)`），从 `AnimationController::State::queue` 的 `ANIMATION QUERY` 处调用；不调用 `43625/13106/63468/41557/58377`，不写玩家变量/图，不派发事件，不推进图。默认对象按请求意图选择：`equip`→81、`unequip`→68、其它→67；`82`/`366` 不查询。
- 日志行（`ANIMATION NATIVE QUERY`，`phase=`）：
  - `phase=gate admitted=false reason=...`（运行时/来源/默认对象门禁拒绝）
  - `phase=default-object`：`dobj`、`object` FormID、`object-editor`、`action-index`、`resolved`、`event`、`action`、`panel-hands`、`previous-hands`、`source-drawn`、`projected-drawn`、`hand-override`
  - `phase=result outcome=unresolved`：43645 返回 false（out 字符串被丢弃，不当作事件名）
  - `phase=condition-sources`：`597-left/right`、`101-weapon-state`、`101-drawn`、`real-drawn`、`675=[...]`、`664-highprocess=unread`、`panel-old-left/right`
  - `phase=virtual-context`：`virtual-old-right/left`、`virtual-drawn`、`empty-vs-unknown`、`old-right-absent/eq-own/eq-0`
- 约束：43645 没有虚拟参数，所以 2a/2b 的“虚拟旧手型/虚拟持出”只在面板侧按 `native_query_policy.h` 求值并记录，日志中与引擎真实读值（597/101/675）分列；不得把虚拟值当作引擎已消费。
- 离线测试：`tests/native_query_probe_test.cpp`（5 约束用例，`buildun_native_query_probe_test.bat`）；既有 `native_query_policy_test` 10/10、`animation_controller_test` 13/13、`animation_repair_test` 4/4 仍通过。
