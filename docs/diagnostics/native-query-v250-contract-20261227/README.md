# v250 预注册 · 通用动作前语境注入与异质等价类交叉验证（`C-3B-GENCTX v1`）

> **状态：已冻结（2026-12-27），待实现与上机验证。**
> 本草案经用户明确批准后才转为「预注册已冻结」并提交冻结 commit；冻结后 §1–§7 判据、样本量规则与上机流程正文不得因实现困难或上机结果而修改。若代码事实与本文冲突导致无法编译或无法安全执行，必须停止实现并另起修订契约，不得私改判据。
> 离线审计依据（反汇编指令地址、源码行号与真实日志证据）：[`audit-notes.md`](audit-notes.md)。
> 基线：v249（`C-3B-SIGNOFF v1`）已对单方向 `DIR-UNEQUIP-M2` 正式签收 `PASS (DIR-UNEQUIP-M2, C-3B-SIGNOFF v1)`（代码 `7a3942a`，[归档](../native-query-v249-20261227/README.md)）。**本轮不是逐武器重复 v249，而是用零武器特化的通用机制替代 v249 的收刀硬编码语境器。**

> **当前修订**　[REVISION-5](REVISION-5.md) 修正 §2 的双槽解除意图、§3 与 §5 的动态待机分类及 §6 的恢复场景。以下冻结正文保留用于历史复核，冲突处按修订执行。

## 1. 目标、层级与非硬编码红线（预注册）

> REVISION-4 仅允许实现层的语义等价内部性能优化，不改变本节非硬编码红线；见 [`REVISION-4.md`](REVISION-4.md)。

### 1.1 本轮要回答的问题

建立一个**与武器/手型无关的通用 3B 虚拟语境构建器**（通用动作前标量 words 注入 + 源世界动作前激活状态机 `currentStateID` 按模板身份回放 + 由装备变化推导的通用 Default Object 事件解析），在不修改机制代码的前提下，检验它能否在**3 个异质动作等价类（覆盖武器图域、法杖/魔法图域、弩的播放方向语义）**上同时给出与非暂停世界参照 W1 一致的过渡选片，并通过**1 个留出等价类（普通弓，契约冻结后首次上机才测）**。

### 1.2 非硬编码红线（代码评审级硬判据，违反即本契约作废）

本轮通用路径（`NativeQueryGenericContextProbe=true`）的 C++ 执行链路上**严禁出现**：

1. 任何武器类型、具体 FormID 数值或 `GraphHandType` 手型图码的 `if/switch` 分支（不得调用 `hand_type` / `graph_hand_type_of_form` 来决定写入私有壳的 words 或状态）。**允许的纯结构比较只有**：手槽 FormID 是否为 `0`（空手 vs 非空）以及 FormID 是否相等（`pre_form[h] != cur_form[h]`，用于判断手槽装备是否增删换）。
2. 任何行为变量名字符串字面量决定写入什么值（如 `"iRightHandType"`、`"currentDefaultState"`、`"IsUnequipping"` 等）。唯一允许的变量名查询仅用于**采集侧稳态质量门**（解析 `IsEquipping`/`IsUnequipping` 下标判断该帧是否处于无过渡稳态），通用注入写回私有壳时**按变量下标与 `m_type` 类型原样写回快照值，不按变量名分支**。
3. 任何状态机名/状态名/子生成器名字符串字面量定位（如 `"Default_Behavior"`、`"Weap_Readied_Lean_Blend"`、`"MT_LeftHandOverride"` 等）；不得调用 `standing_transition_clip` 或任何面板私有图投影选片函数（严禁偷用 P 的选片结果）。
4. 离线判读脚本 `tools/native_query_v250_verdict.py` 中**严禁硬编码任何预期 `.hkx` 路径或预期片段节点名**（`IDLE_LEAF_EXACT` 固定待机循环叶名集合仅用于把循环待机从 W1 过渡候选中排除，允许保留；另从全日志 `idle-stable` 行动态收集 `ALL_IDLE_BASES` 一并排除，不得硬编码其成员）。所有期望选片均从同场景非暂停 **W1 世界实测主过渡**推导。脚本也不硬编码 EQ-A/B/C 的具体 `r-type` 图码常量，而是按日志中出现的 `seg_key` 聚类统计（§5.3）。

### 1.3 明确不宣称的边界

- 本轮通过后仍**不宣称「全范围 3B 替代私有图」**（未覆盖所有武器 × 体态 × 场景组合，未做阶段 5 切换执行方式与阶段 6 移除私有图模块复测）。
- 本轮只验证**每次开包后的第一笔简单单手或对称双手装备增/删动作（见 §4.1）**的过渡选片。**同一开包内连续第 2 笔及以后的链式状态推进**不在本轮范围（机制上主动跳过并打印独立观察行，不冒充通过也不判失败）。
- 不宣称 M2 整段无私有图播放替代（S1 待机编排、阶段 4 模型交接 ≤50 ms 与多采样点时间趋势、DAC 事件顺序均未验收）；不在 3B 侧调用 `evaluate_condition` 求值 OAR 条件树。
- L1「世界图零污染」的口径与 v249 完全一致（白名单快照字段 + `SourceControl` 稳定 + `oar-active-paths-equal`/`active-node-ids-equal` + 0 熔断 + 无崩溃/卡死），共享模板节点内部 `SyncBindings` 写入的已知披露边界见 `engine-63595-semantics.md` §7，并在本轮用 `oar-active-paths-equal`/`active-node-ids-equal` 与多 trial 一致性继续实证检验外部可观测结果是否漂移。

## 2. 通用机制精确定义（冻结候选）

### 2.1 暂停沿封存的动作前非暂停世界快照（新模块 `pre_action_snapshot`）

新增独立只读模块；REVISION-4 允许对 `world_ref_probe.cpp` 及相关辅助做纯内部、语义等价的性能优化，但本节快照字段、`steady`、失效与 `10000 ms` 语义及日志均不变（见 [`REVISION-4.md`](REVISION-4.md)）：
- 仅在 INI `[Experiment] NativeQueryGenericContextProbe=true` 时工作；为 `false` 时入口第一行立即返回（0 缓存更新、0 日志、0 加锁）。
- 采样点：`src/character/scene_graph.cpp` 的 `SceneGraph::update` 中在 `update_monitor(...)` 调用**之前**插入一行 `animation::behavior_graph::sample_pre_action_snapshot(*source, frame.paused, frame.open);`（仅对 `source->IsPlayer()` 生效）。该路径已由 `renderer.cpp` 按渲染帧号去重驱动。
- **滚动更新与暂停沿封存（纯 policy 状态机）**：
  - 当 `!paused && !panel_open`（关包非暂停）：在源世界图 `runtime.updateLock` 短锁内只读采集到函数局部结构（见下），**释放 `updateLock` 后**在缓存 `cache_mutex` 下写入缓存槽 `latest`；若本帧 `steady == true` 同时覆盖 `last_steady`。更新 `prev_paused = false`。
  - 当从非暂停进入暂停（`!prev_paused && paused`）：`pause_epoch += 1`；选用 `last_steady`（若非空，`frozen_from_steady=true`；若 `last_steady` 为空则选 `latest`，`frozen_from_steady=false`）拷贝为本次暂停沿的冻结快照 `frozen`（并把快照自身的 `captured_at` 一并带上），`frozen_epoch = pause_epoch`，`valid = true`；更新 `prev_paused = true`。暂停期间或 `panel_open == true` 时**绝不更新** `frozen` 与 `last_steady`/`latest`。
  - 收到 `kPreLoadGame` / `kNewGame` 消息（在 `main.cpp` 已有消息分支调用 `invalidate_pre_action_snapshot()`）：清空缓存（`valid=false`、`latest`/`last_steady`/`frozen` 清空、`pause_epoch=0`、`prev_paused=false`），同时将 `s_last_predicted_epoch`（epoch 消费原子量）清零。
- **单帧快照采集内容（全在 `updateLock` 内只读完成）**：
  - 从 `source.GetAnimationGraphManager(manager)` 找 `holder == &source && rootNode == source.Get3D(false)` 的 `BShkbAnimationGraph*` `graph`，取其 `behaviorGraph`；要求非空、`isActive`、`data`/`stringData`/`variableValueSet` 可读、`variableValueSet` 的 `+0x10` `hkArray` 的 `data` 非空且 `1 <= size <= 0x8000`。
  - `words`：完整拷贝全部 `size` 个 32 位原始词值（`vector<int32_t>`，实测玩家主图约 652 词）。
  - `variable_writable` 与 `variable_bool`：对每个索引 `i` 查 `data->variableInfos[i].m_type.get()`，在 `0..4`（BOOL/INT8/INT16/INT32/REAL）内则 `variable_writable[i]=true`，否则（`POINTER`/向量等索引槽 `>=5`）为 `false`；`variable_bool[i]` 为 `m_type==0`。
  - `active_sms`：遍历 `behavior->activeNodes`（可读且 `1 <= size <= 4096`），对精确 `vtable == RE::VTABLE_hkbStateMachine[0].address()` 且 `nodeClone` 可读至少 `sizeof(RE::hkbStateMachine)` 的项记录：
    * `node_template = nodeInfo.nodeTemplate`（非空才收）、`current_state_id`（`machine->currentStateID`）、`is_active`（`machine->isActive`）、`has_active_transitions`（`machine->activeTransitions.size() != 0`）、`start_state_mode`（`+0x86` 字节）、`sync_variable_index`（`+0x7C`）、`cs_var_bound`（其 `variableBindingSet` 非空且 `bindings` 中存在 `bindingMode == 0 /* kGet */ && memberOffset == offsetof(RE::hkbStateMachine, currentStateID) + 1` 的条目——**`memberOffset` 为 1-based 已由反汇编证实**）、以及诊断字符串 `name`（`+0x38` 安全截断，仅日志用）。若精确 vtable 的 SM 总数超过 256，本帧置 `steady = false`。
  - `steady` 判定：所有采集到的 `active_sms` 均 `has_active_transitions == false`，且 `IsEquipping`、`IsUnequipping`（若变量表中存在，通过 `stringData->variableNames` 按名字查下标）的源 words 值均为 `0`。
  - 元数据：`actor_form_id`（`source.GetFormID()`）、`graph_ptr`（`graph`）、`behavior_ptr`（`behavior`）、`data_ptr`（`behavior->data.get()`）、`root_3d`（`source.Get3D(false)`）、`hands_form`（`source.GetEquippedObject(false)` 与 `GetEquippedObject(true)` 的非空 `GetFormID()`，空则为 0）、`steady`、`captured_at`（`steady_clock::now()`）。

### 2.2 通用上下文注入器（`apply_generic_snapshot_context`）与私有壳执行顺序

在 `predict_on_private_shell` 末尾追加默认参数 `GenericContextSnapshot const* a_pre = nullptr`（按值复制、不拥有引擎对象所有权的快照结构：含 `words`、`variable_writable`、`variable_bool`、`active_sms` 的精简值数组、`hands_form`、`log_trial`、`log_trials` 等值数据；仅保存准入/配对等所需的原始指针，包括身份校验用的 `graph_ptr`/`behavior_ptr`/`root_3d` 与 `active_sms` 中的 `node_template` 匹配键）。

- **当 `a_pre == nullptr`（legacy 模式）**：v249 的 `window.inputs` 初始化、`activate`、`use_virtual_context`（仅 `event_name == "Unequip"`）与 `apply_unequip_private_context` **一行不改**，行为与日志与 v249 完全一致。
- **当 `a_pre != nullptr`（通用模式，`result.context_mode = "generic-snapshot"`）**：
  1. **激活期 words 保护**：`Window` 增加只读字段（默认空 span）`generic_words`、`generic_writable`、`generic_bool`（生命周期在 `predict_on_private_shell` 栈内覆盖整个 `scratch` 生命周期）。`write_inputs(Window const& window)` 在原 `window.inputs` 写入后，若 `!window.generic_words.empty()` 且 `window.generic_words.size() == window.private_words.size()`，则对每个 `generic_writable[i]` 为真的槽写入 `generic_bool[i] ? (generic_words[i] != 0 ? 1 : 0) : generic_words[i]`。同时通用模式下 `window.inputs` 那 10 个槽的值也从快照 `words[index]` 取（`Sneak`/`Locomotion` 不强置 0，BOOL 归一化），索引无效则安全拒绝 `input-unavailable`。这样 `activate(58453)` 期间每次 `update_active_nodes_thunk` 写入的都是动作前标量 words。
  2. **激活后正式注入（严格按 A → B → C 顺序）**：
     - 前置硬校验：`private_words.size() == a_pre->words.size()` 且非 0 且等于 `generic_writable` 长度，否则安全拒绝 `context-word-count-mismatch`（走 `refuse_loaded` 路径，保证 `SourceControl::finish()` 在析构后执行）。
     - **步骤 A（写标量 words）**：按与 `write_inputs` 完全相同的标量规则把 `a_pre->words` 写入 `private_words`，统计写入数 `ctx_words_written` 与跳过的非单字索引词数 `ctx_index_words_skipped`。
     - **步骤 B（同步绑定）**：用 `58315` 构造私有 `hkbContext`（`ctx.behavior = &graph`），复用 `collect_private_clones` 收集私有非共享 wrapper 的 clone，对精确 vtable 为 `hkbStateMachine` 或 `hkbManualSelectorGenerator` 的项调 `s_bindings.chain(node, ctx, false)`，每次后检查 `window.capture.failure` 非空则返回 `sync-bindings-failed`。
     - **步骤 C（回放源动作前 `currentStateID`）**：
       * 先在私有壳 `graph.activeNodes` 中为精确 `vtable == RE::VTABLE_hkbStateMachine[0]` 且 `nodeTemplate != nullptr` 的项建立 `node_template → 匹配项列表` 映射（遍历前校验 `activeNodes` 可读、`1 <= size <= 4096`）；
       * 遍历 `a_pre->active_sms` 中每项 `S`：
         - `!S.is_active` → 跳过（明细 `action=skipped-inactive`）；
         - `S.has_active_transitions` → 计 `ctx-sm-transition-skip`（明细 `action=skipped-transition`）跳过；
         - 查映射：`0` 个匹配 → 计 `ctx-sm-unmatched`（明细 `action=not-found`）；`>1` 个不同 `nodeClone` → 计 `ctx-sm-ambiguous`（明细 `action=ambiguous`）；均跳过；
         - 恰 1 个匹配 → 若 `S.cs_var_bound` 或该私有 SM 自身带 `currentStateID` 1-based `kGet` 绑定 → 计 `ctx-sm-cs-bound`（明细 `action=cs-bound-sync`）跳过（交给 `SyncBindings` 用已注入的动作前 words 驱动，不强写 `+0x80`）；
         - 否则在私有 SM `states`（可读、`1 <= count <= 2048`）中找 `StateInfo` 非空且 `+0x68` 处读出的 `int32_t stateID` 等于 `S.current_state_id` 的项：若恰有 1 个下标 `idx` 匹配，写私有 `sm->currentStateID`（`+0x80`）为 `S.current_state_id`、`sm->currentStateIndexAndEntered`（`+0x102`，uint16）为 `static_cast<std::uint16_t>((idx << 1) | (原值 & 1u))`，计 `ctx-sm-replayed`（明细 `action=replayed`）；若 0 个匹配下标计 `ctx-sm-badstate`（明细 `action=bad-state`）跳过，>1 个匹配计 `ctx-sm-ambiguous`（明细 `action=ambiguous`）跳过。
       * 打印日志（在 `predict_on_private_shell` 内部、调用 63595 之前，`logger::info`）：
         - 每 trial **1 条**汇总行：
           `GENERIC CONTEXT APPLY actor={:08x} request={} trial={} trials={} phase=context-applied outcome=ok query-event='{}' words-count={} ctx-words-written={} ctx-index-words-skipped={} ctx-sm-src={} ctx-sm-replayed={} ctx-sm-cs-bound={} ctx-sm-unmatched={} ctx-sm-ambiguous={} ctx-sm-badstate={} ctx-sm-transition-skip={} pre-hands-form=({:08x},{:08x})`
         - 随后对 `active_sms` 中每个 SM（含 `is_active=false` 的 `skipped-inactive` 项）按遍历顺序各打 1 条明细行（上限 32 条，超出截断）：
           `GENERIC CONTEXT APPLY actor={:08x} request={} trial={} phase=sm-map name='{}' src-state={} dst-found={} dst-state={} cs-bound={} start-mode={} action={}`
  3. 通用模式返回字段：`result.called`/`returned`/`count`/`items` 由 63595 正常填充；`result.virtual_context_used = true`；`result.hand_source = "latched-snapshot"`；`result.consumed_pre_hands` 填快照 `hands_form`（作为 `pre-hands` 日志值）；`result.consumed_pre_right_graph_type`、`consumed_pre_left_graph_type` 与两个 `*_equip_type` 在通用模式保持 **`-1`**（打印 `pre-graph-types=(-1,-1)`、`pre-equip-types=(-1,-1)`，明确表示通用路径不做手型分类器推导）；另用新字段携带上述 `ctx-*` 计数供 `phase=call` 行尾打印。

### 2.3 通用意图解析与 `probe_prediction_call` 通用流程（去面板 P 与固定字符串）

当 `native_query_generic_context_probe() == true`（且 `native_query_prediction_probe() == true`）时：

1. **`probe_equipment_request` 入口门控**：保持现有逻辑——`e_standing_idle`/`e_weapon_idle`（`intent_default_object` 返回 `nullopt`）仍走原 `phase=intent skipped=no-transition` 提前返回（不产生任何 prediction 行）；`e_unequip`/`e_equip` 继续。现有 `log_context`（`ANIMATION NATIVE QUERY ...`）照常执行；`log_prediction_gate`（`phase=gate`）**仅在 `NativeQueryPredictionProbe=true` 时输出**（`false` 的 N0 档不输出任何 `phase=gate`）。预测开启时，若随后因「同一暂停沿非首笔」跳过，该 `request` 只留下 `0..1 条 phase=gate`（无 `scan/call/refused`），构成 §5.2 允许的合法 `gate-only` 组；N0 下不存在 `gate-only` 组。
2. **`probe_prediction_call` 通用前置与缓存准入**（入口 `if (!native_query_prediction_probe()) return;` 及 `source_current`/`manager_present` 检查保持原样）：
   - 读 `frozen` 快照时先通过缓存 mutex 拷贝到局部变量再释放 mutex（**严禁持缓存 mutex 取 `updateLock`**）。
   - 纯缓存准入函数 `admit_pre_action_snapshot` 依次校验：
     * `frozen.valid == true`（否则 reason `context-cache-missing`）；
     * `UI->GameIsPaused() == true`（否则 `context-not-paused`）；
     * `frozen.actor_form_id == context.actor_id` 且 `frozen.graph_ptr == context.graph` 且 `frozen.behavior_ptr == context.graph->characterInstance.behaviorGraph.get()` 且 `frozen.root_3d == source.Get3D(false)`（否则 `context-cache-stale-identity`）；
     * `frozen.frozen_from_steady == true && frozen.steady == true`（否则 `context-cache-not-steady`）；
     * 当前 `steady_clock` 减 `frozen.captured_at` 得到的毫秒数在 `[-50, 10000]` 内（否则 `context-cache-age`）。
     - 任一失败：打独立前缀行 `GENERIC CONTEXT NOTE actor={:08x} request={} phase=context-refused reason={} age-ms={} epoch={}`，然后调 `log_prediction_refused(context, event, -1, reason)`（`phase=refused` 无 `scan` 前导、无 `trial=`，`prediction-called=false`）并 `return`（**不调 63595**）。
   - **缓存准入通过后**：在 `updateLock` 内继续 `fill_prediction_gate`、`scan_prediction_templates`、`before = capture_prediction_call_state` 与 `admit_private_prediction`：
     * `fill_prediction_gate` 的 `gate_reason != "ok"`：不打 `scan`，直接走 `!admission_ok || !graph_ptr` 打 `phase=refused`（无 `trial=`，`reason` 为门控原因如 `graph-mismatch`/`third-person-mismatch` 等）后返回；
     * `gate_reason == "ok"` 时：通用模式 `query_event`/`query_event_id` 改用下面的「通用意图解析」得出（**不执行** legacy 的 `want_unequip` 固定 `"Unequip"` 和 `panel_event` 分支），`query_source` 固定为 `"intent-default-object"`；`scan` 行的 `virtual-context=` 字段在通用模式打印 `generic-snapshot`（legacy 模式仍打印 `enabled`/`off` 不变）。
     * 通用意图解析：
       - `pre_forms = frozen.hands_form`，`cur_forms = { source.GetEquippedObject(false) ? GetFormID() : 0, source.GetEquippedObject(true) ? GetFormID() : 0 }`；
       - 纯函数 `infer_intent_dobj(pre_forms, cur_forms)`：
         - 先判双槽同时变化：若 `pre == (X, X) && cur == (0, 0) && X != 0` → 返回 `68`（`DefaultObject_ActionSheath`）；若 `pre == (0, 0) && cur == (X, X) && X != 0` → 返回 `67`（`DefaultObject_ActionDraw`）；其它双槽变化（非对称/不等双槽变化，如 `(X,Y)→(0,0)`、`(0,0)→(X,Y)`、`(X,X)→(Y,Y)` 且 `X != Y` 等）→ `std::nullopt`；
         - 恰有唯一手槽 `h` 变化时：使 `pre[h] != 0 && cur[h] == 0` 且另一只手满足 `pre[1-h] == cur[1-h]` → 返回 `68`；使 `cur[h] != 0 && cur[h] != pre[h]` 且另一只手满足 `pre[1-h] == cur[1-h]` → 返回 `67`；
         - 其它（两手完全不变等）→ `std::nullopt`。
       - 若返回 `nullopt`：置 `admission_ok = false`、`refusal = "generic-intent-ambiguous"`（走 `scan` + `refused` 拒绝，无 `trial=`，不消费 `pause_epoch`、不调 63595）。
       - 若返回 `dobj`（67 或 68）：调 `resolve_event(&source, &dobj_id, &gen_event_out)`（只读引擎 43645），成功非空则在 `updateLock` 内用 `lookup_map_slot` 查项目 `unkA0` 得 `query_event_id`（`>=0` 则 `query_event = gen_event_out.c_str()`、`query_source = "intent-default-object"`，并把 `dobj` 存到局部变量 `generic_intent_dobj` 供日志打印）；失败或查不到 `pid` → `query_event` 清空、`admission_ok = false`、`refusal = "generic-intent-unmapped"`（走 `scan` + `refused`）。
     * `admit_private_prediction` 未过（如 `baseline-partial`/`prng-unreadable`）：与 v249 相同 `admission_ok = false` 并保留对应 `refusal`（若 `query_event` 为空且 `admission` 本身已通过，则 `refusal` 置为 `generic-intent-unmapped`）。
3. **同一暂停沿只消费一次（`pause_epoch` 原子去重，在打印 `scan` 之前执行）**：
   - 位置：在 `if (!admission_ok || !graph_ptr)` 拒绝分支**之后**、但在 `if (template_scan_ran) { ... 打印 scan ... }` **之前**执行！这样若 epoch 已被消费，该请求 prediction 行只有 `0..1 条 phase=gate`（无 `scan`/`call`/`refused`），构成最干净的 `gate-only` 组。
   - 操作：模块内封装原子接口 `try_consume_pause_epoch(std::uint64_t epoch)`（内部维护静态 `std::atomic<std::uint64_t> s_last_predicted_epoch{0}`）：当 `epoch > 当前存储值` 时 CAS 更新为 `epoch` 并返回 `true`，否则返回 `false`。`invalidate_pre_action_snapshot()` 把 `s_last_predicted_epoch` 重置为 0。
   - 消费失败处理：打印独立前缀行 `GENERIC CONTEXT NOTE actor={:08x} request={} source-generation={} phase=subsequent-in-pause epoch={} pre-hands=({:08x},{:08x})` 并**直接 `return`**（不打 `scan`、不调 63595）。
4. **通过全部准入与 epoch 消费后的 trial 循环**：
   - 打印 `scan`（`virtual-context=generic-snapshot`）；
   - 打印 **1 行** `SIGNOFF WINDOW N0`（v249 全部原字段 + 末尾追加通用字段）：
     `SIGNOFF WINDOW N0 actor={:08x} request={} source-generation={} trials={} query-event='{}' query-source={} phase=n0-baseline words-count={} queue-head32-readable={} queue-head32=0x{:016x} active-nodes-count={} active-bindings-count={} context-mode=generic-snapshot cache-epoch={} cache-age-ms={}`（`trials` 取归一化后 trials；通用档为 3）。
   - `for (int trial = 1; trial <= trials; ++trial)`：
     * 每个 trial 在循环体内构造独立的 `GenericContextSnapshot` 局部 POD 副本（不跨 trial 共享可变状态），设其 `log_trial = trial`、`log_trials = trials`，调 `predict_on_private_shell(*graph_ptr, query_event, query_event_id, context.actor_id, context.request, 0, 0, frozen.hands_form, &gen_ctx)`；
     * 锁内采 `after = capture_prediction_call_state(...)`；
     * `!pred.called`：若 `template_scan_ran && !same_prediction_state(before, after)` 立即熔断 `s_private_circuit_open = true` 并打 `phase=circuit-open`（同 v249 `world-snapshot-changed-during-prepare`）；随后打 `phase=refused`（带 `trial={} trials={}`，`prediction-called=false`，`reason` 沿用 v249 `contract_prefixed`/`private-shell-` 规则）后 `return`；
     * `pred.called == true`：打 `phase=call`（v249 全部原字段，`hand-source` 为 `latched-snapshot`，`pre-graph-types=(-1,-1)`、`pre-equip-types=(-1,-1)`、`pre-hands` 打印快照 `hands_form` FormID，行尾 ` trial={} trials={}` 后追加）：
       ` context-mode=generic-snapshot query-intent-dobj={} cache-epoch={} cache-age-ms={} ctx-words-written={} ctx-index-words-skipped={} ctx-sm-replayed={} ctx-sm-cs-bound={} ctx-sm-unmatched={} ctx-sm-ambiguous={} ctx-sm-badstate={}`；
       紧随 1 条 `phase=snapshot`（含 `equal={} changed={} oar-active-paths-equal={} active-node-ids-equal={}`）与 `min(count,16)` 条 `phase=record`（格式完全不变）；若 `!equal`（`!world_equal || !source_control_ok`）置熔断、打 `phase=circuit-open`（v249 原格式）并 `return`。

## 3. 世界参照采样与 W1 通用提取规则

1. 按 REVISION-4，`world_ref_probe.cpp` 与 `world_ref_probe_policy.h` 允许做纯内部、语义等价的性能优化（相关辅助 `readable_memory.h`、`oar/hooks.*`、`pre_action_snapshot.cpp` 亦同）；`WORLD REF PROBE` 所有日志字段/顺序/数值、预算与 segment/diff/idle/lived 语义、W1 输入及本节全部资格/判据必须完全不变，不得写死武器/动作名，INI 中 `NativeQueryWorldRefProbe=true` 不变；见 [`REVISION-4.md`](REVISION-4.md)。
2. **基础工具（离线脚本）**：`norm_base`、`leaf_name` 与 v248/v249 一致；`IDLE_LEAF_EXACT = {"mt_idle.hkx", "1hm_idle.hkx", "mlh_idle.hkx", "2hm_idle.hkx", "idle.hkx"}`；`ALL_IDLE_BASES = { norm_base(base) | 全日志（含全部 WREF segment，含 `OUT-OF-SCOPE-SEGMENT`）中 `phase=idle-stable` 且 `norm_base(base)` 非空的行 }`，因此动态包含实测的 `animations\staffright_idle.hkx`、`animations\dlc01\crossbow_idleheld.hkx` 等固定 5 项以外的待机 base（脚本只能从日志收集，不得硬编码这些名称）。`is_transition_candidate(base)` 当且仅当 `norm_base` 非空、叶名不在 `IDLE_LEAF_EXACT`、不以 `mt_idle` 或 `scar_` 开头，且 `norm_base(base) ∉ ALL_IDLE_BASES`。
3. **W1 segment 协议（离线脚本 P-2 WREF 检查）**：每个 `segment` 号在日志中连续成组且 `segment` 号单调不减；组首行必须 `phase=segment-start` 且 `paused=0`、组内 `segment-start` 恰 1 条；紧跟其后为 0 到多条 `pre-clip`；之后只允许 `clip-enter`/`clip-exit`/`idle-stable`/`budget-stop`；任一 `clip-exit` 的 `norm_base` 必须在段内之前的 `pre-clip` 或 `clip-enter` 中出现过（`budget-exhausted` 若出现只允许作为整份 WREF 最后一行）。
4. **合格 W1-Sheath 段判定与主过渡提取**（不写死 `r-type`/`l-type`/`r-eq` 的具体图码常量）：
   - 满足 `segment-start` 的结构式 `trigger-source == "is-unequipping-rise" && paused == 0 && r-eq == r-type && r-type != 0` 的段为「起手合格主动收鞘参照段」。其中 `r-eq` 是当前已装备武器的图码而不是布尔位（本次实测剑/法杖/弩依次为 `1/8/12`，这些数值仅作证据示例，脚本必须做字段相等比较而不得写死）。其它段归入 `OUT-OF-SCOPE-SEGMENT` 透明列出，不进 W1 批次也不判失败。
   - 对起手合格段提取段内满足 `is_transition_candidate(base)` 的 `clip-enter`：按 `norm_base(base)` 分组维护已用 exit 队列下标，按 `seq` 升序的第 j 个 `enter` 配下一个尚未被配出且满足 `exit.t_ms >= enter.t_ms && exit.seq > enter.seq` 的同 `norm_base` `clip-exit`：
     * 配到 exit：`dur = max(exit.lived_ms, exit.t_ms - enter.t_ms)`，`local_exit = exit.local_time`；
     * 未配到 exit：`dur = max(0, 段内最大 t_ms - enter.t_ms)`；`local_exit` 取「段内 `seq > enter.seq` 且 `phase` 为 `clip-enter` 或 `idle-stable` 且 `norm_base(base) == enter.norm_base` 的最后一行的 `local-time`」，若不存在则取段内所有同 `norm_base` 的 `idle-stable` 行 `local-time` 最大值，仍无则取 `enter.local_time`；
      * 记录实例 `{ enter_line, enter_r_eq, exit_r_eq, seq, t_ms, dur_ms, base=norm_base, name, speed, local_enter, local_exit, oar_path }`（`exit_r_eq` 取配到的 `clip-exit` 行的 `r-eq`，未配到时为缺失）。
   - 段内基础候选 = `dur_ms >= 250` 且通过 `is_transition_candidate`（已排除 `IDLE_LEAF_EXACT`、`mt_idle*`/`scar_*` 与全日志 `ALL_IDLE_BASES`）的实例；若基础候选为空 → 记 **`W1-NO-TRANSITION`**（永久失败码，含 segment 号与行号）。
   - **结构优先的主过渡选择**：在基础候选中优先取结构合格子集 `enter_r_eq == segment-start.r-eq` 且 `exit_r_eq == 0`（配对 exit 存在）；若该子集非空，只在子集内按 `t_ms` 最小（并列取 `seq` 最小）选主过渡；若子集为空，则回退到基础候选全体按同一顺序选主过渡。该优先过滤排除 segment 内卸下后的后续重装过渡（重装 `clip-enter` 的 `r-eq` 已是 `0`，或其 `clip-exit` 的 `r-eq` 非 `0`），但不新增失败码。
   - 每个合格 W1 段记录：`segment`、`seg_key = (r-type, l-type, r-eq)`（`segment-start` 上的三值，仅离线分组标签用）、`start_line`（`segment-start` 行号）、`end_line`（该 segment 组内最大行号）、`main_base`、`main_name`、`main_speed`、`main_local_enter`、`main_local_exit`、`main_oar_path`、`w2_idle_bases`（段内全部 `idle-stable` 行的 `norm_base(base)` 集合）。
   - **段级硬检查（方向时钟）**：若 `main_speed == 0` → 永久失败 **`W1-ZERO-SPEED`**；否则令 `advance_sec = (main_local_exit - main_local_enter) * sign(main_speed)`，要求严格正 `advance_sec > 0`（不设容差；`0`、反向或 NaN 一律失败），否则永久失败 **`W1-CLOCK-NOT-ADVANCING`**。负速资源按播放方向判定：实测弩 `speed=-1.0`、`local-time 1.4667→0` 得 `advance_sec=+1.4667 > 0`；法杖实测 `local-time 0→0.0389`（`advance_sec=+0.0389`）同样必须通过。
5. **W1 批次（`WB`）切分与批次内一致性**：
   - 按 `start_line` 升序遍历全部合格 W1 段：若当前段与前一个合格 W1 段的 `seg_key` **相同**则归入当前批次，否则开启新批次（`seg_key` 相同的连续相邻合格段合并为一个批次 `WB_k`）。`WB_k` 记录：`seg_key`、`start_line`（首段 `start_line`）、`end_line`（末段 `end_line`）、`segments` 列表、`main_base`（批内所有段 `main_base` 的共同值，若不一致则为 `None`）、`main_speed`（首段 `main_speed`）、`main_name`（首段 `main_name`）、`sign`（首段 `main_speed > 0 ? 1 : -1`）、`w2_idle_union`（批内所有段 `w2_idle_bases` 的并集）。
   - **批次内一致性硬判据**：若 `len(WB_k) >= 2` 且批内段的 `main_base` 不全部相等或 `sign` 不全部相同 → 触发永久失败 **`W1-HETEROGENEOUS`**（含批次号与行号）。若 `len(WB_k) == 1`：只要段自身无 §3 第 4 条段级失败，不判永久 FAIL，但该批次 `len < 2` 不计有效批次（其下窗口不计有效）。

## 4. 异质等价类与窗口归属

### 4.1 四个异质等价类（3 正式 + 1 留出）

共同前提：全程第三人称、站立、非潜行；动作前关包站稳、右手武器已拔出持出。**每次新冷启动进入 Block A 前，左手必须持有同一个固定法术**（例如火焰术）。EQ-A/EQ-B 属单手类，装备与卸下时左手均保持该固定法术不变；EQ-C/EQ-HOLD 属双手类（Skyrim 双手弩/弓），装备时左右手槽均为同一武器 FormID `(X,X)`、左手法术自动离开是预期，卸下后双手槽为 `(0,0)`。因此左手法术保持不变只适用于 EQ-A/EQ-B，不适用于 EQ-C/EQ-HOLD。

- `EQ-A`（正式，契约叙述中的 `seg_key` 代号记为 `EQ-A`）：右手**单手剑**（One-Handed Sword）→ 开包卸下右手剑；动作前/后手槽为 `(weapon, spell) → (0, spell)`，左手法术不变；W1 参照 = 关包主动收剑（正常收鞘，非卸武器）。
- `EQ-B`（正式，契约叙述中的 `seg_key` 代号记为 `EQ-B`）：右手**单手法杖（Staff，必须可单手装备，不是双手杖 Two-Handed Staff）** → 开包卸下右手单手法杖；动作前/后手槽为 `(weapon, spell) → (0, spell)`，左手法术不变；W1 参照 = 关包主动收法杖。目的：验证机制不靠硬编码剑/武器域，自动切换到法杖/魔法域。
- `EQ-C`（正式，契约叙述中的 `seg_key` 代号记为 `EQ-C`）：右手**弩（Crossbow，双手装备）** → 关包持出时左右槽均为 `(X, X)`（左手法术自动离开属预期），开包卸下右手弩后双手为空 `(0, 0)`；预测意图为对称双手 `(X,X)→(0,0)`（ActionSheath `68`）；W1 参照 = 关包主动收弩。目的：验证不同资源命名、双手槽结构及 `playbackSpeed` 负放方向语义（允许 `sign` 与剑/法杖不同，由跨上下文参照绑定，不硬编码正放或负放）。
- `EQ-HOLD`（留出，契约叙述中的 `seg_key` 代号记为 `EQ-HOLD`）：右手**普通弓（Bow，非弩 Crossbow，双手装备）** → 关包持出时左右槽均为 `(X, X)`（左手法术自动离开属预期），开包卸下右手弓后双手为空 `(0, 0)`；预测意图同样为 `(X,X)→(0,0)`（`68`）；W1 参照 = 关包主动收弓。目的：held-out 泛化验证。**冻结纪律**：契约冻结、实现代码与判据脚本 commit 之前（以及会话 0–3 全部判读通过之前）**严禁在测试中装备或测试普通弓、严禁查看任何弓的预测结果**；普通弓只用于会话 4（见 §6.3）。留出 `seg_key` 不要求等于 `EQ-A`/`EQ-B`/`EQ-C` 三个正式类的 `seg_key` 之一，只要求 ∉ `K3` 且自身满足单会话 `SESSION-PASS`。

**`seg_key` 代号与脚本实际取值的对齐（与 §1.2 第 4 条、§3 第 4–5 条一致）**：上文的 `EQ-A`/`EQ-B`/`EQ-C`/`EQ-HOLD` 是四个异质等价类的人类可读代号；判读脚本**不硬编码**任何类别的 `r-type` 图码或武器名称，脚本中的实际 `seg_key` 一律取对应窗口参照批次 `WB_ref(P_j)` 的 `WB.seg_key = (r-type, l-type, r-eq)` 三元组（§3 第 4–5 条），并在 JSON/stdout 报告中同时输出该三元组与代号的对照表。因此「留出 `seg_key ∉ K3`」精确定义为：留出 `SESSION-PASS` 文件的 `Keys` 中存在一个由 `WB.seg_key` 三元组构成的键，不属于所选 3 元正式键集合 `K3`（若普通弓实测三元组与 `K3` 中某一正式类完全相同，则不满足留出独立性，`holdout_pass = false`）。`main_base` 规范化函数 `norm_base` 与待机排除集合 `IDLE_LEAF_EXACT`、`ALL_IDLE_BASES` 均按 §3 第 2 条定义执行（其中 `ALL_IDLE_BASES` 为全日志所有 `idle-stable` 来源的 `norm_base` 集合）。

**为什么这三类是「异质等价类」而不是「同动作换皮」**：单手剑（近战武器域、手槽 `(weapon, spell)`）、单手法杖（Staff/魔法绑定域，`iRightHandType`/branch 走向不同、手槽 `(weapon, spell)`）、弩（远程弩域、双手槽 `(X,X)`、资源与收鞘方向实测为负放）在 OAR/行为图分支与 `startStateId`/`selectedGeneratorIndex` 变量绑定上走过不同路径；若通用机制只是把某个硬编码 `.hkx` 或某个固定状态名塞进去，不可能在三个域同时命中各自 W1 的 `main_base` 与 `sign` 且互不串扰。

### 4.2 窗口归属规则（预测窗口 ↔ W1 批次）

- W1 批次 `WB_k` 沿用 §3 第 5 条定义（每个 `WB_k` 含 `seg_key`、`start_line`、`end_line`、`segments`、`main_base`、`main_speed`、`main_name`、`sign`、`w2_idle_union` 字段）。
- **预测窗口 `P_j`**：所有含至少 1 条 `phase=call` 的请求组中，若 `scan` 行（无 `scan` 行时用 `call`/`srows` 行上的同名字段兜底核对）的 `query-source`（§2 与 §5 解析字段名，连字符拼写）为 `intent-default-object`，则记为一个预测窗口 `P_j`（若一个含 `call` 的请求组没有 `scan` 行或 `query-source != intent-default-object`，它不是预测窗口，但仍按 §5.2(d) 第 1 条判 `INPUT-SOURCE-VIOLATION` 永久失败）。其 `line_P` = 该组第一条 `call` 所在日志行号（1-based）。所有预测窗口按 `line_P` 升序编号 `P_1, P_2, ...`。
- **参照批次 `WB_ref(P_j)`**：满足 `WB_k.end_line < line_P` 的最后一个 W1 批次 `WB_k`（用 `end_line` 严格小于，保证参照 W1 发生在该次开包卸装之前）；若不存在这样的 `WB_k`，记 `w1_missing_ref=true`（该窗口**不计有效**，但不单独判永久 FAIL）。
- **InventoryMenu 换装污染保护**：只有 `InventoryMenu` 打开期间发生装备变化才会产生预测窗口。每 Block 仅允许步骤③④两次打开 `InventoryMenu` 卸下当前武器；动作前换装、两次开包之间的重新装备必须用关包快捷收藏夹/数字键。若在 `InventoryMenu` 内重装，会额外产生 equip 预测窗口并与计划 unequip 窗口绑定同一 `WB_k`，但 `pre-hands` 不同（EQ-A/B 为 `(0,spell)` vs `(W,spell)`；EQ-C/HOLD 为 `(0,0)` vs `(X,X)`），从而触发下述 `W1-CONTEXT-MIXUP`。
- **上下文混装保护 `W1-CONTEXT-MIXUP`**：若归属于同一个 `WB_k`（即 `WB_ref(P_j) == WB_k`）的所有**候选窗口**（含 `call` 且非 `w1_missing_ref` 的窗口）中出现了 **>1 种不同的 `pre-hands` 值**（按 `call` 行 `pre-hands` 归一化比较：§2 打印格式为 `(右hex,左hex)` 二元组，将两个十六进制分量分别解析为整数后组成二元组 `(int(r,16), int(l,16))` 比较；若混入非元组形式的纯 hex FormID 则按单整数解析），则把这些窗口全部标记 `W1-CONTEXT-MIXUP`，**不计有效**，且**不单独判永久 FAIL**（可能因玩家同一参照批次覆盖区间内换了手型，最终只可能因有效窗口不足落入 `SESSION-NOT-OBSERVED`）。此处用「候选窗口」而非循环自指的「有效窗口」定义 `W1-CONTEXT-MIXUP`，语义与「混装保护只决定不计有效、不单独判永久 FAIL」完全等价。

## 5. 离线判读算法（`tools/native_query_v250_verdict.py`）

REVISION-4 不改变本节判据、样本量、失败码与退出码；已批准的 N0 `run0` 复用及各会话干净 build identity 规则见 [`REVISION-4.md`](REVISION-4.md)。

新建独立脚本 `tools/native_query_v250_verdict.py`，**不修改** `tools/native_query_v249_verdict.py` 及更早脚本（可 import 或复制其纯解析/提取辅助函数到新脚本，但不得改动旧文件）。脚本只做机械日志/INI/文件检查，不含任何武器名、手型名、具体预期动作 `.hkx` 文件名白名单，也不硬编码 EQ-A/B/C 的 `r-type` 图码（§1.2 第 4 条）。除 §3 第 2 条定义的 `IDLE_LEAF_EXACT` 5 个待机叶名常量外，所有期望 `main_base`/`sign`/`main_name` 均从日志 W1 批次动态提取。

### 5.1 CLI 与退出码

三种互斥模式（同一命令行不得同时给出两种模式的主参数，违反按参数错误退出码 4）：

1. **单会话**：`--session <log> --ini <ini> [--expect-mode n0|signoff] [--skse-dir <dir>] [--json <out>]`
   - `--expect-mode` 省略时由 `--ini` 中 `[Experiment] NativeQueryGenericContextProbe` 推导（`false`→`n0`，`true`→`signoff`，布尔解析忽略大小写并接受 `1/0`）；若显式给出且与 INI 推导不符 → `INVALID-CONFIG`（退出码 3）。
   - `--skse-dir` 为 `.crash` 文件扫描目录，默认取标准 SKSE 日志目录 `C:\Users\AmazingBuff\Documents\My Games\Skyrim Special Edition\SKSE`（与 v249 `DEFAULT_SKSE_DIR` 及 v249 契约 §P-5 一致；插件安装目录 `...\Data\SKSE\Plugins` 不是 `.crash` 输出目录）。自测时一律传临时空目录。
2. **跨会话归档判定**：`--archive-dir <dir> [--allow-missing-holdout] [--skse-dir <dir>] [--json <out>]`
   - 正式/N0 会话自动扫描 `<archive-dir>` **顶层** `run*.log`（不递归子目录；排除文件名含 `holdout` 的文件，`attempt1/` 等历史子目录不进入样本），按文件 mtime 升序排列（mtime 相同时按文件名字典序稳定排序），配套同目录同名 `.ini`（`runX.log` → `runX.ini`）自动判定 `n0`/`signoff` 跑 §5.2 单会话规则。
   - **留出会话只自动扫描 `<archive-dir>/holdout/` 子目录下的 `run*.log`**（同样按 mtime 升序、同名 `.ini` 配对，按 `signoff` 规则判单会话；不要求文件名含 `holdout`，但本契约归档规范一律命名为 `run-holdout*.log`）。不设置任何单独指定留出日志/INI 的命令行参数。
3. **自测**：`--self-test`（在临时目录构造全部用例并运行断言，自测内部所有 `--skse-dir` 指向临时空目录；退出码 0=全部自测通过，非 0=自测失败；可与 `--skse-dir` 无关地独立运行）。

**退出码与末行输出**：

- 单会话：`PASS`（`N0-PASS` 或 `SESSION-PASS`）= 0；`FAIL` = 1；`N0-NOT-OBSERVED` / `SESSION-NOT-OBSERVED`（统称 `NOT-OBSERVED` 类）= 2；`INVALID-CONFIG` = 3；命令行参数错误或指定日志/INI 文件不存在 = 4。
- 跨会话：`PASS`（含 `PASS (GENERIC-CONTEXT v1, C-3B-GENCTX v1)` 与 `PASS (GENERIC-CONTEXT CORE, C-3B-GENCTX v1)`）= 0；`FAIL` = 1；`NOT-OBSERVED ...` = 2；参数错误或 `--archive-dir` 目录不存在等用法错误 = 4。
- stdout 最后一行固定打印（`--json` 不影响 stdout 末行格式）：
  - 单会话：`SESSION VERDICT: <status>`（`<status>` ∈ `N0-PASS` / `N0-NOT-OBSERVED` / `SESSION-PASS` / `SESSION-NOT-OBSERVED` / `FAIL` / `INVALID-CONFIG`）；
  - 跨会话：`VERDICT: <overall>`（`<overall>` 为 §5.3 第 6 条定义的完整字符串，含括号说明）；
  - `--self-test` 最后一行：`SELF-TEST PASS (<N> cases)`（`N` 为实际执行通过的独立用例数；若 ⑫ 按规则 SKIP，SKIP 不计入通过 case 数，且须在 stdout 打印 `SKIP case 12: <原因>`）。

### 5.2 单会话判定规则

判定分层与短路顺序：先做 **(a) 配置与身份核对**（失败 → `INVALID-CONFIG` 退出码 3，不再做判 PASS 的统计，但仍执行 `global_safety_ok` 安全扫描供 §5.3 跨会话裁决）；再执行 **(b) L1 不变量与全局安全门** 与 **(c) W1 批次判定**；在 (b)/(c) 发现失败时仍继续收集单会话内可判定的所有失败码（便于报告一次列出全部失败码与行号），但最终结论按优先级 `INVALID-CONFIG`（仅限 (a)）> `FAIL`（任一永久失败码）> `N0-NOT-OBSERVED` / `SESSION-NOT-OBSERVED` > `N0-PASS` / `SESSION-PASS` 汇总。

#### (a) 配置与身份核对（不满足 → `INVALID-CONFIG`，退出码 3）

- **INI 公共项核对**：按 **§6.1 公共 INI 项清单**逐一核对（含 `[Experiment] NativeQueryWorldRefProbe=true`、`NativeQueryProbe=true`、`NativeQueryResourceProbe=false`、`NativeQueryMatrixProbe=false`、`NativeQueryPredictionGateProbe=true`、`IndependentGraph=off` 等 §6.1 表格列出的全部公共键，忽略 INI 注释与空行，section 与键名按仓库 v249 解析器规则匹配），并要求 INI 中显式存在 `NativeQueryGenericContextProbe` 键（缺失即 `INVALID-CONFIG`，见 §7 第 3 条 ⑩）。
- **模式核对**（`--expect-mode` 与 INI 推导已一致的前提）：
  - `n0` 要求 `NativeQueryPredictionProbe=false`、`NativeQueryPredictionTrials=1`、`NativeQueryGenericContextProbe=false`；
  - `signoff` 要求 `NativeQueryPredictionProbe=true`、`NativeQueryPredictionTrials=3`、`NativeQueryGenericContextProbe=true`。
- **日志身份核对**（以日志实际打印格式解析）：
  - 日志中 `SCENEGRAPH BUILD` 行至少 1 条，且所有 `SCENEGRAPH BUILD` 行的 build 标识包含 `v250` 且不包含 `+dirty`；
  - 日志中 `EXPERIMENT setting <Key>=<value>` 行（按 `setting ` 之后的 `key=value` 提取）实读值与上述模式一致：`NativeQueryPredictionProbe`、`NativeQueryPredictionTrials`、`NativeQueryGenericContextProbe` 三项各至少打印 1 次且所有出现值均等于期望模式值，且 `NativeQueryWorldRefProbe=true`；同时 `IndependentGraph=off`、`NativeQueryProbe=true` 若出现也必须与 §6.1 公共值一致（若 `NativeQueryGenericContextProbe` 在 `EXPERIMENT setting` 中未单独打印一行而由构建器汇总打印，则按其打印的键值对解析；若完全缺失则判 `INVALID-CONFIG`）。
  - 首末行时间戳解析：按日志行首 `[HH:MM:SS.mmm]` 解析首行与末行时间（与 `tools/native_query_v249_verdict.py` 的时间解析及跨午夜 +1 天规则一致）；若解析不出首末时间戳 → `INVALID-CONFIG`。

#### (b) L1 不变量与全局安全门（`n0` 与 `signoff` 均判；任一违反 → 单会话 `FAIL`）

- **P-2 prediction 行序与结构**：
  - 流与连续分组口径（沿用 v249 P-2）：把全日志中所有 `ANIMATION NATIVE PREDICTION` 行（记为 `pred` 行）与所有 `SIGNOFF WINDOW` 行（记为 `srows` 行）按日志行号升序合并为流；其它前缀的行（`PANEL CLIP PROJECTION`、`WORLD REF PROBE`、`ANIMATION NATIVE QUERY`、`GENERIC CONTEXT APPLY`、`GENERIC CONTEXT NOTE` 等）对流的连续性透明，但在判断 `context-applied`/`sm-map` 行位置时按原始日志行号比较。流中同一 `request` 必须只形成一个连续段（`request` 缺失或同一 `request` 被其它 `request` 隔断再次出现 → P-2 FAIL）。
  - 允许的 `pred` 行 `phase` 集合恰为 `{gate, scan, call, snapshot, record, refused}`（出现任何其它 `phase` 均 P-2 FAIL；`phase=circuit-open` 同时触发 P-3 的 `circuit-open` 计数失败）；全文匹配正则 `(?<![\w-])w0=` 的出现次数为 0；`base-status` 取值 ∈ `{unique, ambiguous, unresolved}`（`phase=record` 行必须带 `base-status=` 且取值在集合内）。
  - **前导与 `context-applied`/`sm-map` 辅助行**：每组开头允许 `0..1` 条 `gate` + `0..1` 条 `scan`（`gate` 必须在 `scan` 之前，且二者之后不得再出现 `gate` 或 `scan`）。`GENERIC CONTEXT APPLY` 行分两类精确区分：汇总行 = 含 `GENERIC CONTEXT APPLY` 且 `phase=context-applied`；明细行 = 含 `GENERIC CONTEXT APPLY` 且 `phase=sm-map`（`sm-map` 行不单独计入 `context-applied` 汇总行数；其它 `GENERIC CONTEXT APPLY` 的 `phase` 一律 P-2 FAIL）。同一 `request` 的 `context-applied` 汇总行与 `sm-map` 明细行必须落在该 `request` 的流区间之内（不得跨到相邻 `request` 的流区间）。
  - **合法组形态只有以下 3 种**：
    1. **`gate-only`**：只有 `0..1` 条 `gate`（按 §2.3 第 1 条，`probe_equipment_request` 对 `e_unequip`/`e_equip` 仅在 `NativeQueryPredictionProbe=true` 时打 `phase=gate` 且 `prediction-called=false`；同一暂停沿第 2 笔起也只留这一条 `gate`；N0 下 `NativeQueryPredictionProbe=false`，不得产生 `gate`），无 `scan`、无 `call`、无 `refused`、无 `srows`/`SIGNOFF WINDOW`，且无该组的 `context-applied` 汇总行或 `sm-map` 行。纯空组（一个流段 0 行）不可能存在；只有 `scan` 而无 `call`/`refused` 的组不合法（P-2 FAIL）。
    2. **无 `call` 的 `refused` 组**：
       - **不带 `trial=` 的 `refused`**：前导（`gate?` `scan?`）之后**恰 1 条 `refused`** 且 `prediction-called=false` 且无 `trial=`，无 `call`/`snapshot`/`record`/`srows`/`SIGNOFF WINDOW`，且无该组的 `context-applied` 汇总行或 `sm-map` 行（对应 §2.3 缓存准入拒绝「无 `scan`」或意图/门控拒绝「有 `scan`」两类前置拒绝）。该组前面完整 `(call→snapshot→record)` 组数必须为 0（若同 `request` 内已有完整 trial 组再出现无 `trial=` 的 `refused` → P-2 FAIL）。
       - **带 `trial=` 的中止 `refused`**：必须位于该组末尾（其后不允许再有任何 `pred`/`srows`/`context-applied` 汇总行/`sm-map` 行），`prediction-called=false` 且同时带 `trial=k`、`trials=T`，`srows` 恰 1 条（位置在 `scan` 之后、第一个 trial 元素之前），`srows.trials == refused.trials == T`，且满足以下两种位置形态之一：(i) 前面有 `k - 1` 个完整 `(call→snapshot→record)` 组（完整 trial 编号依次为 `1..k-1`）、前面恰 1 条 `scan`、恰 1 条 `srows`，且若该组属于 `signoff` 上下文则前 `k-1` 个完整 trial 各有 1 条 `context-applied` 汇总行而第 `k` 个中止 trial **没有** `context-applied` 汇总行与 `sm-map` 行；或 (ii) 前面有 0 组完整 `call`、`scan` 恰 1 条、`srows` 恰 1 条且 `trial=1`（`trials` 一致，且该组无 `context-applied` 汇总行与 `sm-map` 行）。除这两种带 `trial=` 形态外，带 `trial=` 的 `refused` 一律 P-2 FAIL；跑满 `T` 个完整 trial 的完整组之后不得再有任何多余 `pred`/`srows`/`context-applied`/`sm-map` 行。
    3. **含 `call` 的组**：前导（`gate?` `scan?`）后，`srows`（`SIGNOFF WINDOW`）**恰好 1 条**，位置必须在 `scan`（若有）之后、第一个 trial 元素（`context-applied` 汇总行、`sm-map` 行或 `call`）之前；`srows` 的 `phase` 必须为 `n0-baseline`；`srows.trials` 与组内 `trials` 一致（`signoff` 模式下 `trials` 必须等于 3 且每条 `call`/`srows`/`context-applied` 汇总行必须带 `trials=` 字段，值为 3；带 `trial=` 的 `refused` 行亦须同时带 `trials=`；`phase=sm-map` 明细行只要求 `trial=`，不要求 `trials=`；上述应带 `trials=` 的行缺失该字段 → P-2 FAIL）。
       - 每个完整 trial 严格按连续块 `(call(trial=t) → 恰 1 条 snapshot → min(count,16) 条 record)` 排列，`trial` 从 1 开始连续递增（`1,2,...,m`），所有 `call`/`srows`/`refused`/`context-applied` 汇总行的 `trials` 值全等；`count` 为非负整数，`record` 条数恰等于 `min(count,16)`。若完整 trial 数 `m` 小于 `trials` 且组末尾没有合法的中止 `refused` → P-2 FAIL（完整组未跑满 `trials` 且无合法中止说明）；若 `m == trials` 则该组跑满完整 trial，末尾不得有多余行。
       - 若 `signoff` 模式组内含 `call`（完整 trial 数为 `m >= 1`）：
         - `context-applied` **汇总行**总数必须 `== call` 数（即 `m` 条；若组末尾是第 `m+1` 个 trial 的中止 `refused`，该中止 trial 不计入 `m`，故 `context-applied` 汇总行数仍 `== call` 数 `m`，不多不少）；
         - 对每个 `call(trial=t)`（`1 <= t <= m`），在它之前、且在上一个 trial 的 `record` 块结束之后（第 1 个 trial 则在 `srows`/`SIGNOFF WINDOW` 行之后）**恰有 1 条对应 `trial=t` 的 `phase=context-applied` 汇总行**（且其 `trials` 与 `call.trials` 一致）；
         - 与每个 `call(trial=t)` 关联的 `phase=sm-map` 明细行（若有）必须全部位于该 trial 的 `context-applied` 汇总行**之后**、该 trial 的 `call` **之前**，`trial` 字段等于 `t`，且每个 trial 的 `sm-map` 条数 `<= 32`（与 §2.2 先打 1 条汇总行、随后打 `0..32` 条明细行、再调 63595 打 `call` 的顺序严格一致）；
         - 组内不允许出现孤儿/多余的 `context-applied` 汇总行或 `sm-map` 行（例如落在组首 `gate` 之前、`srows` 之前、或夹在 `call` 与 `snapshot`/`record` 之间均判 P-2 FAIL）；
         - 若某 trial 中止于带 `trial=` 的 `refused`（`prediction-called=false`），该中止 trial **没有** `context-applied` 与 `call` 是合法的（P-2 不报错，由 §5.2(d) 第 2 条判 `CONTEXT-REFUSED` 永久失败，见 §7 第 3 条 ⑪(a) 断言 P-2 通过而失败码恰为 `CONTEXT-REFUSED`）。
       - 若 `n0` 模式下组内含 `call`：因 `n0` 已禁止一切 `ANIMATION NATIVE PREDICTION` 与 `SIGNOFF WINDOW` 行，任何含 `call`/`srows` 的组在 `n0` 下直接 P-2 FAIL；通用脚本仍保留对 `signoff` 结构的判定。
  - **`context-mode=` 字段**：凡出现的 `context-mode` 值都不得为 `legacy`（违反 P-2 FAIL）；`n0` 若出现 prediction/`SIGNOFF` 行本身已在 `n0` 额外禁令判 FAIL。
  - **同会话 `cache-epoch` 唯一性（`DUPLICATE-EPOCH-WINDOW`）**：同一单会话内，所有含 `call` 的窗口（按该组 `srows` 上的 `cache-epoch` 字段读取，若 `srows` 缺失则读首个 `call` 上的 `cache-epoch`；P-2 与 §5.2(d) 已分别核对组内一致性）的 `cache-epoch` 值**两两不得重复**；重复即判 `DUPLICATE-EPOCH-WINDOW`（L1 永久 `FAIL`）。
  - **WREF P-2**：按 **§3 第 3 条（W1 segment 协议 / P-2 WREF 检查）**原样执行（`segment` 连续成组且号单调不减、组首恰 1 条 `segment-start` 且 `paused=0`、随后 `0..n` 条 `pre-clip`、之后仅 `clip-enter`/`clip-exit`/`idle-stable`/`budget-stop`、每个 `clip-exit` 的 `norm_base` 在该段之前的 `pre-clip` 或 `clip-enter` 中出现过、`budget-exhausted` 若出现只允许作为整份 WREF 最后一行），任一违反 → P-2 `FAIL`。
- **P-3 世界图无污染（两模式均判）**：
  - 所有 `phase=snapshot` 行必须 `equal=true changed=none oar-active-paths-equal=true active-node-ids-equal=true`；
  - 所有 `phase=call` 行必须 `snapshot-equal=true world-snapshot-equal=true source-control-ok=true`；
  - 所有 `PANEL CLIP PROJECTION ... phase=source-control when=after-cleanup` 行必须 `outcome=stable`（注意：必须同时匹配 `phase=source-control` 与 `when=after-cleanup` 两个键；忽略 `fields-moved='cloneState'` 且没有 `when=` 字段的行，也忽略任何无 `when=` 的 `phase=source-control` 诊断行，绝不把无 `when=` 的诊断行当 after-cleanup，见 §7 第 3 条 ⑨）；
  - 全日志字符串 `circuit-open` 出现次数为 0。
- **P-5 崩溃与异常（两模式均判）**：
  - 全日志 `[E]` 行数（含子串 `[E]` 的行，与 v249 一致）为 0；
  - 全日志匹配 `exception`（忽略大小写）的行数为 0；
  - 会话时间窗 `[session_start - 60s, session_end + 300s]` 内（时间戳取自日志首末行 `[HH:MM:SS.mmm]`，以日志文件 mtime 的日期为零点，跨午夜自动 +1 天，`dshift ∈ {-1,0,1}` 容差规则沿用 v249 `check_crash_window`；首末时间戳解析不出时按 (a) 已判 `INVALID-CONFIG`）`--skse-dir` 下新产生的 `.crash` 文件数为 0（按 `.crash` 文件 mtime 落在该窗口内判定）。
- **`n0` 额外禁令**（违反计入 P-2 `FAIL`）：`ANIMATION NATIVE PREDICTION` 行、`SIGNOFF WINDOW` 行、`GENERIC CONTEXT APPLY` 行、`GENERIC CONTEXT NOTE` 行在 `n0` 日志中出现条数必须全为 0。代码只在 `NativeQueryPredictionProbe=true` 时输出 `phase=gate`；N0 档 `NativeQueryPredictionProbe=false` 因而本就不应产生任何 `ANIMATION NATIVE PREDICTION`（含 `phase=gate`），但本条 **0 行禁令不放宽**，若 N0 日志出现 `phase=gate` 仍按 P-2 `FAIL`。
- **全局安全扫描函数 `global_safety_ok(log, skse_dir)`（供跨会话复用）**：对任意日志（含缺配对 INI 或判为 `INVALID-CONFIG` 的日志）单独扫描以下 5 项：
  1. `[E]` 行数 `> 0`；
  2. `exception`（ignore case）行数 `> 0`；
  3. `circuit-open` 字符串出现次数 `> 0`；
  4. 任一同时含 `PANEL CLIP PROJECTION`、`phase=source-control`、`when=after-cleanup` 的行 `outcome != stable`（含缺失 `outcome=`）；
  5. 会话时间窗 `[session_start - 60s, session_end + 300s]` 内 `--skse-dir` 下 `.crash` 文件数 `> 0`（只要日志能读出首末时间戳即执行本项扫描；读不出时间戳则跳过第 5 项，但若其它 4 项安全异常命中仍算 `global_safety_ok=False`）。
  以上任一为真则 `global_safety_ok=False`，全部为假（或缺时间戳但前 4 项全假）则 `global_safety_ok=True`。

#### (c) W1 批次判定（`n0` 与 `signoff` 均先跑）

- 按 **§3 第 3–5 条** 的 W1 段提取（结构式资格、全日志动态待机排除、结构优先主过渡）、批次切分与判据执行；W1 失败码严格沿用 §3：
  - **`W1-NO-TRANSITION`**：起手合格 W1 段内 `dur_ms >= 250` 且通过动态待机/过渡候选排除的基础候选实例为空（§3 第 4 条）；
  - **`W1-CLOCK-NOT-ADVANCING`**：合格 W1 段 `main_speed != 0` 且 `(main_local_exit - main_local_enter) * sign(main_speed) <= 0`（§3 第 4 条；严格比较，无容差，NaN 亦失败）；
  - **`W1-ZERO-SPEED`**：合格 W1 段 `main_speed == 0`（§3 第 4 条）；
  - **`W1-HETEROGENEOUS`**：当批次内有效段数 `len(WB_k.segments) >= 2`（即 §3 第 5 条的 `len(WB_k) >= 2`）时，批内各段 `main_base` 不全部相等或 `sign`（由 `main_speed > 0` 定 `+1`、`< 0` 定 `-1`）不全部相同。
- 任一上述 W1 失败码或 §3 第 3 条 WREF P-2 失败 → 该会话 **`FAIL`**（永久失败码，退出码 1），并输出触发失败的 `segment`/批次号与起止行号。
- **N0 单会话结论**：
  - 若 L1（P-2/P-3/P-5）或 W1 任一失败 → `FAIL`（退出码 1）；
  - 否则统计「有效 W1 批次」=`len(WB_k.segments) >= 2` 且 `main_base` 非空的批次：若有效批次数 `>= 3` 且这些有效批次中不同 `main_base` 的数量 `>= 3` → `N0-PASS`（退出码 0）；
  - 否则 → `N0-NOT-OBSERVED`（退出码 2，打印有效批次数、不同 `main_base` 数及未达标原因，不判永久 FAIL）。
  - `N0-PASS` 时在 JSON/stdout 输出 **`B_N0_refs`**（映射：§3 定义的 `seg_key = (r-type, l-type, r-eq)` 三元组 → `(main_base, sign, main_name)`）以及 N0 段集合（`segment` 列表与 `seg_key` 对照）。同一 `seg_key` 在同会话多个有效批次若 `(main_base, sign)` 一致则合并去重；若同一 `seg_key` 在同会话不同有效批次给出不同 `(main_base, sign)`，在报告中显式披露冲突并把该 `seg_key` 从用于跨会话合并的 `B_N0_refs` 中剔除（不发明额外永久码，跨会话合并结果若因此 `len(N0_SegKeys) < 3` 按 §5.3 落入待证）。

#### (d) SIGNOFF 单会话判定（仅 `signoff` 模式）

先跑完 (b) L1 与 (c) W1（任一失败直接 `FAIL`，仍收集下述可判失败码一并报告），再对全部请求组按以下顺序逐组检查（注意顺序：先判输入来源与拒绝等组级永久失败，再判窗口级匹配；一旦某窗口已因永久码失败，该会话最终必为 `FAIL`，下述「不计有效」分支不再改变 `FAIL` 结论）：

1. **输入来源纪律（`INPUT-SOURCE-VIOLATION`，永久失败 → `FAIL`）**：
   - 凡含 `call` 的组：必须存在 `scan` 行且 `scan` 行的 `query-source`（§2/§5 字段拼写，连字符）为 `intent-default-object`（无 `scan` 行或 `query-source != intent-default-object` → `INPUT-SOURCE-VIOLATION`）；每个 `call` 行必须含通用上下文字段且 `context-mode=generic-snapshot`（若缺 `context-mode`、`cache-epoch`、`cache-age-ms`、`ctx-words-written` 等通用字段，或 `context-mode != generic-snapshot` → `INPUT-SOURCE-VIOLATION`）。对应 `srows`（`SIGNOFF WINDOW`）行必须 `query-source=intent-default-object` 且 `context-mode=generic-snapshot`。
   - 完整 trial 的 `call` 行必须满足：`hand-source=latched-snapshot`、`virtual-context=on`（**拼写/取值对齐说明**：按 §2.2 第 3 条 `result.virtual_context_used = true` 与 §2.3 第 4 条「`call` 行沿用 v249 全部原字段」，§2.2 注入器打印的 `virtual-context` 在 `call` 行为 `on`；而 `scan` 行的 `virtual-context` 按 §2.3 第 2 条打印 `generic-snapshot`。二者在不同前缀行上，判据严格按此分工，不把 `generic-snapshot` 套到 `call` 的 `virtual-context` 上）、`pre-graph-types=(-1,-1)`、`pre-equip-types=(-1,-1)`；对应 `srows` 行须带 `cache-epoch`、`cache-age-ms`，`call` 行的 `cache-epoch` 必须与 `srows` 及同窗口另外 2 个 `call` 完全一致（整数比较），且所有 `call`/`srows` 的 `cache-age-ms` 满足 `0 <= cache-age-ms <= 10000`（十进制整数；§2.3 采集准入窗口为 `[-50, 10000]`，本契约离线判据对日志打印值收紧要求非负 `0..10000`）。
   - 对应 trial 的 `context-applied` 汇总行必须 `outcome=ok`、`ctx-words-written > 0`（整数），且 `context-applied` 行上的快照手型字段 `pre-hands-form`（按 §2.2 格式 `({:08x},{:08x})` 打印为 `(右hex,左hex)`）与 `call.pre-hands` 的 FormID 对（同样解析为两个十六进制整数组成的二元组）逐槽相等；若任一行为非元组单值则按单整数解析比较。
   - 违反以上任一项 → 记 **`INPUT-SOURCE-VIOLATION`** → 单会话 **`FAIL`**。
2. **trial 内拒绝与前置拒绝分类**：
   - **带 `trial=` 的 `refused`**（无论 `reason` 是什么，只要不是 `circuit-open`——而 `circuit-open` 字符串已在 P-3 判死）：一律记 **`CONTEXT-REFUSED`** → 单会话**永久 `FAIL`**（不接受用「环境拒绝」解释 trial 内拒绝）。
   - **不含 `call` 的 `refused`（无 `trial=`）**：
     - `reason` 以 `private-pre-`、`private-default-`、`private-intent-`、`private-shell-` 为前缀，或以 `sync-bindings-failed` 开头（含前缀匹配 `sync-bindings-failed*`）→ 记 **`CONTEXT-REFUSED`** → **永久 `FAIL`**（私有壳构建/同步绑定失败，不接受用「环境拒绝」开脱）；
     - 其它 `reason`（如 `context-cache-age`、`context-cache-missing`、`context-cache-stale-identity`、`context-cache-not-steady`、`context-not-paused`、`generic-intent-ambiguous`、`generic-intent-unmapped`、`graph-mismatch`、`third-person-mismatch`、`baseline-partial`、`prng-unreadable` 等未命中上述私有壳前缀的原因）→ 记 **`ENV-GATE-REFUSED`**，计数并在报告中披露，**不单独判永久 FAIL**（这类组也没有有效窗口，不会影响 `Keys` 计数）；
     - 只有 `gate` 的 `gate-only` 组：计数披露，不计失败也不算窗口。
3. **`TRIAL-IDENTICAL`（同一窗口内 3 个 trial 必须完全一致）**：
   - 对含完整 3 个 `call` 且未触发 `INPUT-SOURCE-VIOLATION`、未因 `refused` 中止的窗口，比较 trial 1、2、3 的 `call` 与 `record` 集合：
     - `count` 相等且 `returned` 相等；
     - `records` 规范化元组按**多重集合**比较：每条 `record` 取元组 `(name, norm_base(base), int(base-index), base-status, hex_int(weight), hex_int(f1), hex_int(f2), hex_int(f3), hex_int(b0))`（其中 `hex_int(x)` 表示去掉可选 `0x` 前缀后按 16 进制解析为整数，`int(base-index)` 转十进制整数，`name` 取 `record` 行 `name='...'` 原字符串）。3 个 trial 各自得到的元组列表经 `sorted(...)` 排序后的有序列表**完全相等**（即按元组多重集合比较，避免打印顺序噪声）。
   - 不等 → 记 **`TRIAL-DIVERGENT`** → **永久 `FAIL`**（`signoff` 要求每个完整窗口 3 trial 确定性一致；绝不降级为「不计有效」）。若完整窗口不足 3 个完整 trial 且组末尾无合法 `refused` 中止，则由 P-2 结构判 `FAIL`（见 §5.2(b)）。
4. **`PRED-W1-BASE-AND-DIR-MATCH`（窗口级参照匹配判据）**：
     - **前置条件（不计有效但不单独判永久 FAIL）**：若该窗口 `w1_missing_ref=true`、`len(WB_ref.segments) < 2`（即 `len(WB_ref) < 2` 批内有效段数不足 2；若 `len >= 2` 但批内不一致已先被 §5.2(c) `W1-HETEROGENEOUS` 判永久失败）、`WB_ref.main_base` 为空、或窗口属于 `W1-CONTEXT-MIXUP` → 该窗口**不计有效**，且**不单独判永久 FAIL**（继续检查其它窗口/永久码）。
   - 否则令 `WB = WB_ref(P_j)`，在 `TRIAL-IDENTICAL` 已保证 3 trial 一致的前提下（同时对 3 个 trial 各自独立核验一遍，结果必须一致），对窗口 `records` 与 `call` 检查：
     - **返回数量门控**：要求 `returned=true` 且 `1 <= count <= 4`；否则按以下子码记 `WINDOW-MISMATCH`：
       * 若 `count == 0` 或 `returned=false` → 记 `WINDOW-MISMATCH`（子码 `L2-EMPTY`）；
       * 若 `count > 4` → 记 `WINDOW-MISMATCH`（子码 `L2-OVERBROAD`）；
       * **定死规则**：记 `WINDOW-MISMATCH` 即判该会话 **`FAIL`（永久失败）**，绝不降级为「不计有效」——因为它意味着通用注入后查询结果为空、过宽或与动作前语境无关。
     - `count` 在 `1..4` 内时，要求 `records` 中**存在至少一条 record** 同时满足以下 6 条：
       1. `base-status == unique`；
       2. `norm_base(base) == WB.main_base`（`norm_base` 按 §3 第 2 条，反斜杠归一、小写、去 `.\`、补齐 `animations\` 前缀）；
       3. `weight` 非零且符号与 `WB.sign` 一致：`weight` 日志值形如 `0x...`（或纯 hex），去掉 `0x` 后按 32 位无符号整数解析并用 `struct.unpack('<f', struct.pack('<I', val & 0xFFFFFFFF))[0]` 按 IEEE754 单精度解析为浮点数 `wf`（例如 `0xbf800000` → `-1.0`、`0x3f800000` → `+1.0`）；要求 `wf != 0.0` 且 `(WB.sign < 0 and wf < 0) or (WB.sign > 0 and wf > 0)`（**绝不硬编码 weight 必须为正**）；
       4. `f1` 按同法 IEEE754 解析后 `float(f1) > 0.0`；
       5. `f3` 按同法 IEEE754 解析后 `0.0 <= float(f3) < 0.5`；
       6. 该 record 的叶名 `leaf_name(base)`（`norm_base(base)` 按 `\` 取最后一段，即 §3 的叶名定义）不在 `IDLE_LEAF_EXACT`（§3 第 2 条 5 个叶名）中，且 `norm_base(base)` 不在 `ALL_IDLE_BASES` 中（`ALL_IDLE_BASES` 按 §3 第 2 条从**全日志所有 `idle-stable` 行**动态收集，包含全部 segment/`OUT-OF-SCOPE-SEGMENT`，因此包含实测 `StaffRight_Idle`、`CrossBow_IdleHeld` 等待机 base，非仅合格 W1 段内集合）。
     - **未命中时的子码细分**（若没有任何一条 record 同时满足上述 6 条，则记 `WINDOW-MISMATCH` → 单会话**永久 `FAIL`**，并按下列确定性优先级附子码）：
       * 若**不存在**任何 record 的 `norm_base(base) == WB.main_base`（`norm_base` 未命中参照主 base）→ 子码 `L2-MISMATCH`；
       * 否则（至少有一条 record 的 `norm_base` 命中了 `WB.main_base`，但所有命中 record 都在第 1/3/4/5/6 条的 `base-status`/weight 数值与符号/`f1`/`f3`/叶名待机排除上越界）→ 子码 `L2-FIELD-SEMANTICS`；
       * **额外加标 `CONTEXT-CROSSED`**（与上述二选一的子码叠加记录，不替代主码 `WINDOW-MISMATCH`）：若 `records` 中存在非待机 `norm_base`（`leaf_name` 不在 `IDLE_LEAF_EXACT` 且 `norm_base` 不在 `ALL_IDLE_BASES`）恰好等于**本日志另一个不同 `seg_key`（`!= WB.seg_key`）的 W1 批次的 `main_base`**（非空）→ 额外加标 `CONTEXT-CROSSED`。
     - **跨上下文混入判据（`CROSS-DOMAIN-CONTAMINATION`，独立于上述 6 条是否命中）**：若窗口 trial 的 `records` 同时包含本窗口参照 `B = WB.main_base`（存在某条 record 的 `norm_base(base) == B`）**和**另一个不同 `seg_key` 的 W1 批次的非待机 `main_base`（即存在某条 record 的 `norm_base(base)` 等于另一 `seg_key`（`!= WB.seg_key`）的 W1 批次 `main_base`（非空），且该 `main_base` 不在 `ALL_IDLE_BASES` 中、`leaf_name` 不在 `IDLE_LEAF_EXACT` 中）→ 记 `WINDOW-MISMATCH`（子码 `CROSS-DOMAIN-CONTAMINATION`）→ 单会话**永久 `FAIL`**。这直接抓住「把别的武器上下文混进当前查询」的串扰，即使主 base 也在场同样判死。
     - `node_name_match`（是否存在 record `name == WB.main_name`；因 `TRIAL-IDENTICAL` 已保证 3 trial 的 `name` 多重集合相同，3 trial 取值一致，报告同时给出 `node_name_match` 布尔值与各 trial 匹配条数）**只计算并写进 JSON/stdout 报告字段，不作为硬 PASS/FAIL 条件**。
5. **单会话 SIGNOFF 汇总结论**：
   - 任一永久失败码（`INPUT-SOURCE-VIOLATION`、`CONTEXT-REFUSED`（trial 内或私有壳/同步失败类）、`TRIAL-DIVERGENT`、`WINDOW-MISMATCH`（含子码 `L2-EMPTY`/`L2-OVERBROAD`/`L2-FIELD-SEMANTICS`/`L2-MISMATCH`/`CONTEXT-CROSSED`/`CROSS-DOMAIN-CONTAMINATION`）、`DUPLICATE-EPOCH-WINDOW`）或 L1（P-2 含 WREF P-2 / P-3 / P-5）/W1 任一失败 → 输出 **`FAIL`**（退出码 1），并在 JSON 与 stdout 报告中列出全部失败码、子码与对应行号列表。
     - 否则，定义本 session 达标 `seg_key` 集合：
     `Keys(session) = { WB.seg_key : 归属于该 WB 的有效窗口数 >= 2 }`（归属关系由 §4.2 `WB_ref(P_j)` 决定）。
     其中「**有效窗口**」的定义与文末统一口径一致：完整含 3 个 `call`（`trials=3`）、通过 `TRIAL-IDENTICAL`（§5.2(d) 第 3 条）、通过 `PRED-W1-BASE-AND-DIR-MATCH`（§5.2(d) 第 4 条）、`w1_missing_ref` 为假、非 `W1-CONTEXT-MIXUP`、且所在组无 `INPUT-SOURCE-VIOLATION` 或 `CONTEXT-REFUSED` 等永久失败的窗口（注意「完整 3 个 `call`」要求组内 `m == trials == 3`；若窗口中止于带 `trial=` 的 `refused`，该组已触发 `CONTEXT-REFUSED` 永久 `FAIL`）。
   - 若 `len(Keys(session)) >= 3` → **`SESSION-PASS`**（退出码 0），输出 `Keys`、`KeyBaseMap`（`seg_key → main_base`）、`KeySignMap`（`seg_key → sign`）以及各窗口 `node_name_match`、各 `seg_key` 有效窗口数等诊断统计；
   - 否则 → **`SESSION-NOT-OBSERVED`**（退出码 2），并打印每个已观测 `seg_key` 的有效窗口数与 `ENV-GATE-REFUSED`/`gate-only`/`w1_missing_ref`/`W1-CONTEXT-MIXUP` 各自计数，便于判断补测哪一类。

### 5.3 跨会话判定（`--archive-dir`）

严格按以下步骤与顺序执行（步骤 1–5 全部独立扫描收集证据，不被中间 `FAIL` 短路掉安全扫描与失败码收集；最终在步骤 6 按优先级统一裁决 `overall`）：

1. **样本收集**：
   - 扫描 `<archive-dir>` **顶层** `run*.log`（不递归子目录；排除文件名含 `holdout` 的文件），按 mtime 升序排列（mtime 相同按文件名字典序）；每份找同目录同名 `.ini`（`foo.log` 对应 `foo.ini`，basename 含扩展名替换为 `.ini`）。`attempt1/` 等历史/作废子目录不参与顶层正式/N0 扫描，也不参与本契约计分。
   - 有 `.ini`：由 `.ini` 中 `NativeQueryGenericContextProbe` 自动推导 `n0`/`signoff` 并跑 §5.2 单会话规则，得到该会话状态（`N0-PASS` / `SESSION-PASS` / `FAIL` / `N0-NOT-OBSERVED` / `SESSION-NOT-OBSERVED` / `INVALID-CONFIG`）。若 `--skse-dir` 未显式传入，传给单会话 P-5 与 `global_safety_ok` 的目录取 §5.1 默认标准 SKSE 目录；跨会话报告中记录每个会话实际使用的 `skse_dir`。
   - 无 `.ini`：记该样本状态为 `INVALID-CONFIG`，附带原因标记 `missing paired ini`（报告中显示 `INVALID-CONFIG (missing paired ini)`），同时用 `global_safety_ok(log, skse_dir)` 对该 `.log` 做安全扫描（不跑单会话 PASS 统计）。
   - 留出会话的收集与判定见下面第 5 步（`<archive-dir>/holdout/` 下的文件**不进入**顶层正式/N0 扫描，但参与第 2 步的全局 `DUPLICATE-SESSION-LOG` 检查）；除顶层与 `holdout/` 外不扫描其它子目录。

2. **永久失败原则（跨会话总 `FAIL` 条件，补跑任何 PASS 都不能翻案）**：
   - 任一配对 `.ini` 的正式/N0 会话单会话判为 `FAIL` → 记总 `overall = FAIL`（退出码 1）。哪怕之后再补 `run5.log` 全过也仍然 `FAIL`。
   - 任一 `INVALID-CONFIG` 会话（含缺 `.ini`）：若其 `global_safety_ok == False`（出现 `[E]`/`exception`/`circuit-open`/`after-cleanup` 非 `stable`/时段内 `.crash`）→ 判全局永久 `FAIL`；若 `global_safety_ok == True` → 仅披露该样本 `INVALID-CONFIG` 并不计入有效样本数（`INVALID-CONFIG` 本身**不等于** `FAIL`，也不触发上一条单会话 `FAIL` 规则），不单独判永久 FAIL。
   - **`DUPLICATE-SESSION-LOG`（永久 `FAIL`）**，对参与本次 `--archive-dir` 判定的全部日志文件（正式/N0 顶层样本与第 5 步收集的全部留出样本一并纳入）执行以下两条检查：
     - (i) **整文件哈希雷同**：任意两份 `.log` 文件整文件字节 SHA-256 完全相同（无论是否 PASS、是否有 `.ini`）→ 记 `DUPLICATE-SESSION-LOG` 永久 `FAIL`，报告两组相同文件路径；
     - (ii) **PASS 级会话时间区间重叠**：任意两份判为 `N0-PASS` 或 `SESSION-PASS` 的会话（覆盖：正式与正式、正式与 N0、正式与留出、留出与留出、留出与 N0、N0 与 N0）的首末时间戳区间 `[s1, e1]` 与 `[s2, e2]`（由日志首末行时间戳结合日志文件 mtime 日期换算为绝对时间，跨午夜 +1 天）发生重叠（`max(s1, s2) < min(e1, e2)`；区间首尾恰好相接 `==` 不算重叠）→ 记 `DUPLICATE-SESSION-LOG` 永久 `FAIL`。

3. **跨进程 N0 / SIGNOFF 一致性（永久失败项）**：
   - **N0 合并**：收集所有单会话判为 `N0-PASS` 的会话，合并其 `B_N0_refs`：
     - 若不同 `N0-PASS` 会话对**同一个 `seg_key`** 给出的 `(main_base, sign)` 不一致（忽略 `main_name` 差异，只比 `main_base` 与 `sign`）→ 记 **`N0-PROCESS-HETEROGENEOUS`** 永久 `FAIL`；
     - 在无冲突的前提下，合并映射为各 `seg_key → (main_base, sign, main_name)`，合并后 `N0_SegKeys` = 合并映射的 key 集合；
     - 若不存在任何 `N0-PASS` 会话，或合并后 `len(N0_SegKeys) < 3` → 不算 N0 跨进程达标，归入待证（`generic_core_pass = false`，不因此判永久 `FAIL`；只有上面的 `(main_base, sign)` 冲突才判 `N0-PROCESS-HETEROGENEOUS`）。
   - **SIGNOFF 跨进程一致性**：收集所有 `SESSION-PASS`（正式，不含留出）会话的 `KeyBaseMap`/`KeySignMap`：若两个不同 `SESSION-PASS` 文件对**同一个 `seg_key`** 的 `main_base` 或 `sign` 不一致 → 记 **`SIGNOFF-W1-PROCESS-HETEROGENEOUS`** 永久 `FAIL`。
   - **N0 ↔ SIGNOFF W1 一致性**：对同时出现在 `N0` 合并映射与任一正式 `SESSION-PASS` `KeyBaseMap` 中的 `seg_key`：若 `main_base` 或 `sign` 不一致 → 记 **`N0-SIGNOFF-W1-MISMATCH`** 永久 `FAIL`（即 N0 未开预测时的收鞘参照与 SIGNOFF 会话内 W1 参照在同类 `seg_key` 语境下必须一致）。留出 `SESSION-PASS` 若其 `Keys` 中含正式 `seg_key`，亦并入本一致性检查（不一致同样判 `N0-SIGNOFF-W1-MISMATCH`）；若留出 `seg_key ∉ K3` 为新三元组，不要求出现在 N0 中。

4. **通用核心通过条件 `generic_core_pass`**：
   - **候选 `K3` 集合定义**：`K3_candidates` = 所有满足以下 (a)(b)(c) 的 **3 个互不相同 `seg_key` 组成的集合 `K3`** 的全体：
     - (a) `K3 ⊆ N0_SegKeys`（这同时要求 `N0` 跨进程达标：≥1 个 `N0-PASS` 且 `len(N0_SegKeys) >= 3` 且无 `N0-PROCESS-HETEROGENEOUS`）；
     - (b) `K3` 中每个 `seg_key` 都出现在 **≥3 个不同的正式 `SESSION-PASS` 文件**各自的 `Keys` 集合中（按文件路径/归档样本去重计数，不是同一文件内窗口数，3 个冷启动文件才算 3 个文件）；
     - (c) `K3` 这 3 个 `seg_key` 对应的 `main_base`（取 N0 合并映射或 SIGNOFF `KeyBaseMap`，第 3 步已保证二者在交集上一致）**至少有 2 个不同的值**（证明不是靠同一个 `.hkx` 同名/同 base 蒙混过 3 个 key）。
   - `generic_core_pass = (len(K3_candidates) > 0) and (未触发本契约任何永久失败)`（跨会话最终 `overall` 是否输出 PASS 仍按第 6 步统一优先级决定，见下文「不翻案」原则）。
   - 若不存在满足条件的 `K3`（`len(K3_candidates) == 0`，且未触发永久 `FAIL`）→ 跨会话归待证分支：`overall = NOT-OBSERVED (incomplete runs)`（退出码 2），打印缺失明细（缺哪个 N0 key、`N0-PASS` 会话数是否为 0、合并 `N0_SegKeys` 大小、每个候选 `seg_key` 的正式 `SESSION-PASS` 文件数哪些 `<3`、N0 与 SIGNOFF 覆盖交集、`main_base` 不同值个数是否不足 2 等），并在此情况下**不再判总 PASS**（无论留出是否跑了，`--allow-missing-holdout` 也不能把 `generic_core_pass=False` 变成 PASS）。

5. **留出判定 `holdout_pass`（自动扫 `<archive-dir>/holdout/run*.log`，按 mtime 升序、同名 `.ini` 配对）**：
   - 对 `<archive-dir>/holdout/` 下每一份 `run*.log` 找同名 `.ini` 并按 `signoff` 规则跑 §5.2 单会话（若无同名 `.ini` 按下面的 `INVALID-CONFIG` 规则处理）：
     - **任一份留出会话判 `FAIL` → 立即记全局永久 `FAIL`**（报告中标记 **`HELD-OUT-FAIL`** 及具体失败文件与失败码；**后续再补跑 `run-holdout-2.log` 判 PASS 也绝不翻案**，见 §7 第 3 条 ④）；
     - 留出 `INVALID-CONFIG`（含缺 `.ini`）：若 `global_safety_ok == False` → 全局永久 `FAIL`；若 `global_safety_ok == True` → 披露并不计入有效留出样本（不单独判永久 `FAIL`）；
     - 单会话结果为 `SESSION-NOT-OBSERVED` → 归「留出待证」（不单独永久 `FAIL`，可用递增新文件名补跑，旧文件继续保留且仍计入上述永久失败扫描）；
     - 留出会话同样参与第 2 步 `DUPLICATE-SESSION-LOG`（SHA-256 雷同与 PASS 级时间重叠）和第 3 步涉及已观测 `seg_key` 的一致性检查。
   - **留出泛化命中判据**：在没有任何留出永久失败（也没有其它全局永久失败）的前提下，若 `generic_core_pass` 所对应的 `K3_candidates` 非空，则从留出会话中所有单会话 `SESSION-PASS` 且未卷入 `DUPLICATE-SESSION-LOG` 的文件里查找：是否**至少存在 1 份**这样的留出文件与**至少 1 个** `K3 ∈ K3_candidates`，使得该留出文件 `Keys` 中至少包含 **1 个 `seg_key ∉ K3`**。
     - 若存在多个满足条件的 `K3`：优先选取能使留出达成（存在满足 `seg_key ∉ K3` 的留出 `SESSION-PASS` 文件）的那个 `K3`；仍有多个时按 `sorted(K3)` 字典序取最小者以保证机械确定性，并在报告与 JSON 中写明所选 `K3` 与命中的留出 `seg_key`。
     - 满足上述条件 → `holdout_pass = true`；不满足（且未触发 `HELD-OUT-FAIL` 或其它永久 `FAIL`）→ `holdout_pass = false`（若 `K3_candidates` 为空则直接 `holdout_pass = false`）。

6. **跨会话 `overall` 输出与退出码汇总（优先级从高到低，严格按此顺序）**：
   - **第一优先：任一永久失败**（含正式/N0 的 `FAIL`、留出 `FAIL`/`HELD-OUT-FAIL`、安全异常型 `INVALID-CONFIG`（`global_safety_ok=False`）、`DUPLICATE-SESSION-LOG`、`N0-PROCESS-HETEROGENEOUS`、`SIGNOFF-W1-PROCESS-HETEROGENEOUS`、`N0-SIGNOFF-W1-MISMATCH`）→ `overall = FAIL`（退出码 1）。
   - **第二优先**：无永久失败，且 `generic_core_pass == True` 且 `holdout_pass == True` → `overall = PASS (GENERIC-CONTEXT v1, C-3B-GENCTX v1)`（退出码 0）。
   - **第三优先**：无永久失败，且 `generic_core_pass == True` 且 `holdout_pass == False`：
     - 若命令行带了 `--allow-missing-holdout` → `overall = PASS (GENERIC-CONTEXT CORE, C-3B-GENCTX v1)`（退出码 0）；
     - 若未带 `--allow-missing-holdout` → `overall = NOT-OBSERVED (holdout not run)`（退出码 2；说明：只要留出尚未通过 `holdout_pass == False` 且核心已过、又无留出永久失败，无论留出目录不存在、为空还是留出仅 `SESSION-NOT-OBSERVED` 未命中，未加 `--allow-missing-holdout` 时统一输出 `NOT-OBSERVED (holdout not run)` 并在正文明细中披露留出已跑但未达标的具体原因）。
   - **第四优先（兜底）**：无永久失败且 `generic_core_pass == False` → `overall = NOT-OBSERVED (incomplete runs)`（退出码 2），并打印第 4 步规定的缺失明细。

   **收官效力声明**：**`PASS (GENERIC-CONTEXT CORE, C-3B-GENCTX v1)` 只是核心机制阶段性通过（仅用于 §6.3 会话 4 的前置门槛核对），不等于 `C-3B-GENCTX v1` 契约正式签收；契约正式签收只认 `PASS (GENERIC-CONTEXT v1, C-3B-GENCTX v1)`**（与 §7 第 5 条收官纪律呼应）。

### 5.4 脚本源码自检与 `--self-test` 元测试

- **非硬编码源码元测试断言**：在 `--self-test` 中包含一条独立的元测试断言（并入 §7 第 3 条 ⑤ 或作为 ①–⑫ 之外必跑的常驻断言项，计入总通过断言集），读取 `tools/native_query_v250_verdict.py` 自身源码文本（UTF-8 读取后转 lowercase）进行检查：
  - 断言源码中**不出现**任何预期动作 `.hkx` 文件名常量字符串，至少明确断言不含 `1hm_unequip`（连写形式），并断言不含测试夹具用到的剑/法杖/弩/弓具体预期动画文件名完整字面量（例如 `"1hm_unequip.hkx"` 以及夹具为法杖/弩/弓生成的具体 `.hkx` 文件名 lowercase 文本）；
  - 自测夹具里构造的 `.hkx` 名字通过运行时字符串拼接（例如 `"1hm_" + "unequip" + ".hkx"`）或从外部 fixture 参数拼入，使脚本源码本身不出现完整字面量；
  - **唯一豁免**：待机叶名黑名单 `IDLE_LEAF_EXACT` 中的 **5 个待机叶名常量**（按 §3 第 2 条原样引用：`"mt_idle.hkx"`、`"1hm_idle.hkx"`、`"mlh_idle.hkx"`、`"2hm_idle.hkx"`、`"idle.hkx"`）允许出现在源码中，元测试对这 5 个精确字符串显式豁免（先从源码文本中移除这 5 个字面量再跑上述禁止子串检查）。
- 除 `IDLE_LEAF_EXACT` 这 5 个常量外，判据逻辑不得依赖任何具体动作 `.hkx` 文件名判断 PASS/FAIL（`node_name_match` 仅报告字段可用 `WB.main_name` 动态比较，不算硬编码常量；`is_transition_candidate` 使用的 `mt_idle`/`scar_` 前缀排除仅用于 §3 W1 参照段内循环/前置候选过滤，`ALL_IDLE_BASES` 必须从日志动态收集且源码不得出现 `StaffRight_Idle`/`CrossBow_IdleHeld` 等待机 base 名常量，与 §3 第 2 条保持一致，不作为预测命中值）。

## 6. INI 档位、归档闭环与上机操作步骤

### 6.1 INI 公共项与两档参数

公共 INI 项以仓库现有 v249 实跑归档 `docs/diagnostics/native-query-v249-20261227/run0-n0.ini` 与 `run1.ini`（以及 `dist/native-query-v249-20261227/CharacterPanel-n0.ini` / `CharacterPanel-signoff.ini`）核对：上述 v249 两份归档 INI 的非注释键经比对**仅相差** `NativeQueryPredictionProbe` 与 `NativeQueryPredictionTrials` 两项，与 v249 判读脚本 `COMMON_INI` 完全一致。本轮 v250 以 v249 实验档为基础新增 `NativeQueryGenericContextProbe`（`[Experiment]` 下新增布尔 INI，默认 `false`）。

**`COMMON_INI_V250` 公共 INI 项清单（§5.2(a) 逐键强制核对，全部位于指定 section 下，不得放错 section）**：

| Section | 键 | 必须相等的值 | 说明 |
|---|---|---|---|
| `Experiment` | `NativeQueryWorldRefProbe` | `true` | W1 世界参照探针（§3 第 1 条） |
| `Experiment` | `IndependentGraph` | `off` | 独立图保持关闭，不干扰本轮语境 |
| `Experiment` | `PanelClipProjection` | `true` | 保持 v249 原值（面板自身投影开启，同时提供 P-3 `after-cleanup` source-control 检查行） |
| `Experiment` | `PanelClipProjectionEquipped` | `weapon-type` | 保持 v249 实验档原值不变 |
| `Experiment` | `PanelClipProjectionShell` | `separate` | 保持 v249 原值不变 |
| `Experiment` | `PanelClipProjectionModeGate` | `looping` | 保持 v249 原值不变 |
| `Experiment` | `DisplayPose` | `false` | 保持 v249 原值（不驱动 DisplayPose/DisplayStep） |
| `Experiment` | `DisplayStep` | `false` | 保持 v249 原值 |
| `Experiment` | `DisplayShadow` | `false` | 保持 v249 原值 |
| `Experiment` | `NativeQueryProbe` | `true` | 原生查询探针总开关（面板投影 `log_context` 与门控路径依赖；`phase=gate` 另需 `NativeQueryPredictionProbe=true`） |
| `Experiment` | `NativeQueryResourceProbe` | `false` | 保持 v249 原值关闭 |
| `Experiment` | `NativeQueryMatrixProbe` | `false` | 保持 v249 原值关闭 |
| `Experiment` | `NativeQueryPredictionGateProbe` | `true` | prediction gate 探测所必需；仅当 `NativeQueryPredictionProbe=true` 时才输出 gate 日志/`phase=gate` |
| `Experiment` | `SourceTimeline` | `off` | 保持 v249 原值 |
| `Experiment` | `ClipActivateWatch` | `false` | 保持 v249 原值 |
| `Experiment` | `WorldEquipProbe` | `false` | 保持 v249 原值 |
| `Experiment` | `CandidateDomainSync` | `false` | 保持 v249 实验档原值关闭 |
| `Experiment` | `CandidateDomainDispatch` | `false` | 保持 v249 实验档原值关闭 |
| `Experiment` | `G6Ledger` | `false` | 保持 v249 实验档原值关闭 |
| `Experiment` | `SamplingLiveness` | `off` | 保持 v249 实验档原值 |
| `Experiment` | `ObservationSnapshot` | `false` | 保持 v249 实验档原值 |
| `Diagnostics` | `DetailedAnimationTrace` | `true` | 日志详细诊断输出（v249 `COMMON_INI` 已核对项） |

- **核对口径说明**：上表 `COMMON_INI_V250` 是 v249 `COMMON_INI`（10 项 `Experiment` 键 + `DetailedAnimationTrace=true`）的超集，并额外把 v249 `run0-n0.ini`/`run1.ini` 中已逐字节相同的实验键（`PanelClipProjectionEquipped`、`DisplayPose`、`DisplayStep`、`DisplayShadow`、`NativeQueryResourceProbe`、`NativeQueryMatrixProbe`、`CandidateDomainSync`、`CandidateDomainDispatch`、`G6Ledger`、`SamplingLiveness`、`ObservationSnapshot`）显式钉死，避免换档时误改既有实验项。布尔值比较忽略大小写（`true`/`false` 或 `1`/`0` 归一化为布尔），非布尔字符串（如 `IndependentGraph=off`、`PanelClipProjectionShell=separate`）忽略大小写精确比较。
- **新增键要求**：`NativeQueryGenericContextProbe` 为 v250 新增布尔 INI（默认 `false`），INI 中**必须显式写出该键**（写在 `[Experiment]` 下），缺失或不在 `[Experiment]` 下判 `INVALID-CONFIG`（§5.2(a)、§7 第 3 条 ⑩）。
- **两档差异表（除这 3 个键外，其余 INI 键——包括所有未列在上表的 INI 键——在档 N0 与档 GENCTX 之间必须保持与 v249 对应档完全相同的值；为消除任何自由解释空间，契约规定两档模板之间也仅允许下表 3 个键不同）**：

  | 参数（均在 `[Experiment]` 下） | 档 N0（会话 0） | 档 GENCTX（会话 1–4，含留出） |
  |---|---|---|
  | `NativeQueryPredictionProbe` | `false` | `true` |
  | `NativeQueryPredictionTrials` | `1` | `3` |
  | `NativeQueryGenericContextProbe` | `false` | `true` |

  注：用户按 §6.3 把实跑 INI 归档后，§5.2(a) 对实跑 INI 强制的硬核对项是 `COMMON_INI_V250` 全表 + 上表 3 个模式键（再加 `NativeQueryGenericContextProbe` 必须存在）；「两档之间其余键完全一致」是制作 `CharacterPanel-n0.ini` 与 `CharacterPanel-genctx.ini` 模板时的构建约束（`switch-ini.ps1` 与 `archive-and-switch.py` 在切档前后校验两份模板 diff 仅限上表 3 键）。
- **N0 双保险说明**：N0 档显式要求 `NativeQueryGenericContextProbe=false`——即便 `NativeQueryPredictionProbe=false` 已使预测关闭（且 §2.1 快照采样入口也在 `NativeQueryGenericContextProbe=false` 时第一行返回），INI 核对与日志 `EXPERIMENT setting NativeQueryGenericContextProbe=false` 仍双重检查该键为 `false`。`NativeQueryPredictionProbe=false` 同时抑制 `phase=gate` 输出，但 §5.2(b) 对 N0 日志中 `ANIMATION NATIVE PREDICTION`（含 `phase=gate`）的 0 行禁令仍独立强制核对。

### 6.2 防覆盖归档与判读闭环（每次游戏会话结束后必须严格执行）

- **日志源位置**：游戏每次启动覆盖 `C:\Users\AmazingBuff\Documents\My Games\Skyrim Special Edition\SKSE\CharacterPanel.log`；**实跑当前 INI** 位于安装位 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\CharacterPanel.ini`（归档时从该安装位复制，绝不从源模板复制）。
- **正式/N0 归档目录**：`docs/diagnostics/native-query-v250-<YYYYMMDD>/`（日期 `<YYYYMMDD>` 取实际归档当天）。文件命名：
  - 会话 0：`run0-n0.log` + `run0-n0.ini`；
  - 会话 1/2/3：`run1.log`/`run1.ini`、`run2.log`/`run2.ini`、`run3.log`/`run3.ini`；
  - 补跑正式会话：递增 `run4.log`/`run4.ini`、`run5.log`/`run5.ini`……（若首次跳过 run4 也可直接 `run5.log`，判读脚本按 `run*.log` 扫描不看编号连续性），**任何情况下绝不覆盖已有 `run*` 文件**（目标文件名已存在时归档脚本必须报错或自动取下一个未占用的递增编号，禁止 `-Force` 覆盖）。
- **作废尝试隔离**：因契约缺陷作废的旧日志/INI/判读报告保留原始字节并移入 `<archive-dir>/attempt1/`（附 `attempt1/README.md` 说明作废原因与移动前后 SHA-256），不覆盖、不删除、不参与修订后计分。`--archive-dir` 只扫描顶层 `run*.log` 与 `holdout/run*.log`，不递归 `attempt1/`；修订后新基线必须按上述命名放在归档目录顶层。
- **留出归档目录**：`docs/diagnostics/native-query-v250-<YYYYMMDD>/holdout/`。
  - 判读脚本扫顶层 `run*.log` 时已排除文件名含 `holdout` 的文件，且顶层本来就不放留出文件（双保险）。
  - 留出文件命名：`holdout/run-holdout.log` + `holdout/run-holdout.ini`；若留出判 `SESSION-NOT-OBSERVED`（无永久 FAIL）需补跑，新文件命名 `holdout/run-holdout-2.log` + `holdout/run-holdout-2.ini`，再补 `run-holdout-3.log`/`.ini`……**绝不覆盖旧留出文件**，以便判读脚本自动扫全目录贯彻「任一留出 FAIL 永久失败、补跑不翻案」原则。
  - **文件名防呆规则**：若误把文件名含 `holdout` 字样的日志放在顶层，判读脚本会按规则排除它。因此契约要求归档辅助脚本（`archive-and-switch.py`）对正式/N0 文件名强制只允许 `run<数字>.log` / `run<数字>.ini` 或 `run0-n0.log` / `run0-n0.ini`（均不含 `holdout`）；留出只能写进 `holdout/` 子目录，且文件名必须以 `run` 开头、严格匹配 `run-holdout(-<数字>)?\.(log|ini)`（如 `run-holdout.log`、`run-holdout-2.log`），保证 `holdout/` 子目录扫描 `run*.log` 时全部命中、无遗漏、无越界。
- **强制时序闭环（每次游戏会话后必须逐条执行）**：
  1. 先确认 `SkyrimSE.exe` 进程已完全退出（任务管理器，或 PowerShell 执行 `Get-Process SkyrimSE -ErrorAction SilentlyContinue` 无输出/返回空），再复制 `CharacterPanel.log` 与**当前游戏实际使用的 INI**（从 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\CharacterPanel.ini` 复制）到对应归档路径；
  2. 立即对**刚归档的这一份**跑单会话判读：`python tools/native_query_v250_verdict.py --session <归档log> --ini <归档ini> --skse-dir "<标准SKSE目录>" --json <归档json>`（不要传 `--expect-mode` 让工具自动按 INI 推导，或显式传入并核对与 INI 一致）；
  3. **若该单会话返回 `FAIL`（退出码 1）**：**立即停止后续上机测试，绝不切换下一档 INI、绝不启动下一次游戏**；保留现场（归档日志、INI、`.json` 原样保留，绝不删除或改名重跑），把失败码、子码、行号与日志报告给用户/助手分析；
  4. 若单会话为 `PASS`（退出码 0，`N0-PASS`/`SESSION-PASS`）或 `NOT-OBSERVED`（退出码 2，`N0-NOT-OBSERVED`/`SESSION-NOT-OBSERVED`）或 `INVALID-CONFIG`（退出码 3）但 `global_safety_ok=True`：在按契约流程需要进入下一档时（`NOT-OBSERVED` 是否补测当前档由测试者根据缺失统计决定，补测仍用当前档新文件名；只有确认当前档收工并进入下一阶段时才切档），才运行 `switch-ini.ps1` 切换安装位 INI 到下一档并核对 INI SHA-256（切换前再次确认 `SkyrimSE.exe` 未运行）；
  5. 由助手/归档脚本明确回复用户「**日志已归档，INI 已就绪，可以启动下一次游戏**」之后，用户才能再次启动游戏。严禁用户在游戏未退出时覆盖 INI 或连续开两次游戏。
- **工具约定（§7 第 4 条实现时交付，此处写契约硬性要求）**：归档目录 `dist/native-query-v250-<YYYYMMDD>/`（安装/切档工具目录）与项目归档目录中同步放置：
  - `switch-ini.ps1`：参数 `-Mode n0` 或 `-Mode genctx`（`[ValidateSet('n0','genctx')]`），第一行先检查 `Get-Process SkyrimSE -ErrorAction SilentlyContinue`，若有进程立即 `throw` 退出（退出码非 0）；内部把对应档位 INI（`CharacterPanel-n0.ini` 或 `CharacterPanel-genctx.ini`）复制到安装位 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\CharacterPanel.ini`，并用 `[System.Security.Cryptography.SHA256]::Create()` 计算并打印切换前目标文件与切换后目标文件（以及源模板）的 SHA-256（**不使用 `Get-FileHash`**，避免 WinPS 5.1 `PSModulePath` 污染导致模块加载失效）；
  - `archive-and-switch.py`：参数接收 `-ArchiveDir`（或 `--archive-dir`）、可选 `--next-mode {n0,genctx}`（或 `-NextMode`）与 `--skse-dir`；流程严格为：检查 `SkyrimSE.exe` 未运行 → 复制当前 `CharacterPanel.log` 与安装位当前 INI 到**不重复的新文件名**（按当前模式与已有最大编号自动递增） → 调用 `tools/native_query_v250_verdict.py --session ... --ini ...` 跑单会话判读 → **仅当单会话判为非 `FAIL`（即 `PASS`、`NOT-OBSERVED`，或 `global_safety_ok=True` 的 `INVALID-CONFIG`）且显式指定了 `NextMode` 时**，才调用 `switch-ini.ps1 -Mode <NextMode>` 切档；单会话 `FAIL` 或 `global_safety_ok=False` 时绝不调用 `switch-ini.ps1` 并返回退出码 1。

### 6.3 用户上机操作步骤（共 5 次冷启动，每次全新启动游戏）

本契约共 **5 次冷启动**：会话 0（N0 档）+ 会话 1、2、3（GENCTX 档三次独立冷启动）+ 会话 4（GENCTX 档留出验证）。每次冷启动均指：确认 `SkyrimSE.exe` 已完全退出 →（按需切档并核对 INI SHA-256）→ 全新启动游戏 → 进同一个测试存档 → 做完当次规定动作 → **正常退出游戏到桌面** → 通知助手归档与判读。

#### 背包与状态准备（第 0 次之前一次性备好，全程通用）

- 背包内提前备好 **4 把右手武器**（放入背包但先不乱换装，换装统一按下面各会话步骤在关包状态用快捷收藏夹/数字键进行）：
  1. **单手剑一把**（普通单手剑 One-Handed Sword 即可）；
  2. **单手法杖一把**（装备后只占右手、单手使用、左手仍能拿法术的 Staff；**不是**占双手的两手杖 Two-Handed Staff。拿到后先在关包状态试装备一次确认左手仍持有固定法术、右手武器可单独拔出收鞘，验完再按步骤换装）；
  3. **弩一把**（Crossbow，Skyrim 双手武器：装备时左右手槽均为同一弩 FormID，左手法术被替换；卸下后双手为空）；
  4. **普通弓一把**（Bow，非弩；**第 0–3 次测试全程绝对不要装备或拔出普通弓**，弓只在第 4 次留出测试使用，见 §4.1 冻结纪律）。
- 备好一个**固定的左手法术**（例如最初始的火焰术 Flames，把它放在左手）：**每次新冷启动进入 Block A 前，左手必须持有与之前相同的这一个固定法术**（重跑/补跑也必须先恢复/装备同一法术），不要换法术、不要换左手武器/盾。EQ-A/EQ-B（单手类）期间左手必须一直保持该固定法术；EQ-C/EQ-HOLD（双手弩/弓）装备时左手法术自动离开属预期，卸下后双手 `(0,0)`，在 C/HOLD 期间无需额外恢复左手法术（直至下一次需要从 Block A 重跑）。
- 全程保持：**第三人称视角、站立、非潜行**；不换 OAR 配置、不按 F7（F7 重捕获会改变实验上下文）。
- **InventoryMenu 强制纪律**：只有 `InventoryMenu` 打开期间发生装备变化才会产生预测窗口。会话 1–4 的所有 Block A/B/C/HOLD 每个 Block **只允许在步骤③④两次打开 `InventoryMenu`**，且每次只对该 Block 的当前右手武器执行一次 Unequip。动作前的装备（步骤①）、Block 间换装、以及步骤④之前的重新装备**必须用关包状态下的快捷收藏夹/数字键快捷键**完成并拔出持出，**绝不能在 `InventoryMenu` 中重装/换装**；否则会在同一 W1 批次下产生额外的 equip 预测窗口（`pre-hands` 与计划 unequip 窗口不同），触发 `W1-CONTEXT-MIXUP`。会话 0 不安排开包卸武器，换武器优先用关包收藏夹/数字键。
- **换装后稳态刷新**：任何换装（包括步骤①、步骤④的关包快捷键重新装备以及下一 Block 的装备）后都必须关包站稳满 3 秒，确保至少有一个非暂停帧刷新 `last_steady` 快照，再开始后续动作。
- **标准时间动作定义（下文所有秒数严格按此执行）**：
  - 「**关包站稳满 N 秒**」（N=2 或 3）：关闭所有菜单后角色原地不动站立满 N 秒（可默数 1001…到 N000），且右手武器处于**已拔出持出（readied / drawn）**状态（不是收在鞘里的状态）；
  - 「**收鞘原地等待 4 秒**」：按收鞘键后等收鞘动画完整做完并原地保持满 **4 秒**（不要一收鞘立刻拔刀）；
  - 「**拔出武器站稳 2 秒**」：按拔刀/持出键，等拔出动作完成后原地保持满 **2 秒**；
  - 「**开包卸武器标准动作**」：在关包站稳达标后打开**物品栏（InventoryMenu/Tab）** → 在物品栏中找到当前右手武器点选**卸下（Unequip）**（只点这一件当前武器，不点其它物品，绝不点左手法术/左手物品）→ 按本类确认槽位结果（EQ-A/EQ-B：右手变空、左手法术不变；EQ-C/EQ-HOLD：双手均空 `(0,0)`，左手法术离开属预期）→ **保持背包开启 3–4 秒**（本契约指定的保持时长：既让暂停沿快照充分稳定，又保证背包关闭前只产生一笔有效动作意图）→ 关闭背包 → **关包后原地等 2 秒**（此时当前武器已卸下：A/B 右手空且左手固定法术仍在，C/HOLD 双手均空；不要手动做任何其它攻击/施法/跳跃动作）再做下一步。
- **「同一开包只取首笔动作窗口」说明**：通用缓存与 `pause_epoch` 原子去重机制（§2.3 第 3 条）保证**一次开包只记录第一笔动作前快照对应的预测窗口**；如果玩家在同一次开包内又换了第二件装备，后续请求会被机制自动跳过（日志表现为 `phase=subsequent-in-pause` 的 `GENERIC CONTEXT NOTE` 加 `subsequent-in-pause` 的 `gate-only` 组），**不会判失败**（§5.2(d) 第 2 条与 §7 第 3 条 ⑪(d)）。但这绝不构成在 `InventoryMenu` 重装/换装的许可：每个 Block 只按步骤③④做两笔“卸下当前武器”，所有重装/换装必须关包用收藏夹/数字键，避免额外 equip 预测窗口与 `W1-CONTEXT-MIXUP`。

#### 会话 0（第 1 次冷启动，N0 档，测三类 W1 参照 + 建立 N0 段）

REVISION-4 已批准直接复用当前顶层已判 `N0-PASS` 的 `run0-n0.*` 作为修订后基线 N0 参照，无需重跑会话 0；后续 GENCTX 会话可改用新的干净构建，见 [`REVISION-4.md`](REVISION-4.md)。

1. **启动前确认**：确认 `SkyrimSE.exe` 已退出，INI 已切为**档 N0**（`NativeQueryPredictionProbe=false, NativeQueryPredictionTrials=1, NativeQueryGenericContextProbe=false`，SHA-256 与档 N0 模板一致），收到助手「日志已归档，INI 已就绪，可以启动下一次游戏」或首次部署就绪通知后启动游戏。
2. 进存档后切**第三人称视角**、确认**非潜行**、左手为固定法术（火焰术）。**会话 0 全程不装备普通弓**。
3. 依次对 **`EQ-A`（单手剑） → `EQ-B`（单手法杖） → `EQ-C`（弩）** 三个等价类各做 **2 次关包收鞘循环**（顺序固定 A→B→C）：
   - 进入该类循环前：在关包状态下用**快捷收藏夹/数字键**装备本类右手武器并**拔出持出**；EQ-A/EQ-B 确认左手仍是固定法术（B 若左手法术被顶掉，先确认法杖是单手法杖而非双手杖），EQ-C 装备双手弩后左右槽均为 `(X,X)`、左手法术离开属预期 → **关包站稳满 3 秒**；
   - **第 1 次收鞘**：按收鞘键收鞘 → 原地等 **4 秒**；
   - **拔出**：拔出武器站稳 **2 秒**；
   - **第 2 次收鞘**：再按收鞘键收鞘 → 原地等 **4 秒**；
   - **收尾**：拔出武器站稳 **2 秒**；
   - 准备换下一把武器时：关包状态用**快捷收藏夹/数字键**换到下一把指定武器并**拔出持出**后，**关包站稳满 3 秒**再开始下一把的上述循环。
4. **会话 0 不需要也不安排开包卸武器**：如需换武器，优先用关包快捷收藏夹/数字键完成；`n0` 下 `NativeQueryPredictionProbe=false`，不得产生任何 `ANIMATION NATIVE PREDICTION`（含 `phase=gate`），且仍按 §5.2(b) P-2 硬性核对 0 行。
5. 全部 A→B→C 循环做完后，**正常退出游戏到桌面**（不要直接杀进程），向助手回复「**第 0 次测完**」。助手按 §6.2 归档为 `run0-n0.log` + `run0-n0.ini`。
6. **判读目标**：单会话 `N0-PASS`（L1/W1 全过，且 `>= 3` 个有效 W1 批次且有效批次覆盖 `>= 3` 个不同 `main_base`），其 `B_N0_refs` 进入跨会话 `N0_SegKeys` 合并。若为 `N0-NOT-OBSERVED`（退出码 2）且无 `FAIL`，可在助手用 `switch-ini.ps1 -Mode n0` 核对后按新文件名补跑一次 N0 会话；若为 `FAIL` 立即按异常停止规则处理。

#### 会话 1 / 会话 2 / 会话 3（第 2、3、4 次冷启动，GENCTX 档，每次做完整的 A→B→C 三个 Block）

每次会话 1、2、3 执行**完全相同**的以下步骤（假设上一会话已通过或允许进入下一档，且助手已明确通知「日志已归档，INI 已就绪，可以启动下一次游戏」）：

1. **启动前确认**：确认 INI 已切为**档 GENCTX**（`NativeQueryPredictionProbe=true, NativeQueryPredictionTrials=3, NativeQueryGenericContextProbe=true`，SHA-256 与档 GENCTX 模板一致）。每次新冷启动进入 Block A 前，左手必须持有/重新装备同一个固定法术（火焰术）；进存档后确认第三人称、非潜行，**绝不装备或拔出普通弓**。到 Block C 时左手法术被双手弩替换是预期，卸弩后双手为空，无需恢复左手法术。
2. 严格按 **Block A（单手剑，`EQ-A`） → Block B（单手法杖，`EQ-B`） → Block C（弩，`EQ-C`）** 顺序执行；**每个 Block 内部严格按以下 4 步顺序执行**；每个 Block 只在步骤③④打开 `InventoryMenu` 两次，其余所有换装/重装均用关包快捷收藏夹/数字键：

   | 步骤 | 操作序列与精确时长 | 目的/注意事项 |
   |---|---|---|
   | **① 准备** | 在关包状态用快捷收藏夹/数字键装备本 Block 指定的右手武器并**拔出持出**（若上一 Block 结束右手武器为空，这一步先装备并拔出）；A/B 确认左手固定法术仍在，C 确认双手槽均为 `(X,X)` 且左手法术离开属预期 → **关包站稳满 3 秒** | 换装后满 3 秒确保至少一个非暂停帧刷新稳态快照，建立本类基线 |
   | **② 本类 W1 参照（2 次关包主动收鞘）** | 第 1 次收鞘 → 收鞘原地等 **4 秒** → 拔出武器站稳 **2 秒** → 第 2 次收鞘 → 收鞘原地等 **4 秒**（随后若武器仍在鞘内，进入③前先拔出武器站稳） | 这 2 次收鞘都发生在开包卸武器**之前**，形成本 Block 的 W1 批次 `WB_k`（`len(WB_k.segments) >= 2`），供窗口归属规则 `WB_ref(P_j)` 绑定本类参照 |
   | **③ 第 1 次开包卸武器** | 先统一执行：**拔出武器并关包站稳满 2 秒**（若②结束处于收鞘状态，先拔刀再保持，使总站稳时间不少于 2 秒且最后连续 2 秒静止持出）→ **第 1 次打开 InventoryMenu** 按「开包卸武器标准动作」卸下当前武器（A/B 确认右手变空、左手法术不变；C 确认双手均空 `(0,0)`）→ 保持背包开启 **3–4 秒** → 关包 → 关包后原地等 **2 秒** | 产生本类第 1 个预测窗口 `P_j`（`WB_ref` 绑定步骤②的 `WB_k`）；关包后当前武器已卸下（A/B 右空左法术在，C 双手空），不做任何手动攻击/施法 |
   | **④ 第 2 次开包卸武器** | 在关包状态下用**快捷收藏夹/数字键**重新装备回本 Block 的这把右手武器并**拔出持出**（**绝不能在 InventoryMenu 重装**）→ **关包站稳满 3 秒**（必须满 3 秒，保证至少一个非暂停帧刷新稳态快照）→ **第 2 次打开 InventoryMenu** 卸下当前武器（按 A/B 或 C 的条件确认）→ 保持背包开启 **3–4 秒** → 关包 → 关包后原地等 **2 秒** | 产生本类第 2 个预测窗口，仍归属同一 `WB_k`；A/B 两窗 `pre-hands=(W,spell)` 且左槽为同一法术 FormID，C 两窗 `pre-hands=(X,X)`，均不触发 `W1-CONTEXT-MIXUP` |

3. **收尾与通知**：Block C 步骤④的「关包后原地等 2 秒」完成后，**正常退出游戏到桌面**，向助手回复「**第 X 次测完**」（X=1/2/3）。助手归档为 `run1.log`/`run1.ini`（或会话 2/3 对应 `run2`/`run3`）并立即跑单会话判读。每个 Block 的 `InventoryMenu` 打开次数必须恰为 2（步骤③④）；步骤①、④的重装及 Block 间换装全部用关包快捷收藏夹/数字键。
4. **预期窗口数与单会话达标口径**：每个会话理论上有 3 个 Block × 每 Block 2 次开包卸装 = **6 个含 `call` 的预测窗口**（每类 2 个，`WB_ref` 分别绑定本 Block 步骤②刚做的 W1 批次）；只有每类有效窗口 `>= 2` 才会把该类的 `seg_key`（即 `WB.seg_key` 三元组）计入 `Keys(session)`，最终单会话需 `len(Keys(session)) >= 3`（因只有 A/B/C 三类参照，`len(Keys) >= 3` 即三类都各有 `>= 2` 个有效窗口）才判 `SESSION-PASS`。若单会话判 `SESSION-NOT-OBSERVED`（无 `FAIL`），按 §6.2 闭环用递增新文件名（`run4.log`/`run4.ini`、`run5.log`…）补跑对应未完成类或整套 A→B→C（补跑也建议完整跑 A→B→C 保持 W1 批次清晰）。
5. **独立冷启动纪律**：三次（会话 1、2、3）之间是**三次独立冷启动**，不得在同一次游戏进程里靠读档（F9 或菜单 Load）代替冷启动（`kPreLoadGame` 虽会清缓存与 `s_last_predicted_epoch`，但本契约要求不同 `SESSION-PASS` 文件来自不同进程时间区间且累计按文件去重）。若要补跑，也必须正常退出游戏到桌面、确认 `SkyrimSE.exe` 消失后重新启动游戏，归档为 `run4.log`/`run4.ini` 等新文件名（旧文件绝不删除或覆盖，见 §5.3 永久失败原则）。

#### 会话 4（第 5 次冷启动，留出验证：A→B→C→HOLD 四 Block）

1. **前置硬门槛（不满足严禁进入会话 4）**：只有当会话 0–3 的归档经跨会话判读确认 **`generic_core_pass == true`**（可先用 `python tools/native_query_v250_verdict.py --archive-dir <归档目录> --allow-missing-holdout --skse-dir "<标准SKSE目录>"` 跑出 `PASS (GENERIC-CONTEXT CORE, C-3B-GENCTX v1)`、退出码 0 来确认核心达成）且**没有任何永久 `FAIL`** 后，才允许开始会话 4，并按步骤 5 在 A→B→C 之后于 Block HOLD 首次装备普通弓。在此之前的会话 0–3 中若违反纪律查看或测试了普通弓，必须如实告知助手并按 §7 第 4 条冻结流程处理（留出失效需重新预注册修订，不得隐瞒当作盲测）。
2. **冻结锁定纪律**：从进入会话 4 之前最后一次 `generic_core_pass` 确认起，用于产生上述核心 PASS 的实现代码（DLL 版本与源码 commit）与判据脚本 `tools/native_query_v250_verdict.py` 均不得再做任何改动。**若必须改 C++ 代码或判据脚本**（无论改动大小），则此前已跑出的留出与核心结果组合不得直接签收：必须重新走用户审批、重新构建干净身份版本并重跑会话 0–3 验证核心，再重跑留出（契约里明确写明这一点，防止根据留出结果调参作弊）。会话 4 判读必须使用与核心判读**同一个** `tools/native_query_v250_verdict.py`（归档时记录脚本 SHA-256）。
3. **INI 与启动**：INI 保持**档 GENCTX**（`NativeQueryPredictionProbe=true, NativeQueryPredictionTrials=3, NativeQueryGenericContextProbe=true`），确认 `SkyrimSE.exe` 已退出并收到助手「日志已归档，INI 已就绪，可以启动下一次游戏」后重新冷启动游戏。
4. 进存档后确认第三人称、非潜行、左手是新冷启动进入 Block A 前与前面 4 次**完全相同的同一个固定法术**（火焰术，FormID 不得换）。按 A→B→C→HOLD 执行到 C/HOLD 时，左手法术被双手武器占用/离开属预期，不要求在 C/HOLD 间恢复左手法术。
5. **四 Block 完整流程（与 §6.3 会话 1–3 的 Block 完全同构）**：严格按 **Block A（单手剑，`EQ-A`） → Block B（单手法杖，`EQ-B`） → Block C（弩，`EQ-C`） → Block HOLD（普通弓，`EQ-HOLD`）** 顺序执行；前 3 个 Block 分别使用单手剑、单手法杖、双手弩，**Block HOLD** 使用右手**普通弓（Bow，非弩，双手）**（直到 Block HOLD 才首次装备/拔出普通弓；其「收鞘/拔出持出/卸武器」按普通弓的收弓/拔出持弓（普通持弓待发/持弓就绪，不蓄力瞄准）/卸弓执行）。**每个 Block 均独立完整执行以下 ①–④ 四步**（时间/等待要求与会话 1–3 的 Block 定义完全一致；每块完成第 ④ 步的「关包后原地等 2 秒」后才进入下一 Block）；**每个 Block 只在步骤③④打开 `InventoryMenu` 两次，所有重装/换装必须用关包快捷收藏夹/数字键**：
   - **① 准备**：在关包状态用快捷收藏夹/数字键装备本 Block 指定的右手武器并**拔出持出**；A/B 确认左手仍是固定法术，C/HOLD 确认双手槽均为 `(X,X)`、左手法术离开属预期（Block C 卸弩后双手为 `(0,0)`，随后从空手装备 HOLD 弓即可，无需恢复左手法术）→ **关包站稳满 3 秒**；
   - **② 本类 W1 参照（2 次关包主动收鞘）**：第 1 次收鞘 → 收鞘原地等 **4 秒** → 拔出武器站稳 **2 秒** → 第 2 次收鞘 → 收鞘原地等 **4 秒**（随后若武器仍在鞘内，进入③前先拔出武器站稳）；
   - **③ 第 1 次开包卸武器**：先**拔出武器并关包站稳满 2 秒**（若②结束处于收鞘状态，先拔刀再保持，使总站稳时间不少于 2 秒且最后连续 2 秒静止持出）→ **第 1 次打开 InventoryMenu** 卸下当前武器（A/B 确认右手变空、左手法术不变；C/HOLD 确认双手均空 `(0,0)`）→ 保持背包开启 **3–4 秒** → 关包 → 关包后原地等 **2 秒**（此时当前武器已卸下：A/B 右空左法术在，C/HOLD 双手空；不做任何手动攻击/施法）；
   - **④ 第 2 次开包卸武器**：在关包状态用**快捷收藏夹/数字键**重新装备本 Block 的这把右手武器并**拔出持出**（**绝不能在 InventoryMenu 重装**）→ **关包站稳满 3 秒**（确保至少一个非暂停帧刷新稳态快照）→ **第 2 次打开 InventoryMenu** 卸下当前武器（按 A/B 或 C/HOLD 的条件确认结果）→ 保持背包开启 **3–4 秒** → 关包 → 关包后原地等 **2 秒**。

   **流程目的与预期窗口数**：本会话仍按 GENCTX 档的 `signoff` 规则判单会话；执行完整 A→B→C→HOLD 是为了让该留出会话满足未修改的 §5.2(d) `len(Keys(session)) >= 3` 与 §5.3 要求（A→B→C 补齐正式类键，使留出文件可取得 `SESSION-PASS`；`EQ-HOLD ∉ K3` 仍是唯一留出达标 key 约束）。本会话共 **4 个 Block × 每 Block 2 次开包卸武器 = 8 个含 `call` 的预期预测窗口**（A/B/C/HOLD 各 2 个，`WB_ref` 分别绑定本 Block 步骤②刚做的 W1 批次）；C/HOLD 的预测动作均为对称双手 `(X,X)→(0,0)`，左手法术在装备双手武器时自动离开属预期。
6. **Block HOLD 步骤④结束后（即四个 Block 全部完成）**，**正常退出游戏到桌面**，向助手回复「**第 4 次（留出）测完**」。
7. **归档与判读**：
   - 归档到 `holdout/run-holdout.log` 与 `holdout/run-holdout.ini`（若 `holdout/` 下此前已有留出文件，则递增 `run-holdout-2.log`/`run-holdout-2.ini`、`-3` 等后缀，**绝不覆盖**）。
   - 立即对这份留出跑单会话判读（`--expect-mode` 可省略，由 INI 推导为 `signoff`）：若判 `SESSION-PASS`，再跑完整跨会话判读（不带 `--allow-missing-holdout`）确认输出 `PASS (GENERIC-CONTEXT v1, C-3B-GENCTX v1)`；
   - 若单会话判 `SESSION-NOT-OBSERVED` 且无永久失败（`global_safety_ok=True`），允许用新文件名（`-2`、`-3`）冷启动补跑一次留出（补跑仍需完整跑上述 A→B→C→HOLD 四个 Block 的 ①–④）；
  - **若任一份留出判 `FAIL` → 永久 `HELD-OUT-FAIL`**，立即停止上机测试，保留全部现场文件并报告用户；后续补跑 PASS 也绝不翻案（§5.3 第 5 步、§7 第 3 条 ④）。

#### 异常停止规则（所有 5 次会话通用）

- **立即停手的触发情形**：若游戏中出现以下任一情况：
  - 崩溃到桌面（CTD）、卡死无响应、或角色动作严重异常/卡住（如无限收鞘抽搐、人物模型定住不动）；
  - 会话 0–3 中发现误装备了普通弓或误把普通弓拔出；
  - 在 EQ-A/EQ-B 中发现固定左手法术被更换/误卸（或新冷启动进入 Block A 前未持有指定固定法术）；**EQ-C/EQ-HOLD 装备双手武器时左手法术自动离开属预期，不作为“误换法术”异常**，但卸下后双手若未回到 `(0,0)` 或出现其它法术/左手物品残留应停手报告；
  - 在计划步骤③④之外通过 `InventoryMenu` 发生装备变化（含重装/换装），或任一正式 Block 打开 `InventoryMenu` 超过两次；
  - 误按了 **F7**（重捕获实验上下文）。
- **立即执行的处置动作**：
  1. **立即停止后续所有操作**，不要试图「接着把剩下的步骤做完」；
  2. **正常退出游戏到桌面**（若游戏已崩溃或卡死无响应无法菜单退出，则直接结束进程；退出前若还能打开控制台/菜单不做任何写盘实验改动）；
  3. 保留 `CharacterPanel.log`（位于 `C:\Users\AmazingBuff\Documents\My Games\Skyrim Special Edition\SKSE\CharacterPanel.log`）与安装位当前 `CharacterPanel.ini`，向助手回复「**第 X 次异常退出**」并简述现象（例如「第 2 次异常退出：Block B 第 2 次开包卸法杖时 CTD」或「第 1 次异常退出：Block C 误按了 F7」）以及做到哪一步。
- **归档与判读纪律**：异常退出的日志也按 §6.2 归档（使用**递增新文件名**放入对应目录——正式/N0 放顶层递增 `run<数字>`，留出没到会话 4 绝不测试、若会话 4 异常则放 `holdout/` 下递增文件名——**绝不覆盖已归档的正常样本**），由判读脚本机械决定它是 `FAIL`、`INVALID-CONFIG` 还是 `NOT-OBSERVED`：
  - 若触发安全异常（`[E]`、`exception`、`circuit-open`、`after-cleanup` 非 `stable`、时段内 `.crash`）、私有壳失败（`private-*`/`sync-bindings-failed*`）或 `WINDOW-MISMATCH` 等，严格按 §5.2/§5.3 永久失败规则处理；
  - **绝不偷偷删掉失败日志或改时间戳后重跑**（`DUPLICATE-SESSION-LOG` 与归档脚本会核查 SHA-256 与时间区间）。

## 7. 离线验证、构建部署与收官纪律

REVISION-4 允许纯内部、语义等价性能优化，并批准 N0 `run0` 复用；优化构建完成后暂不部署，须等待用户明确指示，且不得覆盖当前由 sibling worktree `MT_Idle` 占用/构建的安装位（见 [`REVISION-4.md`](REVISION-4.md)）。

1. **非硬编码静态审查（提交前必做 grep/人工审查并写入验证记录）**：
   - 审查范围：通用语境执行路径的全部新增/修改代码，包括新模块 `pre_action_snapshot`（`.h`/`.cpp`）、通用注入与回放代码（`native_query_probe.cpp` 中的 `apply_generic_snapshot_context`、`probe_prediction_call` 通用分支、`infer_intent_dobj`、`admit_pre_action_snapshot`、`try_consume_pause_epoch` 等）、策略头 `pre_action_context_policy.h`、`src/character/scene_graph.cpp` 与 `src/main.cpp` 中的接入行。
   - **禁止项（逐条 grep 并人工核对上下文，命中即违反 §1.2 红线，必须返工，不得上机）**：
     - 不得出现**以状态名决定写入目标**的逻辑（如 `"Default_Behavior"`、`"Weap_Readied_Lean_Blend"`、`"MT_LeftHandOverride"` 等状态机名/状态名/子生成器名字符串字面量用于查找节点、选片或决定写哪个状态）；
     - 不得出现**按变量名决定注入值**的逻辑（如用 `"iRightHandType"`、`"currentDefaultState"`、`"iLeftHandType"`、`"iMagicEquipped"` 等名字决定写哪个值、写 `1` 还是写 `0`）。**明确豁免两类**（契约认可的唯一变量名出现位置）：(i) **仅采集侧 `steady` 稳态过滤**通过 `stringData->variableNames` 查找 `IsEquipping`/`IsUnequipping` 下标并读取源 words 值判断是否处于换装过渡（§2.1 `steady` 判定），以及 §2.2 第 1 条激活期 `window.inputs` 既有的固定 10 个索引槽输入保护（该列表按既有 v249 下标结构工作，不按武器类型分支）；(ii) **只读诊断标签/注释/日志输出**（如 `sm-map` 的 `name='{}'` 把运行时 `name` 原样打印）允许出现或携带变量名，但不参与注入决策；
     - 不得有针对 `Unequip`、`WeapEquip` 等具体事件的硬编码分支（不得写 `if (event_name == "Unequip")` 或 `want_unequip` 之类分支在通用路径生效；`a_pre == nullptr` 的 legacy v249 路径原样保留不受此限）；
     - 不得调用 `hand_type` / `graph_hand_type_of_form` 之类手型分类函数来推导注入值或决定查询事件（`pre-hands` FormID 仅作日志输出与审计对比，不作分类；唯一允许的 FormID 结构比较是「是否为 `0`」与「两个 FormID 是否相等」，§1.2 第 1 条）；
     - 决定查询事件时**绝不读取 `context.panel_event`**：只能用 `infer_intent_dobj(pre_forms, cur_forms)` 从快照右手/左手 FormID 与当前右手/左手 FormID 的变化推导 `67`（`DefaultObject_ActionDraw`）/`68`（`DefaultObject_ActionSheath`）意图并调 `resolve_event` 解析事件字符串与 ID（§2.3 第 2 条）；
     - 不得调用 `standing_transition_clip` 或任何面板私有图投影选片函数（严禁偷用 P 的选片结果，§1.2 第 3 条）。
   - **允许的通用 SM 遍历依赖**：通用 SM 遍历与配对回放只依赖运行时结构字段与偏移——`nodeTemplate`、`currentStateID`、`isActive`、`activeTransitions`、`states`、`memberOffset`、`bindingMode`（及 §2.1/§2.2 已列明的 `vtable`、`nodeClone`、`variableBindingSet`/`bindings`、`variableInfos`/`m_type` 等结构元数据）。不写死任何 SM 名字或行为 `stateID` 业务数值（注意区分：结构布局常量 `+0x80`（`currentStateID`）、`+0x102`（`currentStateIndexAndEntered`）、`+0x68`（`StateInfo` 内 `stateID` 偏移）、`+0x81`（`currentStateID` 的 1-based `memberOffset` = `0x80 + 1`）属于 CommonLibSSE/Havok 结构体布局，不算行为硬编码；而像把 `currentStateID` 写死成 `12` 或 `1` 属于行为硬编码，严禁出现）。
   - 静态审查产出：把每条 grep 命令、匹配行号与人工判定结论整理写入归档目录的 `static-audit.md`（或构建验证记录章节），随收官 commit 一起提交。

2. **单元测试与编译验证**：
   - 新增 header-only 纯逻辑策略头 `src/animation/behavior_graph/pre_action_context_policy.h` 与独立单测 `tests/pre_action_context_policy_test.cpp`（不依赖游戏运行时、不依赖 Skyrim 进程，纯数据结构输入断言，用与 `tests/native_query_policy_test.cpp` 相同的 `cl /std:c++latest /EHsc /W4 /WX /utf-8 /Isrc` 直接编译运行方式纳入 `build_and_test.bat`）。策略头至少把以下纯函数/纯状态机拆出并全部单测覆盖：
     - **暂停沿封存状态机**：非暂停且关包滚动写 `latest`、若 `steady=true` 同时写 `last_steady`；非暂停→暂停沿（`!prev_paused && paused`）令 `pause_epoch += 1` 并冻结 `frozen`——有 `last_steady` 时选 `last_steady` 且 `frozen_from_steady=true`（同时带上原 `captured_at`）、无 `last_steady` 时回退 `latest` 且 `frozen_from_steady=false`；暂停期间（`paused=true`）或 `panel_open=true` 时拒绝更新 `frozen`/`latest`/`last_steady`；重复处于暂停态（`prev_paused` 已为 `true`）不重复递增 `epoch`；`try_consume_pause_epoch` 对同一 epoch 只有第一次原子消费返回 `true`、后续同 epoch 或更小 epoch 返回 `false`，更大 epoch 可再次消费，invalidate（`kPreLoadGame`/`kNewGame`）后 `pause_epoch=0`、`prev_paused=false`、缓存清空且 `s_last_predicted_epoch` 清零；
     - **缓存年龄准入边界与身份匹配**：`admit_pre_action_snapshot` 对毫秒年龄 `-50..10000 ms` 闭区间（含 `-50` 与 `10000`）放行，`< -50`（如 `-51`）与 `> 10000`（如 `10001` 或 `10000 ms + 1 ns`）拒绝并给出 `context-cache-age`；身份匹配逐项断言 `actor_form_id`（actor FormID）、`graph_ptr`、`behavior_ptr`（`behaviorGraph` 指针）、`root_3d` 任一不符均拒绝（`context-cache-stale-identity`）；`frozen.valid=false` 拒绝 `context-cache-missing`、`!paused` 拒绝 `context-not-paused`、`frozen_from_steady=false` 或 `steady=false` 拒绝 `context-cache-not-steady`；读档/新游戏清缓存后一律返回 `context-cache-missing` 且 `s_last_predicted_epoch == 0`；
     - **`steady` 采集质量门**：源活动 SM 集合中存在任一 `has_active_transitions == true`（非空 `activeTransitions`），或变量表中存在的 `IsEquipping`/`IsUnequipping` 源 words 值任一非 `0`（及变量名查找下标越界安全返回不崩），均判 `steady=false`；全部 SM 无 `activeTransitions` 且两个变量（若存在）均为 `0` 才判 `steady=true`；变量名查询仅用于本质量门；
     - **标量 words 类型过滤与 BOOL 归一化**：`m_type` ∈ `0..4`（BOOL/INT8/INT16/INT32/REAL）判定可写并写入，BOOL（`m_type == 0`）把非 `0` 归一化为 `1`、把 `0` 保持 `0`；`type >= 5`（POINTER/向量等多字索引槽）跳过且计入 `skipped`/`ctx-index-words-skipped` 计数、不覆盖原词；越界索引（负索引、`>= words.size()`、`words` 长度不一致）安全拒绝且不越界写内存；
     - **1-based `memberOffset` 与 `bindingMode` 判定**：绑定 `currentStateID` 的正确 `memberOffset` = `offsetof(RE::hkbStateMachine, currentStateID) + 1`（即 `0x80 + 1 = 0x81`）**且 `bindingMode == 0 (kGet)`** 才视为 `cs_var_bound = true`；`memberOffset == 0x80`（未加 1 的裸偏移）不得误判为已绑定；`memberOffset == 0x81` 但 `bindingMode != 0`（如 `kSet(1)` 等其它模式）不算读取绑定驱动、`cs_var_bound` 为 `false`；`cs_var_bound` 为真时回放计划跳过手动写 `+0x80`/`+0x102`（计入 `ctx-sm-cs-bound`）交给 `SyncBindings`；
     - **SM 配对与回放计划纯函数**：按 `nodeTemplate` 指针对 `active_sms` 与私有壳 SM 列表配对——源项 `is_active == true && has_active_transitions == false` 才进入回放候选（`!is_active` 记 `skipped-inactive`、`has_active_transitions` 记 `skipped-transition` 均跳过）；私有侧匹配 `nodeClone` 数为 `0` 记 unmatched（`ctx-sm-unmatched`）跳过、`> 1` 记 ambiguous（`ctx-sm-ambiguous`）跳过、恰 `1` 才继续；状态查找在私有 SM `states` 中按 `StateInfo + 0x68` 读出的 `stateID` 找等于源 `current_state_id` 的唯一下标 `idx`——找到 0 个（`ctx-sm-badstate`）或重复 stateID 导致 >1 个匹配（`ctx-sm-ambiguous`）均跳过不写；恰 1 个下标 `idx` 时计算写入值 `+0x80 = stateID`、`+0x102 = static_cast<std::uint16_t>((idx << 1) | (old_val & 1u))`（用 `old_val` 最低位分别为 `0` 和 `1`、以及 `idx > 0` 的多组用例断言**保留原最低位 entered 位**且高位为 `idx << 1`）；
     - **`infer_intent_dobj` 全分支与 FormID 数值无关性**：对 `infer_intent_dobj(pre_forms, cur_forms)`（`pre_forms`/`cur_forms` 为 `(右,左)` FormID 二元组，纯函数，内部也可拆单手判定 helper）断言全分支：恰一槽变化按既有单手规则——`非 0 → 0`（且另一只手 `pre == cur` 不变）→ 返回 `68`（ActionSheath），`0 → 非 0` 或 `A → B`（`A != B` 且均非 `0`，且另一只手不变）→ 返回 `67`（ActionDraw）；双槽同时变化只接受对称双手 `(X,X)→(0,0)`（`X != 0`）→ `68`、`(0,0)→(X,X)`（`X != 0`）→ `67`；其它双槽变化（非对称/不等双槽变化如 `(X,Y)→(0,0)`、`(0,0)→(X,Y)`，以及 `(X,X)→(Y,Y)`（`X != Y`）、`(X,X)→(Y,0)` 等）与两手完全不变（两手都 `pre == cur`）→ 返回 `nullopt`；用多组不同伪随机 FormID（涵盖高低位、不同 `0x...` 数值，含小值 `1`、`0x12345678`、大值 `0xFEABCDEF` 等）验证结果只取决于「是否为 `0`」「两槽是否相等」与「双槽是否对称增/删」关系，而与具体武器/法术 FormID 数值完全无关；
     - **W1 提取/方向时钟与 `TRIAL-IDENTICAL`/`PRED-W1` 匹配的 Python 纯函数对应自测**：在 `--self-test` 中直接调用判据脚本内拆出的纯函数断言：
       - W1 资格：以结构生成法杖夹具（`r-type=8, r-eq=8`）与双手弩夹具（`r-type=12, l-type=12, r-eq=12`）均合格，`r-eq=0`、`r-type=0` 或 `r-eq != r-type` 均归 `OUT-OF-SCOPE-SEGMENT`；8/12 仅作为夹具输入样本，判据只能做结构式比较，不得专门识别这些图码；
       - 全日志动态待机排除：夹具中全日志 `idle-stable` 的 `StaffRight_Idle`、`CrossBow_IdleHeld` 等待机 base 必须进入 `ALL_IDLE_BASES` 并从候选中排除（夹具名称运行时拼接，脚本源码不出现完整字面量）；同时验证固定 5 个 `IDLE_LEAF_EXACT` 及 `mt_idle*`/`scar_*` 旧排除仍生效；
       - 结构优先：段起手 `r-eq=start` 的主过渡配对 `clip-exit r-eq=0`，其后同段内存在 `clip-enter r-eq=0` 的重装过渡时，主过渡必须选前者；结构合格子集为空时回退到基础候选全体；并断言同 `seg_key` 批内 `main_base` 或 `sign` 不一致仍触发 `W1-HETEROGENEOUS`；
       - 方向时钟：`speed=+1` 且 local 前进通过；`speed=-1` 且 `local 1.4667→0` 通过（负放）；法杖 `local 0→0.0389` 通过；`speed=0` 触发 `W1-ZERO-SPEED`；正向速度却后退/不动、负向速度却前进/不动、或 delta 恰为 0 触发 `W1-CLOCK-NOT-ADVANCING`；
       - `TRIAL-IDENTICAL` 规范化元组多重集合比较（顺序打乱仍相等、任一元组字段不同则不等）与 `PRED-W1` 匹配纯函数（正放 `sign=+1` 要求 `weight > 0` 且 `weight=+1.0` 通过、`weight=-1.0` 不通过；负放 `sign=-1` 要求 `weight < 0` 且 `weight=-1.0`（`0xbf800000`）通过、`weight=+1.0` 不通过；`count` 在 `1..4` 内通过边界、`0` 与 `5` 越界；`IDLE_LEAF_EXACT`（5 个名字：`mt_idle.hkx`、`1hm_idle.hkx`、`mlh_idle.hkx`、`2hm_idle.hkx`、`idle.hkx`）与动态 `ALL_IDLE_BASES` 排除生效；`f1` 在 `0.0` 处拒绝、`>0.0`（如最小正浮点/`0.001`）接受；`f3` 在 `0.0` 接受、`<0.5` 接受、`0.5` 处拒绝；`base-status` 仅 `unique` 接受、`ambiguous`/`unresolved` 拒绝）。
   - **既有 4 组单测回归全部通过**：仓库现有直接编译运行的 4 组探针/策略单测（与 `build/offline-v248-a/build_and_test.bat` 及 `build/offline-v249-code/build_and_test.bat` 一致的编译单元）：
     1. `tests/native_query_policy_test.cpp`（policy）
     2. `tests/native_query_probe_test.cpp`（probe）
     3. `tests/panel_clip_projection_test.cpp`（projection，另有纯策略 `tests/panel_clip_projection_ab_policy_test.cpp` 若在该批脚本内亦一并跑）
     4. `tests/world_ref_probe_policy_test.cpp`（world-ref policy）
     连同新增 `tests/pre_action_context_policy_test.cpp` 全部编译并以退出码 0 运行通过（具体目标/可执行文件名以仓库现有构建批处理与 CMake 测试目标名为准，不硬改 CMake 测试开关；若用 CMake `BUILD_TESTS` 目标构建亦一并跑通）。
   - **单 TU `/W4 /WX` 与全量构建**：所有新增/改动 C++ 翻译单元（TU，至少含 `src/animation/native_query_probe.cpp`、`src/character/scene_graph.cpp`、`src/main.cpp` 及新增 `pre_action_snapshot` 实现 TU 如非 header-only）按项目既有 `/W4 /WX` 参数单独编译通过（含 PCH `/FI` 参数、`/wd...` 抑制列表与 `/external:W0` 路径，参考 `build/offline-v248-a/build_and_test.bat` 与 `build/offline-v249-code/build_and_test.bat` 的 `cl` 参数格式，输出 `.obj` 放到临时离线目录如 `build/offline-v250-genctx/`）；随后 `cmake --build --preset Release`（或仓库既有 CMake Release 构建命令）全量构建通过，产物为 `build/Release/CharacterPanel.dll` 与 `.pdb`。

3. **判据脚本自测 `python tools/native_query_v250_verdict.py --self-test`（至少 12 个独立 case，全在临时目录构造，`.crash` 扫描指向临时空 `--skse-dir`）**：
   - 通用要求：每个 case 在独立 `tempfile.TemporaryDirectory()` 子目录构造日志、配套 `.ini`、（需要时）`holdout/` 子目录与临时空 `--skse-dir`；除非 case 明确测试 mtime，合成日志时间戳通过行首 `[HH:MM:SS.mmm]` 控制且不同 PASS 文件之间不重叠；每次调用把 `--skse-dir` 指向该 case 的临时目录（或空的 `empty_skse` 子目录），绝不读写真实 SKSE 目录；断言退出码与输出字符串/JSON 字段双重匹配；全部 case 通过时末行打印 `SELF-TEST PASS (<N> cases)`。
   - 契约要求的 **12 个独立 case**（编号 ①–⑫ 逐条实现，缺一不可）：
     - **① 全合格完整样本**：在临时 archive 目录构造 1 份 `N0-PASS`（≥3 个有效 W1 批次且 ≥3 个不同 `main_base`）+ 3 份时间区间互不重叠的正式 `SESSION-PASS`（覆盖 3 个异质 `seg_key`，即三个不同 `(r-type, l-type, r-eq)` 三元组，且 3 个 `seg_key` 对应 `main_base` 至少有 2 个不同的值——例如两个类共享一个 `main_base`、第三类不同）+ `holdout/run-holdout.log` 与同名 `.ini` 留出 `SESSION-PASS` 且其 `Keys` 命中 `seg_key ∉ K3`（第 4 个不同三元组）→ 跑跨会话不加 `--allow-missing-holdout` → 断言 `overall == "PASS (GENERIC-CONTEXT v1, C-3B-GENCTX v1)"`、stdout 末行 `VERDICT: PASS (GENERIC-CONTEXT v1, C-3B-GENCTX v1)`、退出码 `0`；并同时跑单会话验证 `N0` 那份返回 `N0-PASS`/0、3 份正式各返回 `SESSION-PASS`/0、留出返回 `SESSION-PASS`/0。N0 夹具必须不含任何 `ANIMATION NATIVE PREDICTION`（含 `phase=gate`）且仍判 `N0-PASS`；再向该 N0 注入一条 `ANIMATION NATIVE PREDICTION ... phase=gate` → 断言 `L1-FAIL`/P-2 计数为 1，验证 0 行禁令未放宽。另在该 archive 的 `attempt1/` 放入失效/重复 `.log` 与 `run9.log` 等旧尝试文件，断言跨会话结果仍 `PASS`，验证 `--archive-dir` 不递归计分 `attempt1/`。
     - **② 无留出目录/空留出的核心达标样本**：构造与 ① 相同但**没有** `holdout/` 目录（另子测：有空 `holdout/` 目录但无 `run*.log`）的核心达标样本：不带 `--allow-missing-holdout` 跑跨会话 → 断言输出 `NOT-OBSERVED (holdout not run)` 且退出码 `2`；加 `--allow-missing-holdout` → 断言输出 `PASS (GENERIC-CONTEXT CORE, C-3B-GENCTX v1)` 且退出码 `0`；再另构造一个 `generic_core_pass=False` 的样本（如只有 2 个正式类各 1 个文件）加 `--allow-missing-holdout` → 断言仍为 `NOT-OBSERVED (incomplete runs)` 退出码 `2`（验证该开关不能掩盖核心未达标）。
     - **③ 正式窗口预测错 `main_base` 且补跑不翻案**：构造 1 份 `N0-PASS` 与 3 份正式会话，其中正式 `run2.log` 的某个窗口 3 个 trial 的 `record` 全部改成另一个非 `WB_ref.main_base` 且非其它 W1 主 base 的 `.hkx`（保证不触发 `CROSS-DOMAIN-CONTAMINATION` 干扰断言主码，子码为 `L2-MISMATCH`）→ 断言单会话判 `WINDOW-MISMATCH` `FAIL`（退出码 `1`）；跨会话判 `FAIL`（退出码 `1`）；随后往同一 archive 目录补入一份全合格递增命名 `run5.log`/`run5.ini`（`SESSION-PASS`，不覆盖任何旧文件）再跑跨会话（带 `--allow-missing-holdout` 与不带各测一次）→ 断言**仍 `FAIL`**（退出码 `1`），验证永久失败不因补跑翻案。
     - **④ 留出失败不翻案（`HELD-OUT-FAIL`）**：先放入 ① 的全合格正式/N0 样本，再放入一份判 `FAIL` 的 `holdout/run-holdout.log`（+ 同名 `.ini`，构造 `WINDOW-MISMATCH`）→ 跨会话断言 `FAIL`（退出码 `1`）；再补一份全合格 `holdout/run-holdout-2.log`（+ `.ini`，`SESSION-PASS` 且命中 `seg_key ∉ K3`）→ 再跑跨会话 → 断言**仍 `FAIL`**、退出码 `1`，且 stdout/JSON 报告中包含 `HELD-OUT-FAIL` 标记与 `run-holdout.log` 的文件名。
     - **⑤ 负放 W1、方向时钟、法杖/双手待机与符号判据 + 非硬编码元测试断言**：
       (a) 构造某异质类 W1 参照 `sign=-1`（WREF `speed=-1.0` 使 `main_speed < 0`，按 §3 解析；`local-time 1.4667→0` 即按播放方向前进）且该窗口所有 trial 对应命中 record 的 `weight=0xbf800000`（`-1.0`）、`f1=0x3f800000`（`1.0`）、`f3=0x00000000`（`0.0`）、`base-status=unique` → 断言方向时钟与 `PRED-W1` 均通过、该会话满足条件时 `SESSION-PASS`（退出码 `0`）；
       (b) 保持其余字段完全不变，仅把命中 record 的 `weight` 改成 `0x3f800000`（`+1.0`）→ 断言判 `WINDOW-MISMATCH`（子码 `L2-FIELD-SEMANTICS`，因为 `norm_base` 命中了 `WB.main_base` 只是 weight 符号不符）`FAIL`、退出码 `1`；
       (c) 方向时钟与资格/动态待机/结构过滤夹具：法杖类以 `r-type=8, r-eq=8` 起始，段内含 `idle-stable` 的 `StaffRight_Idle` 与实测法杖动作（`local 0→0.0389`），断言待机 base 由全日志动态进入 `ALL_IDLE_BASES` 被排除、法杖动作通过资格与方向时钟；双手弩类以 `r-type=12, l-type=12, r-eq=12` 起始，段内 `CrossBow_IdleHeld` 待机被排除、首个动作 enter 为起手 `r-eq` 且配对 exit `r-eq=0`、其后同段重装 enter `r-eq=0` 不得被选主过渡，负放 `speed=-1.0, local 1.4667→0` 通过；再构造正向速度却 local 后退/不动、负向速度却 local 前进/不动、delta 恰为 0（均 `W1-CLOCK-NOT-ADVANCING`）、`speed=0`（`W1-ZERO-SPEED`）、以及同批 `main_base`/`sign` 不一致（`W1-HETEROGENEOUS`）的反例；夹具中的待机/动作名均由运行时拼接生成，不在脚本源码出现完整字面量；
       (d) 元测试断言：读取 `tools/native_query_v250_verdict.py` 自身源码 UTF-8 文本转 lowercase，按 §5.4 豁免移除 `IDLE_LEAF_EXACT` 的 5 个待机叶名常量后，断言不含 `1hm_unequip`、不含 `"1hm_" + "unequip" + ".hkx"` 拼出的完整名字，不含自测夹具为法杖/弩/弓生成的具体预期动作 `.hkx` 文件名常量，也不含 `StaffRight_Idle`/`CrossBow_IdleHeld` 等待机 base 名常量（夹具文件名与动态待机名一律由运行时拼接生成，源码不出现完整字面量）。
     - **⑥ `TRIAL-DIVERGENT`（两组独立子用例）**：
       (a) 某窗口 trial 1 与 trial 2/3 的 record 规范化元组不同：仅改 trial 1 的 `weight` 十六进制值（例如 `0x3f800000` 改为 `0x40000000`，使 trial 1 仍非空但元组不同）→ 断言 `TRIAL-DIVERGENT` `FAIL`（退出码 `1`）；
       (b) 改 `count`/`returned` 使 trial 集合不一致：例如 trial 2 的 `count` 从 `1` 改为 `2` 并补足 `2` 条合法 `record`（保证 P-2 的 `min(count,16)` 条数结构先通过，不触发 P-2 结构误报）→ 断言判 `TRIAL-DIVERGENT` `FAIL`（退出码 `1`）且 P-2 通过；再补一组改 `returned=true` 为 `returned=false` 的断言同样 `TRIAL-DIVERGENT` `FAIL`。
     - **⑦ 输入来源违规（两组子用例）**：(a) 把窗口 `call` 行 `hand-source` 改成 `previous`（其余字段合法）→ 断言 `INPUT-SOURCE-VIOLATION` `FAIL`（退出码 `1`）；(b) 把含 `call` 组的 `scan` 行 `query-source` 改成 `panel-event`（或把 `call` 行 `virtual-context` 改成 `off`）→ 断言判 `INPUT-SOURCE-VIOLATION` `FAIL`（退出码 `1`），且不以 `L2` 子码替代主码 `INPUT-SOURCE-VIOLATION`。
     - **⑧ 重复样本（会话内 epoch 重复 + 跨会话重复日志两种）**：(a) 同一单会话内把第二个含 `call` 窗口的 `srows` 与所有 `call` 上的 `cache-epoch` 改成与第一个窗口相同的值 → 断言 `DUPLICATE-EPOCH-WINDOW` `FAIL`（退出码 `1`）；(b) 跨会话下分两种子情形分别断言 `DUPLICATE-SESSION-LOG` `FAIL`（退出码 `1`）：(b1) 将两份内容完全相同、分别判 `SESSION-PASS` 的 `.log` 以不同文件名（不同 mtime 排序位置）放入同一 archive 目录并各配 `.ini` → 因 SHA-256 相同判 `DUPLICATE-SESSION-LOG`；(b2) 构造两份内容不同（SHA-256 不同，例如其中一份多一行无害注释性 `GENERIC CONTEXT NOTE` 或不同 `request` 编号位移）、各自单会话均判 `SESSION-PASS` 但首末时间戳区间 `[s1,e1]` 与 `[s2,e2]` 部分重叠（`max(s1,s2) < min(e1,e2)`）的日志 → 同样判 `DUPLICATE-SESSION-LOG` `FAIL`。
     - **⑨ 世界图污染 P-3 与 `circuit-open`（多个独立子用例，并验证不误伤）**：在一个原本 `SESSION-PASS` 的基线日志上分别单独注入/修改，断言每一种均判 P-3 `FAIL`（退出码 `1`）：
       (a) 把某条 `phase=snapshot` 行改为 `oar-active-paths-equal=false`（其余快照字段保持 true）；
       (b) 把某条 `phase=snapshot` 行改为 `equal=false`；
       (c) 把某条 `phase=call` 行改为 `source-control-ok=false`（或 `snapshot-equal=false`、`world-snapshot-equal=false` 各测其一）；
       (d) 添加一行 `PANEL CLIP PROJECTION ... phase=source-control when=after-cleanup outcome=drift`（`outcome!=stable`）；
       (e) **对照不误伤断言**：仅在基线日志中添加带 `fields-moved='cloneState'` 且**没有 `when=` 字段**的 `PANEL CLIP PROJECTION ... phase=source-control fields-moved='cloneState' outcome=changed` 行 → 断言**不触发** P-3 after-cleanup 失败（该会话仍 `SESSION-PASS`）；
       (f) 添加任意一行含 `circuit-open` 的日志行 → 断言判 `FAIL`（`circuit-open` 计数 >0）。
     - **⑩ `INVALID-CONFIG` 与安全门交叉**：单会话下分别构造：(1) INI 缺少 `NativeQueryGenericContextProbe` 键；(2) INI 的 `NativeQueryPredictionTrials` 与模式不符（如 `signoff` 模式写成 `1`）或 `--expect-mode` 与 INI 推导冲突；(3) 日志 `SCENEGRAPH BUILD` 标识含 `+dirty`（或缺 `v250`）→ 均断言单会话退出码 **`3`**、末行 `SESSION VERDICT: INVALID-CONFIG`。
       再测跨会话交叉：(a) 某 `INVALID-CONFIG` 日志（如 `+dirty` 或 INI 缺键）中分别注入 `[E]` 行、`exception` 行、或时段内 `.crash` 文件（在 case 临时 `--skse-dir` 目录里创建 `fake.crash` 并用 `os.utime` 把 mtime 设为该日志会话时间窗 `[start-60s, end+300s]` 内；再测一个对照 `.crash` mtime 在窗口外 2 小时不被计入）→ 断言跨会话全局 **`FAIL`**（退出码 `1`）；(b) 某 `INVALID-CONFIG` 日志 `global_safety_ok=True`（只含 `+dirty` 或 INI 模式不符，无安全异常，可附无 `when=` 的 `cloneState` 行）与其它足量达标样本（足够 `N0-PASS` 与 3 个正式 `SESSION-PASS` 及留出 PASS，且时间区间不重叠）一起放入 archive → 断言不判全局 `FAIL`（仅在报告中披露 `INVALID-CONFIG` 并不计入有效样本，其余样本达标时跨会话正常判 `PASS (GENERIC-CONTEXT v1, C-3B-GENCTX v1)`、退出码 `0`）。
     - **⑪ 拒绝分类精确性（四个子用例，精确断言失败码集合）**：
       (a) **trial 1 前置中止 `refused`**：在一个窗口中让 trial 1 直接出现带 `trial=1 trials=3` 的 `phase=refused`（`prediction-called=false`），其前导为合法 `gate`/`scan` 与恰 1 条 `SIGNOFF WINDOW`（`srows`，`trials=3`，在 `scan` 后、`refused` 前），无 `context-applied`/`call`/`snapshot`/`record` → 断言该单会话 P-2 结构检查**通过（`p2` 失败列表为空）**，且失败码恰为 `CONTEXT-REFUSED`（不多报 P-2 结构错误，也不归 `ENV-GATE-REFUSED`），最终单会话 `FAIL`（退出码 `1`）；
       (b) **前置环境门拒绝不判死**：在一个原本满足三类各 2 个有效窗口的 `SESSION-PASS` 日志中，额外插入一个独立 `request` 的前置无 `trial=` 的 `phase=refused`（`prediction-called=false`、`reason=context-cache-age`，可带 `gate` 与/或 `scan` 合法前导，无 `srows`/无 `call`）→ 断言其被归类为 `ENV-GATE-REFUSED`（计数 +1、报告中披露），**不**判 `CONTEXT-REFUSED`，P-2 通过，且该会话在三类各 2 个有效窗口均达标时仍判 `SESSION-PASS`（退出码 `0`）；
       (c) **私有壳/同步失败前置拒绝判死**：分别构造无 `trial=` 且 `reason=private-shell-...`（如 `private-shell-activate-failed`）与 `reason=sync-bindings-failed`（及 `sync-bindings-failed-timeout`）的前置 `phase=refused`（`prediction-called=false`）→ 均断言判 `CONTEXT-REFUSED` `FAIL`（退出码 `1`）且不属 `ENV-GATE-REFUSED`；
       (d) **同开包第 2 次请求 `gate-only` 合法（仅预测开启）**：在 `signoff`（`NativeQueryPredictionProbe=true`）合格日志中加入一个独立 `request` 只产生 1 条 `phase=gate`（`prediction-called=false`，并可在其前/后配套 `GENERIC CONTEXT NOTE ... phase=subsequent-in-pause` 行）无任何 `scan`/`call`/`refused`/`srows` → 断言为合法 `gate-only` 组，`gate-only` 计数 +1，不判 P-2、不影响会话 `SESSION-PASS`（退出码 `0`）。
     - **⑫ 历史真实日志兼容 smoke test**：
       通过脚本文件自身位置推导仓库根（`Path(__file__).resolve().parent.parent`），定位两份已归档真实日志：v249 的 `docs/diagnostics/native-query-v249-20261227/run1.log` 与 v248 的 `docs/diagnostics/native-query-v248-20261227/CharacterPanel-v248-B-20261227.log`（若未来 v248 归档文件名不同，先在 `docs/diagnostics/native-query-v248-*/` 下查找非空且含 `WORLD REF PROBE` 的 `.log` 回退匹配；仅当两份都找不到时才允许跳过对应文件，并在 stdout 明确打印 `SKIP case 12 (<which>): <原因>`，默认仓库内两份均存在必须命中执行）。
       对找到的每份真实日志：只调用脚本的日志解析子函数、WREF P-2 检查（`check_wref_p2`）与 §3 W1 提取/批次切分纯函数（**绝不调用 v250 的 (a) 身份门/`INVALID-CONFIG` 检查或整份 `evaluate_session`**，因为 v249 日志 build 是 v249、`context-mode` 缺省/`legacy`、且 `query-source=intent-fixed-unequip`）→ 断言解析不抛异常、不崩溃，且 WREF P-2 无结构错误；断言提取出的合格 W1 段中 **`main_base` 经 `norm_base` 归一化后等于 `norm_base` 后的剑收鞘 base（即 `norm_base` 等于 `animations\1hm_unequip.hkx`，叶名 lowercase 为 `unequip` 相关的 `1hm_unequip.hkx`，文件名断言在源码里通过 `"1hm_" + "unequip" + ".hkx"` 拼接构造以配合 ⑤ 的元测试）恰好有 2 段参照**（实测 v249 `run1.log` 的 `segment=2,3` 与 v248 日志的 `segment=2,3` 各 2 段，`seg_key` 均为 `(1, 9, 1)`，按 §3 第 5 条合并为 1 个含 2 段的批次 `WB`）。断言写为「2 个合格段的 `main_base` 全部 `norm_base` 匹配该剑收鞘 base，且合并批次结果非空且其 `main_base` 同样匹配」，明确断言的是 **2 段 W1 段参照**（不是 2 个合并后批次），只验证 W1 提取器解析能力，不要求 v249/v248 日志在 v250 契约下 PASS。

4. **`+dirty` 纪律、冻结流程与部署纪律**：
   - **构建身份纪律（消除 `+dirty` 的唯一合法路径是先提交、后干净构建，严禁改源码绕过 dirty 后缀）**：
     1. 构建前必须先 `git add` 并 `git commit` 所有实现代码、单测、`tools/native_query_v250_verdict.py`、CMake 源列表与 INI 模板（冻结后的契约文档已在独立冻结 commit 中提交，不得混入代码改动）；提交时**明确排除 `extern/CommonLibSSE`**（绝不 `git add extern/CommonLibSSE`）与 `build/`、`dist/` 临时产物；
     2. 确认 `git status --porcelain` 输出为**完全空**（包括 `extern/CommonLibSSE` 也必须干净：若其因历史 dirty 状态非空，先查明原因并在不动用户历史数据的前提下解决或停下报告；CMake `CHARACTER_PANEL_COMMONLIB_STATUS` 非空同样会拼出 `+dirty`）；
     3. CMake configure 传入 `-DCHARACTER_PANEL_BUILD_LABEL=v250-genctx-<YYYYMMDD>`（`<YYYYMMDD>` 为构建当天日期）并重新 configure 使 `CHARACTER_PANEL_BUILD_IDENTITY` 重算（生成形如 `CharacterPanel-scenegraph-v250-genctx-<YYYYMMDD>-<commit>-cl<clrev>-<UTC时间戳>` 的 identity）；
     4. 执行 CMake Release 构建（产物 `build/Release/CharacterPanel.dll` 与 `build/Release/CharacterPanel.pdb`；若本机 preset 输出目录不同，以 CMake 实际 Release 输出目录为准并记录路径）；
     5. 检查二进制内嵌 identity 字符串（用 Python 读取 `.dll` 字节查找 `CharacterPanel-scenegraph-` 起的可打印 ASCII 串）：必须包含 `v250`（具体含 `v250-genctx-`）且**绝不包含 `+dirty`**（主仓与 CommonLibSSE 均不得带 `+dirty`），并打印完整 identity 字符串写入验证记录。任何带 `+dirty` 的构建产物一律不得部署、不得用于上机（上机后 §5.2(a) 也会判 `INVALID-CONFIG`）。
   - **契约冻结流程**：
     1. 用户明确批准本草案后 → 允许做一次且**仅一次纯文字消歧定稿**（不得改变已批准的验证标准松紧、样本量、失败码集合或永久失败语义，只做措辞/字段名/编号/交叉引用对齐，例如本文件内已标注的 `seg_key` 代号与三元组说明、`virtual-context` 字段分工与 §3 内部条款引用写法说明；**若状态行从「草案」改为「已冻结」，冻结 commit 里状态行更新为 `> **状态：已冻结（YYYY-MM-DD），待实现与上机验证。**`**，正文判据自该冻结 commit 起逐字节锁定）；
     2. 提交**冻结 commit**（独立 commit，只含本契约文档 `docs/diagnostics/native-query-v250-contract-20261227/README.md` 的定稿与必要时的同目录说明文件，不混入 C++/脚本实现）并记录 commit hash（`<freeze-commit>`）；
     3. **之后才开始写 C++ 实现与判据脚本**（实现阶段严格按冻结正文执行）；
     4. 冻结后若发现契约正文非改不可：必须**立即停下**实现/测试，向用户说明原因与拟改条款，经用户重新批准并另作冻结修订记录（或重立修订契约）后方可继续，**不得擅自修改冻结正文**。
   - **部署与回退纪律**：
     - **备份先行**：部署前把当前安装位 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\` 中的 v249 `CharacterPanel.dll`、`CharacterPanel.pdb`、当前 `CharacterPanel.ini` **三件套完整复制备份**到 `dist/deploy-backup-<YYYYMMDD>-v249-v250pre/`（目录名中日期为实际部署日，`<YYYYMMDD>-v249-v250pre` 标明从 v249 升到 v250 之前；若目录已存在则校验内容一致或换新后缀目录，绝不覆盖性混写），并用 `[System.Security.Cryptography.SHA256]::Create()` 逐文件校验**备份文件 SHA-256 与源文件一致**；
     - **部署 v250 与初始档位**：确认 `SkyrimSE.exe` 完全退出后，把构建好的 v250 `CharacterPanel.dll` 与 `CharacterPanel.pdb` 部署到安装位 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\`；部署后初始安装位 INI 切到**档 N0**（`switch-ini.ps1 -Mode n0`，最安全起点：预测关闭、`NativeQueryGenericContextProbe=false`，会话 0 直接可测），并核对安装位 INI SHA-256 与档 N0 模板一致；
     - **辅助脚本与模板交付位置**：在分发/工具目录 `dist/native-query-v250-<YYYYMMDD>/` 写好 `CharacterPanel-n0.ini`、`CharacterPanel-genctx.ini`（两者仅 §6.1 表列 3 键不同，其余字节一致）、`switch-ini.ps1`（支持 `-Mode n0` 与 `-Mode genctx`，内部检查 `SkyrimSE.exe` 未运行并用 `[System.Security.Cryptography.SHA256]::Create()` 打印切换前后哈希，不用 `Get-FileHash`）和 `archive-and-switch.py`（满足 §6.2 工具约定的自动归档→单会话判读→非 `FAIL` 才按指定切档流程），并同步复制到归档目录方便随 git 归档；同时写好回退说明 `ROLLBACK.md`（明确写清：先退出游戏确认 `SkyrimSE.exe` 消失 → 把 `dist/deploy-backup-<YYYYMMDD>-v249-v250pre/` 备份的 `CharacterPanel.dll`、`CharacterPanel.pdb`、`CharacterPanel.ini` 三件套复制回 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\` → 核对三件套 SHA-256 与备份一致即回到 v249）。
   - **单实例纪律**：一次游戏会话只装一个 DLL、只用一个档 INI；部署、回退或切档必须在 `SkyrimSE.exe` 完全退出后进行。

5. **收官条件与文档同步（只有完整 PASS 才收官）**：
   - **唯一收官门槛**：只有跨会话判读输出 **`PASS (GENERIC-CONTEXT v1, C-3B-GENCTX v1)`**（退出码 `0`，含留出通过；**仅有 `PASS (GENERIC-CONTEXT CORE, C-3B-GENCTX v1)` 不得收官**）后，才进入以下收官步骤（五步全部做完才算收官）：
     1. **写归档 `README.md`**：在 `docs/diagnostics/native-query-v250-<YYYYMMDD>/` 写归档 `README.md`，如实记录：各次冷启动（会话 0/1/2/3/4 及每次补跑）的起止时间、对应 `.log`/`.ini`/`.dll`/`tools/native_query_v250_verdict.py` 的 SHA-256、每次单会话判读结果与退出码、跨会话判读完整输出与 `overall` 结果、任何失败/补跑/异常退出事件经过、`ENV-GATE-REFUSED`/`gate-only`/`w1_missing_ref`/`W1-CONTEXT-MIXUP` 计数披露、留出结果以及所选 `K3` 与命中的留出 `seg_key` 明细（`seg_key` 三元组与 EQ-A/B/C/EQ-HOLD 代号对照）、`node_name_match` 统计与已知边界；**逐会话如实披露 build identity，并说明 identity 差异原因（REVISION-4 语义等价性能优化、复用 `run0-n0.*` N0 参照等）**；
     2. **同步更新 5 处文档**：同步更新仓库根 `CHANGELOG.md`、`docs/README.md`、`docs/testing.md`、`docs/native-animation-query-feasibility.md`、`docs/independent-behavior-graph.md`，如实写明本轮机制范围、5 次冷启动结果、正式签收结论与仍不宣称的边界（§1.3），不夸大外推；
     3. **契约正文逐字节锁定核验**：本契约 `docs/diagnostics/native-query-v250-contract-20261227/README.md` **只改状态行**为已签收 PASS（格式：`> **状态：已签收 PASS（YYYY-MM-DD），C-3B-GENCTX v1 完整跨会话判读通过（含留出）；归档：[native-query-v250-<YYYYMMDD>](../native-query-v250-<YYYYMMDD>/README.md)。**`，日期为签收当天）——契约 §1–§7 正文（以及标题和其余非状态行文字）必须与冻结 commit **逐字节一致**，用 `git diff <freeze-commit> -- docs/diagnostics/native-query-v250-contract-20261227/README.md` 核对输出 diff 中**只有状态行那一行 `-`/`+` 变更**（除状态行外无任何增删行）；若同时发现 `audit-notes.md` 需要更正错别字也不在本收官 commit 改动（审计依据保持冻结时原样）；
     4. **原始日志强制入库与字节一致性**：归档的 `.log` 用 `git add -f` 强制加入 git 索引（因为仓库 `.gitignore` 忽略 `*.log`）；提交前用脚本逐文件校验**工作区 `.log` 文件的 SHA-256 与 `git show :<path>`（git index blob）的 SHA-256 完全一致**（确保未被 git 换行符转换改动字节）；同时确认归档目录的 `.gitattributes`（如 `docs/diagnostics/native-query-v250-<YYYYMMDD>/.gitattributes` 写 `*.log -text whitespace=cr-at-eol,-blank-at-eof,-blank-at-eol`）或根 `.gitattributes` 的 `docs/diagnostics/**/*.log` 规则对该 `.log` 生效且包含 `-text` 以及 `cr-at-eol`、关闭行尾空白清洗（`-blank-at-eol`，可与既有 `-blank-at-eof` 并存）属性（可用 `git check-attr -a -- <log路径>` 核验，确保属性值包含 `-text` 与 `-blank-at-eol`；若现有规则只写了 `-blank-at-eof` 未显式写 `-blank-at-eol`，在收官前为归档目录 `.gitattributes` 补齐 `*.log -text whitespace=cr-at-eol,-blank-at-eof,-blank-at-eol`）；
     5. **本地提交，绝不 push**：本地 `git commit` 提交收官材料，提交中**排除 `extern/CommonLibSSE`**（不 stage、不提交子模块指针变化）以及 `build/`、`dist/` 临时文件；**绝不执行 `git push`**（push 由用户自行决定）。提交后在最终回复中向用户汇报冻结 commit hash、收官 commit hash、`git status` 状态与完整判读命令及输出。
- **「有效窗口」统一定义（与 §5.2(d) 第 5 条口径一致）**：本契约全文所称「有效窗口」，均指同时满足以下条件的完整 3-trial 窗口：含完整 3 个 `call`（`trials=3`）、通过 `TRIAL-IDENTICAL`（§5.2(d) 第 3 条）、通过 `PRED-W1-BASE-AND-DIR-MATCH`（§5.2(d) 第 4 条）、`w1_missing_ref` 为假、未触发 `W1-CONTEXT-MIXUP`、且所在组未触发 `INPUT-SOURCE-VIOLATION`、`CONTEXT-REFUSED` 等永久失败（精确判定流程与优先级以 §5.2 为准）。
