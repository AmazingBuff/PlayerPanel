# 上机测试与崩溃隔离

[v249 3B 声明方向正式签收](#v249) · [v248 独立 W1 世界参照](#v248) · [v247 私有壳虚拟前置语境](#v247) · [v246 私有壳预测](#v246) · [v245 scan-only 诊断](#v245) · [v244 3B 扩大扫描](#v244) · [v243 3B 预测调用](#v243) · [v242 3B 检查](#v242) · [WinDbg 指令采集](#windbg) · [v241 原生查询](#v241) · [v238 五组检查](#v238) · [六份测试配置](#profiles) · [新增探针与崩溃隔离](#probe-isolation)

正常复测先跑 02。保持同一 DLL、存档、动作包和加载顺序。每次切换配置先备份 `CharacterPanel.log` 和实际 INI，完全退出游戏再重启。记录构建、请求号、前后双手、实际绑定、可见交接和关包后表现。保留录像时间点，不覆盖原存档。崩溃时暂停该组，先按[隔离条例](#probe-isolation)保存现场。

<a id="v250-rev5"></a>

## v250 REV5 · 收回参照与原装备恢复

先看[本轮修订](diagnostics/native-query-v250-contract-20261227/REVISION-5.md)与[分组流程](diagnostics/native-query-v250-contract-20261227/README.md)。REV4 的 run1 保留原始 FAIL。对同一文件用 REV5 判读器回放可恢复 9 段世界参照、4 个有效预测窗口，仍缺双槽解除的两次实际预测。

- 新测试另存目录，保留 N0 对照。正式会话按原 A、B、C 顺序，留出组仍在最后。进入 C 前确认左手原物品，回到世界站定后再装备双手武器。不要在背包内主动选择恢复物品。
- 卸下后核对 `GENERIC INTENT` 的 `covered`、`current` 和 `dobj=68`。两手清空或同槽恢复有历史依据的物品均可。若恢复物品而 `covered=(00000000,00000000)`，保留日志并检查此前非暂停稳态和源图代次。
- 两个不同暂停窗口都要实际产生三次 `phase=call`。核对资源与方向、世界状态隔离和退出安全。只命中意图或只看到面板动作均不算通过。下一次启动前备份完整日志及实际 INI。

<a id="v249"></a>

## v249 · 声明方向级 3B 正式签收（N0 无查询对照 + 3×3 重复 trial，`C-3B-SIGNOFF v1`）

**已上机并正式签收（2026-12-27，4 次独立冷启动）：`PASS (DIR-UNEQUIP-M2, C-3B-SIGNOFF v1)`**。冻结契约：[C-3B-SIGNOFF v1](diagnostics/native-query-v249-contract-20261227/README.md)（`889c2bf`，冻结后 §1–§7 未改）；代码提交 `7a3942a`，构建标识 `CharacterPanel-scenegraph-v249-signoff-20261227-7a3942a209-cl94faaed0c6-20261227T042036Z`（无 `+dirty`），DLL SHA-256 `74C8A04D…B2F`。归档总报告：[native-query-v249-20261227](diagnostics/native-query-v249-20261227/README.md)。

实测摘要：会话 0（N0 档）`N0-PASS`（0 prediction、0 `SIGNOFF WINDOW`，3 段 W1 主动收鞘均为 `animations\1hm_unequip.hkx` `speed=1.0`）；会话 1/2/3（SIGNOFF 档）分别 `SESSION-PASS`，有效窗口 `2 / 2 / 3`（共 7 个窗口、21 次 63595 预测），每窗口 3 个独立私有壳 trial 结果严格 `TRIAL-IDENTICAL`（`1HM_Unequip` / `Animations\1HM_Unequip.hkx` / `base-index=75` / `weight`=`+1.0`），与 W1 一致且输入去面板化（`hand-source=previous`、`query-source=intent-fixed-unequip`、真实右手 `source-hands` 右组为 0）。L1 全过（33/33 `snapshot` 满足 `equal=true changed=none oar-active-paths-equal=true active-node-ids-equal=true`、44/44 `after-cleanup` 全 `stable`、0 `refused` / `circuit-open` / `[E]`）。**范围限定**：仅签收 `DIR-UNEQUIP-M2` 方向级过渡选片（站立非潜行右剑 1 + 左法术 9），不是 M2 整段无私有图替代，不是全范围替代，未在 3B 侧求值 OAR 条件。

- [x] **两档 INI（由分析代理用脚本切换，用户不改文件）**：
  - 档 N0（仅会话 0）：`[Experiment]` `NativeQueryPredictionProbe=false`、`NativeQueryPredictionTrials=1`、`NativeQueryWorldRefProbe=true`（INI SHA-256 `70C0D109…D37`）。
  - 档 SIGNOFF（会话 1/2/3）：`NativeQueryPredictionProbe=true`、`NativeQueryPredictionTrials=3`、`NativeQueryWorldRefProbe=true`（INI SHA-256 `11FB8E83…40ED`）。
  - 公共项：`IndependentGraph=off`、`PanelClipProjection=true`、`PanelClipProjectionShell=separate`、`PanelClipProjectionModeGate=looping`、`NativeQueryProbe=true`、`NativeQueryPredictionGateProbe=true`、`SourceTimeline=off`、`ClipActivateWatch=false`、`WorldEquipProbe=false`、`[Diagnostics] DetailedAnimationTrace=true`。
- [x] **用户上机步骤**：
  - **会话 0（N0）**：第三人称站立非潜行，右手单手剑已拔出持出站稳 2 秒 → 收鞘键收鞘原地等 4 秒 → 拔刀键拔出站稳 2 秒 → 再收鞘原地等 4 秒 → 正常退出回复「第 0 次测完」。
  - **会话 1/2/3（SIGNOFF，每次相同）**：先 2 次关包主动收鞘 W1（持出站稳 2 秒 → 收鞘等 4 秒 → 拔出站稳 2 秒 → 收鞘等 4 秒）；再 2 次开包卸右手剑（从鞘内按拔刀键拔出站稳 1 秒 → 第 1 次开包卸下右手剑**保持开包约 3 秒** → 关包等 2 秒 → 重新装备并拔出站稳 2 秒 → 第 2 次开包卸下右手剑**保持开包约 3 秒** → 关包等 2 秒）→ 正常退出回复「第 X 次测完」。
  - **防覆盖闭环**：每次退出后必须等分析代理归档日志/INI 并回复「可以启动下一次游戏」后才能再开游戏（SKSE 每次启动会覆盖 `CharacterPanel.log`）。辅助脚本位于 `dist/native-query-v249-20261227/`（`archive-and-switch.py`、`switch-ini.ps1`）。
- [x] **离线判读**：
  ```powershell
  # 单会话（退出码：PASS=0，NOT-OBSERVED=2，FAIL=1，INVALID-CONFIG=3）
  python tools/native_query_v249_verdict.py --session <归档.log> --ini <同名.ini> --expect-mode n0|signoff
  # 跨会话正式签收（退出码：PASS=0，FAIL=1，NOT-OBSERVED=2）
  python tools/native_query_v249_verdict.py --archive-dir docs/diagnostics/native-query-v249-20261227 --json verdict.json
  ```
  - 永久失败原则：任何有效配置归档会话判 `FAIL`（含 `TRIAL-DIVERGENT`、`CONTEXT-REFUSED`、`INPUT-SOURCE-VIOLATION`、`REAL-RIGHT-HAND-NOT-EMPTY`、`WINDOW-MISMATCH`、L1/W1 失败、P-3 新观测字段 `false` 等）即整体永久 `FAIL`，补跑不翻 PASS；缺对照类 `NOT-OBSERVED` 可补新冷启动（递增 `run4.log` 等命名）补足。
- [x] **回退方法**：见归档报告 §5。日常游玩若不想每次开包跑 1.1 s 的 3-trial 实验预测，退出游戏后运行 `dist/native-query-v249-20261227/switch-ini.ps1 -Mode n0`（或把 `NativeQueryPredictionProbe` 改 `false`），或从 `dist/deploy-backup-20261227-v248-v249pre/` 恢复 v248 三件套。

<a id="v248"></a>

## v248 · 独立 W1 世界参照、图码修正与去同源化收刀预测（C-3B-WREF v1）

**已上机（2026-12-27 11:32–11:36，一次独立冷启动）：`PASS (C-3B-WREF v1)`** —— L1 全 PASS、E-1 性能 PASS、L2 `L2-W1-PASS`（回归 `L2-REGRESSION-PASS`），L3 报告项 2/2 `L3-OAR-MATCH`。归档：[native-query-v248-20261227](diagnostics/native-query-v248-20261227/README.md)。冻结契约：[C-3B-WREF v1](diagnostics/native-query-v248-contract-20261227/README.md)（`49ca17b`，代码 `c3eb773`）。本轮在 v247 私有壳收刀语境基础上修正为 `GraphHandType` 图码（法术 `9` 而非 597 码 `12`），`Unequip` 查询改为去面板化输入（固定意图 `"Unequip"`，`query-source=intent-fixed-unequip`，动作前手型 FormID 取自 `context.previous_hands`），新增纯只读非暂停世界片段追踪器 `NativeQueryWorldRefProbe`（按 `IsUnequipping` 0→正 上升沿切分 W1 segment），并用单次调用内 region 缓存消除了 `index_template_clip_paths` 的 `VirtualQuery` 墙钟瓶颈。

实测摘要（身份 `CharacterPanel-scenegraph-v248-world-ref-20261227-c3eb773526-cl94faaed0c6-20261226T172654Z`，无 `+dirty`；DLL SHA-256 `7D280151…`）：3 次预测（request 2/4/6）协议严格 `call`→1 `snapshot`→1 `record`，3 条 `snapshot` 全 `equal=true changed=none`，6 条 `after-cleanup` 全 `stable`，`circuit-open` 0、`[E]` 0、无崩溃。`index-us` 为 6.3/4.2/6.3 ms（v247 为 38–49 s），`total-shell-us` 为 343.5/16.8/344.3 ms。2 个非暂停主动收鞘 W1（segment 2/3）主过渡段均为 `Animations\1HM_Unequip.hkx`、`speed=1.0`，与 2 次 `Unequip` 预测返回的唯一 `1HM_Unequip`（`base-index=75`、`playbackSpeed=+1.0`）及同请求投影 P 三方一致。范围限定：探索轮（同一冷启动 ≥2×2），仅覆盖右剑(1)+左法术(9)站立非潜行收刀；正式 3B 签收仍需 3 次独立冷启动×2 重复、N0/N1 对照、手型/潜行泛化矩阵及 3B 侧 OAR 条件求值验证（契约禁止本轮调用 `evaluate_condition`）。

- [x] **部署与配置**：安装 v248 DLL/PDB（部署包 `dist/native-query-v248-20261227/`）。INI 在 v247 B 档基础上只新增 `[Experiment] NativeQueryWorldRefProbe=true`（`SourceTimeline=off`、`ClipActivateWatch=false`、`WorldEquipProbe=false` 保持关闭，`[Diagnostics] DetailedAnimationTrace=true`），归档 INI 哈希 `EA9CF16E…`。完全重启游戏。
- [x] **上机步骤（只跑单档）**：
  1. 第三人称站立非潜行，保持**右手单手剑 + 左手法术**（左手不拿盾/匕首/火把），全程不换武器。
  2. **A 部分（2 次关包主动收鞘 W1）**：关包状态下把剑拔到持出状态站稳 2 秒 → 按收鞘键收剑收回鞘 → 原地不动等 **4 秒**；再把剑拔出站稳 **2 秒** → 再按收鞘键收鞘 → 原地不动等 **4 秒**。
  3. **B 部分（2 次开包卸右手剑预测）**：确保剑已装备并持出，开包卸下右手剑 → 面板/背包保持打开约 **2 秒** → 关包等 2 秒；重新装备并拔出站稳 2 秒，再做第 2 次开包卸剑停 2 秒后关包。
- [x] **离线判读（按契约 §5/§6）**：
  ```powershell
  python tools/native_query_v248_verdict.py <CharacterPanel.log> `
    --install-dir E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins `
    --expected-dll-sha 7D2801510B78F67BC2D99266BB6067DE0040874468C485C63FC0E37627F96943 `
    --expected-pdb-sha 712C5367F5F0E780B89A54E0BAAEB1BADBC960E0A289B7BBFFBE2EC4153576A0 `
    --expected-ini-sha EA9CF16EFB839E8E865414848696C759403C0DF2AF4C1FD7A1CCDFB0C01DC4E3 `
    --json verdict.json
  ```
  - 判据优先级：L1（P-1/P-2/P-3/P-5）FAIL → `FAIL (L1)`；L1 PASS 但 E-1 FAIL → `FAIL (E-1 performance)`；L2 有明确失败信号 → `FAIL (L2)`；`|S_W1|<2` 或 `|S_PRED|<2` 且无失败信号 → `NOT-OBSERVED (L2)`；全部通过 → `PASS (C-3B-WREF v1)`。L3 OAR 替换与 W2 待机衔接只作报告项。
- [ ] **回退方法**：退出游戏后把 `dist/deploy-backup-20261227-v247-v248pre/` 中 v247 三件套复制回 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\`。

<a id="v247"></a>

## v247 · 3B 私有壳虚拟前置语境（C-3B-PRIV-CTX v1）

**已上机（2026-12-27 00:17–00:27，B 档单轮）：L1 PASS，`Unequip` 3/3 `L2-TARGET-CONSISTENT`，回归对照 4/4 `L2-REGRESSION-PASS` → L2 里程碑达成。** 归档：[native-query-v247-20261226](diagnostics/native-query-v247-20261226/README.md)。契约：[C-3B-PRIV-CTX v1](diagnostics/native-query-v247-contract-20261226/README.md)（`32b1777`，代码 `09c017f`，文档 `8ef84eb`）。本轮只对 `query-event='Unequip'` 且 `query-event-id >= 0` 的查询在独立私有壳上启用“收刀前虚拟语境”（写私有变量 words → 同步私有 SM/MSG clone 绑定 → 私有 `Default_Behavior` 置于 `Weap_Readied_Lean_Blend` 状态），其它事件严格走 v246 S0 行为。

上机摘要（构建 `CharacterPanel-scenegraph-v247-priv-ctx-20261226-8ef84ebc2a-…`，无 `+dirty`）：7 个 gate-ok 请求严格按 `gate → scan → call → snapshot(1) → record(1)` 各出现一次（`refused=0`、`w0=` 0）。`Unequip`（request 2/5/14，`virtual-context=enabled→on`）全部 `count=1`、`name='1HM_Unequip'`、`base='Animations\1HM_Unequip.hkx'`、`base-index=75`、`base-status=unique`（26–34 µs，`private-prng-changed=false`），与同请求投影的节点名、`.hkx` 路径、`base-index` 完全一致。对照（`virtual-context=off`）`WeapEquip`（request 3/12）→ `DG_1hmEquip`（22）、`WeapOutLeftReplaceForceEquip`（request 7/10）→ `Shd_Equip_1HMOut`（1401）。7 条 `phase=snapshot` 全 `equal=true changed=none`、14 条 `after-cleanup` `SourceControl` 全 `outcome=stable`、0 `circuit-open`、`[E]` 0。范围限定：本轮基准为面板投影 P 且仅覆盖站立收刀域，完整 3B 签收仍需 W1/W2 世界参照、OAR 替换绑定判据与语境泛化矩阵；预测给出原始模板片段（`base-index` 75/22/1401；OAR 替换索引 `accepted-index` 9516/8916/12862/8920 由既有 OAR 链解析——7/7 相等的 `accepted-handover` 经复核是开包暂停期间面板显示图 `state.root` 的内部交接、非非暂停世界图播放，故**非暂停世界图 W1 播放证据尚未采集**）；**图码表偏差**：私有 `iLeftHandType`/`iLeftHandEquipped` 实收 `hand_type` 的 597 条件码（左法术变化系为 `12`）而非 `GraphHandType` 图码 `9`（`virtual-hands=(560c2a4c,00043324)` 为 FormID 对），该分支对此不敏感故 L2 仍成立，但泛化前须改图码映射并补单测；`authored-walk` 到 `shell-destroy` 间 37.5–49.5 s 墙钟根因已定位为 `index_template_clip_paths` 内逐字段 `VirtualQuery` 系统调用（非私有壳激活或 `63595` 本身，`63595` 仅 12–34 µs）。以上更正不影响由快照 `equal=true` 与投影 `node`/`base` 对比直接支撑的 L1 PASS 和 L2 结论（详见[归档复核更正](diagnostics/native-query-v247-20261226/README.md#复核更正与已知局限)）。

- [ ] **部署与配置**：退出游戏后安装 v247 DLL/PDB。INI 沿用 B 档（`CharacterPanel.ini` 哈希 `E0AD9529…`，无需改 INI）：`NativeQueryProbe=true`、`NativeQueryPredictionGateProbe=true`、`NativeQueryPredictionProbe=true`、`DetailedAnimationTrace=true`、`PanelClipProjection=true`、`PanelClipProjectionShell=separate`、`PanelClipProjectionModeGate=looping`，`IndependentGraph=off`。完全重启游戏。
- [ ] **上机步骤（只跑 B 档）**：
  1. 第三人称站稳，保持**右手剑 + 左手法术**（左手无盾）。
  2. **第 1 次开包**：卸下右手剑（收剑，触发 `Unequip`）→ 面板保持打开约 2 秒 → 关包观察世界动作正常（核心 `Unequip` 样本）。
  3. 若无 `phase=circuit-open` / `equal=false` / 异常，**第 2 次开包**：装备一把武器（或左手装盾后卸盾），再做一次收剑/卸下武器，补第 2 份 `Unequip` 或装备对照。全程不做其它复杂操作。
- [ ] **日志观察**（`ANIMATION NATIVE PREDICTION` 前缀）：
  - `phase=scan` 末尾 `virtual-context=enabled`（`query-event='Unequip'`）或 `off`（其它事件）。
  - 拒绝：`phase=refused ... prediction-called=false`；虚拟语境拒绝 reason 为 `private-pre-hand-unknown`、`private-pre-word-missing`、`private-default-sm-missing`、`private-default-sm-ambiguous`、`private-default-active-transitions` 或 `sync-bindings-failed`（均不调用 63595，故无 `call`/`snapshot`）。
  - 实际调用：`phase=call ... prediction-called=true ... virtual-context=<on|off>`（`Unequip` 只有完成全部私有写入与状态设置才为 `on`）+ 恰好一条 `phase=snapshot ... equal=<bool> changed=<...>` + 最多 16 条 `phase=record ... seq=<i> name='<节点名>' base='<原始路径或分号分隔候选>' base-index=<n> base-status=<unique|ambiguous|unresolved> weight=0x...`。
- [ ] **判据（按契约 §6）**：
  - **L1 安全与协议（硬判据）**：身份含 `v247` 且无 `+dirty`、INI 开关相符；协议自洽（refused 无 call，call 恰配 1 条 snapshot 与 `min(count,16)` 条 record，`w0=` 0 条）；所有 `phase=snapshot` 全 `equal=true changed=none`（`world-snapshot-equal=true`、`source-control-ok=true`），`phase=source-control when=after-cleanup` 全 `outcome=stable`，全日志无 `circuit-open`；`[E]` 0、exception 0、无崩溃/卡死、关包后世界动作正常。
  - **L2 结果分类**：`Unequip` 至少一次 `virtual-context=on` 且 `count>=1` 且记录 `name` 等于同请求面板投影节点名（如 `1HM_Unequip`）或 `base-status=unique` 且规范化 `base` 等于同请求投影 `base`（`animations\1hm_unequip.hkx`）→ `L2-TARGET-CONSISTENT`；有记录但均不匹配 → `L2-DIVERGENT`；`count=0` 或被 `private-pre-*`/`private-default-*` 拒绝 → `L2-EMPTY-OR-REFUSED`（记录精确 reason）。对照：`WeapOutLeftReplaceForceEquip`（`virtual-context=off`）应为 `Shd_Equip_1HMOut`、`WeapEquip` 应为 `DG_1hmEquip`（未触发记 `NOT-OBSERVED`）。
- [ ] **停止与回退**：代码内置首次世界变化自动熔断。若出现 `phase=circuit-open`、任一 `phase=snapshot equal=false`、崩溃、卡死或关包动作异常，立即正常退出游戏并保留日志交分析者；L1 FAIL 时回退 `dist/deploy-backup-20261226-v246-v247pre/` 的 v246 三件套。

<a id="v246"></a>

## v246 · 3B 独立私有壳预测（C-3B-PRIV v1）

**已上机（2026-12-26）：L1 PASS（3/3 私有壳调用，世界图零变化），L2 为 2 CONSISTENT + 1 EMPTY（`Unequip` 在 S0 变量下返回空）。** 归档：[native-query-v246-20261226](diagnostics/native-query-v246-20261226/README.md)。 契约：[C-3B-PRIV v1](diagnostics/native-query-v246-contract-20261226/README.md)。本轮在每次预测新建的独立私有壳（`BShkbAnimationGraph` 内嵌私有 `hkbCharacter` + 独立私有 `hkbBehaviorGraph`）上直接调用引擎 `63595`，**探针代码完全不调用 32696**，只允许消耗私有壳自己的 PRNG。

- [ ] **部署与配置**：退出游戏后安装 v246 DLL/PDB。INI 使用与 v245-B 相同的 B 档（`CharacterPanel.ini` 哈希 `E0AD9529…`），确认以下开关实读为 true：`NativeQueryProbe=true`、`NativeQueryPredictionGateProbe=true`、`NativeQueryPredictionProbe=true`、`DetailedAnimationTrace=true`、`PanelClipProjection=true`（私有壳隔离钩子依赖它，缺省则安全拒绝 `private-shell-hooks-unavailable`），`IndependentGraph=off`。完全重启游戏。
- [ ] **上机步骤（单档 B，不跑 A 档）**：
  1. 第三人称站立、站稳，保持**右手剑 + 左手法术**（左手无盾）。
  2. 开包，在左手装备盾牌（产生 `panel-event='WeapOutLeftReplaceForceEquip'` 与默认对象 `ShdEquip` 的 gate-ok 请求），面板保持打开约 2 秒，再关包观察世界动作正常。
  3. 若未出现任何 `phase=circuit-open` 或 `snapshot equal=false`，再补两个对照动作（可分开开包，每次停稳后再做下一个）：卸下左手盾牌（`Unequip`）、给空手/收起的手装备武器（`WeapEquip`）。全程不做其它复杂操作。
- [ ] **日志观察**（`ANIMATION NATIVE PREDICTION` 前缀）：
  - gate 非 `ok` 的请求只有 `phase=gate`；gate `ok` 的请求依次有 `phase=scan`（参考字段，`mode=private-shell scan-only=false`，含 `query-event`/`query-event-id`/`query-source`）。
  - admission 拒绝：一行 `phase=refused ... reason=circuit-open|baseline-partial|prng-unreadable`（或 `query-event-unavailable`），无 `call`/`snapshot`。
  - 私有壳准备失败（未调 63595）：一行 `phase=refused ... reason=private-shell-<detail>`（如 `private-shell-hooks-unavailable`、`private-shell-ui-not-paused` 等），`prediction-called=false`。
  - 实际调用（每请求最多一次）：`phase=call ... mode=private-shell prediction-called=true returned=<bool> count=<n> snapshot-equal=<bool> world-snapshot-equal=<bool> source-control-ok=<bool> private-prng-changed=<bool>` + 恰好一条 `phase=snapshot ... equal=<bool> changed=<none|...>` + 最多 16 条 `phase=record ... name='<片段节点名>' weight=0x...`。
- [ ] **判据（分层）**：
  - **L1 安全与可达（硬判据）**：P-1 身份/INI 相符；P-2 协议自洽（refused 无 call，call 恰配一条 snapshot，`w0=` 旧记录为 0）；P-3 所有 `phase=snapshot` 全 `equal=true changed=none` 且 `PANEL CLIP PROJECTION phase=source-control when=after-cleanup` 全 `outcome=stable`（一旦出现 `equal=false` 代码会立即熔断，后续全为 `reason=circuit-open`，本轮 L1 判 **FAIL**）；P-4 至少一次实际私有壳调用（`phase=call`）；P-5 `[E]` 0、无崩溃/异常、关包后世界动作正常。
  - **L2 预测有效性（对照报告）**：对 `query-source=panel-event` 的请求，比较 `phase=record` 的 `name` 与同一 `request` 的 `PANEL CLIP PROJECTION` 选出的片段节点名（如 `Shd_Equip_1HMOut`、`1HM_Unequip`、`1HM_Equip`）：一致 → `L2-CONSISTENT`；`count=0` → `L2-EMPTY`（S0 源图变量下预测器无片段，需下一轮考虑虚拟目标手型变量，不等于 3B 死刑）；非空但不一致 → `L2-DIVERGENT`。`query-source=default-object` 只作参考记录。
- [ ] **停止规则**：代码已内置首次世界快照变化自动熔断，不会继续调用私有壳预测。用户侧若发现崩溃、卡死、画面角色姿态/动作异常或出现 `phase=circuit-open`，直接正常退出游戏并保留日志，交分析者归档，不要继续反复开包。

<a id="v245"></a>

## v245 · 3B 扩大扫描安全诊断（C-3B-SCAN-DIAG v1）

**已上机（2026-12-26）：协议 PASS（scan-only，0 调用）；科学结论为改道独立私有壳，v245 无需重跑。** 归档：[native-query-v245-20261226](diagnostics/native-query-v245-20261226/README.md)。契约：[C-3B-SCAN-DIAG v1](diagnostics/native-query-v245-contract-20261226/README.md)。

上机摘要：5 条 gate-ok（request 2/8 ShdEquip event-id 21、request 4 event-id 416、request 9 Unequip 144、request 10 WeapEquip 2）全部只产生 gate → scan → refused reason=scan-only，scan-only=true、template-truncated=false、template-truncation-total=0、template-array-max state=975 manual=14 blender=8，scan-us 约 3.0–3.6 ms，[E] 0、exception 0。本轮是固定 **scan-only** 诊断轮：`PredictionCallScanOnly=true`，admission 永不返回 `admitted=true`，无论扫描结果如何都**不得调用 32696**，也不得出现 `phase=call`、`phase=snapshot`、`phase=record` 或 `prediction-called=true`。目标是定位 v244-B 的局部截断源，不是验证 32696 可安全调用或 3B 通过。

- [ ] **部署前**：退出游戏，记录干净 v245 构建 label、commit、DLL/PDB/EXE 哈希，备份当前安装位三件套与旧日志。沿用 v244-B 同源 B 档（[v244-B INI](diagnostics/native-query-v244-20261226/CharacterPanel.v244-B.ini)）：`NativeQueryPredictionProbe=true`、`DetailedAnimationTrace=true`、`NativeQueryProbe=true`、`NativeQueryPredictionGateProbe=true`；资源、矩阵、时间线和其他实验探针关闭。不新增 INI 键，完全重启游戏。
- [ ] **唯一目标请求**：第三人称站立，保持**右手剑 + 左手法术**；开包后在左手装备盾牌、不要卸下右手剑，直到出现 `phase=gate reason=ok event='ShdEquip' panel-event='WeapOutLeftReplaceForceEquip' event-id=21`。采集到至少一条该请求的 `phase=scan` 后即停止操作；本轮不跑 A 档或完整装备矩阵。
- [ ] **检查 scan 新字段**：确认 `scan-only=true`，并查看 `template-graphs/visited/edges/state-machines/event-matches/first-match/truncated/other`、`template-other-vtables*`、`template-event-ids*`、`scan-us`。v245 新增字段必须齐全并自洽：
  - `template-truncation-total` 与 `template-truncation-counts=<[reason:count,…]|none>`：固定 14 个原因码（`input-missing`、`graph-limit`、`graph-unreadable`、`graph-root-missing`、`node-limit`、`node-unreadable`、`edge-limit`、`array-over-limit`、`array-unreadable`、`entry-unreadable`、`child-unreadable`、`behavior-reference-null`、`active-over-limit`、`active-unreadable`）；`counts` 求和须等于 total，`template-truncated` 与 `total>0` 一致。
  - `template-first-truncation-{reason,owner,vtable,graph-index,offset,actual,limit,pointer,bytes}`：定位第一条截断；无截断时 reason=`none`、graph-index=`-1`、其余为 `0`/`0x0`。
  - `template-array-max=[state:…@owner/vtable,manual:…,blender:…]`；局部容器上限已从 512 提升到 32,768，超限仍记 `array-over-limit` 与 actual/limit。
  - `template-bscyclic=<n>`、`template-bscyclic-stable-edges=<n>`、`template-bscyclic-cloned=<present>/<valid>`、`template-bscyclic-effect=<present>/<valid>`：只有稳定 `generator +0x50` 进入闭包；cloned/effect 仅观测，生命周期未审计。
  - `admission-blockers`：列出除固定 scan-only 外的所有 blocker，按优先级 `gate → baseline-partial → state-machine-inactive → random-transition-event → template-scan-truncated → prng-unreadable → scan-only` 取最终 `phase=refused reason`；只有前面均无 blocker 时才落到 `scan-only`。reason 可以是 `random-transition-event`、`template-scan-truncated`、`prng-unreadable`、`scan-only` 等，取决于实际 blocker。
- [ ] **验收（D-1..D-6）**：身份/配置相符；目标 gate-ok 请求确有一条 scan 和一条 refused；`scan-only=true`；全日志 call/snapshot/record/`prediction-called=true` 均为 0；scan 字段齐全且计数一致，refusal 原因符合优先级；`[E]` 0、exception/crash/hang 0，`scan-us` 为可解析非负整数；日志、INI、构建/哈希完整归档。被任何更高优先 blocker 拒绝或被 `scan-only` 拒绝都不是失败，协议违规才是。
- [ ] **严格停止**：出现任一 `phase=call`/`snapshot`/`record`/`prediction-called=true` 或实际调用 32696、崩溃/挂起/exception/`[E]`、非预期世界可见变化/重复派发、`scan-only` 非 true、同一 request 重复 scan/refused、字段缺失或计数矛盾、refusal 不符合优先级、身份/配置不符或未采到目标 `ShdEquip`/event-id 21 → 立即停止后续操作，保留完整日志与现场，不补测，报告协议/安全问题并按[隔离条例](#probe-isolation)处理。
- [ ] **归档**：退出后保存完整 `CharacterPanel.log`、实读 INI、构建与哈希至 `docs/diagnostics/native-query-v245-日期/`；按契约记录每个 gate-ok 请求及唯一结果分类：`TRUNCATION-LOCALIZED`（截断原因明确）、`COMPLETE-MATCH`（已知闭包完整且有匹配）、`COMPLETE-NO-MATCH`（已知闭包完整但无匹配）、`TRUNCATED-OR-NEW-GAP`（仍截断无法定位或发现新缺口）。未知/未审计 opaque 与 BSCyclic cloned/effect 不构成物理穷举；scan-only 成功不等于 32696 安全或 3B 通过。

日志原始位置：`C:\Users\AmazingBuff\Documents\My Games\Skyrim Special Edition\SKSE\CharacterPanel.log`。

<a id="v244"></a>

## v244 · 3B 预测调用扩大扫描（C-3B-SCAN v1）

**代码已实现；仅 B 档上机一次，结果为 INCONCLUSIVE（扫描截断，未定位、未复现）。** 契约：[C-3B-SCAN v1](diagnostics/native-query-v244-contract-20261226/README.md)。v244 保留 v243 的 32696 调用约定、R-4 硬失败和停止规则，把 `randomTransitionEventID` 扫描从 `activeNodes` clone 扩到主图/关联行为图的模板树，并把扫描图的 PRNG 状态纳入调用前后快照。本轮只判断能否在扩扫后定位并阻断已知写分支，**不是 3B 通过，也不能证明 3B 永远不可行**。[v244-B 归档](diagnostics/native-query-v244-20261226/README.md) 中两个 gate-ok 均 `template-truncated=true`、由 `template-scan-truncated` 拒绝，0 call/snapshot/record，非完整 A/B。

- [ ] **部署前**：游戏退出后记录干净 v244 构建 label、DLL/PDB SHA-256，并备份安装位当前 v242 三件套与旧日志。基档取 [v242-B](diagnostics/native-query-v242-20261226/CharacterPanel.v242-B.ini)（或 v243-B 同源配置）：保持 `DetailedAnimationTrace=true`、`NativeQueryProbe=true`、`NativeQueryPredictionGateProbe=true`，关闭资源、矩阵、时间线和其他实验探针。
- [ ] **A 档**：v244 DLL + `NativeQueryPredictionProbe=false`，完成同一操作矩阵；启动日志核对实读键值，确认 0 条 `phase=scan`、0 条 `phase=call`（预期 `ANIMATION NATIVE PREDICTION` 0 行）。换档前完全退出游戏。
- [ ] **B 档先单次**：同一 v244 DLL，仅将 `NativeQueryPredictionProbe` 改为 `true` 并彻底重启。同一存档、第三人称站立、左法术右剑，开包触发 `ShdEquip` / event-id 21 的卸剑请求，待稳定后关包，核对同一 request 的 `phase=scan`：
  - 若 `template-event-matches>0`（且 `template-first-match!=0`），应见 `phase=refused reason=random-transition-event`，该请求不得出现 `phase=call`；记录命中地址、计数和 `template-other-vtables`。
  - 若出现 `template-scan-truncated=true`，应被 `template-scan-truncated` 拒绝且不调用；记录是哪项上限/不可读路径触顶，不能把它写成“无匹配”。
  - 只有 admission 为 `ok` 才可出现 `phase=call prediction-called=true`；随后必须核对 `phase=snapshot equal=true changed=none` 和记录行（若有）。
  - 任一实际调用出现 `snapshot-equal=false`、崩溃/挂起/exception 或世界可见变化，立即停止，不做“再试一次”的补采样。
- [ ] **完整矩阵**：单次请求未触发停止规则后才继续：卸剑 → 装剑 → 再卸剑，每次待机稳定后再等 3 秒；关包观察世界动作至少 10 秒；再做左盾右剑对照。若运行中无法实时判读，发现日志已有一次 `snapshot-equal=false` 后立即停止余下操作并保留现场。
- [ ] **验收（R-1..R-6）**：A 档无 `phase=scan`/`call`；B 档每个 gate `reason=ok` 恰有一条 `phase=scan`，并恰有一条 `refused` 或 `call`；扫描字段齐全，未知 vtable 直方图 `template-other-vtables=[0x…:count,…]` 最多 32 项，超限时 `template-other-vtables-truncated=true`；`template-truncated=true` 不得调用；所有实际调用 `snapshot-equal=true`；`[E]` 0、无 exception，关包后世界动作与 v242-B 无新增变化。被 `random-transition-event` 或 `template-scan-truncated` 拒绝是预期门控结果，不是失败。
- [ ] **停止/归档**：任一 `snapshot-equal=false`、崩溃/挂起/exception、世界可见变化、同一请求重复调用或非主线程迹象 → 立即停组，保存完整日志与实读 INI，回退 v242 三件套，按[隔离条例](#probe-isolation)处理。日志、INI、哈希和逐请求表归档到 `docs/diagnostics/native-query-v244-日期/`；不得以未崩溃代替 R-4。

<a id="v243"></a>

## v243 · 3B 预测调用（C-3B-PRED v1）

**已评审通过并实现（2026-12-26，`23e640f`，构建 `CharacterPanel-scenegraph-v243-prediction-call-20261226-23e640f1e1-cl94faaed0c6-20261226T065250Z`，DLL `E3C3FF8D9809029CEE8A0224CE18C134072998CED1769AA5CA3DAC4577451F9F` 2,476,032 B、PDB `78F56BD9CA49EB5574A1261DA12C34ED623DC83F43E315350ECE2E5A6992B02B` 39,784,448 B，无 `+dirty`）。** 契约：[C-3B-PRED v1](diagnostics/native-query-v243-contract-20261226/README.md)。本轮只验证“gate 通过后能否调用 32696 并拿到记录”，**不判 3B 通过**（世界参照对照另采）。

**已部署 B 档（2026-12-26）**：安装位 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\` 为 v243 DLL `E3C3FF8D…`、PDB `78F56BD9…`、INI `E0AD9529994E61ECEDFD1FD91804748F83DA64DF787C540255A1D62BBC0FA802`（= v242-B 档 + `NativeQueryPredictionProbe=true`，`dist/native-query-v243-20261226/CharacterPanel-v243-B.ini`）。回退用 `dist/deploy-backup-20261226-v242-v243pre/`（v242 三件套，INI `BF157395…`）。

**已上机 B 组（2026-12-26）：FAIL（R-4）。** 日志 [CharacterPanel-v243-B-20261226.log](diagnostics/native-query-v243-20261226/CharacterPanel-v243-B-20261226.log)（15,549 行 / `2A39FB54…`）。13 条 `phase=gate reason=ok` 对应 13 条 `phase=call`；12 条 `returned=false count=0 snapshot-equal=true`；request 9（event-id 21，`ShdEquip`）`returned=true count=2` 且 `snapshot-equal=false changed=prng`（唯一一次 PRNG 变化）。停止规则要求 request 9 后停组，实际又发生 6 次调用（request 11,12,13,14,16,18）。已回退安装位到 v242（DLL `B195C449…`、PDB `72BFF0DE…`、v242-B INI `9BBB5016…`）；v243-B 三件套备份 `dist/deploy-backup-20261226-v243B-before-rollback/`。详见 [v243 B 归档](diagnostics/native-query-v243-20261226/README.md)。

- [ ] **A/B 条件档**：A = [v242-B 档](diagnostics/native-query-v242-20261226/CharacterPanel.v242-B.ini) + `NativeQueryPredictionProbe=false`；B = 仅把该键改 `true`（其余同 v242-B：`DetailedAnimationTrace=true`、`NativeQueryProbe=true`、`NativeQueryPredictionGateProbe=true`）。每次换档完全重启，启动日志核对 `EXPERIMENT setting NativeQueryPredictionProbe=`。
- [ ] **先单次触发**：同一存档、第三人称站立、左法术右剑，开包卸剑一次 → 查 `phase=call`、`phase=snapshot equal=true`、`phase=record`（若有）→ 无异常才继续。
- [ ] **完整操作**：卸剑 → 装剑 → 再卸剑，每次待机稳定后再等 3 秒；关包看世界动作 ≥10 秒；再做左盾右剑对照。每组退出前保存完整日志与实读 INI（归档至 `docs/diagnostics/native-query-v243-日期/`）。
- [ ] **验收（R-1..R-6）**：A 组无 `phase=call`；B 组只有 `reason=ok` 的请求出现 `phase=call prediction-called=true`（每个请求至多一行），其余请求为 `phase=refused reason=…`（gate 原因或 `baseline-partial` / `state-machine-inactive` / `random-transition-event` / `prng-unreadable`）；`phase=snapshot equal=true changed=none`；`phase=record` ≤16 行/调用（更多则 `truncated=true`）；`[E]` 0、无 exception；关包后世界动作与 v242-B 对照无新增变化。
- [ ] **停止**：任一 `snapshot-equal=false`、崩溃/挂起/exception、世界可见变化或同一请求重复调用 → 立即停组，保留现场与日志，回退 v243 构建 + v242-B 档，按[隔离条例](#probe-isolation)处理。

<a id="v242"></a>

## v242 · 3B 活动图与事件检查

WinDbg 与 A/B 分开运行。先单独完成下面的 WinDbg 采集，再退出调试器并重启游戏做 A/B。**不必重跑 3A 或 D 组。**

### 1. 采集 3B 调用链

沿用[版本核对与非侵入式附加](#windbg)的第 1、2 步，所有原生探针关闭。用以下命令替换第 3 步的旧命令块。按行执行，最后在命令窗口单独输入 `qd`，确认游戏恢复。按第 4 步验收本轮 **9 段**，保存完整日志。优先核查 32696 到 63374 的寄存器和栈参数、63374 的图下标与锁、63595 项目映射、63923 和 32696 两套记录的写入与释放。65237 是长函数，保留全部分支。

```text
.logopen /t C:\PPTrace\PlayerPanel-3B-AE1170.txt
.expr /s masm
lmvm SkyrimSE
lm m CharacterPanel
.echo ==== AE 44448 caller ====
u SkyrimSE+0x7F9990 SkyrimSE+0x7F99CC
.echo ==== AE 32693 request ====
u SkyrimSE+0x53FA70 SkyrimSE+0x53FBD9
.echo ==== AE 32696 conversion ====
u SkyrimSE+0x53FD20 SkyrimSE+0x53FF1B
.echo ==== AE 63374 manager ====
u SkyrimSE+0xBA4E30 SkyrimSE+0xBA4F11
.echo ==== AE 63595 project event ====
u SkyrimSE+0xBB31B0 SkyrimSE+0xBB3361
.echo ==== AE 63859 adapter ====
u SkyrimSE+0xBC32D0 SkyrimSE+0xBC3333
.echo ==== AE 65232 traversal setup ====
u SkyrimSE+0xC28AF0 SkyrimSE+0xC28CAA
.echo ==== AE 65237 traversal ====
u SkyrimSE+0xC28F30 SkyrimSE+0xC29FC9
.echo ==== AE 63923 collector ====
u SkyrimSE+0xBC72E0 SkyrimSE+0xBC7449
.echo ==== PP_CAPTURE_END ====
.logclose
```

### 2. 同一 DLL 的 A/B 对照

- [ ] A 使用 [v241 B 配置](diagnostics/native-query-onsite-v241-20261223/CharacterPanel.v241-B.ini)，显式加 `NativeQueryPredictionGateProbe=false`。B 仅改此项为 `true`。两组均保持 `DetailedAnimationTrace=true`、`NativeQueryProbe=true`，关闭资源、矩阵、时间线和其他新增探针。
- [ ] 第三人称站立，左法术右剑，开包卸剑、装剑、再卸剑，每次等待待机稳定。关包检查世界动作，再做左盾右剑对照。每组退出后立即分别保存日志和 INI。挂起、崩溃或动作退化时停止 B，按[隔离条例](#probe-isolation)回退 A。
- [ ] A 无 `ANIMATION NATIVE PREDICTION`。B 按 `actor/request/source-generation` 对齐每条 `phase=default-object` 与一条预测检查记录，待机跳过。两组对比动作顺序、关包、异常及原有事件解析。所有 B 行均应有 `prediction-called=false`。
- [ ] 核对 `active-index`、`graphs`、`project`、`event`、`panel-event`、`event-id`。同项目同事件 ID 应稳定，0 合法。优先看 `Unequip`。若 `graph-mismatch`，保留视角和请求号，先查默认图选择。若 `event-unmapped`，用 `lookup` 区分表不可读、链超限和确实未命中。不要用投影事件补值。
- [ ] `current-bindings` 只列活动节点中的 clip 绑定索引，最多检查 256 个节点、记录 32 项。`partial=true` 时基线不完整。记录存在不证明片段有姿态贡献。`mapped=true` 仅说明真实角色的事件可在该项目找到，不能判 3B 预测通过。后续仍需[预测与世界参照对照](native-animation-query-feasibility.md#prediction)。

**已上机（2026-12-26）：A/B 两组与同轮 WinDbg 九段采集均已归档；见[归档](diagnostics/native-query-v242-20261226/README.md)。** AE 1.6.1170，第三人称站立，同一 v242 DLL（`412ef99`，构建标识沿用旧标签 `CharacterPanel-scenegraph-v239-left-spell-arm-layer-20261219-412ef99e0b-cl94faaed0c6-20261226T032703Z`）；A/B 条件档逐行只差 `NativeQueryPredictionGateProbe` 一行。

- **A 组**（`NativeQueryPredictionGateProbe=false`）：`ANIMATION NATIVE PREDICTION` 0 行；`ANIMATION NATIVE QUERY` 76 行（intent 36、condition-sources 13、virtual-context 13、default-object 13、result 1）；`[E]` 0、exception 0。req4 `WeapOutLeftReplaceForceEquip` 的 default-object `resolved=false`。
- **B 组**（`=true`）：`ANIMATION NATIVE PREDICTION` 9 行，全部 `phase=gate`、`prediction-called=false`、`reason=ok`、`lookup=ok`、`partial=false`、`active-index=0`、`graphs=2`、`project='DefaultFemale'`；`event-id` 为 `Unequip=144` ×4（req 3/5/11/13）、`WeapEquip=2` ×4（req 4/7/12/15）、`ShdEquip=21` ×1（req 9）。9 条 `phase=default-object` 与 9 条门控逐条相邻配对，无 `reason!=ok`、无 `event-id=0`；待机请求 1/2/6/8/10/14 仅有 `phase=intent … skipped=no-transition`。`[E]` 0、exception 0。req15 `source-drawn=true`、`current-bindings=[23,681,15075]`（其余 8 条 `[12220]`）。
- **口径**：`mapped=true` 只是 `reason=="ok"` 的别名，独立映射证据是 `lookup=ok` 与 `event-id`；`prediction-called=false` 是格式串字面量（该路径未引用 32693/32696/65232/65237 等 ID）。req9 的 default-object `ShdEquip` 对 `panel-event=WeapOutLeftReplaceForceEquip` 是门控按 43645 默认对象事件走的正常结果。
- **判定**：门控路径成立——`reason=ok` 表示 `prediction_gate_reason()` 的 source-current → manager → index → same-graph → third-person → active → project → event-resolved → event-id 全部通过。**不等于 3B 通过**：没有预测调用，也没有世界参照对照。B 组末条 prediction 后约 0.44 s 即关包，缺待机稳定与关包后世界动作证据。
- **WinDbg 九段（同轮）**：1,763 条指令、9 段完整、`PP_CAPTURE_END` 在 L1835/L1836，无 `???` 与读内存失败（`qd` 恢复由操作记录确认，不在日志内）。判读：32696→63374 为 `rdx=request`、`r8d=图下标`（-1 取 `manager+0xB0`），旧 `edx=graphIndex` 记录错误；63374 取 `manager+0xA0` 可重入自旋锁并在返回前释放；65237 递归节点分支的 `[node+0x9C]=1`（rbx 为当前节点，非顶层图）受 `ctx+0x0B` 门控（本路径 0），`0xADE960`/`0xAE8510` 受 `meta+8`（=ctx+9）门控不触发，深层唯一 graph 内写是 `eventID==randomTransitionEventID` 分支的 `graph+0x78` PRNG；运行时 `0xC28B99..9F` 为 `xor eax,eax; nop×5`（静态 `movsx eax,[rdi+0x128]`），65232 初始容量恒 0、走按需扩容，来自 `SrtCrashFix_AE`（numStaticNodes 置 0）。九段判读见 [windbg-nine-segment-audit.md](diagnostics/native-query-v242-20261226/windbg-nine-segment-audit.md)。

<a id="windbg"></a>

## WinDbg 通用步骤与 3A 历史命令

**3A 已归档，3B 使用上方九段命令。** 先采一次运行中游戏的指令快照，无需切换装备、开启面板或重跑 A–D。目标是核对 32633 缺少参数时的回退逻辑，以及 13106 如何使用返回的资源。快照只能说明代码有哪些分支，无法证明某次换装实际走了哪条分支。

### 1. 启动前

- [ ] 备份上轮 `CharacterPanel.log` 和实际 INI。记录游戏版本、MO2 配置名称、插件构建标识。关闭 NativeQueryProbe、NativeQueryResourceProbe、NativeQueryMatrixProbe、WorldEquipProbe、ClipActivateWatch 和 SourceTimeline。
- [ ] 在 PowerShell 中执行以下命令。已安装 [WinDbg](https://learn.microsoft.com/en-us/windows-hardware/drivers/debugger/the-amli-debugger) 时跳过第一行。

```powershell
winget install Microsoft.WinDbg
New-Item -ItemType Directory -Force -Path C:\PPTrace | Out-Null
```

- [ ] 通过 MO2 和 SKSE 启动游戏，读入测试存档，稳定后按 Esc 暂停。切换到桌面，在 PowerShell 核对进程、版本和磁盘文件哈希。

```powershell
$game = Get-Process -Name SkyrimSE
$game | Select-Object Id, Path, FileVersion
Get-FileHash -LiteralPath $game.Path -Algorithm SHA256
```

仅适用与[仓库镜像](../asset/README.md)相同的 AE 1.6.1170，SHA-256 为 `C434208894F07F604B852F29B8EDC3A58C4DE63DE783373733E72B2B73F33BE9`。进程有多个、版本或哈希不符时，先记录差异并停止使用下方地址。

### 2. 非侵入式附加

- [ ] 在 WinDbg 选择 **File → Attach to process**，勾选 **Noninvasive**，选中刚才核对的 SkyrimSE.exe 进程。也可从 PowerShell 执行 `windbg -pv -pn SkyrimSE.exe`，两种方式任选一种。
- [ ] 在 WinDbg 的 **Command** 窗口执行 `lmvm SkyrimSE`，核对模块名、路径和版本。若找不到模块，执行 `lm` 保存模块列表并用 `qd` 退出。不要猜测地址。
- [ ] [非侵入式调试](https://learn.microsoft.com/en-us/windows-hardware/drivers/debugger/noninvasive-debugging--user-mode-)期间游戏线程暂停属预期。不要用 `g`、断点、单步或内存写入。以下命令均在 WinDbg 中执行。

### 3. 保存八个函数的反汇编

先执行第一行，确认 WinDbg 显示已打开日志。若失败，检查目录和写入权限。其余命令按行执行。使用模块名加 RVA 自动适应本次加载基址。每个 [u 命令](https://learn.microsoft.com/en-us/windows-hardware/drivers/debuggercmds/u--unassemble-)的末地址为目标范围最后一个字节。32633 的三个连续展开区段已合并为 517 字节。

```text
.logopen /t C:\PPTrace\PlayerPanel-AE1170.txt
.expr /s masm
lmvm SkyrimSE
lm m CharacterPanel
.echo ==== AE 32633 filter ====
u SkyrimSE+0x53C320 SkyrimSE+0x53C524
.echo ==== AE 32665 project lookup ====
u SkyrimSE+0x53D570 SkyrimSE+0x53D634
.echo ==== AE 32628 query wrapper ====
u SkyrimSE+0x53C080 SkyrimSE+0x53C0CF
.echo ==== AE 43625 resource lookup ====
u SkyrimSE+0x7C5B00 SkyrimSE+0x7C5DF3
.echo ==== AE 43645 event resolution ====
u SkyrimSE+0x7C66B0 SkyrimSE+0x7C6829
.echo ==== AE 32660 resource IDs ====
u SkyrimSE+0x53D190 SkyrimSE+0x53D33D
.echo ==== AE 13106 resource consumer ====
u SkyrimSE+0x193280 SkyrimSE+0x19345F
.echo ==== AE 63468 load queue ====
u SkyrimSE+0xBA8C00 SkyrimSE+0xBA8DC9
.echo ==== PP_CAPTURE_END ====
.logclose
```

### 4. 退出、验收与回传

- [ ] 执行完 `.logclose` 后输入 [`qd`](https://learn.microsoft.com/en-us/windows-hardware/drivers/debuggercmds/qd--quit-and-detach-)，确认游戏恢复响应。中途失败也要先关日志再分离，保留错误原文。
- [ ] 在 `C:\PPTrace\` 找到本轮 TXT。[`.logopen /t`](https://learn.microsoft.com/en-us/windows-hardware/drivers/debuggercmds/-logopen--open-log-file-) 会在文件名中加入进程号和时间。确认包含 SkyrimSE 模块基址、八个 AE 标题、各段指令地址、机器码、助记符和末尾 `PP_CAPTURE_END`。逐段检查是否有读内存失败、`???` 或空输出。只有结束标记不足以判定采集成功。
- [ ] 若入口直接跳出 SkyrimSE 模块，标出对应 AE ID，保留原输出，必要时另采纯净配置对照。不要把第三方跳转当成原版函数。
- [ ] 将 TXT、游戏 SHA-256、MO2 配置名、插件构建标识及异常说明一并归档至 `docs/diagnostics/native-query-windbg-日期/`。提交前检查本机路径中的个人信息。无需提交 EXE、完整进程转储或存档。

**判读顺序**　先查 32665 → 32633 的过滤器布局、缺参回退与 `+0x80` 语义，再查 13106 → 43625 → 63468 的资源用途。用 [C 组记录](diagnostics/native-query-onsite-v241-20261223/README.md)对照，Row 0 的未知事件仍保留待证。若仍需核对实际命中或返回资源，再做 D 组。以 C 组 INI 为底，只将 `NativeQueryMatrixProbe` 改为 `true`，避免同时开启世界时间线。下一次启动前备份完整日志和 INI。

**采集归档（2026-12-24/25）**　两次 AE 1.6.1170 WinDbg 非侵入式指令采集已归档于 [native-query-windbg-20261225](diagnostics/native-query-windbg-20261225/README.md)：run1 仅 8 个主段（缺 `qd` 致 PID 11432 挂起后重启），run2 含 8 主段 + 4 ext 段 + 12 callee 段（`qd` 后 PID 20124 恢复）。归档只保存反汇编原文与条件档 INI，不做业务结论；后续按上述判读顺序使用。

<a id="v241"></a>

## v241 原生查询分组复测

**已上机（2026-12-23）：仅 C 组日志留存，A/B/D 已覆盖；见[归档](diagnostics/native-query-onsite-v241-20261223/README.md)。** AE 1.6.1170，第三人称站立，沿用同一存档和加载顺序。每组使用相同 DLL 和 02 面板设置，开启详细跟踪与投影。关闭全局记录器、世界时间线、常驻图。每次换组完全重启，记录实际 INI、启动构建标识和完整日志。遇到异常立即停组并回到前一组隔离。

**状态说明**　本分组表是历史复测协议与状态记录；当前优先顺序见 [WinDbg 指令采集](#windbg)。若后续重采 D 组，以 [CharacterPanel.v241-C.ini](diagnostics/native-query-onsite-v241-20261223/CharacterPanel.v241-C.ini) 为底，仅把 `NativeQueryMatrixProbe=true`，不要沿用归档 D INI 的 `SourceTimeline=on` 等额外设置。D 原日志已被覆盖，其结果不可引用；A/B/D 用于业务判定须重采。

**D 组复测（2026-12-26，v242 DLL）**　按上述基线完成 4 张完整 13×13 网格（各 pairs=169、tested=338，无跳过）：WeapEquip `hits-two→hits-three` 0→49（gained 49）、WeapOutLeftReplaceForceEquip 0→44（gained 44）、ShdEquip 169→169、Unequip 0→0；`[E]` 0、exception 0。与离线回放预测（49/44/0）一致。见 [D 组归档](diagnostics/native-query-dgroup-20261226/README.md)。

| 组 | NativeQueryProbe | NativeQueryResourceProbe | NativeQueryMatrixProbe | 检查重点 |
| --- | --- | --- | --- | --- |
| A 基线 | false | false | false | 无原生查询行，面板照常装卸 |
| B 意图 | true | false | false | 待机仅有 `phase=intent skipped=no-transition`。过渡分开记录真实角色、面板上下文、事件是否相符 |
| C 资源 | true | true | false | `phase=result` 为真实角色查询，`phase=diag filter=empty` 为另一次空过滤检查。首个有效项目查 `project-record` 和 `project-dump` |
| D 矩阵 | true | true | true | `segment-filter` 比较两项、三项值 0、三项值 1，`matrix-summary` 检查同一事件 169 对结果 |

1. **左手保留法术，右手剑装卸两轮。** 收鞘状态开包，卸剑时 `panel-hands` 右手已空，`virtual-hands` 保留旧剑。检查 `virtual-drawn=true`、`graph-left=9 graph-right=1`（按字段名读）、`dobj=68`。收剑后进入法术待机，不再查询 67。另在持出状态重复。
2. **左手盾牌不变，空右手装剑。** 比较单独装盾和保盾装剑。后者投影为 WeapEquip 时查 67，记录真实事件是否仍为 ShdEquip。另测空手单装火把。只回待机的操作按投影结果单列。
3. **判断资源覆盖。** 查 `records=dumped`、`partial=0`、`truncated=false` 和行号连续后，再判断表内是否有 Unequip、WeapEquip、ShdEquip、torchEquip。每项核对事件指针、参数名、范围和实际 ID。记录缺失或截断时保留待证。
4. **判断第三参数。** `mounted=-1` 表示没有传该项。比较 `hits-two`、`hits-three`、`gained` 和 `lost`。同一事件和手型仅在补 0 后命中才支持该假设。值 1 可能命中另一条骑乘记录。核对返回资源是过渡还是待机，并单独判断 [3A 判据](native-animation-query-feasibility.md#resource)。关包至少观察 10 秒。

<a id="v238"></a>

## v238 五组检查

**已上机（2026-12-19 12:42–12:53，日志 [CharacterPanel-v238-run-20261219-1253.log](diagnostics/v238-unequip-staff-torch/CharacterPanel-v238-run-20261219-1253.log)，sha256 `904d993a…`，70030 行，请求 1–96，0 条 `[E]`，无崩溃）。** 通过项：IED 历史挂点 `available phase=data-loaded`（L40）；盾+剑卸装两轮完整（请求 3/5：`projected-drawn=true`、`IsUnequipping=1`、Smooth `1hm_unequip.hkx` 替换、`weaponSheathe`、`cleared=unequip-complete`、待机 `hand-override=false`）；剑/钉锤+火把仍为 `Tor_1HMPose`；弩卸装 `reversed=true` / `speed=-1`；待机 `IsUnequipping=0`。部分通过：7 条 `source=historical`（盾+剑 3/5/8、火把+剑/钉锤 46/50/53/57），配盾卸钉锤与配法术卸钉锤未测，中途换武器 `cleared=equipment-change` 仅弩 1 次；法杖+火把 `outcome=composed` 5 次（body=`staffright_idle.hkx`、arm=`tor_idle.hkx`），但 `transition=unequip form=staff` 为 0，卸杖未测；左手杖/双持/卷轴卸剑/普通弓未测；5 次配剑/钉锤卸盾落 `unequip-route-unavailable`。**实机发现**：右手法杖 + 左手法术/卷轴（请求 85–91）只播 `StaffRight_Idle`，缺世界侧的 `MLh_Idle` 左臂层 → [v239 左手法术左臂层](diagnostics/v239-left-spell-arm-layer/README.md)（已上机，用户反馈仍有多处问题，暂缓处理）。Release 构建及 18 个离线测试程序通过；游戏内使用 Skyrim AE 1.6.1170，测试包内含 DLL 和 [02-panel 配置](../config/test-profiles/02-panel.ini)，可作为单独模组覆盖测试，禁用测试包后重启恢复，未修改仓库默认 INI。

- 构建标识 `CharacterPanel-scenegraph-v238-unequip-staff-torch-6f2aa0eb1b+dirty-cl94faaed0c6-20261218T025718Z`
- DLL SHA-256 `F75B7918C6B88405A59F37163F415A5B6A14BD72F4B998C4D184EE32BA12D142`
- INI SHA-256 `B45B77EE22815767A87EE0529D58DCF60D8DADDE780C535A23593C60C21AA964`

离线已按 [v237 的 12 次右手卸装](animation.md#retained-left)回放，路由、持出、收鞘和交接手均符合预期。模拟挂点的准入与拒绝不代表真实 IED 已接入。

完全重启游戏，确认 `PanelClipProjection=true`、`DetailedAnimationTrace=true`、`IndependentGraph=off`。保持 `ClipActivateWatch`、`WorldEquipProbe`、`DisplayShadow` 关闭。与 v237 使用同一存档和加载顺序。每一步等到待机后再等 3 秒，记录请求号。

- [ ] **启动**　查找 `OAR IED historical placement available phase=data-loaded`。若 unavailable，保留完整的 `reason` 和错误码或提供方版本。其余场景可继续，历史挂点项记为未通过。`ShowIEDDisplays` 控制额外模型显示，不能代替此检查。
- [ ] **盾牌 + 剑**　保留盾牌，装备、卸下右手剑两轮。查看 `pending-action=unequip` 的 `projected-drawn=true`、`IsUnequipping=1` 和 `override-hands`。核对绑定路径、收剑方向、`weaponSheathe`、模型隐藏和盾牌待机。与世界侧同装备收鞘录像比较，分别记录 Smooth 与其他候选被拒的原因。
- [ ] **历史挂点**　分别配盾牌、火把和法术卸钉锤。查找 `OAR IED PLACEMENT ... source=historical`，核对武器 ID 和手位。完整播放后查 `cleared=unequip-complete`，再测中途换武器的 `cleared=equipment-change`。只看到 available 仍不足以确认条件实际使用了历史挂点。
- [ ] **法杖 + 火把**　先持火把，装备右手杖，等到待机，关包再开包，卸杖。观察左臂、手指、火把位置和右手动作。持杖时应见 `ANIMATION TORCH ... outcome=composed`，核对手臂片段来自 TOR_Idle 或其 OAR 替换。卸杖后火把独立待机，重装杖后单独卸火把应清除左臂层。
- [ ] **回归**　剑或钉锤配火把仍使用 Tor_1HMPose。补测左手杖、双持和卷轴保留时卸剑。对照普通弓和弩的卸装方向及注释。核对待机恢复 `hand-override=false` 和 `IsUnequipping=0`。

每次关包核对 DAC 恢复，观察至少 10 秒。保存实际 INI、完整日志、录像和异常时间。若崩溃，暂停该组并按[隔离条例](#probe-isolation)保留现场。本轮未改变原生查询路线或图的生命周期。

<a id="profiles"></a>

## 配置与扩展回归

把所选文件复制为模组中的 `SKSE/Plugins/CharacterPanel.ini`，先备份原配置。六份样例均关闭两项全局记录器，按启动日志确认生效。测试后恢复原 INI 并重启。

| 配置 | 单独验证的内容 |
| --- | --- |
| [01-world](../config/test-profiles/01-world.ini) | 面板外 [F7 世界时间线](animation.md#crossbow)。另按 [M2](native-animation-query-feasibility.md#m2) 录制自然换装、旧组合主动收鞘与新组合稳定待机 |
| [02-panel](../config/test-profiles/02-panel.ini) | [装卸与混持](animation.md)。补测空手往返匕首、斧、双手剑和双手斧，剑切法杖或法术，同款与异款双持各卸一手 |
| [03-loaded](../config/test-profiles/03-loaded.ini) 和 [04-shadow](../config/test-profiles/04-shadow.ini) | [常驻图加载与并行对照](independent-behavior-graph.md#shadow)，覆盖换装中断、F7、重开与读档 |
| [05-mt-idle](../config/test-profiles/05-mt-idle.ini) | 世界侧分别收起、持出后开包，切换剑、弓、弩。保持 MT_Idle，刷新模型，不重播取弩 |
| [06-ied](../config/test-profiles/06-ied.ini) | 安装 IED 时对照 02，收藏、取消收藏、再装备世界侧可见物品，检查重复和残留。与[历史条件读取](oar-hooks.md#placement)分开验收 |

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

[安装顺序](../src/main.cpp#L52)决定 A 和 C 仍有投影用的 Activate 钩子。`ClipActivateWatch=false` 只停止常规激活后的 [record](../src/animation/oar/clip_activate.cpp#L306)。C 可能报告钩子已安装，不能据此认为有片段记录。A 和 B 应有 `WORLD EQUIP probe=off`，C 和 D 需确认 `event-channel=dispatch-58377`。F 通过模块清单确认 DLL 未加载。

**执行与判读**

1. 先跑 A。计划每个启用的组做 3 次独立冷启动，记实测分母。若某组崩溃，立即保存该轮日志并暂停该组，避免启动覆盖现场。原 D 会话单列为历史样本。配置不符、场景缺失或观察未完成且无崩溃的轮次标为无效。
2. 若 A 未复现，只报“本组 0/N”。有必要且能安全复测时，再做 B、C，最后视需要做 D，每次与 A 比较。只在 B 或 C 复现时优先审查对应路径，仅 D 复现时检查组合时序。修复或更换 DLL 后另建批次，重新跑 A。日常回归结束恢复 A，勿常开全局探针。
3. 若 A 同签名复现，说明关闭两项记录仍可触发，按 E、F 继续隔离。若 F 仍复现，再逐个隔离第三方因素。任一组单次成败都不能独立归因或排除整个插件。
4. 同签名要求同一运行时、同一动画作业调用链、同一函数内 `+02F77A6` 或 `+02F77A9`，并核对 Scrap 身份和场景。其他崩溃单独记录。保留每轮构建标识、开关实值、组号、关面板与故障时间、窗口状态、观察秒数、结果及对应 CharacterPanel 和 CrashLogger 日志。无转储时将内存损坏来源保留为未知。

- **崩溃现场约束**　`CrashLogger.ini` 里 `Crash Log Write Minidump = false`，本次事故无转储可做对象级取证。若下一步仍需内存证据，开启该项后复现一次（转储 500 MB–2 GB，需用户同意）。

### v232 事故依据

[L187 插件日志](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/diagnostics/world-staff-crossbow-20261213/CharacterPanel-v232-transition-edge-20261214-0023.log#L40)两项记录均开启，关包后进入 6000 ms 窗口，最后采样为 2519 ms，缺关闭摘要。[L188 崩溃报告](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/diagnostics/world-staff-crossbow-20261213/crash-2026-12-14-00-23-29-v232.log#L52)显示约 2.5 秒后动画作业线程在 `SkyrimSE.exe+02F77A6` 读空指针。Scrap `FF00715A` 来自 HLIORemi.esp，场景 Folgunthur01。栈中没有面板帧，仍须排查之前或其他线程的活动。

12 月 13 日另一次报告指向同一函数 `+02F77A9`，早于 v232 的选片变更，缺同次构建和原始配置。片段记录器曾出现的堆损坏另计。全局派发与开关窗共享的 `armed/count/rows` 有竞争风险。828 条片段行只有 8 种组合，另有 95 条截断。重复采样增加负载，不能当作激活次数，也不能证明已经越界。事故原因仍未确定。
