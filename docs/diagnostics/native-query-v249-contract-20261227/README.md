# v249 预注册 · 声明方向级 3B 正式签收（`C-3B-SIGNOFF v1`）

> **状态：已正式签收 `PASS (DIR-UNEQUIP-M2, C-3B-SIGNOFF v1)`（2026-12-27 上机完成，代码 `7a3942a`，[归档报告](../native-query-v249-20261227/README.md)）；§1–§7 冻结正文未改。**
> 本文件提交冻结后，§1–§7 判据、样本量规则与上机流程正文不得因实现困难或上机结果而修改。若代码事实与本文冲突导致无法编译或无法安全执行，必须停止实现并另起修订契约，不得私改判据。
> 基线：v248（`C-3B-WREF v1`）已在探索样本量（1 次冷启动 `2 W1 × 2 预测`）上证明去面板同源化的 `Unequip` 预测与非暂停世界主动收鞘 W1 在原始 `.hkx` 与 `playbackSpeed` 方向上一致（归档：[`native-query-v248-20261227/README.md`](../native-query-v248-20261227/README.md)）。

## 1. 签收层级与声明范围（冻结）

### 1.1 层级声明（严格对齐 `docs/native-animation-query-feasibility.md` §3.3 与 §3B）

本契约做的是**「声明支持的方向级」3B 过渡片段预测正式签收**（§3.3「每个声明支持的方向至少 3 次独立冷启动，每次 2 次有效重复」），**明确不宣称**以下更高层级目标：

- 不宣称「M2 整段无私有图替代」（S1 待机编排、阶段 4 播放/交接 ≤50 ms、3 个非端点采样点的资源时间趋势属于阶段 4 执行层范畴）；
- 不宣称「全范围 3B 替代私有图」（M1–M10、阶段 5/6 与移除模块复测属于后续范围接管）；
- 不宣称 2a–2d 虚拟上下文泛化（2a 旧手型剑/斧/空切换、2b 虚拟持出切换、2c 任意世界历史免疫、2d S1 待机直选属于后续泛化契约；2a–2d 在阶段 2 事件解析层的历史探针样本见 `docs/diagnostics/native-query-onsite-20261219/README.md` §10–§11）。

### 1.2 本契约声明的唯一签收方向：`DIR-UNEQUIP-M2`

- **物理意图**：收刀/收鞘过渡片段预测（M2 第 1 段「S0 收回右手武器，保留左手法术，不重装左手」的过渡段选片能力）。
- **输入域（预注册唯一支持域）**：第三人称、站立非潜行（`iIsInSneak=0`）、武器就绪域码（私有 `currentDefaultState=1`）、动作前右手装备单手剑（`GraphHandType` 图码 `1`）且动作前持出、左手法术（图码 `9`）且无盾牌。
- **触发场景（M2 暂停窗口）**：开包暂停期间在背包中卸下右手剑，使**真实玩家 Actor 右手已变为空**时触发 3B 查询（查询输入仍来自虚拟动作前语境：固定意图 `"Unequip"` + 动作前 `previous_hands` 图码 `(1,9)`）。
- **预期输出（声明值）**：原始模板片段 `.hkx` 路径 `Animations\1HM_Unequip.hkx`（规范化 `animations\1hm_unequip.hkx`），正放（`playbackSpeed > 0`），同时与非暂停世界**关包主动收鞘 W1-Sheath** 的主过渡段一致（判据同时核对 `main_base == norm_base("Animations\\1HM_Unequip.hkx")` 与预测命中实测 W1 的 `main_base`）。
- **其它事件**（如 `WeapEquip`、`WeapOutLeftReplaceForceEquip`）在本契约中仅作非阻断观察/信息报告，不纳入本方向 PASS 或 FAIL 判定（但若出现 `phase=snapshot equal=false` 或 `circuit-open` 仍按全局 L1 硬判据判永久 FAIL）。

## 2. 不变原则与全局 L1 安全边界（冻结）

1. **预测代码语义不变**：`predict_on_private_shell`、`apply_unequip_private_context`（图码、`i*Equipped` 非空图码空 0、`currentDefaultState=1`、可选变量、私有 clone `SyncBindings(false)`、`Default_Behavior` 定位与 `+0x80`/`+0x102` 写入）、`index_template_clip_paths`（含 region 缓存优化）的**行为逻辑一行不改**，保持 v248 已验证实现。
2. **世界图与锁/快照夹逼不变**：沿用 v248 全部机制——`updateLock` 内采 `before`、放锁跑私有壳、重持锁采 `after`；`scratch.reset()` 析构完成后才执行 `SourceControl::finish()`；`before`/`after`（`same_prediction_state`：全量图变量 words、PRNG、active SM 状态、`activeNodes` 指针与数量、`animationBindingIndex` 列表、`isActive`）不等或 `SourceControl`（`word_hash`、`queue-header-21` 事件队列头哈希、`activeNodes` 身份哈希等）不等，立即触发进程内熔断 `s_private_circuit_open` 并打印 `phase=circuit-open`。
3. **L1「世界图零污染」的诚实口径**：指 `phase=snapshot` `equal=true changed=none` 且新增观测字段 `oar-active-paths-equal=true active-node-ids-equal=true` + 预测窗口 `after-cleanup outcome=stable` + 无 `circuit-open` + 无崩溃/卡死、关包后世界动作正常 + 窗口内 N0 基线与预测后快照严格一致。已知引擎内部 `SyncBindings` 对未克隆模板成员的理论写入边界已在 `engine-63595-semantics.md` §7 披露；本轮的**重复查询对照（§3）专门实证检验这种写入是否会造成后续查询结果漂移**，但原有 `equal` 计算与快照白名单本身不扩改（新增两个独立字段单独校验）。
4. **禁止同开记录器**：测试 INI 中 `SourceTimeline=off`、`ClipActivateWatch=false`、`WorldEquipProbe=false`、`IndependentGraph=off`（严禁开启 F7 记录器或 `ClipActivateWatch`）。

## 3. 新增「同一冻结窗口无查询 / 单次查询 / 重复查询对照」（N0 基线 + 重复 trials）

### 3.1 新 INI 开关 `NativeQueryPredictionTrials`

- 位置：`[Experiment]` 下 `NativeQueryPredictionTrials`（`ini.GetIntValue("Experiment", "NativeQueryPredictionTrials", 1)`），默认 `1`。
- 夹取规则（写成 policy 纯函数并配单测）：`inline constexpr int normalize_prediction_trials(int raw) noexcept { return raw == 3 ? 3 : 1; }`（即只有恰为 `3` 才为 `3`，`0/1/2/4/-5` 全部归 `1`）。
- `settings.cpp` 读取原始值后经 `normalize_prediction_trials` 夹取，存为 `int g_native_query_prediction_trials`；`settings.h` 提供 `[[nodiscard]] int native_query_prediction_trials();`；启动日志在 `EXPERIMENT setting NativeQueryPredictionProbe={}` 紧接其后一行打印：
  `EXPERIMENT setting NativeQueryPredictionTrials={}`（输出夹取后的值 `1` 或 `3`）。

### 3.2 `probe_prediction_call` 内的重复预测执行结构（`trials = native_query_prediction_trials()`）

保持 `probe_prediction_call` 现有的前置门控、锁内 `query_event`/`query_event_id`/`query_source` 解析、`phase=scan`（每请求只打印 1 次，格式不变）、锁内 `before = capture_prediction_call_state(...)`、`admission_ok` 判断与 `private-intent-event-unmapped` 拒绝**完全不变**。在通过前置门控（`admission_ok == true` 且 `graph_ptr` 非空）之后（v248 约 2112 行处）：

1. **N0 无查询基线标记行（不调用任何预测）**：
   - 在进入 trial 循环前，在 `updateLock` 内对已验证可读的源角色 `character.eventQueue`（或直接从 `behavior->variableValueSet` 无关，取 `graph->characterInstance.eventQueue` 字段）对象头 32 字节做只读 `memcpy` + FNV-1a 64 位哈希（计算前必须先 `readable` 校验该 32 字节可读；`eventQueue` 为空或不可读则置 `queue-head32-readable=false`、`queue-head32=0x0`），读完后立即释放 `updateLock`。注：若 `graph->characterInstance.eventQueue` 是 `hkRefVariant`/智能指针类型，用 `.get()` 或参考 `SourceControl::source_snapshot` 里取 `queue` 指针的**同一行代码**拿到同一个 `queue` 指针再读其头 32 字节（与 `SourceControl` 的 `queue-header-21` 保持同一对象来源，只是长度统一取 32 字节方便换算）。若实现上直接在 `before` 的 `capture_prediction_call_state` 或 `SourceControl` 取队列指针处扩展读取更稳妥，允许在 `PredictionCallState` 中新增 `queue_head32_readable` 与 `queue_head32_hash` 字段在 `capture_prediction_call_state` 锁内一并采集（推荐这样做，直接复用 `SourceControl` 取 `queue` 的偏移/指针来源并在锁内完成可读检查）。
   - 打印 1 行**独立前缀**日志（不使用 `ANIMATION NATIVE PREDICTION` 前缀，因此完全不占用其 phase 集合、不影响 P-2 配对）：
     `SIGNOFF WINDOW N0 actor={:08x} request={} source-generation={} trials={} query-event='{}' query-source={} phase=n0-baseline words-count={} queue-head32-readable={} queue-head32=0x{:016x} active-nodes-count={} active-bindings-count={}`
     （`actor` 取 `context.actor_id`，`trials` 取 `trials`，`words-count` = `before.variable_words.size()`，`active-nodes-count` 取 `before` 中记录的活动节点数（见 `PredictionCallState` 字段）或重新在锁内读 `activeNodes->size()`，`active-bindings-count` = `before.bindings.size()`；所有字段类型用 `{}` 对应整型/字符串）。`trials=1` 时也打印这条 N0 基线行（`trials=1`），保持单 trial 与三 trial 结构一致。
2. **按 `trial = 1 .. trials` 循环执行预测（trial 1 即 N1 单次查询；trial 1..3 合起来即 N2 重复查询）**：
   - 每次循环都**完整重新执行** v248 的私有壳预测（包括重新按 `context.previous_hands` 计算虚拟图码并经 `graph_hands` 归一化，每次新建私有壳调用 `predict_on_private_shell(...)`——**不复用上一次调用的私有壳或状态**），以及紧随其后的 `updateLock` 内 `after = capture_prediction_call_state(...)` 与 `same_prediction_state(before, after)` / `source_control_ok` 计算。预拒绝逻辑（`!context.has_previous || context.previous_hands[0] == 0` → `private-pre-hand-source-missing`；图码 `<0` → `private-pre-hand-unknown`）放在每次循环内同样执行。
   - **每个 trial 独立生效世界快照保护**：
     - 若 `!pred.called`：若 `template_scan_ran && !same_prediction_state(before, after)` 则立即 `s_private_circuit_open = true` 并打 `phase=circuit-open`（格式同 v248 `world-snapshot-changed-during-prepare`）；打 `phase=refused`（v248 全部字段保持不变，**在该 `phase=refused` 行末尾追加** ` trial={} trials={}`）；随后**立即 `return` 中止本次请求后续 trial**（第 1 次失败绝不继续跑第 2/3 次）。
     - 若 `pred.called == true`：打印 `phase=call`（v248 全部字段保持不变，**在行末尾追加** ` trial={} trials={}`）、紧随 1 条 `phase=snapshot`（原字段 `equal={} changed={}` 后按 §3.3 追加观测字段）、再紧随 `min(count,16)` 条 `phase=record`（格式完全不变）。若 `!equal`（`!world_equal || !source_control_ok`），置 `s_private_circuit_open = true` 并打印 `phase=circuit-open`（v248 原格式 `reason=world-snapshot-changed changed={}`），随后**立即 `return` 中止后续 trial**。
   - **循环结束后正常返回**。同一请求的日志形态严格是：
     - 门控通过路径：1 条 `phase=scan`（若 `admission_ok` 为 true 进入锁内块后必打印 `scan`）+ 1 条 `SIGNOFF WINDOW N0 ... phase=n0-baseline` + 随后 `trials` 组（或第 t 个 trial 中止时 `t-1` 组 + 1 条 `phase=refused`（带 `trial=t`）/ `phase=circuit-open`）连续的 `(call → 1 snapshot → min(count,16) record)` 组，每组内部不允许插入其它请求的 prediction 行；
     - 门控未通过路径（`!admission_ok || !graph_ptr` 或 `gate.source_current`/`manager_present` 失败）：保持 v248 原样打印 `phase=refused`（行尾**不追加** `trial=` 字段），且不打 `SIGNOFF WINDOW` 行、不打 `phase=call`/`snapshot`/`record`。
   - 各 trial 调用之间不 `Sleep`、不做任何 `DispatchEvent`/`Update`（世界处于 `GameIsPaused()==true` 冻结态，每个私有壳独立新建析构，`trials=3` 总耗时约 `1.0 s`）。

### 3.3 `phase=snapshot` 行尾附加观测字段（不改 `equal` 原公式）

- 在 `phase=snapshot` 行末尾（`changed={}` 之后，空格分隔）追加：
  ` oar-active-paths-equal={} active-node-ids-equal={}`
  （布尔参数用 `true`/`false` 字符串或 bool 输出——**统一传 `equal_flag ? "true" : "false"` 字符串或 bool，保证日志显示为 `true`/`false`**）。
- 计算方式（纯只读、在 `before` 与每次 `after` 的 `capture_prediction_call_state` 锁内采集时计算）：
  - `active_node_ids_equal`：在 `PredictionCallState` 新增 `std::uint64_t active_node_ids_hash`（FNV-1a 64 位，对前 256 个 `activeNodes` 中每个槽位哈希 `nodeClone` 指针值与该节点的 `id`（若节点不可读则只哈希一个固定标记常量））。`before` 与 `after` 的该哈希相等即为 `true`；为空 nodes 时可读性标志一并校验。
  - `active_oar_hash`：在 `PredictionCallState` 新增 `std::uint64_t active_oar_hash` 与 `bool active_oar_readable`（初始 `true`），在 `capture_prediction_call_state` 内对前 32 个精确 vtable 为 `RE::hkbClipGenerator` 的 `nodeClone`（不可读则跳过并置 `active_oar_readable=false`）调用 `oar::current_clip_replacement(clip)`（已核实的纯只读 getter，锁内调用并在锁内完成字符串哈希，返回的 `std::string` 不外泄指针），哈希其 `path` + `"|"` + `variant` 与 `clip->animationBindingIndex`；同时统计哈希的 clip 数。`active_oar_paths_equal` = `before.active_oar_readable && after.active_oar_readable && before.active_oar_hash == after.active_oar_hash`。
- 原 `same_prediction_state`（驱动 `equal` 与熔断）**不加入这两个新哈希**（避免改变原有熔断白名单），`equal` 公式保持 `world_equal && source_control_ok` 不变；离线 P-3 判据同时独立要求 `oar-active-paths-equal=true` 与 `active-node-ids-equal=true`。

## 4. 世界参照采样器（`NativeQueryWorldRefProbe`）

`world_ref_probe.cpp` 与 `world_ref_probe_policy.h` **一行不改**，保持 v248 已验证的分段与 `WORLD REF PROBE` 日志格式。离线判据沿用 v248 的 `norm_base`、待机叶名白名单与 `is_transition_candidate` 规则（见 §5.1）。

## 5. 离线判读算法（写死，单次会话级与跨会话级分离）

### 5.1 通用基础规则

- `norm_base(path)`：与 v248 完全一致（`strip()` → 小写、`/`→`\`、去掉开头 `./` 或 `.\` 重复、确保以 `animations\` 开头，空字符串返回 `""`）。
- `leaf_name(path)`：`norm_base` 后最后一个 `\` 之后的部分。
- 待机叶名精确集合 `IDLE_LEAF_EXACT = {"mt_idle.hkx", "1hm_idle.hkx", "mlh_idle.hkx", "2hm_idle.hkx", "idle.hkx"}`；`is_transition_candidate(base)` 为真当且仅当 `norm_base(base)` 非空、`leaf_name` 不在 `IDLE_LEAF_EXACT` 且不以 `mt_idle` 或 `scar_` 开头。
- **单个 W1 segment 提取规则（与 v248 §5.3 相同）**：某 `segment` 组首行必须是 `phase=segment-start`（`paused=0`），`pre-clip` 紧跟其后，之后为 `clip-enter`/`clip-exit`/`idle-stable`/`budget-stop`。仅当 `segment-start` 的 `trigger-source == "is-unequipping-rise"` 且 `r-type == 1 && l-type == 9 && r-eq == 1` 时属于「起手合格 rise 段」（其它段归入 `OUT-OF-SCOPE-SEGMENT` 透明列出，不进 `W_list` 也不判失败）。
  - 对起手合格 rise 段：提取段内满足 `is_transition_candidate(base)` 的 `clip-enter`，按「同键 `(node_id, norm_base(base))` 第 j 次 enter 配对第 j 次 `t-ms >= enter.t-ms` 且 `seq > enter.seq` 的 exit」配对：
    - 配到 exit：`dur = max(exit.lived_ms, exit.t_ms - enter.t_ms)`，`local_exit = exit.local_time`；
    - 未配到 exit：`dur = 该段最大 t-ms - enter.t_ms`（小于 0 取 0），`local_exit = 段内该实例最后一行（enter 自身或后续非 exit 采样）的 local_time`（若只有 enter 一行则 `local_exit` 取段内其它 `idle-stable` 中同名行 `local-time` 的最大值；都取不到则 `local_exit = local_enter`）。
    - 候选集 = `dur >= 250` 的实例；候选集为空则该段判 `W1-NO-TRANSITION`；主过渡 = `t-ms` 最小（并列取 `seq` 最小）实例。
  - 合格 W1 元素记录：`segment`、`main_base = norm_base(...)`、`main_speed = speed`、`main_local_enter`、`main_local_exit`、`main_oar_path`。

### 5.2 单次会话判读（`--session <log> --ini <该会话ini副本> --expect-mode n0|signoff`）

1. **会话 INI 与身份核对**：
   - `--expect-mode n0` 要求：`NativeQueryPredictionProbe=false`、`NativeQueryPredictionTrials=1`；`--expect-mode signoff` 要求：`NativeQueryPredictionProbe=true`、`NativeQueryPredictionTrials=3`。
   - 两种模式共同核对归档 INI 副本中：`NativeQueryWorldRefProbe=true`、`IndependentGraph=off`、`PanelClipProjection=true`、`PanelClipProjectionShell=separate`、`PanelClipProjectionModeGate=looping`、`NativeQueryProbe=true`、`NativeQueryPredictionGateProbe=true`、`SourceTimeline=off`、`ClipActivateWatch=false`、`WorldEquipProbe=false`（`[Experiment]`）、`DetailedAnimationTrace=true`（`[Diagnostics]`）。
   - 日志启动行实读核对（关键可机检项）：身份行含 `v249` 且不含 `+dirty`；`EXPERIMENT setting NativeQueryPredictionProbe=<期望值>` 存在；`EXPERIMENT setting NativeQueryWorldRefProbe=true` 存在；当模式为 signoff 时 `EXPERIMENT setting NativeQueryPredictionTrials=3` 存在（n0 模式要求 `NativeQueryPredictionTrials=1`）。若 INI 键值或上述 `EXPERIMENT setting` 日志实读值与模式不符 → 判 **`INVALID-CONFIG`**（不是模型 FAIL，该会话不计入有效样本，报告中明确写出哪一项不符）。

2. **L1 硬判据（无论模式均判）**：
   - **P-2 协议**：
     - `ANIMATION NATIVE PREDICTION` 的 phase 只含 `gate|scan|call|snapshot|record|refused`，`w0=` 为 0；
     - 按日志中 `phase=gate|scan` 或相邻归属把 prediction 行按 `request=` 连续分组（同一 `request` 若出现多组非连续行判 FAIL）。对每组：若含 `call`，组内不得有 `refused`；按顺序解析：允许开头 `0..1` 条 `gate`（`gate` 阶段门控行的 `phase=gate` 属预测前置检查，允许出现且与调用/拒绝共存——注意 v248 实测每个请求都有 1 行 `phase=gate` 在 `scan` 之前，所以合法序列允许 `0..1 gate` + `0..1 scan`），然后进入以下分支之一：
       - **拒绝分支**（无 `call`）：若有 `scan`（最多 1 条），其后跟 **1 条 `phase=refused`**（且 `prediction-called=false`，行尾可有 `trial=` 可无）；若无 `scan`（锁外门控拒绝），后跟 **1 条 `phase=refused`**。`refused` 之后不得有任何 `call`/`snapshot`/`record`/`refused` 或 prediction 行。同时允许 `refused` 前有一条 `phase=circuit-open`？——**不允许**，出现 `phase=circuit-open` 直接计入 L1 FAIL（下面 P-3 处理）。若只有 `phase=gate`（无 `scan`/`call`/`refused`，例如 `gate` 行本身 `prediction-called=false` 且是环境前置未达预测调用点，如 intent 跳过其实不打 prediction gate）：只要该 `gate` 行含 `prediction-called=false` 且后续无任何 prediction 行则允许（记为 gate-only 非调用组）。
       - **调用分支**（含 `call`）：`gate`（0..1）+ `scan`（0..1）后，紧跟 **0 或 1 条** `SIGNOFF WINDOW N0`（该 `SIGNOFF WINDOW N0` 前缀不是 `ANIMATION NATIVE PREDICTION`，所以检查 `ANIMATION NATIVE PREDICTION` 子序列时它自然不在其中；但在离线脚本检查原始行顺序时，若存在 `SIGNOFF WINDOW N0` 行，它必须位于该请求最后一条 `scan`/`gate` 之后、第一条 `call` 之前，且 `request` 相同、`trials=` 与该组 `call` 行的 `trials=` 一致）。随后是一组或多组连续的 `(1 条 phase=call → 紧随 1 条 phase=snapshot → 紧随 min(count,16) 条 phase=record)`：
         - 若 `call` 行含 `trials=` 字段（signoff 模式 v249 必含）：各组 `trial=` 必须严格为 `1, 2, ...` 连续递增，`trials=` 全部等于 3（signoff 模式）或 1（若 trials=1）；允许最后一组不是 `call` 而是一行 `phase=refused`（带 `trial=k`，`k` 恰为上一完整组 trial 序号 + 1，且前面完整组数 `< trials`），之后立即结束该组（「中止调用形态」，协议合法但按 §5.2 第 4 条判 `WINDOW-ABORTED` 失败信号）；若跑满 `trials` 组则最后一组 `record` 后不得再有该请求 prediction 行。若每组 `call` 不含 `trials`（兼容非 signoff 门控外路径或旧格式）：要求恰 1 组完整 `call→snapshot→record`。
     - `record` 的 `base-status` 属于 `{unique, ambiguous, unresolved}`；
     - `WORLD REF PROBE` 行检查同 v248 P-2：`paused=0`、phase 集合合法、每段首行 `segment-start` 且仅 1 条、`pre-clip` 只紧跟 `segment-start`、`segment` 号单调不减、`clip-exit` 的 `norm_base` 在段内之前出现过（在 `pre-clip` 或更早 `clip-enter` 中）。
   - **P-3 世界监控零变化**：
     - 所有 `phase=snapshot` 行 `equal=true changed=none` 且行尾 `oar-active-paths-equal=true active-node-ids-equal=true`；
     - 所有 `phase=call` 行 `snapshot-equal=true world-snapshot-equal=true source-control-ok=true`；
     - 所有 `PANEL CLIP PROJECTION ... phase=source-control when=after-cleanup` 行均 `outcome=stable`；
     - 全日志字符串 `circuit-open` 出现次数为 0（**注意**：判 `circuit-open` 时搜索精确 `circuit-open`，不搜索单独的 `phase=circuit`）。
   - **P-5 进程安全**：`[E]` 0、`exception` 0（若出现则列出原文由脚本判 FAIL 并给行号）、无对应时段 `.crash` 文件（若提供 `--skse-dir` 且 mtime 在日志会话期间新增则 FAIL；默认检查 `C:\Users\AmazingBuff\Documents\My Games\Skyrim Special Edition\SKSE` 下 mtime 在会话结束后不晚于 5 分钟的文件需谨慎——归档旧日志复跑时 `.crash` 文件时间早已固定，判据写为：列出 SKSE 目录 `.crash` 文件列表供报告参考，**不将目录中其它历史时间点的 `.crash` 误算到本日志头上**；脚本仅当 `.crash` 文件 mtime 落在本日志会话 `[start-60s, end+300s]` 区间内才计 P-5 FAIL）。

3. **N0 模式（`--expect-mode n0`）会话判定**：
   - `N0` 会话额外要求：`ANIMATION NATIVE PREDICTION` 行数为 **0**，`SIGNOFF WINDOW` 行数为 **0**（若 `NativeQueryPredictionProbe=false` 但出现了 prediction 行，判协议 FAIL 或 `INVALID-CONFIG`——直接判 P-2 FAIL）。
   - 提取 `W_list`（按 §5.1）：若有任何起手合格 rise 段为 `W1-NO-TRANSITION` → 触发明确失败信号 `W1-NO-TRANSITION`（属于永久失败）；若有 `main_speed == 0` → `W1-ZERO-SPEED`（永久失败）；若 `W_list` 非空但 `main_base` 不全部相等或 `main_speed` 正/负符号不一致 → `W1-HETEROGENEOUS`（永久失败）。
   - 检查 W1 时钟推进与声明路径（与 N1 世界参照一致）：要求每个 `main_local_exit - main_local_enter > 0`（否则 `W1-CLOCK-NOT-ADVANCING` 永久失败），且共同 `main_base == norm_base("Animations\\1HM_Unequip.hkx")`（否则 `W1-UNEXPECTED-BASE` 永久失败）。
   - 要求 `len(W_list) >= 2`：若满足且无上述失败信号且 L1 PASS → 判 **`N0-PASS`**（该 N0 会话 `B_N0 = W_list[0].main_base`）；若无失败信号但 `len(W_list) < 2` → 判 **`N0-NOT-OBSERVED`**（样本不足，不计 PASS 也不是永久失败，可补做一次真正的 N0 会话；已触发的永久失败信号仍永久保留）。

4. **SIGNOFF 模式（`--expect-mode signoff`）会话判定**：
   - 窗口分组：遍历每个含 `call` 的 `Unequip` 请求组（`scan` 中 `query-event='Unequip'`）。对每个请求组检查其完整性与内容：
     - 若组内有任何 `phase=refused`（含 trial 中止 `refused`）：
       - 若 `reason` 以 `private-pre-`、`private-default-`、`private-intent-` 开头或等于 `sync-bindings-failed` → 记明确失败信号 **`CONTEXT-REFUSED`**（永久失败）；
       - 若含带 `trial=` 的中止 `refused` 且 `reason` 以 `private-pre-`/`private-default-`/`private-intent-`/`private-shell-` 开头或等于 `sync-bindings-failed` → 记 **`CONTEXT-REFUSED`**（私有语境构建失败属错用上下文，永久失败）；若 `reason` 为其它非 `private-*` 类（按 §3.3「缺对照归待证」原则）→ 记 **`WINDOW-ABORTED-PENDING`**（三 trial 因非语境原因未跑完，该窗口不计入有效窗口、属待证缺对照而**不单独触发永久失败**，在报告如实列出次数与行号，但要求最终有效窗口数 `>= 2` 才 `SESSION-PASS`）；
       - 若是在进入 trial 循环前（无 `call`、`refused` 不带 `trial=`）被非 `private-*` 的环境门控拒绝（如 `not-paused`、`graph-mismatch` 等）→ 记入 `ENV-GATE-REFUSED` 列表（该请求不产生有效窗口，本身不单独触发永久失败，但要求最终有效窗口数 `>= 2` 才能 `SESSION-PASS`；注意 `circuit-open` 已在 P-3 判永久 FAIL）。
     - 对完整跑满 3 个 trial（无 `refused`）的请求组：
       - **协议字段核对**：3 个 `call` 行均含 `trial=1/2/3`（连续递增）、`trials=3`，且该请求前面恰有 1 条 `SIGNOFF WINDOW N0`（`trials=3`）；
       - **TRIAL-IDENTICAL（三 trial 结果完全一致）**：trial 1、2、3 的 `count`、`returned` 以及各自全部 `record` 的 `(name, norm_base(base), base-index, base-status, weight_hex_lower, f1_hex_lower, f2_hex_lower, f3_hex_lower, b0_hex_lower)` 列表必须**逐一相等**；不相等记 **`TRIAL-DIVERGENT`**（永久失败）；
       - **上下文与真实卸剑核验**：
         - 要求 3 个 `call` 均 `virtual-context=on`、`pre-graph-types=(1,9)`、`hand-source=previous` 且 `scan` 行 `query-source=intent-fixed-unequip`：若不满足但 `pre-graph-types` 不是 `(1,9)`（且 `virtual-context` 为 `on` 或 `off` 已由输入决定）→ 归入 `OUT-OF-SCOPE-WINDOW` 透明记录（不进有效窗口，不判 FAIL，但同样不算有效样本）；若 `pre-graph-types == (1,9)` 而 `hand-source != previous` 或 `query-source != intent-fixed-unequip` → 记 **`INPUT-SOURCE-VIOLATION`**（永久失败，去面板化来源被违背）；
         - 查同 `request=` 的 `ANIMATION NATIVE QUERY ... phase=condition-sources` 行中 `source-hands=\(([0-9a-fA-F]+),([0-9a-fA-F]+)\)`：要求存在至少一条且其右手组（第 1 组）转成整数等于 `0`（允许小写或大写 `0`）→ 满足「真实角色右手已卸空」；若找不到 `condition-sources` 行或右手值非 `0` → 记 **`REAL-RIGHT-HAND-NOT-EMPTY`**（永久失败，场景上下文不符合预注册）。
       - **W1 匹配与字段语义（与 `W_list` 交叉核对）**：若 `W_list` 非空（令 `B = W_list[0].main_base`，`sign_w = 1` 要求 `main_speed > 0`）：对 trial 1（因 `TRIAL-IDENTICAL` 已保证 3 个 trial 相同，再额外断言三次各自也都匹配以防万一——直接对全部 3 个 trial 的 record 都检查）要求：每个 trial 都 `returned=true` 且 `1 <= count <= 4`，且其 `record` 中存在至少一条满足：`base-status == "unique"`、`norm_base(base) == B`、`bits_to_float(weight) > 0` 且与 `main_speed` 同号、`bits_to_float(f1) > 0.0`、`0.0 <= bits_to_float(f3) < 0.5`；且该命中 record 的 `norm_base(base)` 不在 `IDLE_LEAF_EXACT` 内、并且不等于该会话所有 W1 段后的 `idle-stable` 行的 `norm_base` 集合（预测与当前/目标待机可区分）。若不满足：细分 `L2-EMPTY`（`count==0` 或 `!returned`）、`L2-OVERBROAD`（`count>4`）、`L2-FIELD-SEMANTICS`（`weight`/`f1`/`f3` 字段范围不符）或 `L2-MISMATCH`（其余不匹配，若预测 base 等于 P 选片而非 B 则加标 `P-ONLY`）→ 全部记为 **`WINDOW-MISMATCH`**（永久失败，报告写细分原因与行号）。
     - 会话级 `W_list` 自身失败信号：同 §5.2 第 3 条的 `W1-NO-TRANSITION` / `W1-ZERO-SPEED` / `W1-HETEROGENEOUS` / `W1-CLOCK-NOT-ADVANCING` / `W1-UNEXPECTED-BASE`（这些即使 `W_list` 只有部分段不满足也按全量检查：`W1-CLOCK-NOT-ADVANCING` 与 `W1-UNEXPECTED-BASE` 对 `W_list` 中每一个元素检查，任一为 `<=0` 或 `norm_base != norm_base("Animations\\1HM_Unequip.hkx")` 即触发对应永久失败）。
     - **会话结论**：若出现上述任一永久失败信号或 L1 FAIL → 会话判 `FAIL`（属于永久失败会话，列出全部失败码与行号）；否则若完整有效窗口数 `count_valid_windows >= 2` 且 `len(W_list) >= 2` 且 L1 PASS → 判 **`SESSION-PASS`**；否则判 **`SESSION-NOT-OBSERVED`**（样本不足，列明当前 `count_valid_windows`、`len(W_list)`、`OUT-OF-SCOPE-WINDOW` 数、`ENV-GATE-REFUSED` 数）。

### 5.3 跨会话正式签收判据（严格 §3.3，绝不允许用补跑消除已发生的 FAIL）

离线脚本 `--archive-dir` 扫描归档目录下所有按 `run*.log` 命名（如 `run0-n0.log`、`run1.log`、以及用户补跑归档的 `run4.log`、`run-extra-*.log` 等所有匹配 `*.log` 的会话日志文件；为避免把说明性文件误读，只扫匹配 `run*.log` 的文件）的日志，配对同名 `.ini`（`run0-n0.log` → `run0-n0.ini`，找不到对应 `.ini` 则判该文件 `INVALID-CONFIG (missing paired ini)` 但不计入有效配置会话，报告披露）：
- 按**文件内日志首条时间戳或日志文件名 mtime**（优先用文件 mtime 排序即归档顺序，因为每次会话退出后才归档，mtime 顺序 = 真实测试先后顺序）确定会话先后顺序。
- **永久失败原则**：只要**任意一份**配对到 `.ini` 的已归档会话日志在 §5.2 中被判为 `FAIL`（含 L1 FAIL、P-3 观测字段 `false`、`CONTEXT-REFUSED`、`TRIAL-DIVERGENT`、`INPUT-SOURCE-VIOLATION`、`REAL-RIGHT-HAND-NOT-EMPTY`、`WINDOW-MISMATCH`、W1 一致性/字段语义失败等——**但 `INVALID-CONFIG` 会话除外**：`INVALID-CONFIG` 只检查它是否发生 `[E]`/崩溃/circuit-open，若发生全局安全异常仍判全局永久 FAIL，否则仅列为无效配置会话披露，不计有效样本）——**`DIR-UNEQUIP-M2` 正式签收立即且永久判 `FAIL`**，列出该会话文件名、失败码与精确行号。后续补跑再多 `SESSION-PASS` 也不能把总判定改成 PASS。
- **跨进程 N0 对照达成（`N0-PROCESS-PASS`）**：
  - 至少存在 **1 个**判为 `N0-PASS` 的会话；
  - 所有判为 `N0-PASS` 的会话其 `B_N0` 必须全部相等且等于 `norm_base("Animations\\1HM_Unequip.hkx")`（若 `N0-PASS` 之间互不相等，虽单会话内部一致但跨 N0 进程不一致 → 判永久失败 `N0-PROCESS-HETEROGENEOUS`）；并且该共同 `B_N0` 必须等于所有 `SESSION-PASS` 会话的共同 `main_base`（`B_sign`），若 `B_N0 != B_sign` 判永久失败 `N0-SIGNOFF-W1-MISMATCH`（证明开预测改变了世界主动收鞘参照或输入域漂移）。
- **正式 PASS 条件**：无永久失败 + `N0-PROCESS-PASS` 成立 + 判为 `SESSION-PASS` 的不同日志文件数 `>= 3`（这 3 个会话必须是 3 次不同的冷启动日志文件，且每份日志会话起止时间区间不重叠——脚本检查任意两个 `SESSION-PASS` 文件的日志首末时间戳范围不重叠，防止把同一次日志复制成两份冒充 3 次冷启动！若时间戳重叠则该重复文件判 `DUPLICATE-SESSION-LOG` 永久失败或拒绝计入并判 FAIL——**写死判 `DUPLICATE-SESSION-LOG` FAIL**，保证 3 次独立冷启动真实性）→ **`PASS (DIR-UNEQUIP-M2, C-3B-SIGNOFF v1)`**。
- 未满足上述 PASS 且无永久失败 → **`NOT-OBSERVED (incomplete runs)`**，输出还缺：`valid N0-PASS sessions`（现有数/需 1）与 `SESSION-PASS sessions`（现有数/需 3）以及每个已有 SIGNOFF 会话为何是 `SESSION-NOT-OBSERVED`（缺几个窗口或 W1）。

### 5.4 非声明事件的观察说明

判读脚本单独列出所有 `virtual-context=off` 的 `phase=call`（如 `WeapEquip`）的 `record` 名称与 `base` 供参考，**不计入本方向 PASS/FAIL**（但其 `phase=snapshot` 同样受 P-3 硬判据约束，若 `equal=false` 照样触发全局永久失败——因为世界污染是全局安全问题不分方向）。

## 6. 测试 INI、上机流程与防覆盖归档协议（用户严格照做）

### 6.1 安装位 INI（两档，由分析代理在每轮切换时改好，用户无需手动改 INI）

- **档 N0（仅会话 0 使用）**：公共项相同，`NativeQueryPredictionProbe=false`、`NativeQueryPredictionTrials=1`、`NativeQueryWorldRefProbe=true`。
- **档 SIGNOFF（会话 1/2/3 使用）**：`NativeQueryPredictionProbe=true`、`NativeQueryPredictionTrials=3`、`NativeQueryWorldRefProbe=true`。
- **公共项（两档都必须满足）**：`[Experiment]` 下 `IndependentGraph=off`、`PanelClipProjection=true`、`PanelClipProjectionShell=separate`、`PanelClipProjectionModeGate=looping`、`NativeQueryProbe=true`、`NativeQueryPredictionGateProbe=true`、`SourceTimeline=off`、`ClipActivateWatch=false`、`WorldEquipProbe=false`；`[Diagnostics]` 下 `DetailedAnimationTrace=true`。
- 每个会话归档时同时保存当时的 `CharacterPanel.ini` 为同名 `.ini` 副本，离线脚本用**该会话对应的 `.ini` 副本**核对 INI 项，用日志里的 `EXPERIMENT setting` 行核对 `NativeQueryPredictionProbe` / `NativeQueryPredictionTrials` / `NativeQueryWorldRefProbe` 的实读值。

### 6.2 严格防日志覆盖协议（每次冷启动必须走闭环）

SKSE 每次启动游戏会覆盖 `C:\Users\AmazingBuff\Documents\My Games\Skyrim Special Edition\SKSE\CharacterPanel.log`。因此：

1. 用户完成某次会话并**正常退出游戏**后，在聊天里回复「**第 X 次测完**」（X = 0, 1, 2, 3）；
2. 分析代理**先确认 `SkyrimSE.exe` 已退出**，立即把游戏目录的 `CharacterPanel.log` 与安装位 `CharacterPanel.ini` 复制到 `docs/diagnostics/native-query-v249-20261227/` 下（命名 `run0-n0.log` / `run0-n0.ini`、`run1.log` / `run1.ini`、`run2.log` / `run2.ini`、`run3.log` / `run3.ini`；若某次因样本不足需补开冷启动，命名 `run4.log` 等顺序递增，绝不覆盖已有归档文件），并对该会话跑单会话判读给出即时反馈（PASS / NOT-OBSERVED 还差几个样本 / 触发永久 FAIL 立即停止）；
3. 分析代理确认日志已安全归档后：
   - 若已触发永久 FAIL：立即通知用户**停止继续测试**，保留现场并分析/回退，不让用户白跑；
   - 若未 FAIL：把安装位 INI 切到下一轮需要的档位（会话 0 测完后切到 SIGNOFF 档；后续保持 SIGNOFF 档），然后明确告诉用户「**日志已归档，INI 已就绪，可以启动下一次游戏**」。
4. 用户**必须等分析代理回复「可以启动下一次游戏」之后才能启动游戏**（否则新进程会覆盖上一次还没复制出来的 `CharacterPanel.log`，被覆盖且未归档的会话样本不得计入，只能重开冷启动补足）。
5. 用户每启动一次游戏都算一次真实独立进程；离线脚本通过日志起止时间戳与游戏内 Session/进程唯一标识（若有）或起止时间区间不重叠检查，杜绝同一日志重复计数。

### 6.3 每个会话的用户操作步骤（统一、简单）

**通用准备**：载入与 v248 相同的存档（或同一测试角色），切**第三人称**、站立非潜行；装备固定为**右手单手剑 + 左手法术（左手绝不拿盾/近战/火把）**，会话期间不更换武器或法术，不改 OAR 设置。

- **会话 0（档 N0，无查询对照）**：
  1. 关包状态下确保右手剑**已拔出持出**（未拔先按拔刀/收刀键拔出），站稳 2 秒。
  2. 按正常**收鞘键**把右手剑收回鞘，原地不动等 **4 秒**。
  3. 按拔刀/收刀键把右手剑**拔出到持出状态**，站稳 2 秒。
  4. 再按收鞘键把剑收回鞘，原地不动等 **4 秒**。
  5. **正常退出游戏**（完全退出进程），回复「**第 0 次测完**」，等我归档并换 INI 后通知你再开下一次。
- **会话 1、2、3（档 SIGNOFF，每次冷启动做完全相同步骤）**：
  1. **先做 2 次关包主动收鞘 W1**：关包状态下确认右手剑已持出（若未持出按拔刀键拔出），站稳 2 秒 → 按正常**收鞘键收鞘** → **原地不动等 4 秒** → 再按拔刀键**拔出剑** → **站稳 2 秒** → 再按**收鞘键收鞘** → **原地不动等 4 秒**。
  2. **再做 2 次开包卸右手剑**：上一步结束时剑在鞘内（装备槽里还有剑），**按拔刀键把右手剑拔出到持出状态**（不用在背包卸下重装！），站稳 1 秒 → **第 1 次开包**：打开背包，**卸下右手剑**，保持打开约 **3 秒** → 关包原地等 **2 秒** → **把右手剑重新装备并确保拔出到持出状态**，站稳 **2 秒** → **第 2 次开包**：打开背包，**卸下右手剑**，保持打开约 **3 秒** → 关包原地等 **2 秒**。
  3. **正常退出游戏**（完全退出进程），回复「**第 1 次测完**」（或第 2/3 次），等我归档确认并通知「可以启动下一次」后再开游戏。
- **停止规则**：若出现崩溃、卡死、角色姿态或关包后动作明显异常，立即正常退出游戏（不要强杀进程，若完全卡死只能强退则如实说明），回复「第 X 次异常退出」并描述现象（分析代理仍会先把残留日志归档再分析）。

## 7. 离线验证、构建、部署与判读脚本要求

1. **离线验证（`/W4 /WX`）**：
   - 改动 TU 单 TU `/W4 /WX` 零警告编译；全量 Release 构建通过；
   - 既有离线单测全过：`tests/native_query_probe_test.cpp`（17 项）、`tests/native_query_policy_test.cpp`（10 项）、`tests/panel_clip_projection_test.cpp`（11 项）、`tests/world_ref_probe_policy_test.cpp`；
   - 新增纯逻辑单测覆盖 `normalize_prediction_trials`（`0→1, 1→1, 2→1, 3→3, 4→1, -5→1`）及 `PredictionCallState` 新增哈希相关纯计算辅助函数（若有抽取纯 FNV helper 则测确定性）。
2. **构建身份与提交**：代码与测试先 commit（不 push，排除 `extern/CommonLibSSE` 与 `build/`/`dist/`），确认 `git status --porcelain` 为空后 `cmake -S . -B build -DCHARACTER_PANEL_BUILD_LABEL=v249-signoff-20261227` 并 `cmake --build build --config Release`，确认二进制 identity 含 `v249` 且无 `+dirty`。构建后契约状态行单独 commit 更新（不动 §1–§7 正文）。
3. **部署与备份**：
   - 部署前确认 SkyrimSE 未运行，把当前 v248 三件套备份到 `dist/deploy-backup-20261227-v248-v249pre/` 并校验哈希；
   - 部署 v249 DLL/PDB 到安装位，初次部署 INI 切为**档 N0**（会话 0 用：`NativeQueryPredictionProbe=false`、`NativeQueryPredictionTrials=1`、`NativeQueryWorldRefProbe=true`，其余公共项按 §6.1 保持）；
   - 保存两档标准 INI 到 `dist/native-query-v249-20261227/CharacterPanel-n0.ini` 与 `CharacterPanel-signoff.ini`，保存 v249 三件套包及 `MANIFEST.txt`（commit、identity、DLL/PDB SHA-256、两档 INI SHA-256、备份路径）。
   - 写切换脚本 `dist/native-query-v249-20261227/switch-ini.ps1`（参数 `-Mode n0` 或 `-Mode signoff`）：检查 SkyrimSE 未运行 → 复制对应模板覆盖安装位 `CharacterPanel.ini` → 输出新 INI SHA-256 与关键行。
4. **离线判读脚本 `tools/native_query_v249_verdict.py`**：
   - 支持 §5.2 单会话模式（`--session <log> --ini <该会话ini副本> --expect-mode n0|signoff`）与 §5.3 跨会话总签收模式（`--archive-dir <dir>` 扫描所有 `run*.log` 及同名 `.ini`，按文件 mtime 排序，按 §5.3 判 `PASS` / `FAIL` / `NOT-OBSERVED (incomplete runs)`，`--json` 输出明细），可选 `--skse-dir` 检查对应会话时段 `.crash`；
   - 判读脚本必须用合成日志通过自测（至少 6 个 case）：① 1 N0 + 3 SIGNOFF 全合格且起止时间不同 → `PASS`；② run2 中 trial 3 `base` 与 trial 1 不同（`TRIAL-DIVERGENT`）→ 永久 `FAIL`（即使另有 run4 全过也不翻 PASS）；③ `source-hands=(560c2a4c,...)` → `REAL-RIGHT-HAND-NOT-EMPTY` 永久 `FAIL`；④ 仅 1 N0 + 2 SIGNOFF 合格 → `NOT-OBSERVED (incomplete runs)` 且指出缺 1 个 SIGNOFF；⑤ 同一份 PASS 日志复制成两个文件名 → `DUPLICATE-SESSION-LOG` 判 `FAIL`；⑥ `phase=snapshot` 行 `oar-active-paths-equal=false` → P-3 判 `FAIL`。
5. **正式上机完成后的收官**：判 `PASS` 后写归档总报告 `docs/diagnostics/native-query-v249-20261227/README.md`（明确签收范围仅为「站立非潜行右剑 1 + 左法术 9 的 `Unequip` 过渡选片（3B 方向级）」，不是 M2 整段替代、不是全范围替代），同步 `CHANGELOG.md`、`docs/README.md`、`docs/testing.md`、`docs/native-animation-query-feasibility.md`、`docs/independent-behavior-graph.md` 并 commit（不 push）。