# v248 预注册 · 独立 W1/W2 世界参照、图码修正与原始片段三方对照（`C-3B-WREF v1`）

> **状态：预注册已冻结；已实现与部署，待上机（代码 commit c3eb773，部署后文档 commit 不改判据正文；构建身份 CharacterPanel-scenegraph-v248-world-ref-20261227-c3eb773526-cl94faaed0c6-20261226T172654Z，DLL SHA-256 7D2801510B78F67BC2D99266BB6067DE0040874468C485C63FC0E37627F96943，部署包 dist/native-query-v248-20261227/，v247 回退备份 dist/deploy-backup-20261227-v247-v248pre/）。**
> 本文件经提交冻结后，§1–§7 正文与判据不得因实现困难或上机结果而修改；如实现中发现代码事实与本文不符导致无法编译或无法安全执行，必须停止实现并另起修订契约，不得私改判据。
> 基线：v247（`C-3B-PRIV-CTX v1`，HEAD `9ee7fa6`）已达成 L1 PASS 与「预测与面板私有图投影 P 一致」的 L2 里程碑（见 [`native-query-v247-20261226/README.md`](../native-query-v247-20261226/README.md) 与补充审计 [`engine-63595-semantics.md`](../native-query-v247-20261226/engine-63595-semantics.md)）。本契约的判据与上机流程为全新独立预注册。

## 1. 背景、研究问题与本轮边界

### 1.1 为什么需要本轮（避免同源循环论证）

- v247 的 `Unequip` 预测输入（事件名 `panel-event`、手型 `segment_context(panel_hands, override_hands, projected_drawn).hands`）与对照基准（面板私有图投影 P）**共享了同一套面板编排输入**，只证明了「给定相同输入，63595 与 P 选片一致」，没有证明 63595 预测的就是非暂停世界真实动作片段。
- 补充复核还发现三处必须修正/明确的事实：
  1. v247 把 597 IDLE 条件码（`equipped_type`/`hand_type`，法术按学派为 `12..16`）误写进了图变量 `iLeftHandType`（图码 `GraphHandType` 法术应为 `9`）；实测源图 `iRightHandEquipped=1`、`iLeftHandEquipped=9`（法术）/`10`（盾）均为图码。v247 因 `iLeftHandType=12` 被 MSG 夹取到子项 `11`（恰好也是 `1HM_Unequip`）而结果未跑偏，但机制不严谨。
  2. v247 归档曾把 `ANIMATION DECISION decision=accepted-handover` 当作关包后世界实际播放，复核已确认它是面板内部交接（`state.root` 为摄影棚克隆图），不是 W1 世界参照；当前日志没有非暂停世界单动作的独立片段记录。
  3. v247 每次预测墙钟耗时约 `38–49 s`，已定位为 `index_template_clip_paths` 在遍历全模板树时每个字段读取都单独触发一次 `VirtualQuery` 系统调用（数百万次 syscall），而非私有壳激活或 `63595`（`63595` 本身仅 `12–34 µs`）。每次预测卡 40 秒会让任何多轮上机测试不可操作。

### 1.2 研究问题

在保持 v247 私有壳隔离、锁与快照夹逼、熔断机制完全不变的前提下：

1. 修正虚拟语境写入的图码为 `GraphHandType`，并把 `Unequip` 预测的消费输入去面板化（意图事件固定为 `"Unequip"`，动作前手型 FormID 取 `context.previous_hands` 而非 P 的 `override_hands`/`projected_drawn`）；
2. 用新增的纯只读非暂停世界片段追踪器（`NativeQueryWorldRefProbe`），以 `IsUnequipping` 上升沿自动切分并记录**关包非暂停世界主动收鞘（W1-Sheath）**的过程片段与后续**稳定待机（W2）**；
3. 消除模板路径索引的 `VirtualQuery` 墙钟瓶颈。

验证：**3B 对 `Unequip` 的原始片段预测（规范化原始 `.hkx` `base` + `playbackSpeed` 方向符号）是否与非暂停世界主动收鞘 W1 的主过渡段一致**，并且预测端到端不再出现数十秒卡顿。

### 1.3 本轮明确不做的范围（防止过度声明）

- 本轮按可行性 §3.3 定位为**探索性 W1 对齐与三方对照轮**：要求同一次独立冷启动游戏会话内至少 `2` 个有效 W1-Sheath 参照与 `2` 个有效 `Unequip` 预测样本；**不宣称**正式 3B 签收（正式签收要求的「每个声明方向至少 3 次独立冷启动 × 每次 2 次有效重复」留给后续契约）。
- 本轮只声明支持以下单一动作前起手域：**第三人称、站立非潜行、右手单手持剑（图码 `1`）且处于持出状态、左手法术（图码 `9`）、无盾牌**。不开放潜行、左手盾/近战、双持、弓/弩、双手武器矩阵。
- OAR 替换层只做**纯只读记录与分类报告（L3）**，不在本轮设 PASS 一票否决（OAR 随机变体无法强制复现时按可行性 §3.3 降级到已证明层级）；**严禁调用 OAR 条件重评估接口 `evaluate_condition` 或任何会写 OAR 变体历史/触发替换重算的接口**。产品层分工假定为：3B 提供原始过渡片段选择，最终播放文件由 OAR 替换链决定（该分工需本轮 L3 数据检验）。
- 本轮不做 N0（关预测）/N1（开预测）跨进程对照；列入正式签收轮。

## 2. 不变原则与 L1 边界（冻结）

1. **作用域**：虚拟前置语境只作用于 `Unequip` 查询分支（`query_event == "Unequip"` 且 `query_event_id >= 0`，见 §3.1 对该分支触发的定义）。非 `Unequip` 事件严格沿用 v246/v247 的 S0 路径：`virtual_context_used = false`、不写私有变量、不做额外 `SyncBindings`、不改私有 `Default_Behavior` 当前状态。
2. **世界图只读与锁/快照顺序**：沿用 v247 全部机制：
   - 世界环境前置同 v247（`PanelClipProjection=true`、`UI->GameIsPaused()`、`s_window == nullptr`、隔离黑名单、`preflight_authored` + `private_active_nodes` 检查）；
   - `before` 快照在 `updateLock` 内采集 → 释放锁执行私有壳预测 → 短暂重持 `updateLock` 采 `after`；
   - `SourceControl::finish()` 必须在私有壳 `scratch.reset()` 析构完成之后执行；`refuse_loaded` 路径同样先 `scratch.reset()` 再 `source_control.finish()`；
   - `before`/`after` 快照不等或 `SourceControl` 不等立即触发进程内熔断 `s_private_circuit_open`；已尝试构建但 `called=false` 的拒绝路径同样做 `before`/`after` 比对。
3. **禁止的状态推进**：预测路径禁止 `DispatchEvent`/`Update`/`UpdateGraph`/`Generate`/`UpdateActiveNodes`（私有 clone 与引擎内部 `SyncBindings` 除外）。不得主动激活未激活子树来改变图拓扑。
4. **L1「世界图零变化」的诚实定义**：与 v247 相同并明确披露边界——指 `phase=snapshot` 既有监控字段 `equal=true changed=none` + 预测窗口 `phase=source-control when=after-cleanup outcome=stable` + 无 `circuit-open` + 无崩溃/卡死且关包后世界动作正常。**已知引擎边界（见 `engine-63595-semantics.md` §7）**：63595 内部的 `0xC29FD0`/`0xBC8260` 会对未克隆而映射回共享模板节点的 MSG/SM 调用 `SyncBindings(false)`，改写其 `selectedGeneratorIndex`/`startStateID` 等绑定成员；这些成员不在既有 `phase=snapshot` 逐字段比对白名单内，后续真实世界激活子树时会被激活 SyncBindings 覆盖。本轮**不改动**快照白名单，仅如实披露，判读时不得把 L1 表述为「全部模板成员字节绝对未动」。

## 3. 预测侧改动规范（`native_query_probe.cpp` / `panel_clip_projection*`）

### 3.1 `Unequip` 查询事件与图码输入（仅 `Unequip` 去面板化）

- **事件触发与 `query_event`**：探针仍在现有 `probe_equipment_request` 请求点运行。仅当该请求的查询意图属于 `Unequip`（即现有逻辑选出的 `query_event` 候选恰为 `"Unequip"`，见下）时进入本轮 `Unequip` 分支：
  - 触发判定规则（写死，替代 v247 的 `panel-event` 首选顺序，仅限 `Unequip`）：先按现有 `context.panel_event`（若非空）与回退 `event`（若 `event_id >= 0`）计算候选事件名——若 `context.panel_event == "Unequip"` 则候选为 `"Unequip"`；若 `context.panel_event` 不是 `"Unequip"`（例如面板编排选了别的目标事件）但回退 `event->c_str() == "Unequip"`，或本请求本身就是卸右手武器动作（`context.action_name == "unequip"`）且能通过 `unkA0` 查到 `"Unequip"`，也归入 `Unequip` 分支。统一归结为**唯一确定性判据**：`bool want_unequip = (context.panel_event == "Unequip") || (!context.action_name.empty() && context.action_name == "unequip") || (event && *event == "Unequip");` 其中 `event` 是 `probe_prediction_call` 已持有的默认对象解析事件参数（与 v247 现有回退分支用的是同一个 `event` 变量，请直接复用，不要新造）；若 `want_unequip` 为真则本轮强制查询 `"Unequip"`，`query_source` 固定输出 `intent-fixed-unequip`；若 `want_unequip` 为假则完全走 v247 原有 `query_event` 选择逻辑（`panel_event` 优先、回退 `event`），`query_source` 保持 v247 原值不变。
  - 当 `want_unequip == true` 时：`query_event` 固定赋为 `"Unequip"`；`query_event_id` 用项目现有 `lookup_map_slot(reinterpret_cast<std::uintptr_t>(&db->unkA0), first_qword(&name))` 对 `RE::BSFixedString("Unequip")` 查 `graph->projectDBData->unkA0`（与现有 `panel-event` 查询同一表同一函数）：读到 `pid >= 0` 则采用；查不到或 `pid < 0` 则拒绝 `reason=private-intent-event-unmapped`（`prediction-called=false`）。
  - `phase=scan` 的 `virtual-context` 字段：`query_event == "Unequip"` 时为 `enabled`，其它事件为 `off`（保持 v247 语义）。`phase=scan` 其余字段（含 `query-source` 的现有引号样式）保持 v247 原样不动。
- **虚拟动作前手型 FormID 来源（去 P 同源化）**：
  - 取 `context.previous_hands[0]`（右手 FormID）与 `context.previous_hands[1]`（左手 FormID）；**禁止使用** `override_hands`、`projected_drawn`、`segment_context(...)` 的 `segment.hands`、`panel_hands` 或 `graph_left`/`graph_right`（后者是 P 的 segment 手型码）作为虚拟图码来源。
  - 预注册唯一合法性规则：若 `!context.has_previous` 或 `context.previous_hands[0] == 0`（动作前右手无装备，无法构成「卸下右手剑」动作前语境）→ 拒绝 `reason=private-pre-hand-source-missing`（`prediction-called=false`），不调 63595。
  - `context.source_drawn` 仅记录/核对（实测均为 `true`），不作为额外拒绝条件。
- **FormID → `GraphHandType` 图码转换（必须新增纯函数 + 单测）**：
  - 将现有 `read_equipment_hands`（`panel_clip_projection.cpp:624-651`）中的**单个 FormID → `GraphHandType`** 分类逻辑抽成可在 policy 头测试的纯接口（建议形式：`panel_clip_projection_policy.h` 提供纯函数 `graph_hand_type_from_kind(std::optional<int> weapon_type, bool is_spell, bool is_scroll, bool is_light, bool is_shield)` 或等价清晰的参数结构体 `HandItemKind`，再由 `panel_clip_projection.cpp` 的运行时薄包装从 `TESForm` 提取这些标志后调用；函数命名实现自定，但纯映射函数必须放 policy 头可被 `tests/panel_clip_projection_test.cpp` 直接包含测试）：
    - FormID `0` → `e_empty(0)`（纯映射调用方传 `form == 0` 直接给 `e_empty`）；
    - `TESObjectWEAP`：`WeaponTypes` `kOneHandSword(1)..kStaff(8)` 与 `GraphHandType::e_sword(1)..e_staff(8)` 数值一致直接映射；`kCrossbow(9)` → `e_crossbow(12)`；
    - 法术（`Spell`）或卷轴（`Scroll`）→ `e_magic(9)`（与现有 `read_equipment_hands` 保持一致，Scroll 也归 `9`）；`Light`（火把）→ `e_torch(11)`；
    - 盾牌（`TESObjectARMO::IsShield()`）→ `e_shield(10)`；
    - 其它/无法识别 → `GraphHandType::e_unavailable(-1)`。
  - 两手单 FormID 分类后，**调用现成的 `graph_hands(...)`**（`panel_clip_projection_policy.h:65`）做双手武器占手归一化。
  - 若归一化后的任一 `GraphHandType` 为 `e_unavailable`（负值）→ 拒绝 `reason=private-pre-hand-unknown`（`prediction-called=false`），不调 63595。
  - **严禁在写入 `i*Type`/`i*Equipped` 图变量时调用 `equipped_type`/`hand_type`（597 码）**。597 码只允许继续出现在既有 `condition-sources`/`virtual-context` 诊断日志里。
- **写入私有 `variableValueSet` words**（沿用 v247 按 `name_index` 查 `variableNames` + 校验 `variableInfos` 类型为 bool/int8/int16/int32 的机制，禁止硬编码下标）：
  - 必需 5 变量（缺失/不可读/类型越界 → 拒绝 `reason=private-pre-word-missing`）：`iRightHandType`、`iLeftHandType`、`iRightHandEquipped`、`iLeftHandEquipped`、`currentDefaultState`；
  - 写入值：
    - `iRightHandType = pre_right_graph_type`、`iLeftHandType = pre_left_graph_type`（均为归一化后的 `GraphHandType` 整数值）；
    - `iRightHandEquipped = (pre_right_graph_type != 0 ? pre_right_graph_type : 0)`、`iLeftHandEquipped = (pre_left_graph_type != 0 ? pre_left_graph_type : 0)`（即非空写图码、空写 `0`）；
    - `currentDefaultState = 1`（武器就绪 settled 码）；
  - 可选变量（存在且类型合法才写，缺失跳过）：`Input_Names[Sneak]`（`iIsInSneak`）`=0`、`Input_Names[Locomotion]`（`iSyncIdleLocomotion`）`=0`、`bIsInMT`（或 `Input_Names[In_Move_Template]`，沿用 v247 现有写法）`=0`、`i1stPerson`（查不到回退 `IsFirstPerson`）`=0`。bool 类型按 `1/0` 写整数 word。
- **`SyncBindings(false)`、`Default_Behavior` 私有 clone 当前状态定位与写入、写后 `window.capture.failure` 检查**：**逐字沿用 v247 契约 §3.2 与 §3.3**，拒绝 reason 保持不变（`sync-bindings-failed`、`private-default-sm-missing`、`private-default-sm-ambiguous`、`private-default-active-transitions`）：
  - 目标 `Default_Behavior` 私有 clone 仍按 generator name 自校验三项（`Weap_Readied_Lean_Blend`、`Weap_UnequipModifierGenerator`、`MT_LeftHandOverride`）并把目标状态设为 `Weap_Readied_Lean_Blend` 对应 `stateId` 与 `target_index`，`+0x80` 写 `stateId`、`+0x102` 写 `(old & 1) | (uint16_t(target_index) << 1)`（前提 `isActive` 且 `activeTransitions.size()==0`）。
- **日志拒绝 reason 输出规则**：`private-pre-*`、`private-default-*`、`private-intent-*` 与 `sync-bindings-failed` 在 `phase=refused` 日志的 `reason=` 中必须**原样输出**（不叠加 `private-shell-` 前缀）；其余 v246/v247 拒绝 reason 保持原前缀规则不变。

### 3.2 预测日志新增/变更字段（格式写死）

统一前缀 `ANIMATION NATIVE PREDICTION`：

- `phase=scan`：保留 v247 全部字段与格式（含 `virtual-context=enabled|off` 与原有 `query-source` 字段），不修改原字段顺序与引号。
- `phase=call`：保留 v247 全部字段与格式（含 `returned`、`count`、`virtual-context=on|off` 以及原有 `elapsed-us`），在**该行末尾**依次追加（严格按以下字段名与顺序，格式占位符类型与值对应）：
  ` pre-graph-types=(%d,%d) pre-equip-types=(%d,%d) pre-hands=(%08x,%08x) hand-source=%s load-us=%llu activate-us=%llu context-us=%llu predict-us=%llu index-us=%llu total-shell-us=%llu`
  （实现用 fmt 格式串对应写法：` pre-graph-types=({},{}) pre-equip-types=({},{}) pre-hands=({:08x},{:08x}) hand-source={} load-us={} activate-us={} context-us={} predict-us={} index-us={} total-shell-us={}`。）
  - `pre-graph-types` / `pre-equip-types`：本次实际写入的归一化后右手/左手图码（`pre-equip-types` 为写入 `Equipped` 的值即非空图码或 `0`）；非 `Unequip`（`virtual-context=off`）时这两个元组固定打印 `(0,0)`、`pre-hands=(00000000,00000000)`、`hand-source=none`，各计时字段照常打印真实耗时（非 Unequip 的 `context-us=0`）。`hand-source` 在 `Unequip` 分支取 `previous`（v248 只从 `previous_hands` 取）。
  - 计时字段单位均为微秒（`std::chrono::steady_clock` 差值，`uint64_t`）：`load-us`（私有壳构造/`load_project` 完成）、`activate-us`（`activate(58453)` 与激活后检查完成，自 `load` 终点起算）、`context-us`（`apply_unequip_private_context` 耗时，非 Unequip 为 `0`）、`predict-us`（63595 调用耗时，与既有 `elapsed-us` 同源）、`index-us`（`index_template_clip_paths` 耗时）、`total-shell-us`（从进入私有壳构建前到 `index_template_clip_paths` 结束、`scratch.reset()` 之前的累计耗时）。在 `PrivateShellPrediction` 结构体中新增相应 `std::uint64_t` 字段返回给探针。
- `phase=snapshot`：与 v247 完全相同（`equal={} changed={}`）。
- `phase=record`：与 v247 完全相同：
  `seq=<i> name='<片段名>' base='<路径>' base-index=<n> base-status=<unique|ambiguous|unresolved> weight=0x... f1=0x... f2=0x... f3=0x... b0=0x..`
  - **语义勘误声明（不改日志标签）**：`weight` 字段的 32 位 float 在引擎中实为 **`clip->playbackSpeed`**（方向判据必须用它的符号：`>0` 正放、`<0` 倒放）；`f1` 为路径主权重（`meta+0`）；`f2` 为次级权重（`meta+4`）；`f3` 为起始 localTime 偏移（**不是时长**）；`b0` 为 `(flags & 4) != 0`。
  - `base_status` 仍严格只有 `unique`、`ambiguous`、`unresolved` 三种，语义与 v247 完全相同。
- 协议不变式：不在 `phase=gate|scan|call|snapshot|record|refused` 之外新增任何 `ANIMATION NATIVE PREDICTION` 的 `phase=` 类型（计时全部并入 `phase=call`）。

### 3.3 `index_template_clip_paths` 性能修复（纯只读等价优化）

- 在 `predict_on_private_shell` **单次调用局部作用域**内为只读校验建立已提交内存 region 缓存（记录已用 `VirtualQuery` 确认为 `MEM_COMMIT` 且无 `PAGE_GUARD | PAGE_NOACCESS` 的 `[BaseAddress, BaseAddress + RegionSize)` 区间；读取范围完全落在任一缓存区间内即直接判定可读，否则调 `VirtualQuery` 校验并缓存新区间）。
  - **严禁跨请求静态/全局缓存 `VirtualQuery` region**（防止私有内存释放复用导致陈旧缓存）；region 缓存随单次 `predict_on_private_shell` 调用销毁。
  - 缓存未命中时的 `VirtualQuery` 检查仍须完整覆盖跨页区间（未覆盖部分继续查 `VirtualQuery`）。
- 遍历子容器（`sm->states`、MSG `generators`、Blender `children`）时：先一次性检查整段指针数组 `[entries, entries + count*sizeof(void*))` 可读，再用 `memcpy` 拷入局部缓冲遍历，**消除循环内对每个 `entries[i]` 和每个字段偏移重复调 `read_at_offset`→`VirtualQuery`**。节点头（一次校验覆盖所需字段最大偏移，例如读 `+0x70` bindingIndex 时一次确认 `0x78` 字节可读）同样遵循「先一次性验证区间可读，再在已验证区间直接读字段」，不得每 4/8 字节一次 `VirtualQuery`。`hkString` 读取可按 64 字节块验证可读后用指针扫描至 NUL 或上限（已验证块内直接读字节）。
- 遍历的边类型、图/节点/边/子数组上限（`64 / 262144 / 524288 / 32768`）、字符串上限、`vtable == RE::VTABLE_hkbClipGenerator[0].address()` 精确匹配、`wanted` 集合去重、`summarize_clip_base` 规范化与 `unique`/`ambiguous`（最多 4 候选 `;` 分隔）/`unresolved` 语义**全部保持与 v247 完全一致**。只为 `wanted` 中实际出现的名字建索引（`wanted` 最多 16 个）。
- 结果中只存 `std::string` 与整数等值类型，绝不保存游戏内存指针跨调用使用。

## 4. 只读世界参照采样器 `NativeQueryWorldRefProbe`（W1/W2 采集）

### 4.1 开关与挂点

- INI 键：`[Experiment]` 下的 `NativeQueryWorldRefProbe`（`ini.GetBoolValue("Experiment", "NativeQueryWorldRefProbe", false)`），默认 `false`。
  - 在 `settings.cpp` 读取、`settings.h` 提供 `[[nodiscard]] bool native_query_world_ref_probe();`、日志启动处照其它 `EXPERIMENT setting ...` 样式输出 `NativeQueryWorldRefProbe=` 开关值。
- 挂点：`src/render/renderer.cpp` `post_ui_draw` 中 `player = RE::PlayerCharacter::GetSingleton()` 非空块内、`sample_world_equip`（约 167 行）之后调用 `animation::behavior_graph::sample_world_ref_probe(*player)`（新建 `src/animation/behavior_graph/world_ref_probe.h` / `.cpp` 与纯函数头 `world_ref_probe_policy.h`，并在 `CMakeLists.txt` 显式 sources 中登记）。
- 开关为 `false` 时入口第一行立即返回，零副作用。本探针**只在非暂停时工作**：入口检查 `RE::UI::GetSingleton()` 非空且 `!ui->GameIsPaused()`；若 `GameIsPaused()` 为 true，把内部状态标记为 `was_paused = true` 后返回（不采样、不打印）。
- **严禁**调用 `DispatchEvent`/`Update`/`UpdateGraph`/`Generate`/`NotifyAnimationGraph`/`SetGraphVariable*`/`evaluate_condition` 或任何写接口；**严禁**触碰私有壳 `s_window`/`window` 或 F7 `SourceTimeline` 状态。本采样器与 F7 记录器、`ClipActivateWatch`、`WorldEquipProbe` 完全独立（测试 INI 中它们必须关闭）。

### 4.2 世界图身份与锁/读取纪律

- 只从玩家自身 `player.GetAnimationGraphManager(manager)` 取 `manager->GetRuntimeData().activeGraph` 索引 `manager->graphs` 的第 3 人称默认图（核对逻辑参照 `native_query_probe.cpp` `fill_prediction_gate`）：
  - 要求 `manager` 有效、`activeGraph < graphs.size() && graphs.size() <= 64`、`graph != nullptr`；
  - 校验 `graph->holder == &player`、`graph->behaviorGraph != nullptr`、`graph->projectName` 非空；
  - **绝不使用**面板 `state.root`、摄影棚 `NiNode` 或投影 `characterInstance` 推导采样图。
- 内存与锁纪律（严格禁止放锁后解引用任何游戏内存指针）：
  - 所有指针与结构字段读取前用 `VirtualQuery`（`MEM_COMMIT`、非 `PAGE_GUARD|PAGE_NOACCESS`）做只读校验；
  - **所有**游戏内存解引用（图变量 words、clip 字段、`bound` 字符串查表）以及 OAR `GetCurrentReplacementAnimationInfo(clip)` 纯 getter 调用都在**持有 `updateLock` 的短临界区内完成**，并把结果立即拷贝进局部 POD/`std::string` 快照结构（最多 `128` 个 clip）。已核实 OAR `GetCurrentReplacementAnimationInfo`（`OpenAnimationReplacer` `src/ModAPI.cpp:10-39`）为纯只读 map 查询、0 条件求值、0 日志、0 变体写入，允许在该短锁内调用并当场拷走字符串；`logger::info` **严禁在 `updateLock` 内调用**，所有日志格式化与输出都在释放 `updateLock` 之后对局部快照副本执行。
  - `variableNames` 下标按名字解析（可用 `RE::hkbCharacterStringData` 现有成员或 `name_index` 逻辑；为减少锁内字符串比较开销，允许在非暂停首帧/图指针或 `variableNames.size()` 变化时解析一次下标并缓存整数值，之后每帧在锁内只做下标范围检查与 word 读取）。
  - 为 OAR 只读信息在 `src/animation/oar/hooks.h/.cpp` 新增纯只读包装函数（返回纯 `std::string` 字段的结构体，如 `path`、`variant`、`mod`、`submod`、`project`、`api_available`），内部仅调用 `s_animations->GetCurrentReplacementAnimationInfo(clip)` 并立即拷贝字符串（`c_str()` 判空）；**不得改动 `world_clip_report` 现有输出格式**。

### 4.3 采样字段与图变量读取（只读）

- clip 字段（仅遍历 `behaviorGraph->activeNodes` 中 `nodeClone != nullptr` 且精确 `vtable == RE::VTABLE_hkbClipGenerator[0].address()`（或与 `src/animation/oar/hooks.cpp:1367` 相同的 `RE::hkbClipGenerator::VTABLE[0].address()`，二者同地址，按仓库可编译写法）的节点，最多取 `128` 个；超过 128 只取前 128 并在该行 `truncated=` 标 `true`）：
  - `binding-index`：`clip->animationBindingIndex`（`+0x70`，uint16）；
  - `name`：`clip->name.c_str()`（`+0x38`）；`base`：`clip->animationName.c_str()`（`+0x48`）；`bound`：`animation_binding_name` 查到的字符串；日志输出前对这四个字符串清洗：仅保留 ASCII `0x20..0x7E` 且非单引号 `'` 的字符（保留 `\`、`/` 与大小写）；`base` 与 `name` 与 `bound` 非空检查按实际字符串（若 `base` 为空也照实打印 `base=''`，判据处理）；
  - `speed`：`clip->playbackSpeed`（`+0x64`，float），以 `{:.4f}` 打印；
  - `local-time`：`clip->localTime`（`+0xF0` 成员 `clip->localTime`；若 CommonLib 编译可用，仓库 `hooks.cpp:1377` 已在用），以 `{:.4f}` 打印；
  - `mode`：`static_cast<int>(clip->mode.get())`（整数：`0` single、`1` looping）；
  - `flags`：`clip->flags`，打印 `0x{:02x}`；
  - OAR 字段：`oar-path`、`oar-variant`（`info.variantFilename`）、`oar-mod`（`info.modName`），取 `GetCurrentReplacementAnimationInfo(clip)` 返回值字符串清洗后输出（API 不可用或空时打印空字符串 `''`，不打印 `<missing>` 以免误判非空）。
- 图变量（按名查下标 + 校验类型为 bool/int8/int16/int32 后从 `variableValueSet` words 读整数 word；查不到、不可读或类型不符返回 `-1`）：
  - `r-type`：`iRightHandType`；`l-type`：`iLeftHandType`；`r-eq`：`iRightHandEquipped`；`l-eq`：`iLeftHandEquipped`；`cds`：`currentDefaultState`；`iuneq`：`IsUnequipping`；
  - `drawn`：`Util::actor_weapon_drawn(player)`（`0` 或 `1`；在释放 `updateLock` 后基于局部 `RE::Actor&` 读取，与 `source_drawn` 现有调用方式一致）；
  - `wstate`：`player.AsActorState() ? static_cast<int>(player.AsActorState()->GetWeaponState()) : -1`（在锁外读取）。

### 4.4 分段、状态机与日志格式（写死精确格式，供离线脚本机器解析）

日志统一前缀：`WORLD REF PROBE`。

**内部状态**：
- 维护上一帧非暂停快照 `prev_snapshot`（含全部标量字段与活动 clip 列表，每个活动 clip 记录其匹配键 `(node_id, norm_base(base))` 与本次进入时刻 `enter_time`（`steady_clock::time_point`））。
- 状态变量：`bool was_paused = true`（初始为 true 使首个非暂停帧走 baseline 分段）、`bool in_segment = false`、`uint64_t segment_id = 0`（每次开新段前 `+1`，故首段为 `1`）、`uint64_t seq = 0`（进程内全局递增行序号，每打印一行 `seq` 先自增或用当前值后自增——统一约定：每条打印的日志行取 `++seq`，首行 `seq=1`）、`uint64_t segment_lines = 0`、`uint64_t global_lines = 0`、`steady_clock::time_point segment_start_time`、`steady_clock::time_point last_change_time`、`bool idle_emitted_for_current = false`。
- 若某帧非暂停但图无效（§4.2 校验不过）：本帧直接返回（不打日志、不更新 `prev_snapshot`），并设 `was_paused = true`（使下次图恢复有效时以 `pause-resume` 开启新段，避免跨图/跨场景混段）；同时 `in_segment` 状态在下次开新段时重置。
- **开新段操作 `open_segment(trigger_source, snapshot_for_start, curr_after_edge_or_same)`**（统一封装）：
  1. `segment_id += 1`，`segment_lines = 0`，`in_segment = true`，`trigger_source_current = trigger_source`，`idle_emitted_for_current = false`；
  2. 先把**旧活跃表中所有尚在的 clip** 若属于上一段且该段需要收尾——**简化规则（写死）**：切换段时**不打旧段的 `clip-exit`**（避免跨段归属混乱；旧段最后一个已知状态已由该段最后的 `clip-exit`/`idle-stable` 记录，新段的 `pre-clip` 独立完整列出起点 clip 集合，因此世界活跃栈完整性由新段 `pre-clip` 无缝承接！），直接清空旧活跃表（但保留每个 `(node_id, norm_base(base))` 的原始 `enter_time` 映射吗？**不保留**——新段从 `snapshot_for_start`（即上升沿前一帧或暂停恢复首帧）重建初始「段内已见集合」，其成员的 `enter_time` 初始化为 `now`（段起点时刻），若它在段内一直存续未触发 `clip-enter` 也没关系，因为它已作为 `pre-clip` 记录在段首，而主过渡段只从 `clip-enter` 提取（段首已存在的待机 clip 本就不该是过渡段，若段首已存在非待机 clip 说明上段遗留未消退，预注册不把它当本次新过渡段！这条最干净！））；
  3. `segment_start_time = now`（单调时钟当前时刻）、`last_change_time = now`；
  4. 用 `snapshot_for_start` 打印 1 条 `phase=segment-start`（`t-ms=0`、`trigger-source=trigger_source_current`、标量取 `snapshot_for_start`），随后为 `snapshot_for_start` 中的每个活动 clip 按 `(node_id, norm_base(base))` 排序打印 `phase=pre-clip`（`t-ms=0`、`trigger-source` 同上，标量取 `snapshot_for_start`，clip 字段取该 pre-clip 快照值）；
  5. 初始化「当前已见键集合」`seen_keys` = `snapshot_for_start` 的键集合（用于后续帧差分），并把 `prev_snapshot` 设为 `snapshot_for_start`。

**每帧非暂停且图有效时的执行顺序（写死，保证无遗漏无重复）**：

1. 读取得到局部快照 `curr`（含当时的 `now`）。
2. **分支 A：`!in_segment` 或 `was_paused == true`**（首次运行/从暂停或图失效恢复）：
   - 调用 `open_segment("pause-resume", curr, now)`（用 `curr` 自身作为段首快照）；
   - `was_paused = false`；
   - **本帧不再做差分**（因为 `curr` 已全部作为 `pre-clip` 列出），`prev_snapshot = curr` 并返回。
3. **分支 B：检测 `IsUnequipping` 上升沿**：当 `prev_snapshot.iuneq >= 0 && curr.iuneq > 0 && prev_snapshot.iuneq == 0`（严格 `0 -> 正数` 上升沿；`iuneq < 0` 变量缺失时不触发）：
   - 用 `prev_snapshot`（上升沿前一帧快照，真正动作前状态）作为 `snapshot_for_start` 调用 `open_segment("is-unequipping-rise", prev_snapshot, now)`；
   - `was_paused = false`；
   - **紧接着用刚初始化的 `seen_keys`（= `prev_snapshot` 键集）与 `curr` 做一次正常帧差分**（见步骤 5 的差分逻辑，但不更新 `prev_snapshot` 的标量到下一帧前——直接执行完步骤 5 后令 `prev_snapshot = curr` 并返回）。这样：`prev_snapshot` 里没有而 `curr` 里新出现的收鞘 clip 会在**本帧当帧**打出 `clip-enter`（`t-ms=0` 或 `now - segment_start_time` 毫秒）；`prev_snapshot` 里存在而 `curr` 里仍存在的 clip 已在 `pre-clip` 列出、不再重复 `clip-enter`。逻辑完全闭合！
4. **分支 C：普通帧（无切分）**：直接对 `prev_snapshot` 与 `curr` 做步骤 5 的差分，令 `prev_snapshot = curr` 并返回。
5. **差分与稳定锚点逻辑（作用于当前 `segment`）**：
   - 计算 `prev_snapshot` 的键集 `K_prev` 与 `curr` 的键集 `K_curr`（键 = `(node_id, norm_base(base))`）；
   - 新增键（在 `K_curr` 不在 `K_prev`）：按 `(node_id, norm_base)` 升序为每个新增键打印一条 `phase=clip-enter`（标量与 clip 字段均取自 `curr` 中该项，`t-ms = max(0, ms_since(segment_start_time, now))`），并在内部记录该键的进入时刻 `enter_time_map[key] = now`（**注：键在 `K_curr` 且也在段首 `pre-clip` 里时不算新增，所以段首已存在的 clip 不会重复 `clip-enter`；若某键先退出（打 `clip-exit`）后又进来，因它已不在 `K_prev` 中会再次正常打 `clip-enter` 并刷新 `enter_time_map`！**）；
   - 消失键（在 `K_prev` 不在 `K_curr`）：按 `(node_id, norm_base)` 升序为每个消失键打印一条 `phase=clip-exit`（标量与 clip 字段取**它最后一次出现时的快照**即 `prev_snapshot` 中该项，`t-ms = max(0, ms_since(segment_start_time, now))`），`lived-ms` 取 `max(0, now - enter_time_map[key])`（若 `enter_time_map` 没有该键——理论上不会，段首 `pre-clip` 成员也已写入 `enter_time_map[key] = segment_start_time`——兜底用 `t-ms`），随后从 `enter_time_map` 移除该键；
   - 若新增键数 + 消失键数 `> 0`：`last_change_time = now` 且 `idle_emitted_for_current = false`；
   - 否则（无键变化）：若 `!idle_emitted_for_current` 且 `ms_since(last_change_time, now) >= 750` 且 `now - prev_stable_frame_counter` 满足「自 `last_change_time` 起连续无变化帧数 >= 30」（维护一个整数 `unchanged_frames`，每次有键变化清零、无变化 `+1`，判据写 `unchanged_frames >= 30`）：若 `curr` 活动 clip 非空，为 `curr` 中每个 clip（按 `(node_id, norm_base)` 升序）打印一条 `phase=idle-stable`（标量与 clip 字段取 `curr`，`t-ms` 同上，`truncated` 按是否超 128 截断）；打完后置 `idle_emitted_for_current = true`（若 `curr` 为空也置 `true`）。
- **行预算保护（在每次准备打印一行前统一检查）**：
  - 若 `global_lines >= 20000`：若尚未打印过 `budget-exhausted` 则打印 1 条 `phase=budget-exhausted` 并置 `global_lines = 20001`（表示永久休眠，后续所有行包括本条直接不再输出）；本采样器所有日志行输出函数统一在预算耗尽时静默丢弃。
  - 若 `segment_lines >= 600`：若本段尚未打印过 `budget-stop` 则打印 1 条 `phase=budget-stop` 并置 `segment_lines = 601`；本段后续所有行静默丢弃（内部 `seen_keys`/`prev_snapshot`/`idle` 状态仍正常更新，直到下次 `open_segment` 重置 `segment_lines = 0`）。
  - 正常行每打印一条：`global_lines += 1`、`segment_lines += 1`、`seq` 递增。

**精确日志行格式**（所有字段顺序与名称严格固定；字符串清洗为仅保留 `0x20..0x7E` 且非 `'` 字符）：

1. `phase=segment-start`（`trigger-source` 无单引号，取值 `baseline`?——本契约统一只用 `pause-resume` 与 `is-unequipping-rise` 两种 `trigger-source` 值，`pause-resume` 对应分支 A/B 之外的首次/恢复段，写死只用这两个字符串值！）：
   ```
   WORLD REF PROBE actor={:08x} segment={} seq={} phase=segment-start t-ms=0 trigger-source={} r-type={} l-type={} r-eq={} l-eq={} cds={} iuneq={} drawn={} wstate={} paused=0
   ```
   （`trigger-source` 取值仅为 `is-unequipping-rise` 或 `pause-resume`。）
2. `phase=pre-clip`（每段 0..N 条，紧跟 `segment-start`；`trigger-source` 为本段来源字符串；`r-type` 等标量取 `snapshot_for_start` 的标量值）：
   ```
   WORLD REF PROBE actor={:08x} segment={} seq={} phase=pre-clip t-ms=0 trigger-source={} r-type={} l-type={} r-eq={} l-eq={} cds={} iuneq={} drawn={} wstate={} paused=0 name='{}' base='{}' binding-index={} speed={:.4f} local-time={:.4f} mode={} flags=0x{:02x} bound='{}' oar-path='{}' oar-variant='{}' oar-mod='{}' truncated={}
   ```
3. `phase=clip-enter`（`t-ms` 为非负整数毫秒；`trigger-source` 为本段来源字符串；`r-type` 等标量与 clip 字段取自本行对应的当次采样快照）：
   ```
   WORLD REF PROBE actor={:08x} segment={} seq={} phase=clip-enter t-ms={} trigger-source={} r-type={} l-type={} r-eq={} l-eq={} cds={} iuneq={} drawn={} wstate={} paused=0 name='{}' base='{}' binding-index={} speed={:.4f} local-time={:.4f} mode={} flags=0x{:02x} bound='{}' oar-path='{}' oar-variant='{}' oar-mod='{}' truncated={}
   ```
4. `phase=clip-exit`（与 `clip-enter` 字段顺序完全一致，末尾追加 ` lived-ms={}`）：
   ```
   WORLD REF PROBE actor={:08x} segment={} seq={} phase=clip-exit t-ms={} trigger-source={} r-type={} l-type={} r-eq={} l-eq={} cds={} iuneq={} drawn={} wstate={} paused=0 name='{}' base='{}' binding-index={} speed={:.4f} local-time={:.4f} mode={} flags=0x{:02x} bound='{}' oar-path='{}' oar-variant='{}' oar-mod='{}' truncated={} lived-ms={}
   ```
5. `phase=idle-stable`（与 `clip-enter` 字段格式完全相同，仅 `phase=idle-stable`）：
   ```
   WORLD REF PROBE actor={:08x} segment={} seq={} phase=idle-stable t-ms={} trigger-source={} r-type={} l-type={} r-eq={} l-eq={} cds={} iuneq={} drawn={} wstate={} paused=0 name='{}' base='{}' binding-index={} speed={:.4f} local-time={:.4f} mode={} flags=0x{:02x} bound='{}' oar-path='{}' oar-variant='{}' oar-mod='{}' truncated={}
   ```
6. `phase=budget-stop` 与 `phase=budget-exhausted`（格式同 `segment-start`，仅 `phase=` 替换，其中 `budget-exhausted` 也带 `segment`（当前段号或 0）、`seq`、`t-ms=0`、`trigger-source`（当前段来源或 `pause-resume`）、各标量与 `paused=0`）。
   - `truncated` 字段为 bool，fmt 输出 `{}` 对应 C++ `bool` 会打印 `true`/`false`（离线解析两种都兼容 `true/false/1/0`）。

## 5. 离线判定规则（写死算法，禁止事后挑数据）

### 5.1 规范化函数（判据与离线脚本共用）

```python
def norm_base(path: str) -> str:
    p = (path or "").strip().replace("/", "\\").lower()
    while p.startswith(".\\"):
        p = p[2:]
    if not p:
        return ""
    if not p.startswith("animations\\"):
        p = "animations\\" + p.lstrip("\\")
    return p

def leaf_name(path: str) -> str:
    b = norm_base(path)
    return b.rsplit("\\", 1)[-1] if b else ""

def bits_to_float(hexstr: str) -> float:
    import struct
    v = int(hexstr, 16) & 0xFFFFFFFF
    return struct.unpack("<f", struct.pack("<I", v))[0]
```

（注：对不含目录分隔符的路径，上面 `norm_base` 自动补 `animations\` 前缀；对形如 `animations\...` 的路径保持不变。若某非标准子路径两边都不带 `animations\` 但带子目录，补 `animations\` 对两边一致适用，规范化幂等：`norm_base(norm_base(x)) == norm_base(x)`。）

### 5.2 非待机片段判定（只用于从 segment 内识别过渡段，绝不用于筛掉 segment）

- 待机/常驻基底 `.hkx` 叶名白名单（小写叶名精确匹配）：
  `IDLE_LEAF_EXACT = {"mt_idle.hkx", "1hm_idle.hkx", "mlh_idle.hkx", "2hm_idle.hkx", "idle.hkx"}`
- `is_transition_candidate(base, mode)` 为真当且仅当：
  - `norm_base(base)` 非空；
  - `leaf_name(base)` 不在 `IDLE_LEAF_EXACT` 中；
  - `leaf_name(base)` 不以 `"mt_idle"` 开头、不以 `"scar_"` 开头。
  - 判定只看叶名，不用 `mode` 过滤（`mode` 字段仅报告）——**严禁**在 segment 级筛选中使用 `is_transition_candidate`（它只用于 segment 内部从 `clip-enter` 列表中找过渡候选）。

### 5.3 合格 W1-Sheath segment 提取（`S_W1`）

对日志中每一个 `segment` 值分组：

1. 该组首行必须为 `phase=segment-start`，且 `paused=0`、`trigger-source` 属于 `{"is-unequipping-rise", "pause-resume"}`；若不符合则属于 P-2 协议 FAIL（见 §6.2）。该组所有 `phase=pre-clip` 行必须紧跟在 `segment-start` 之后（在任何 `clip-enter`/`clip-exit`/`idle-stable`/`budget-stop` 之前）。
2. **只按 `segment-start` 行的段首动作前起手字段筛选（绝不用段内 `clip-enter`/`clip-exit` 的 `base`/`oar-path`/`name` 筛选 segment）**：
   - 若 `segment-start` 满足 `r-type == 1` 且 `l-type == 9` 且 `r-eq == 1`：归入「起手合格候选段」，继续第 3 步；
   - 否则：归入 `OUT-OF-SCOPE-SEGMENT`（记录其 `segment` 号与起手元组，在报告中透明列出，不计入 `S_W1`，也不判 FAIL）。
3. 对「起手合格候选段」，仅当其 `trigger-source == "is-unequipping-rise"` 时参与 W1 提取（`pause-resume` 段无上升沿锚点，直接记 `OUT-OF-SCOPE-NOT-RISE` 透明列出、不进 `S_W1` 也不判 FAIL）。
4. 对 `trigger-source == "is-unequipping-rise"` 的起手合格段：
   - 提取该段全部 `phase=clip-enter` 行，保留满足 `is_transition_candidate(base, mode)` 的行；
   - 对每条这样的 `clip-enter`（用 `(node_id, norm_base(base), t-ms, seq)` 标识这一次进入实例；`clip-exit` 按「同段、`norm_base` 相同、`t-ms >= enter.t-ms` 且 `seq > enter.seq` 的最近一条 `clip-exit`」配对——同一键若有多次进入则按顺序一一配对第 j 次 enter 与第 j 次 exit）：
     - 若配对到 `clip-exit`：持续时长 `dur = max(exit.lived_ms, exit.t_ms - enter.t_ms)`；
     - 若未配对到 `clip-exit`：取 `dur = 该段所有日志行（含 idle-stable）的最大 t-ms - enter.t_ms`（若结果 `< 0` 取 0）；
   - 候选集 = 上述实例中 `dur >= 250`（毫秒）的实例；
   - 若候选集为空 → 该段判为 **`W1-NO-TRANSITION`**（记入起手合格 W1 的明确失败信号，不得静默丢弃）；
   - 主过渡段 = 候选集中 `t-ms` 最小者，若并列 `t-ms` 取 `seq` 最小者；同最早 `t-ms` 的其它并列候选一并放入 `w1_candidates` 列表报告。
   - 合格 W1 记录包含：`segment`、`main_base = norm_base(...)`、`main_speed = float(主过渡行 speed)`、`main_oar_path`、`main_bound`、`w1_candidates`。

### 5.4 合格预测样本提取（`S_PRED` 与 `OUT-OF-SCOPE-PRED`）

对每个请求的 `ANIMATION NATIVE PREDICTION` 输出块（用 `request=` 与相邻 `phase=scan` 关联）：

- `phase=scan` 若存在，读其 `query-event`（格式按现有行解析）与 `virtual-context`：
  - 若 `phase=scan` 的 `virtual-context == "off"`：归入回归对照（§5.6），不进 `S_PRED`。
  - 若 `phase=scan` 的 `virtual-context == "enabled"`（即 `query-event == "Unequip"`）：
    - 若该请求出现 `phase=refused`（`prediction-called=false`）：
      - 若 `reason` 属于 `private-pre-*`、`private-default-*`、`private-intent-*` 或 `sync-bindings-failed` → 记为 **`PRED-CONTEXT-REFUSED`**（L2 明确失败信号）；
      - 若 `reason == "circuit-open"` → L1 FAIL；
      - 其它环境前置拒绝 `reason`（如 `not-paused` 等）→ 记为 `ENV-REFUSED` 计数并在报告列出，**不进 `S_PRED`**（不单独判 FAIL，但要求 §6.4 样本数达标）；
    - 若该请求出现 `phase=call`：解析行末 `virtual-context` 与 `pre-graph-types=(r,l)`：
      - 若 `virtual-context != "on"` 或 `(r, l) != (1, 9)` → 归入 `OUT-OF-SCOPE-PRED`（透明记录其 `pre-graph-types` 与 `virtual-context`，不计入 `S_PRED` 也不判 FAIL；**唯一排除理由为调用前即已确定的图码输入不属本轮声明域**，与预测输出无关）；
      - 若 `virtual-context == "on"` 且 `(r, l) == (1, 9)` → **无条件进入 `S_PRED`**，收集同请求紧随的 `phase=record` 行（应有 `min(count, 16)` 条，数量不符按 P-2 协议 FAIL）。

### 5.5 L2 一致性判据（原始 `.hkx` 资源层 + `playbackSpeed` 方向）

- 当 `S_W1` 非空且全部 `main_base` 一致、方向符号一致时，令参考主键 `B = S_W1[0].main_base`，参考方向符号 `sign_w = sign(S_W1[0].main_speed)`（`sign(>0)=+1`，`sign(<0)=-1`）。
- 单次 `S_PRED` 样本 `p` 匹配参考 `(B, sign_w)` 当且仅当以下全部成立：
  1. `p.returned == true` 且 `1 <= p.count <= 4`；
  2. `p` 的 `phase=record` 中至少存在一条满足：
     - `base-status == "unique"`；
     - `norm_base(base) == B`；
     - `s = bits_to_float(weight)`（即引擎 `playbackSpeed`）满足 `s != 0.0` 且 `sign(s) == sign_w`；
     - `bits_to_float(f1) > 0.0`。
- 若 `p` 不满足上述匹配，按以下子类记录（均属于 L2 明确失败信号）：
  - 若 `p.count == 0` 或 `p.returned == false` → `L2-EMPTY`；
  - 若 `p.count > 4` → `L2-OVERBROAD`；
  - 若 `p` 的 `record` 中某条的 `name` 或 `norm_base(base)` 等于**同请求 P 投影选片**（从日志 `PANEL CLIP PROJECTION actor=... request=<相同 request>` 行的 `phase=dispatch` 或含 `node='...'`/`base='...'` 的选片汇总行提取该请求 P 选出的片段 `node` 与 `base`；若同请求存在多条取 `phase=dispatch` 主选片行）但不等于 `B` → `L2-P-ONLY-NOT-W1`；
  - 其余 → `L2-DIVERGENT-W1`。

### 5.6 回归对照（`WeapOutLeftReplaceForceEquip` 与 `WeapEquip`）

- 对 `phase=scan` 中 `virtual-context == "off"` 且 `query-event` 为 `'WeapOutLeftReplaceForceEquip'` 或 `'WeapEquip'` 的请求，若其实际调用（`phase=call` 且 `returned=true count>=1`）：
  - `WeapOutLeftReplaceForceEquip` 的 `record` 中应含 `name == 'Shd_Equip_1HMOut'`（若该条 `base-status=unique` 还应 `norm_base(base) == norm_base('Animations\\Shd_Equip_1HMOut.hkx')`）；
  - `WeapEquip` 的 `record` 中应含 `name == 'DG_1hmEquip'`（`norm_base(base)` 对应 `animations\1hm_equip.hkx`）。
  - 若触发了任一类且不符合上述期望 → 判 `L2-REGRESSION-FAIL`（属于 L2 明确失败信号）；若两类均未触发（或触发了但未实际调用而被环境拒绝）→ `L2-REGRESSION-NOT-OBSERVED`（本轮允许，不判 FAIL）；若触发且符合 → `L2-REGRESSION-PASS`。

## 6. 预注册判据（PASS / FAIL / NOT-OBSERVED）

### 6.1 测试 INI（B 档扩展，无 A 档）

安装位 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\CharacterPanel.ini` 必须满足（判读核对日志开头开关行与归档 INI 文件 SHA-256）：

- `[Experiment]`：
  - `IndependentGraph=off`
  - `PanelClipProjection=true`
  - `PanelClipProjectionShell=separate`
  - `PanelClipProjectionModeGate=looping`
  - `NativeQueryProbe=true`
  - `NativeQueryPredictionGateProbe=true`
  - `NativeQueryPredictionProbe=true`
  - `NativeQueryWorldRefProbe=true`（本轮新增）
  - `SourceTimeline=off`（字符串，**严禁**写 `false`）
  - `ClipActivateWatch=false`
  - `WorldEquipProbe=false`
- `[Diagnostics]`：
  - `DetailedAnimationTrace=true`

### 6.2 L1 安全与协议判据（硬判据）

- **P-1 身份与配置**：
  - 日志插件身份含 `v248` 且不含 `+dirty`；
  - 安装位 `CharacterPanel.dll`/`CharacterPanel.pdb`/`CharacterPanel.ini` SHA-256 与部署归档清单一致；
  - 日志实读 INI 开关与 §6.1 一致。
- **P-2 协议自洽**：
  - `ANIMATION NATIVE PREDICTION` 仅出现 `phase=gate|scan|call|snapshot|record|refused` 六种 phase，`w0=` 出现 0 次；
  - 对每个请求：若出现 `phase=call`，则恰有 `1` 条 `call`、紧随 `1` 条 `phase=snapshot`、再紧随 `min(count, 16)` 条 `phase=record`（`count` 取 `call` 行字段），且无 `phase=refused`；若出现 `phase=refused`（`prediction-called=false`），则该请求无 `call`/`snapshot`/`record`；
  - 每条 `phase=record` 的 `base-status` 属于 `{unique, ambiguous, unresolved}`；
  - 每条 `WORLD REF PROBE` 行 `paused=0`；每个 `segment` 的日志行**恰以 1 条 `phase=segment-start` 开始**（段内首行，且全段只有 1 条 `segment-start`），紧随其后的是 0..N 条 `phase=pre-clip`，再往后只允许 `clip-enter`/`clip-exit`/`idle-stable`/`budget-stop`；全日志 `segment` 号随日志顺序单调不减；`phase` 取值仅限 `segment-start`、`pre-clip`、`clip-enter`、`clip-exit`、`idle-stable`、`budget-stop`、`budget-exhausted`（`budget-exhausted` 作为进程最后一行允许出现在任意段尾）。同一 `segment` 内 `clip-exit` 不得违反基本因果（对应键要么在 `pre-clip` 出现过、要么在该 `exit` 之前有过同段 `clip-enter`，否则记 P-2 FAIL）。
- **P-3 世界监控零变化**：
  - 所有预测 `phase=snapshot` 均 `equal=true changed=none`（且对应 `call` 行 `world-snapshot-equal=true`、`source-control-ok=true`）；
  - 全日志所有 `phase=source-control when=after-cleanup`（前缀 `PANEL CLIP PROJECTION`）均 `outcome=stable`（且至少出现 1 条）；
  - 全日志 `circuit-open` 字符串出现 0 次。
- **P-5 进程安全**：日志中 `[E]` 错误行 0、`exception` 0（大小写不敏感的 `exception` 匹配排除源码正常词——按日志级别/明确异常文本核对）、SKSE 目录无对应时段新 `.crash` 文件、无卡死强杀；用户能正常关包并正常操作角色至主动退出游戏（或明确反馈关包后动作正常）。

### 6.3 工程性能判据（E-1，硬判据但语义独立于世界污染）

- 每条 `phase=call` 的计时字段满足：`index-us >= 0` 且 `index-us < 1000000`（单次模板路径索引 `< 1 s`），`total-shell-us < 5000000`（私有壳单次构建+预测+索引总耗时 `< 5 s`）。
- 至少出现 1 条 `phase=call` 才能判 `E-1 PASS`；若没有任何 `phase=call`（全拒绝）则 `E-1` 记 `NOT-OBSERVED`。

### 6.4 L2 与 L3 判据

- **L2 总判定**（三选一：`L2-W1-PASS` / `L2-W1-FAIL` / `L2-NOT-OBSERVED`）：
  - **明确失败信号（出现任一即 `L2-W1-FAIL`，不能用补跑消除）**：
    1. 存在起手合格（`segment-start` 的 `r-type=1, l-type=9, r-eq=1`）且 `trigger-source=is-unequipping-rise` 的段被判为 `W1-NO-TRANSITION`；
    2. 合格 `S_W1` 中存在 `main_speed == 0` 的样本（`W1-ZERO-SPEED`）；
    3. `S_W1` 非空且所有 `main_base` 不全部相等（`W1-HETEROGENEOUS`），或 `main_speed` 的正/负符号不全部一致（`W1-DIRECTION-HETEROGENEOUS`）；
    4. `S_W1` 非空（已能提供一致参考 `(B, sign_w)`）且 `S_PRED` 非空，其中**任一** `p` 不满足 §5.5 的匹配条件（出现 `L2-EMPTY`/`L2-OVERBROAD`/`L2-P-ONLY-NOT-W1`/`L2-DIVERGENT-W1` 任一）；
    5. 出现任何 `PRED-CONTEXT-REFUSED`；
    6. 回归对照被判 `L2-REGRESSION-FAIL`。
  - **样本充分性与总判**：若未触发上述任一明确失败信号：
    - 要求 `|S_W1| >= 2`（至少 2 个合格 W1-Sheath 样本）且 `|S_PRED| >= 2`（至少 2 次 `pre-graph-types=(1,9)` 且 `virtual-context=on` 实际调用的 `Unequip` `phase=call`），且满足第 4 条的匹配条件已对所有 `S_PRED` 成立（当 `S_W1` 非空提供 `B` 时）；
    - 满足以上全部条件 → **`L2-W1-PASS`**；
    - 否则（`|S_W1| < 2` 或 `|S_PRED| < 2`，且无明确失败信号）→ **`L2-NOT-OBSERVED`**（待证/样本不足；可在同一构建下按 §6.6 继续补采，不修改判据、不抹除已有日志）。
  - **P 三方并列对照（报告必填）**：对每次 `S_PRED` 请求列出同请求 `P` 投影选出的 `node`/`base`（能提取到则列），统计 `P == W1`、`Pred == W1`、`Pred == P` 的情况，仅作透明展示，主判据以上面写死的规则为准。
- **L3 OAR 只读对照与 W2 衔接（分类报告，不影响本轮 PASS/FAIL）**：
  - 对每个 `S_W1` 样本主过渡段：报告 `main_base`、`main_oar_path`（W1 实际播放替换路径）、`main_bound`，与同轮 `S_PRED` 命中 `record` 的 `base` 及 P 侧同 `base` 的替换路径（若日志有）对照，机器初判分类：`L3-OAR-MATCH`（`main_oar_path` 非空且与对照替换路径规范化后相同）/ `L3-OAR-VARIANT-DIFF`（同一模组/目录前缀但变体文件不同）/ `L3-OAR-PATH-DIFF`（非空但不同资源路径）/ `L3-OAR-NATIVE`（`main_oar_path` 为空）/ `L3-UNOBSERVED`（缺对照数据）。报告中列出 `oar-variant`/`oar-mod` 供解释变体差异，L3 不参与本轮总 PASS/FAIL。
  - **W2 衔接对照**：列出每个 `S_W1` segment 内第一条 `idle-stable` 批次全部行的 `base`/`oar-path`/`speed` 列表（收鞘后右手空+左法术的稳定世界待机栈），如实报告是否出现非待机过渡残留或明显异常层。

### 6.5 总体判定优先级

1. **L1 FAIL**：若 P-1、P-2、P-3、P-5 任一项 FAIL，则本轮总判定为 **`FAIL (L1)`**。其中一旦出现 `phase=snapshot equal=false` 或 `circuit-open`，立即停止测试、退出游戏、保留日志并回退到已验证的 v247 三件套（备份目录以 §7.3 实际部署创建的 `dist/deploy-backup-20261227-v247-v248pre/` 为准）。
2. **L1 PASS 但 E-1 FAIL**：总判定为 **`FAIL (E-1 performance)`**（已采到的 L2 数据照常报告作参考，但不判本轮通过）。
3. **L1 PASS 且 E-1 PASS**：
   - `L2-W1-PASS` → 本轮 **`PASS (C-3B-WREF v1)`**：宣告达成「3B 在私有壳上基于去面板化的动作前图码语境预测 `Unequip`，其原始 `.hkx` 片段与 `playbackSpeed` 方向和非暂停世界主动收鞘 W1 参照一致（探索轮 ≥2 W1 × ≥2 预测样本），且对世界监控字段零污染、模板路径索引墙钟瓶颈消除」。**仍明确声明**：完整 3B 正式签收尚需后续做每方向 3 次独立冷启动 × 2 次有效重复的正式契约，以及扩展 OAR 替换与手型矩阵验证。
   - `L2-W1-FAIL` → 本轮 **`FAIL (L2)`**（给出具体失败子类与日志行号证据；若 L1 安全无虞，可不回退 DLL，是否修复另起契约）。
   - `L2-NOT-OBSERVED` → 本轮 **`NOT-OBSERVED (L2)`**（缺有效样本，非已发生的预测错误；可在同构建下按 §6.6 继续补采同一判据要求的样本，严禁修改判据）。

### 6.6 上机操作流程与停止规则（用户照此执行）

- **准备姿态**：启动游戏（一次冷启动会话完成本轮），读入常用测试角色存档，切换到**第三人称**，站立非潜行。装备固定为**右手单手剑 + 左手法术（左手绝不拿盾、不拿匕首/火把）**。测试期间不更换武器或法术，不调 OAR 设置。
- **第 A 部分：采 2 次非暂停世界主动收鞘 W1（关包状态做）**
  1. 确认背包/面板关闭。若右手剑当前未拔出，按游戏正常拔刀/收刀键把右手剑**拔出到持出状态**，站稳等 **2 秒**。
  2. **第 1 次 W1 收鞘**：在**关包非暂停状态**按游戏正常收鞘/收刀键把右手剑收回（触发收鞘），收鞘后**原地不动等 4 秒**（让收鞘动画完整播完并进入稳定待机）。
  3. 再按拔刀/收刀键把右手剑**重新拔出到持出状态**，原地站稳等 **2 秒**。
  4. **第 2 次 W1 收鞘**：再按收鞘/收刀键把右手剑收回，原地不动等 **4 秒**。
- **第 B 部分：采 2 次开包卸右手剑预测（背包操作）**
  1. 先确保右手剑仍在装备槽里（A 部分只是收鞘并未卸下装备；若已卸下请重新装备）。若剑未持出，按拔刀/收刀键拔出，站稳 1 秒。
  2. **第 1 次开包预测**：按你平时测试开背包（或打开角色面板背包视图，与 v247 测试时相同方式），在背包里**卸下右手剑**（触发 `Unequip` 面板请求），**保持面板/背包打开约 2 秒**，然后关闭，原地等 2 秒观察动作。
  3. 把右手剑**重新装备并确保拔出到持出状态**，站稳 2 秒。
  4. **第 2 次开包预测**：再次打开背包，**卸下右手剑**，保持打开约 **2 秒**，然后关闭，原地等 2 秒观察动作。
- **补充与诚实报告**：若中途某次操作失误（如误按、左手误切装备），**如实告知分析者哪一步有误**；在未触发 L1 FAIL 或 L2 明确失败信号的前提下，可额外多做 1–2 次标准「关包收鞘（等 4 秒）」或「开包卸右手剑（停 2 秒）」以补足样本数。测试完成后正常退出游戏，回复「已测完」。
- **停止规则**：若出现崩溃、卡死、角色姿态或关包后动作明显异常，立即正常退出游戏并保留日志，说明现象。

## 7. 实现、验证、部署与归档要求

1. **离线验证（`/W4 /WX`）**：
   - 改动 TU（含新增 `world_ref_probe.cpp`、`panel_clip_projection.cpp`、`native_query_probe.cpp`、`hooks.cpp`、`settings.cpp`、`renderer.cpp` 等）单 TU `/W4 /WX` 零警告编译通过；
   - 既有离线测试全部通过：`tests/native_query_probe_test.cpp`（17 项）、`tests/native_query_policy_test.cpp`（10 项）、`tests/panel_clip_projection_test.cpp`；
   - 新增纯逻辑单测至少覆盖：
     a) FormID/道具类别 → `GraphHandType` 映射（剑 `1`、匕首 `2`、斧 `3`、锤 `4`、双手剑 `5`、双手斧 `6`、弓 `7`、法杖 `8`、法术 `9`、卷轴 `9`、盾 `10`、火把 `11`、弩 `12`、空手 `0`、未知 `-1`）与 `graph_hands` 双手占手归一化（特别断言法术为 `9` 而非 597 码 `12..16`）；
     b) 若把 `norm_base` / 叶名待机排除 / `is_transition_candidate` 放在 C++ `world_ref_probe_policy.h` 中作为 `inline` 纯函数，则对它们写单测（规范化幂等、`mt_idle.hkx`/`MLh_Idle.hkx`/`Scar_xxx` 排除、`1HM_Unequip.hkx`/`DG` 对应 `1hm_equip.hkx` 保留）；若离线判据用 Python 实现，C++ 侧对应的键规范化函数也用同一规则并有单测；
     c) 既有 `summarize_clip_base` / `canonical_clip_path_lower` 单测原样通过（验证性能优化未改输出语义）。
2. **干净提交与构建**：
   - 先 commit 代码与测试（不 push，排除 `extern/CommonLibSSE` 与 `build/`/`dist/` 临时文件），确认 `git status --porcelain` 为空后 configure（`-DCHARACTER_PANEL_BUILD_LABEL=v248-world-ref-20261227`）并 `cmake --build build --config Release`；
   - 验证二进制 identity 含 `v248` 且**不含 `+dirty`**。
3. **部署与备份**：
   - 部署前确认 `SkyrimSE.exe` 未运行；把当前 v247 安装位三件套备份到 `dist/deploy-backup-20261227-v247-v248pre/` 并校验备份哈希；
   - 把新 `CharacterPanel.dll`/`CharacterPanel.pdb` 复制到 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\`，并按 §6.1 修改安装位 `CharacterPanel.ini`（保留 INI 其它所有键与段落格式，仅按 §6.1 增改必要键）；
   - 部署后复核安装位 dll/pdb/ini SHA-256，并保存三件套与 `MANIFEST.txt` 到 `dist/native-query-v248-20261227/`（记录 commit、完整 identity、SHA-256、备份路径与回退命令）。构建完成后另做一个小的文档 commit 把本契约顶部状态行改为「已实现与部署，待上机」并附构建 identity/哈希（**不得改动 §1–§7 任何判据与流程正文**）。
4. **上机后归档（测试完成后）**：归档原始日志与 INI 到 `docs/diagnostics/native-query-v248-20261227/`，写离线判读脚本按 §5/§6 逐条复算并给出精确行号证据与 README 报告，同步 `CHANGELOG.md`、`docs/README.md`、`docs/testing.md`、`docs/native-animation-query-feasibility.md`、`docs/independent-behavior-graph.md` 当前进展句。实现部署阶段**不要**提前在文档里写测试 PASS/FAIL 结果。
