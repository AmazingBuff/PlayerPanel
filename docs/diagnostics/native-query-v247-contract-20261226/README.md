# v247 预注册 · 3B 私有壳虚拟前置语境（C-3B-PRIV-CTX v1，2026-12-26）

**状态：预注册已冻结（`32b1777`）；代码已实现并提交（`09c017f`），离线单测与 `/W4 /WX` 单 TU 编译通过；已上机（2026-12-27，B 档）判定 L1 PASS 且 `Unequip` 3/3 `L2-TARGET-CONSISTENT`、对照 4/4 `L2-REGRESSION-PASS` → §6.2 L2 里程碑达成。** 完整判据证据见[上机归档](../native-query-v247-20261226/README.md)（完整 3B 签收仍按 §6.2 末句留待 W1/W2 与 OAR 替换绑定对照）。以下冻结的目标、前置语境写入规则、安全边界、日志与判据不变。

## 1. 依据与研究问题

### 1.1 v246 已证实的事实（[v246 归档](../native-query-v246-20261226/README.md)）

- 在独立私有壳上调用 `63595` 安全可达：3 次调用耗时 13–16 µs，真实世界图前后快照严格零变化（L1 PASS），0 熔断、`[E]` 0。
- `WeapOutLeftReplaceForceEquip`（416）返回 `Shd_Equip_1HMOut`、`WeapEquip`（2）返回 `DG_1hmEquip`，均与同请求面板私有图投影 `phase=dispatch` 选出的节点名完全一致。
- `Unequip`（144）在源图 S0 状态下返回 `count=0`（L2-EMPTY），而同请求面板投影选出 `node='1HM_Unequip'`（`Animations\1HM_Unequip.hkx`）。

### 1.2 `Unequip` 在 S0 下为空的机制根因（离线 HKX 转储 + 脱壳反汇编核实）

1. **卡点状态机是 `Default_Behavior`**（`RootBehaviorGraph` state `14` `Default_State` 下的 `hkbStateMachine`，`name='Default_Behavior'`）：
   - 它的 9 个状态（HKX `0_Master.hkx` 权威导出）为：
     - `stateId=0` `MT_Behavior_State`（generator `MT_LeftHandOverride`）
     - `stateId=1` `Weap_Readied_State`（generator `Weap_Readied_Lean_Blend`）
     - `stateId=2` `Magic_Behavior_State`（generator `Mag_Readied_Lean_Blend`）
     - `stateId=10` `Weap_Equip_State`（generator `WeapEquipModifierGenerator`）
     - `stateId=11` `Magic_Equip_State`（generator `Magic_EquipModifierGenerator`）
     - `stateId=12` `Weap_Unequip_State`（generator `Weap_UnequipModifierGenerator`）
     - `stateId=13` `Magic_Unequip_State`（generator `Magic_UnequipModifierGenerator`）
     - `stateId=14` `KillMove_State`（generator `KillMoveModGen`）
     - `stateId=20` `NonLethal_PairedAnimations`（generator `MT_PairedAnimationsBehavior`）
   - `eventId=144` 在 `Default_Behavior` 中**只有两条出边**（`cond=null`）：`state 1 → 12` 和 `state 2 → 13`。`state 0` 出边只有 `208` 和 `2`，7 条 `wildcardTransitions` 也不含 `144`。
   - 私有壳 `activate(58453)` 后 `Default_Behavior` 按 `startStateId` 落在 state `0`（`MT_Behavior_State`），而 63595 是**不派发事件、不做 Update 的静态前向遍历**（`0xBC8260` 在非强制覆盖 `meta.word[8]==0` 时从私有 clone 状态机的 `currentStateID`（`+0x80`，若 `activeTransitions` 非空则取最后一项目标 stateID）出发，`0xADA660` 映射 state index 后查 `states[idx]` 出边与 `wildcardTransitions`）。因此 144 在 `Default_Behavior` 的 state 0 就被剪掉，到不了 `Weap_Unequip_State`。
2. **变量与成员绑定的区别**：
   - `hkbExpressionCondition::IsTrue`（`0xAE6B50` → `0xB062E0` → `0xB077A0`）读取的是 `hctx->character->behaviorGraph->variableValueSet` 的 word 值（通过 `variableIDMap` 映射索引），写私有 `variableValueSet` 对条件立即可见。
   - 但 ManualSelector 的 `selectedGeneratorIndex`（如 `1HM_UnequipMSG` 绑定 `iLeftHandType`）和状态机 `startStateId` 绑定在节点成员上，只有 SyncBindings（`0xAC1660` / `REL::ID(58522)`）才把它们从私有 `variableValueSet` 拷进私有 clone 成员。
   - 对于 `Unequip`，从 state `1` 走到 `12`（`Weap_Unequip_State` 的 generator 为 `Weap_UnequipModifierGenerator`，非状态机）后，内层 `WeapUnequipTypeBehavior` 在 `iRightHandType=1` 激活时落在 state `1`（`State23`），`1HM_UnequipMSG` 选 `selectedGeneratorIndex = iLeftHandType = 0` 的子项即 `name='1HM_Unequip'`（HKX 核实：`iLeftHandType=0` 对应子项 0）。

### 1.3 研究问题

在**每次预测新建的独立私有壳**上，仅对 `Unequip` 查询写入“收刀前虚拟手型变量 + 私有 clone 绑定同步 + 私有 `Default_Behavior` 当前状态置于 `Weap_Readied_State`”，能否在不改变真实世界图任何被监控状态的前提下，使 `Unequip` 预测返回非空且与同请求面板投影片段（节点名或 `.hkx` 原始路径）一致，同时保持 v246 已通过的 `WeapOutLeftReplaceForceEquip` 与 `WeapEquip` 结果不回归？

## 2. 作用域与不变原则（冻结）

1. **只针对 `Unequip` 启用虚拟前置语境**：仅当 `query-event == "Unequip"` 时进入虚拟语境分支（要求 `query-event-id` 在项目事件表中确实映射为 `Unequip` 对应非负 ID；实现中判据为 `query_event == "Unequip"` 且 `query_event_id >= 0`）；其它所有事件**严格沿用 v246 的 S0 行为**（不改私有变量、不改私有状态机当前状态、不做额外 SyncBindings）。这把变更面限制在最小范围，`WeapEquip` / `WeapOutLeftReplaceForceEquip` 天然是零回归对照组。
2. **世界图绝对只读**：所有写入目标必须属于本次预测专用的私有壳（私有 `variableValueSet` words、私有 clone `hkbStateMachine` 成员字段）。不得调用 `DispatchEvent`、`Update`、`UpdateGraph`、`Generate`、`UpdateActiveNodes` 或任何改变私有图遍历结构的状态推进函数（私有 clone 的 SyncBindings 除外，见 §3.2）；绝不触碰共享模板的成员字段。
3. **环境前置与 v246 相同**：`PanelClipProjection=true`（隔离 detour 已安装且完好）、`UI->GameIsPaused()`、`s_window == nullptr`、完整隔离黑名单（私有 `behaviorGraph` != 源图、`characterInstance.behaviorGraph == 私有图`、私有 `pseudoRandomGenerator` 对象 != 源图、`variableValueSet`/`eventQueue`/`activeNodes` 独立）以及 `preflight_authored` + `private_active_nodes` 检查。
4. **锁与快照**：沿用 v246 的短锁夹逼（`before` 在 `updateLock` 内采 → 释放锁调私有壳预测 → 短暂重持 `updateLock` 采 `after`）；`SourceControl::finish()` 必须在私有壳 `scratch.reset()` 析构完成后执行。任一世界快照不等或 `SourceControl` 不等立即触发进程内熔断 `s_private_circuit_open`，后续全部 `refused reason=circuit-open`。已尝试构建但 `called=false` 的拒绝路径也做 `before`/`after` 世界快照比对，发现世界变化同样熔断。

## 3. 虚拟前置语境规则（冻结，仅对 `Unequip` 生效）

### 3.1 输入变量写入（仅写私有壳 `variableValueSet`）

在私有壳 `activate(58453)` 与激活后检查全部通过之后、调用 `63595` 之前，对私有 `graph->variableValueSet` 的 `m_wordVariableValues`（按 `data->stringData->variableNames` 用 `name_index` 查下标并校验 `variableInfos` 类型，禁止硬编码变量索引）写入：

1. **动作前手型类型**：通过 `predict_on_private_shell` 新增的显式参数接收来自 `NativeQueryProbeContext` 的虚拟动作前左右手 `EquippedType`（调用方用现有纯函数 `hand_type` / `segment_context` 推导）：
   - 调用方计算 `virtual_pre_right_type` / `virtual_pre_left_type`：取 `segment_context(context.current_hands, context.hand_override ? optional{context.override_hands} : std::nullopt, context.source_drawn)` 的 `segment.hands`（即面板推导的收刀前手型 FormID 对：request 6 即 `virtual-hands=(560c2a4c,00000000)`，右手剑 type `1`、左手空 type `0`），每个 FormID 经现有 `hand_type(form_id)` 分类（0 → `0`，非零经 `equipped_type(form)`）。仅当需要进入 `Unequip` 分支时计算并校验；若任一返回 `EquippedType_Unknown` 负值，则拒绝 `private-pre-hand-unknown`，不调用 63595。
   - 写入私有 words：`iRightHandType = virtual_pre_right_type`、`iLeftHandType = virtual_pre_left_type`。
2. **装备占用字**：`iRightHandEquipped`、`iLeftHandEquipped` 在非 bool 整数类型时写入：非空手写对应手型 type 值，空手写 `0`（清除源图 S0 中 `iLeftHandEquipped=10` 的残留）。
3. **固定语境字**：`Input_Names[Sneak]`（`iIsInSneak`）写 0、`Input_Names[Locomotion]`（`iSyncIdleLocomotion`）写 0、`bIsInMT` 写 0（可选变量，不存在则跳过）、`i1stPerson`（查不到则尝试 `IsFirstPerson`，均无则跳过）写 0、`currentDefaultState` 写 1（武器就绪 settled 码）。bool 类型按变量类型写 `1`/`0` 整数 word。
   - 必需变量（`iRightHandType`、`iLeftHandType`、`iRightHandEquipped`、`iLeftHandEquipped`、`currentDefaultState`）缺失、不可读或类型越界：拒绝 `private-pre-word-missing`（先销毁私有壳再 `SourceControl::finish()`），**不调用 63595**。

### 3.2 私有 clone 成员绑定同步（仅限私有 clone 的 SM / MSG）

写完私有变量 words 后，为了让已存在的私有 clone 成员上的 `selectedGeneratorIndex` 和 `startStateId` 等绑定生效，遍历私有 `graph->activeNodes` 中 `nodeClone` 与 `nodeTemplate` 指针（或只读私有 clone 树，上限节点 8192），筛选 `node->cloneState == RE::hkbNode::CloneState::kClone` 且 `!shared_wrapper(*node)` 的节点：

- 仅对精确 vtable 为 `VTABLE_hkbStateMachine` 或 `VTABLE_hkbManualSelectorGenerator` 的**私有 clone** 节点，构造栈上局部 `RE::hkbContext ctx{}`（`ctx.character = &character`、`ctx.behavior = graph`、`ctx.eventQueue = character.eventQueue.get()`），调用 `s_bindings.chain(node, ctx, false)`（即原始 `0xAC1660` SyncBindings，`activation=false` 与引擎 `0xBC832A` 一致）。绝不直接对 `shared_wrapper` 或模板节点调 SyncBindings。
- **安全校验**：若调用后 `window.capture.failure` 非空立即 `refuse_loaded("sync-bindings-failed")`（先 `scratch.reset()` 再 `source_control.finish()`）。
- 边界说明：若 `1HM_UnequipMSG` 属于尚未激活的目标状态子树（不在当前私有 `activeNodes` / 私有 clone 树中），本轮不主动激活它（避免改变节点树结构），如实记录遍历结果；若 63595 在该子树上能按其私有 clone/模板默认或成员路径走到 `1HM_Unequip` 则计为成功，若因该子树未同步而未命中则如实归类为 L2 非命中，不在本轮扩大为图驱动。

### 3.3 私有 `Default_Behavior` 前置状态设置

在私有 clone 树（从私有 `graph->activeNodes` 的 `nodeClone` 出发，只遍历私有 `kClone` 非共享 wrapper 节点）中定位 `hkbStateMachine` 且 `node->name` 为 `"Default_Behavior"` 的**唯一**私有 clone（要求 `isActive == true`；若找到 0 个或多个，拒绝 `private-default-sm-missing` 或 `private-default-sm-ambiguous`，先销毁壳再 `finish()`），并做结构自校验：

1. 遍历 `sm->states`（`+0x90` data、`+0x98` count，要求 `count` 在 `1..64` 且数组可读），对每项 `StateInfo*` 读 `stateId`（`+0x68`，int32）和 `generator`（`+0x58`，非空可读节点），读 `generator` 的 `hkbNode::name`（`+0x38`，`hkStringPtr` 掩码 `& ~1` 有界读最多 256 字节）。
2. **自校验**：要求 states 集合同时包含 generator name `"Weap_Readied_Lean_Blend"`、`"Weap_UnequipModifierGenerator"`、`"MT_LeftHandOverride"` 三项（验证这确实是目标 `Default_Behavior`，防同名误中）；目标状态为 generator 名为 `"Weap_Readied_Lean_Blend"` 的那一项，取其 `stateId` 和数组下标 `target_index`。
3. **写前安全检查**：`sm->activeTransitions.size()`（`+0xB8`）必须为 `0`（若不为 0，`0xBC8336` 会优先读 activeTransitions 而忽略 `currentStateID`，此时拒绝 `private-default-active-transitions` 以保证确定性）。只写当前私有 clone 的两个标量字段：
   - `currentStateID`（`+0x80`）= 查得的 `target_state_id`；
   - `currentStateIndexAndEntered`（`+0x102`，uint16）= `(原值 & 1) | (static_cast<uint16_t>(target_index) << 1)`（保留 entered 位）。
   - **不修改 `activeTransitions`（`+0xB0`）容器**，不修改 `states` 数组或任何模板内存。该私有壳在预测后立即 `scratch.reset()` 整体销毁。

## 4. 返回片段 `.hkx` 原始路径解析（只读共享模板树）

在 `predict_on_private_shell` 调用 `predict` 之前（对预测返回的候选名字尚不可知，故在拿到 `records` 后、在私有壳存活期内建立一次只读索引映射；索引只遍历**源图共享模板树**、不读私有壳成员，因此无悬空风险），对预测返回的所有 `name`（最多 16 个）建立只读索引：

- **索引来源**：从源世界图 `source_graph->rootGenerator` 及源图 `activeNodes[i].behavior` 发现的关联图 `rootGenerator` 开始遍历（只读共享模板树），沿已审计的 `hkbStateMachine`（`states` → `StateInfo+0x58`）、`hkbManualSelectorGenerator`（`+0x48`）、`hkbBlenderGenerator`（`+0x60` → `entry+0x30`）、`hkbModifierGenerator`（`+0x50`）、`BSCyclicBlendTransitionGenerator`（`+0x50`）、`hkbBehaviorReferenceGenerator`（`+0x50` 作为新图 seed）和 `hkbBlendingTransitionEffect`（`fromGenerator +0x60` / `toGenerator +0x68`）展开；限制图 ≤64、去重节点 ≤262,144、边 ≤524,288、单容器 ≤32,768，全部指针和 `hkStringPtr` 字符串经 VirtualQuery 跨页检查。
- **匹配规则**：对精确 `vtable == RE::VTABLE_hkbClipGenerator[0]` 的模板节点，读其 `node->name`（`+0x38`），若等于某条预测的 `name`，记录其 `animationName`（`+0x48` `hkStringPtr`）与 `animationBindingIndex`（`+0x70` uint16）。
- **结果字段**（`PrivatePredictionItem` 新增 `base_path`、`base_index`、`base_status` 字段，`phase=record` 打印 `base='<路径>' base-index=<n> base-status=<unique|ambiguous|unresolved>`）：
  - 不同 `animationName`（规范化小写、`/`→`\`）恰有 1 个 → `base_status=unique`，`base_path` 为原始路径（保留原始大小写），`base_index` 为该模板节点的 `animationBindingIndex`；
  - 多个不同路径 → `base_status=ambiguous`，`base_path` 打印最多 4 个候选（用 `;` 分隔），`base_index` 为第一个候选索引；
  - 0 个 → `base_status=unresolved`，`base_path` 为空，`base_index` 为 `-1`。

## 5. 日志格式（冻结）

沿用 `ANIMATION NATIVE PREDICTION` 前缀：

- `phase=gate`：与 v246 相同。
- `phase=scan`：保留 v246 字段，并追加 `virtual-context=enabled|off`（当 `query-event == "Unequip"` 时为 `enabled`，其余为 `off`）。
- 拒绝：`phase=refused ... mode=private-shell reason=<...> prediction-called=false query-event=...`（未实际调用 63595 时均无 `call`/`snapshot`）。
- 实际调用（每请求最多一次）：`phase=call` 保留 v246 字段，追加 `virtual-context=<on|off>`（仅当实际执行了 `Unequip` 虚拟语境写入与私有状态设置时为 `on`）；恰好一条 `phase=snapshot ... equal=<bool> changed=<...>`。
- `phase=record`：`seq=<i> name='<片段名>' base='<路径>' base-index=<n> base-status=<...> weight=0x... f1=0x... f2=0x... f3=0x... b0=0x..`。

## 6. 判据与停止规则（冻结）

只跑 B 档（`NativeQueryPredictionProbe=true`、`PanelClipProjection=true`）。

### 6.1 L1 安全与协议判据（硬判据）

- **P-1 身份与配置**：干净 v247 构建身份无 `+dirty`、含 `v247`；安装位 DLL/PDB/INI 哈希一致；日志实读开关正确。
- **P-2 协议自洽**：同一请求预测路径只出现 `refused` 或 `call`(+`snapshot`+`record`×N)，不混出；每次 `call` 恰配一条 `snapshot` 和 `min(count,16)` 条 `record`；`w0=` 0 条。
- **P-3 世界图零变化（核心硬判据）**：所有 `phase=snapshot` 必须 `equal=true changed=none`（含 `world-snapshot-equal=true`、`source-control-ok=true`），预测窗口内的 `phase=source-control when=after-cleanup` 必须全部 `outcome=stable`；全日志无 `circuit-open`。
- **P-5 进程安全**：`[E]` 0、exception 0、无崩溃/卡死，用户关包后世界动作正常。
- **L1 总判定**：P-1、P-2、P-3、P-5 全过 = **L1 PASS**；任一 `phase=snapshot equal=false` 或 `circuit-open` = **L1 FAIL**（立即停止，归档并回退到已验证的 v246 三件套）。

### 6.2 L2 预测结果判据（分类报告）

- **`Unequip`（本轮目标）**：
  - `L2-TARGET-CONSISTENT`：至少 1 次对 `Unequip` 的实际调用 `virtual-context=on` 且 `returned=true count>=1`，且至少一条 `phase=record` 满足 `name` 等于同请求面板投影选出的节点名（如 `1HM_Unequip`），或（`base-status=unique` 且规范化 `base` 路径等于同请求投影 `base` 路径，如 `animations\1hm_unequip.hkx`）。
  - `L2-DIVERGENT`：`Unequip` `returned=true` 有记录但名字和路径均不匹配同请求投影。
  - `L2-EMPTY-OR-REFUSED`：`Unequip` 调用后 `count=0` 或被 `private-pre-*` / `private-default-*` 拒绝（报告精确 reason 以区分）。
- **回归对照（`WeapOutLeftReplaceForceEquip` 与 `WeapEquip`）**：
  - `L2-REGRESSION-PASS`：若触发这两个事件的实际调用（`virtual-context=off`），其结果与 v246 一致（分别为 `Shd_Equip_1HMOut`、`DG_1hmEquip`）。未触发记 `NOT-OBSERVED`，不单独判失败。

**里程碑口径**：L1 PASS 且 `Unequip` 达到 `L2-TARGET-CONSISTENT`，判定为“**3B 在私有壳 + 虚拟前置语境下，对装备与收刀两类意图均能给出与面板私有图投影一致的片段预测，且对世界图零污染（L2 里程碑达成）**”；完整 3B 签收仍需后续补 W1/W2 世界参照与 OAR 替换绑定对照。

### 6.3 用户上机操作与停止规则

- 第三人称站稳、保持**右手剑 + 左手法术（左手无盾）**。
- 第 1 次开包：**卸下右手剑**（收剑，触发 `Unequip`）→ 面板保持打开约 2 秒 → 关包观察动作（提供本轮核心 `Unequip` 样本）。
- 第 2 次开包：装备一把武器（或左手装盾后卸盾）再做一次**收剑/卸下武器**（再补 1 次 `Unequip` 或装备对照）。
- 代码内置首次世界变化自动熔断。若出现 `phase=circuit-open`、崩溃、卡死、角色姿态或关包动作明显异常，立即正常退出游戏并保留日志交分析者。

## 7. 离线验证与归档要求

- 离线单测（既有 17 项全过；如新增纯逻辑状态映射/路径规范化函数补充用例）在 `/W4 /WX` 下通过，改动 TU 单 TU `/W4 /WX` 零警告编译。
- 提交后干净构建（VS18 CMake 4.x），确认 `plugin.h` 身份含 `v247` 且不含 `+dirty`；部署前备份当前 v246 三件套到新目录 `dist/deploy-backup-20261226-v246-v247pre/`。
- 上机归档到 `docs/diagnostics/native-query-v247-YYYYMMDD/`，并同步 `CHANGELOG.md`、`docs/README.md`、`docs/testing.md`、`docs/native-animation-query-feasibility.md`。
