# v249 正式签收归档：`C-3B-SIGNOFF v1`（`PASS (DIR-UNEQUIP-M2, C-3B-SIGNOFF v1)`）

> 状态：**正式上机签收 PASS（2026-12-27）**。4 次独立冷启动（1 次 N0 跨进程无查询对照 + 3 次 SIGNOFF 三 trial 重复查询）全部一次通过，无任何 `INVALID-CONFIG`、无任何永久失败或补跑。
> 冻结契约：[`C-3B-SIGNOFF v1`](../native-query-v249-contract-20261227/README.md)（预注册冻结 commit `889c2bf`，冻结后 §1–§7 判据与流程正文未改一字，仅更新第 3 行状态行）。
> 代码提交：`7a3942a2092b06bc3f63faf16be9655549f453a7`（判读工具后续提交 `74c5f76`）；构建标识：`CharacterPanel-scenegraph-v249-signoff-20261227-7a3942a209-cl94faaed0c6-20261227T042036Z`（无 `+dirty`）。
> 声明签收方向（仅此一项）：**`DIR-UNEQUIP-M2`** —— 第三人称站立非潜行（`iIsInSneak=0`、私有 `currentDefaultState=1`）、动作前右手单手剑图码 `1` 持出 + 左手法术图码 `9` 且无盾、开包卸下右手剑使**真实角色右手为空**（`source-hands` 第 1 组为 `0`）时，3B 预测返回原始模板片段 `Animations\1HM_Unequip.hkx`（规范化 `animations\1hm_unequip.hkx`）正放（`playbackSpeed`，日志字段名 `weight`，`+1.0 > 0`），且与非暂停世界关包主动收鞘 **W1-Sheath** 主过渡段一致。

## 1. 正式判定（跨会话 `C-3B-SIGNOFF v1`）

运行命令（在工作区根目录 `E:\SkyrimTools\Proj\CharacterPanel` 执行）：

```powershell
python tools/native_query_v249_verdict.py `
  --archive-dir docs/diagnostics/native-query-v249-20261227 `
  --json docs/diagnostics/native-query-v249-20261227/verdict.json
```

退出码 `0`，原始输出（见 [`verdict-output.txt`](verdict-output.txt)）：

```text
==============================================================================
N0-PROCESS-PASS: True  |  valid N0-PASS sessions: 1/1  |  SESSION-PASS sessions: 3/3
B_N0 values: ['animations\1hm_unequip.hkx']  |  B_sign values: ['animations\1hm_unequip.hkx']
  run0-n0.log          [n0     ] N0-PASS windows=0 W1=3
  run1.log             [signoff] SESSION-PASS windows=2 W1=2
  run2.log             [signoff] SESSION-PASS windows=2 W1=3
  run3.log             [signoff] SESSION-PASS windows=3 W1=3
VERDICT: PASS (DIR-UNEQUIP-M2, C-3B-SIGNOFF v1)
==============================================================================
```

### 跨会话硬判据逐项核对

| 判据（契约 §5.3 / §3.3） | 实测结果 | 结论 |
| --- | --- | --- |
| 永久失败原则（任何有效配置会话 `FAIL` 即永久 FAIL，补跑不翻 PASS） | 4 份已归档会话均 `N0-PASS` / `SESSION-PASS`，**0 次 `FAIL`、0 次 `INVALID-CONFIG`、0 次补跑**；`permanent_failures = []` | PASS |
| 跨进程 N0 无查询对照（`N0-PROCESS-PASS`） | 1 个独立冷启动 `N0-PASS`（要求 ≥1）；`B_N0 = animations\1hm_unequip.hkx` | PASS |
| N0 与 SIGNOFF 世界主动收鞘参照一致 | 所有 `B_N0` 与所有 `B_sign` 均为唯一值 `animations\1hm_unequip.hkx`（无 `N0-PROCESS-HETEROGENEOUS` / `N0-SIGNOFF-W1-MISMATCH`） | PASS |
| 声明方向 ≥3 次独立冷启动、每次 ≥2 次有效重复 | 3 个不同冷启动日志文件（`run1`/`run2`/`run3`）均为 `SESSION-PASS`，有效窗口数分别为 **2 / 2 / 3**（每次 ≥2） | PASS |
| 冷启动真实性（`DUPLICATE-SESSION-LOG`） | 4 份日志首末时间戳区间互不重叠（见下表），文件 SHA-256 互不相同 | PASS |

## 2. 四次独立冷启动明细

所有会话使用同一测试角色、同一动作包/OAR 配置（Smooth Moveset 1HM 非战斗收鞘替换 + SVFI 待机）、同一游戏运行时 AE 1.6.1170。两档 INI 仅 `NativeQueryPredictionProbe`（`false`/`true`）与 `NativeQueryPredictionTrials`（`1`/`3`）不同；公共项全部满足契约 §6.1（`IndependentGraph=off`、`PanelClipProjection=true`、`PanelClipProjectionShell=separate`、`PanelClipProjectionModeGate=looping`、`NativeQueryProbe=true`、`NativeQueryPredictionGateProbe=true`、`NativeQueryWorldRefProbe=true`、`SourceTimeline=off`、`ClipActivateWatch=false`、`WorldEquipProbe=false`、`[Diagnostics] DetailedAnimationTrace=true`），且日志实读 `EXPERIMENT setting NativeQueryPredictionProbe` / `NativeQueryPredictionTrials` / `NativeQueryWorldRefProbe` 与档位完全一致。

| 归档基名 | 档位 | 日志时间区间（不重叠） | `.log` SHA-256 | `.ini` SHA-256 | 单会话判定 | 有效窗口 | W1 段数（全部 `1hm_unequip.hkx` `speed=1.0`） | L1（P-2 / P-3 / P-5 / W1） |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `run0-n0` | `n0`（关预测） | `12:42:25.351`–`12:46:44.589` | `43C826125D2C110ADCA50D7766853F8C906F2CFAD4769F73241B7CB56E04E7A7` | `70C0D1096D342F53F9C1CD1C7DAA619CBCABF49B71AEE168148D8063D3C64D37` | `N0-PASS` | —（对照） | 3（seg 2/3/4，dur 2367/2370/2371 ms） | 全 PASS（`ANIMATION NATIVE PREDICTION` 0 行、`SIGNOFF WINDOW` 0 行） |
| `run1` | `signoff`（3 trials） | `12:53:25.396`–`12:58:57.696` | `48FC8AAC4CFEB1F4D8A3594403ED793FD9088A28DAF9422E66B1CC0DE2601825` | `11FB8E839911BCCF388AB12618185E66B3511CA81C9E94A229CF4CA7F85C40ED` | `SESSION-PASS` | 2（req 2、6） | 2（seg 2/3，dur 2365/2354 ms） | 全 PASS（9 `snapshot` 全过，12 `after-cleanup` 全 `stable`） |
| `run2` | `signoff`（3 trials） | `13:27:49.758`–`13:41:03.742` | `147471C866F71BBEC21A6FF7A5D4D2745F430425763AEE523F283C192FE03615` | `11FB8E839911BCCF388AB12618185E66B3511CA81C9E94A229CF4CA7F85C40ED` | `SESSION-PASS` | 2（req 2、6） | 3（seg 2/3/5，dur 2284/2331/2290 ms） | 全 PASS（9 `snapshot` 全过，12 `after-cleanup` 全 `stable`） |
| `run3` | `signoff`（3 trials） | `13:49:23.952`–`13:56:16.538` | `126E55CEC4750DBA4122048A084C853C39657075BA195E9BD8F061330D89A37E` | `11FB8E839911BCCF388AB12618185E66B3511CA81C9E94A229CF4CA7F85C40ED` | `SESSION-PASS` | 3（req 2、6、10） | 3（seg 2/3/4，dur 3048/2345/2341 ms） | 全 PASS（15 `snapshot` 全过，20 `after-cleanup` 全 `stable`） |

### 单会话 L2 / N1-N2 重复对照具体读数

- **协议形态（P-2）**：每个声明 `Unequip` 窗口严格为 `phase=gate`（0..1 条）→ `phase=scan`（`query-event='Unequip'`、`query-source=intent-fixed-unequip`）→ **1 条** `SIGNOFF WINDOW N0 ... phase=n0-baseline trials=3`（位于 `scan` 之后、第一条 `call` 之前）→ 严格连续 3 组 `(phase=call trial=1/2/3 trials=3 → 紧随 1 条 phase=snapshot → 紧随 1 条 phase=record)`，无组间穿插、无 `refused`、无 `w0=`、`base-status` 全为 `unique`。
- **N0 vs N1/N2（世界行为不受查询影响）**：
  - 会话 0（`NativeQueryPredictionProbe=false`）整个进程 0 行 prediction、0 行 `SIGNOFF WINDOW`，用户关包正常收鞘 W1 主过渡段 3/3 为 `Animations\1HM_Unequip.hkx`（`local-time` 从 `0.0` 推进到 `1.4667`，`speed=1.0`）。
  - 会话 1/2/3 开启预测（每次开包在暂停冻结窗口内连续执行 3 次独立私有壳预测）后，非暂停世界主动收鞘 W1 主过渡段全部仍为 `animations\1hm_unequip.hkx`（`speed=1.0`，`local-time` `0.0→1.4667`，时钟推进正常），共同 `B_N0 == B_sign`。用户实测全程无卡死、无姿态异常、关包后世界动作正常。
- **三 trial 一致性（N1 单次查询 vs N2 重复查询，`TRIAL-IDENTICAL`）**：3 个 SIGNOFF 冷启动共产生 **7 个完整 `Unequip` 声明窗口**（`run1` 2 个 + `run2` 2 个 + `run3` 3 个）、共 **21 次 `Unequip` 63595 预测调用**。每个窗口内 trial 1、2、3 的 `count`（全 `1`）、`returned`（全 `true`）与 `record` 元组 `(name='1HM_Unequip', base='Animations\1HM_Unequip.hkx', base-index=75, base-status='unique', weight=0x3f800000, f1=0x3f800000, f2=0x00000000, f3=0x00000000, b0=0x00)` **逐一完全相等**（0 `TRIAL-DIVERGENT`），证明冻结窗口内连续重复查询结果不漂移。
- **上下文与去面板化输入源**：7 个窗口全部满足 `virtual-context=on`、`pre-graph-types=(1,9)`（右单手剑 `GraphHandType=1` + 左法术 `9`）、`hand-source=previous`（取自动作前 `context.previous_hands`）、`query-source=intent-fixed-unequip`（固定意图，不取面板选片覆盖），且同请求 `ANIMATION NATIVE QUERY ... phase=condition-sources` 的 `source-hands` 第 1 组为 `00000000`（真实玩家右手确实已卸空）。0 `INPUT-SOURCE-VIOLATION`、0 `REAL-RIGHT-HAND-NOT-EMPTY`。
- **字段语义与 W1 交叉核对**：每个 trial 均 `1 <= count <= 4`（实际恒 `count=1`），命中记录 `base-status=unique`、`norm_base(base) == B == animations\1hm_unequip.hkx`、`bits_to_float(weight)=1.0 > 0` 且与 W1 `main_speed=1.0` 同号、`bits_to_float(f1)=1.0 > 0.0`、`bits_to_float(f3)=0.0 ∈ [0, 0.5)`；`norm_base(base)` 不在 `IDLE_LEAF_EXACT` 内，也不等于任何 W1 段后 `idle-stable` 行的 `norm_base`（段后待机栈为 `MT_Idle.HKX` / `1HM_Idle` / `MLh_Idle` / `SCAR_1HM_Ready_Dummy*`，与收鞘过渡明确可区分）。`P-ONLY` / `WINDOW-MISMATCH` / `L2-*` 均未触发。
- **L1「世界图零污染」实测口径全部满足**：
  - 3 个 SIGNOFF 会话共 **33 条 `phase=snapshot`** 全部 `equal=true changed=none oar-active-paths-equal=true active-node-ids-equal=true`（原快照白名单：全量图变量 `variable_words`、PRNG、active SM 字段、`activeNodes` 指针/数量、`animationBindingIndex`、`isActive` 不变；新增观测：前 32 个活动 `hkbClipGenerator` 的 OAR 当前替换 `path`/`variant`/`bindingIndex` 聚合哈希不变、`activeNodes` 槽位指针与节点 `id` 哈希不变）；
  - 全部 33 条 `phase=call` 均 `snapshot-equal=true world-snapshot-equal=true source-control-ok=true`；
  - 全部 **44 条** `phase=source-control when=after-cleanup` 均 `outcome=stable`（在私有壳析构 `scratch.reset()` 之后采集）；
  - 全部 4 份日志 `circuit-open` 出现次数为 **0**，`[E]` 0、`exception` 0，会话时段内无 `.crash` 文件（4 次均正常退出游戏）。

### 性能与非阻断观察

- **单次 `Unequip` 预测耗时**：`predict-us`（63595 引擎调用本体）仅 **25–36 µs**；`index-us`（模板路径索引）**5.7–6.4 ms**（保持 v248 性能修复成果）；`total-shell-us` 为 **0.351–0.374 s**（主要开销仍是私有壳 `context-us` SyncBindings/语境准备，与 v248 相同）。因此一个 3-trial 窗口总耗时约 **1.05–1.12 s**，在用户「开包保持约 3 秒」内从容跑完，无卡顿。
- **非声明事件观察（§1.2 / §5.4，只报告不计 PASS/FAIL，同样受 L1 约束）**：
  - `WeapEquip`（`query-source=panel-event`、`virtual-context=off`、`pre-graph-types=(0,0)`、`hand-source=none`）：`run1` request 4（3 trials）、`run2` request 4（3 trials）、`run3` request 4/8（各 3 trials）全部 `returned=true count=1`，返回 `DG_1hmEquip` / `Animations\1HM_Equip.hkx` / `base-index=22`，3 trials 各自一致，且其 `snapshot` 同样 `equal=true` 及 `oar-active-paths-equal=true`、`active-node-ids-equal=true`。
  - `run3` 出现了额外第 3 次开包卸剑（`request=10`，`Unequip`）和额外拔刀（`WeapEquip`），均完整通过协议与 W1/L2 判据，故 `run3` 有效窗口为 3（超出契约下限 2）。

## 3. 本轮实现与离线验证摘要（备查）

- 代码（`7a3942a`）：`native_query_policy.h` 新增纯函数 `normalize_prediction_trials`（仅 `3→3`，其余→`1`）；`settings.cpp` 用 `ini.GetLongValue("Experiment", "NativeQueryPredictionTrials", 1)` 读取（仓库 SimpleIni 无 `GetIntValue`，行为等价，契约正文未改）并打印 `EXPERIMENT setting NativeQueryPredictionTrials={}`；`probe_prediction_call` 仅在 `NativeQueryPredictionProbe=true` 且通过前置门控/`admission_ok` 时输出 N0 基线行并进入 `trial = 1..trials` 循环（每次重新由 `previous_hands` 计算 `graph_hands` 图码并新建私有壳调用 `predict_on_private_shell`），`log_prediction_refused` 仅在 trial 内追加 `trial=/trials=`，`phase=snapshot` 追加 `oar-active-paths-equal` 与 `active-node-ids-equal`；`same_prediction_state` 原公式与熔断白名单一行未改，`world_ref_probe.cpp` 一行未改。
- 离线验证：改动 TU（`native_query_probe.cpp`、`settings.cpp`）`/W4 /WX` 零警告零错误；4 组离线单测全过（`native_query_policy_test`、`native_query_probe_test`、`panel_clip_projection_test`、`world_ref_probe_policy_test`）。判读脚本 `tools/native_query_v249_verdict.py` 内置 `--self-test` **8/8 通过**（含契约 §7.4 的 6 个必测 case + `INVALID-CONFIG` 安全异常区分 + trial 1 预拒绝 `CONTEXT-REFUSED`），并与独立第二实现对拍一致、经 v248 真实日志验证正则与 W1 提取无错位。

## 4. 签收边界（严格限定，不可外推）

本次 **`PASS (DIR-UNEQUIP-M2, C-3B-SIGNOFF v1)` 仅证明**：

> 在冻结的 `DIR-UNEQUIP-M2` 声明输入域（第三人称站立非潜行、武器就绪 `currentDefaultState=1`、动作前右单手剑图码 `1` 持出 + 左法术图码 `9` 无盾）下，于开包暂停且真实右手已卸空的窗口，**3B 私有壳过渡选片预测（引擎 63595）给出的原始模板过渡片段（`Animations\1HM_Unequip.hkx`）及其正放方向（`playbackSpeed>0`）与非暂停世界主动收鞘 W1 一致，且在 ≥3 次独立冷启动 × 每次 ≥2 有效窗口（每窗口 3 次重复 trial）下稳定可复现、重复查询结果无漂移、世界图受监控状态零污染。**

**明确不宣称**以下任何更高层级目标：

1. **不是「M2 整段无私有图替代」**：本轮只签收了 M2 第 1 段（S0 收回右手剑过渡）的**方向级 3B 过渡选片能力**。S1 待机编排（保留左手法术、不重装左手）、阶段 4 的实际播放/模型交接（≤50 ms 交接对齐、3 个非端点资源时间采样点趋势）、DAC 事件顺序与段间衔接均属于后续阶段 4/5 执行层验收范畴，本轮未验收。
2. **不是「全范围 3B 替代私有图」**：其它武器手型组合（2a 旧手型剑/斧/匕首/左手小件 `1HM_Dual_Unequip` 分支、盾 `10`、空手 `0`、斧/弓/弩含弩倒放 `playbackSpeed<0`）、2b 虚拟持出切换、2c 任意世界历史免疫、2d S1 待机直选、潜行（`iIsInSneak=1`）以及 M1–M10 矩阵、阶段 5 切换执行方式与阶段 6 移除私有图模块复测均未在本契约范围内。
3. **3B 返回的是原始模板 `base`，未在 3B 侧做 OAR 条件树自动求值**：与 v248 一致，本轮刻意未调用 `evaluate_condition`（避免推进 OAR 全局变体历史）。W1 实测实际播放的 OAR 替换文件来自 `...Smooth Moveset - 1hm\1hm Non-Combat Equip Base\1hm_unequip.hkx`，支持「3B 提供原始 `base` + 既有 OAR 播放链负责解析替换文件」的分工，但「3B 侧动作前语境下直接求得 OAR 替换路径 == W1 `oar-path`」仍待后续专门契约验证（v248 L3 已证明 W1 与面板投影 P 的 OAR 路径一致）。
4. **「L1 世界图零污染」的已知披露边界不变**：指本契约明确的白名单快照字段（`variable_words`、PRNG、active SM 字段、`activeNodes` 指针/数量、`bindings`、`isActive`）+ `SourceControl` 稳定 + 新增观测字段（前 32 个活动 clip 的 OAR 路径摘要哈希、`activeNodes` 槽位节点 id 哈希）严格一致、队列头 32 字节基线记录可读，且重复 trial 结果零漂移；引擎 `SyncBindings` 对未克隆共享模板成员的理论内部写入边界见 [`engine-63595-semantics.md`](../native-query-v247-20261226/engine-63595-semantics.md) §7（本轮 21 次连续预测全部 `active-node-ids-equal=true` 且 `TRIAL-IDENTICAL`，未观察到任何后续查询漂移或世界行为改变）。

## 5. 回退与当前安装位

- 正式签收完成后，当前安装位（`E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\`）保留 **v249 DLL/PDB + SIGNOFF 档 INI**（`NativeQueryPredictionProbe=true`、`NativeQueryPredictionTrials=3`、`NativeQueryWorldRefProbe=true`；日常开包卸剑会额外触发约 1.1 s 的 3-trial 诊断预测与大量 `PANEL CLIP PROJECTION` 日志，属于实验档，仅用于继续观察或复测，**日常游玩建议切回无探针配置或回退**）。
- 回退到已验证的 v248 探索档（`NativeQueryPredictionProbe=true`、单 trial、`NativeQueryWorldRefProbe=true`，INI SHA-256 `EA9CF16E…`）：
  退出游戏后执行：
  ```powershell
  Copy-Item "E:\SkyrimTools\Proj\CharacterPanel\dist\deploy-backup-20261227-v248-v249pre\CharacterPanel.dll","E:\SkyrimTools\Proj\CharacterPanel\dist\deploy-backup-20261227-v248-v249pre\CharacterPanel.pdb","E:\SkyrimTools\Proj\CharacterPanel\dist\deploy-backup-20261227-v248-v249pre\CharacterPanel.ini" "E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins" -Force
  ```
- 若只想保留 v249 DLL 但关闭预测实验档（日常游玩推荐）：把安装位 `CharacterPanel.ini` 中 `[Experiment]` 的 `NativeQueryPredictionProbe` 改为 `false`（或运行 `dist/native-query-v249-20261227/switch-ini.ps1 -Mode n0` 切到 N0 档，仅保留只读 `NativeQueryWorldRefProbe` 采样）。

## 6. 建议下一步（后续独立契约，不在本契约内执行）

1. **2a/手型泛化矩阵（建议 v250）**：把 `apply_unequip_private_context` 的虚拟语境参数化（解耦硬编码站立武器就绪字段），每次只动一个维度采集对应 W1 世界参照并做单会话预注册判读：优先左手近战小件（图码 `1..4`，检验 `1HM_Dual_Unequip` 分支，节点名与 `.hkx` 路径同时核对）与左手盾(`10`)/空手(`0`)，再扩展其它右手单手武器（斧/锤/匕首）与双手/弓/弩（特别核对弩收鞘是否倒放 `playbackSpeed<0`），最后扩展潜行域（`iIsInSneak=1`）。
2. **3B 侧 OAR 替换对照**：在严格证明 `evaluate_condition`（或受控只读条件树副本）不改变 OAR 全局变体历史的前提下，核对 3B 选出的原始 `base` 在动作前语境下的 OAR 替换结果是否等于 W1 `oar-path`；或正式确立「3B 选 `base` + OAR 播放链接管替换」架构边界。
3. **阶段 4/5 执行层验证**：若要推进「去私有图」收益，另起契约验证 M2 第 1 段从 3B 预测片段到 S1 待机片段的实际私有播放器播放、模型交接（≤50 ms）与取消/回退安全性（注意本轮 0.35 s/次的 `context-us` 私有壳构建开销若用于实时面板选片，需先优化或改为常驻干净壳池——而「常驻壳复用」必须重新通过 N0/N1/N2 零污染与零漂移验证，不能直接套用本轮「每次新建私有壳」的结论）。
