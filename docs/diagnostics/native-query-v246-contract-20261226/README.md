# v246 预注册 · 3B 独立私有壳预测（C-3B-PRIV v1，2026-12-26）

**状态：已上机（2026-12-26），L1 PASS（P-1..P-5 全部满足）；P-6 为 2 CONSISTENT + 1 EMPTY。** 归档见 [native-query-v246-20261226](../native-query-v246-20261226/README.md)。 本契约冻结目标、调用入口、隔离边界、判据与停止规则。

## 1. 背景与核心判断

- **v243-B（FAIL，R-4）**：在真实世界图上调用 32696 一次（`ShdEquip`，外部 event-id 21）返回 `count=2` 并伴随主行为图 `changed=prng`。
- **v244-B（INCONCLUSIVE）**：仅扫描 activeNodes 与部分模板树的 admission 触发 `template-truncated=true`（512 局部容器上限），0 调用。
- **v245-B（协议 PASS，方向性证据，[归档](../native-query-v245-20261226/README.md)）**：scan-only 下 5 条 gate-ok 全被拒绝、0 调用；局部上限提高到 32,768 后 `template-truncated=false`（实测最大 `state` 数组 975），但闭包内 `randomTransitionEventID` 只有 `{91,398,402}`。
- **后续离线反汇编与 HKX 审计（依据见 v245 归档附录）**：
  1. `0xBC8260` 在比对 `randomTransitionEventID` 前，先用**当前递归上下文 `hctx->behavior` 的 `eventIDMap`** 把外部事件 ID 映射为该图的**局部事件 ID**，而 `hctx->behavior` 在遍历中会随图/关联图切换，静态预扫描无法可靠复现。
  2. 存在**与事件 ID 无关**的 PRNG 推进路径：`startStateMode==kRandom(2)` 的状态机经 `0xADE960` 选择初始随机状态时调用同一 `0xADECA0`；另有未审计的条件虚调用 `[vtable+0x18]`。
  3. 被推进的 PRNG 是 `character->behaviorGraph` 的伪随机数状态（`graph+0x78` 对象的 `+4` dword）。消耗随机数是预测器完成随机分支/随机起始状态选择的**内在动作**。
- **推论**：在真实世界图上做 32696/63595 预测并要求世界 PRNG 不变，机制上不可实现；但预测本身并未被判不可行——应把调用放到**独立私有壳**上，让预测消耗私有图的 PRNG，同时严格保证真实世界图零变化。

## 2. 研究问题与本轮范围

研究问题：**在本次查询专用的独立私有壳（独立 `hkbCharacter` 内嵌于 `BShkbAnimationGraph` 壳 + 独立私有 `hkbBehaviorGraph`）上调用引擎预测函数，能否在不改变真实世界图任何被监控状态的前提下，返回非空且与盾牌装备意图相符的片段列表？**

本轮是“私有壳预测可达性与世界图零污染”验证，**不直接等同于 3B 完整通过**：3B 完整通过还需要把预测结果与同窗口世界参照 W1/W2 和投影结果做语义/绑定比对（见 §7 后续阶段）。

## 3. 调用入口与 ABI（冻结）

### 3.1 直接调用 63595，不构造伪造 manager

32696（`0x53FD20`）的调用链为 `32696 → 63374（加 manager 锁、按 idx 取 graph、复制 projectName）→ 63595（0xBB31B0）`；32696 拿到 63595 写出的原始 0x20 记录后，只是额外调用 `0x537D50` 把字符串名转换为两个内部元数据指针（原日志的 `w0`/`w1`），并丢弃字符串名。

v246 因此直接调用 **63595**，不构造伪造 `BSAnimationGraphManager`、不依赖全局 `0x3138D50`：

- 函数指针类型：`using PredictOnGraph = bool (*)(RE::BShkbAnimationGraph*, RE::BSScrapArray<RE::BSFixedString>*, RE::BSScrapArray<PrivatePredictionClipRecord>*);`，使用 `REL::ID(63595)`。
- 参数 1（`rcx`）：独立私有壳的 `RE::BShkbAnimationGraph*`（注意不是私有 `hkbBehaviorGraph*`；63595 内部检查 `graph+0x200` 的 `projectDBData`，再用其 `+0xC8` 表解析字符串事件名，然后调 `63859(graph+0xC0, &ids, sink)` 走预测核心）。
- 参数 2（`rdx`）：请求事件字符串容器，仅含 1 个事件字符串，`reserve(1)` 后 `push_back`。
- **查询事件选择（每个 gate-ok 请求只查 1 个事件、最多调用 1 次 63595）**：
  1. **首选 `panel-event`**（如 `WeapOutLeftReplaceForceEquip` 416、`Unequip` 144、`WeapEquip` 2）——它是面板意图分析后要派发的目标动作事件，与同一请求私有图投影（`PANEL CLIP PROJECTION`）的事件 1:1 对应，也是 3B “预测指定动作片段”的目标。前提：非空且能在项目 `ProjectDBData+0xA0`（`unkA0`）事件映射表查到非负 ID。
  2. **回退 `default-object` `event`**（43645 解析结果，如 `ShdEquip` 21）——仅当 `panel-event` 为空或映射不到非负 ID 时使用；`event` 本身也非负有效才允许回退，否则拒绝 `query-event-unavailable`。
  3. 日志在 `phase=scan` / `phase=refused` / `phase=call` 中记录实际查询字符串 `query-event`、其外部 ID `query-event-id` 和来源 `query-source`（`panel-event` 或 `default-object`），并同时保留 `event`/`event-id`（default-object）与 `panel-event` 字段以便区分。
- 参数 3（`r8`）：本地 `RE::BSScrapArray<PrivatePredictionClipRecord>` 输出容器，`reserve(16)`。

### 3.2 原始记录布局（0x20 字节）

由适配器槽 5（`0xBC72E0`）写入：

```cpp
struct PrivatePredictionClipRecord
{
    RE::BSFixedString name;              // +0x00 片段名 BSFixedString
    float weight;                        // +0x08 节点权重 [clip+0x64]
    float f1;                            // +0x0C meta 权重/时间分量
    float f2;                            // +0x10 meta 分量
    float time_offset;                   // +0x14 时间偏移或时长分量
    std::uint8_t flag;                   // +0x18 ([node+0x73] & 4) != 0
    std::array<std::uint8_t, 7> pad;     // +0x19 未由引擎写入，日志不读
};
static_assert(sizeof(PrivatePredictionClipRecord) == 0x20);
```

- 日志每条最多打印前 16 条记录：`name`（在容器析构前通过 `c_str()` 读取复制为 `std::string`）、`weight`、`f1`、`f2`、`time_offset` 的 IEEE-754 位模式（`0x........`）以及 `flag`（`0x00`/`0x01` 整数）。
- **字符串与容器所有权（已核实反汇编）**：`BSScrapArray` 布局为 allocator `+0x00`、data `+0x08`、capacity `+0x10`、size `+0x18`（与引擎 `0xCC6890` 一致）。引擎写入每个记录时先 `reserve`/扩容（`0xCC6890` 只搬字节），再用 `0xCEC680` 拷贝构造 `name`（引用计数 +1）。调用方 CommonLib `~BSTArray` 的 `release()` → `clear()` 会对 `size()` 个已写元素调用 `~BSFixedString()`（release8 = `REL::ID(69192)`，RVA `0xCED9A0`，与引擎清理函数 `0xCEC740` 同体）减引用，随后 `~BSScrapArrayAllocator` 释放缓冲。
- 实现中把 `name` 复制为 `std::string` 后存入返回结构体，`records` 局部容器在 `scratch`（私有壳）析构**之前**离开作用域并析构（先声明后析构顺序保证），不手动 `free` 引擎字符串指针。`pad` 未初始化字节不参与任何比较或日志输出；`item.flag` 日志输出为 `& 0xFF` 整数。

## 4. 私有壳构造、初始化与隔离保护（冻结）

### 4.1 复用 `panel_clip_projection` 既有隔离设施

为避免绕开已上机验证的共享模板保护（`clone_thunk`、`sync_bindings_thunk`、`default_update_thunk`、`linked_update_thunk` 与 OAR `clip_activate` 私有路由），私有壳的建立、激活与预测调用必须在 `src/animation/behavior_graph/panel_clip_projection.cpp` 内部完成，对外暴露一个内部函数（声明在 `panel_clip_projection.h`），形如：

```cpp
PrivateShellPrediction predict_on_private_shell(
    RE::BShkbAnimationGraph const& source,
    std::string_view event_name, std::uint32_t actor_id, std::uint64_t request);
```

强制约束：

1. **前置条件**：运行时 AE 1.6.1170；`s_installed` 且全部隔离 detour `hook_intact`、`shared_callbacks_intact()`、`projection_route()` 非空；`s_window == nullptr`（不可嵌套在投影 `RebuildScope` 内）；UI `GameIsPaused()`；源图 `holder` 非空、`projectDBData`、`rootGenerator`、`variableValueSet`、`characterInstance.projectData`、`setup->animationSkeleton` 等齐全；`hkMemoryRouter` 与 TLS monitor 可用。任一不满足即返回 `status=refused` 及明确 `reason`，**绝不调用 63595**。
2. **作用域保护**：函数内部创建独立的局部 `Window`（与 `standing_transition_clip` 的 `Window` 隔离，不复用外部投影状态），并同时持有：
   - `RebuildScope rebuild_scope(window)`（设置 `s_window=&window`，使 `update_active_nodes_thunk`/`sync_bindings_thunk`/`clone_thunk` 对本私有根生效）；
   - `oar::clip_activate::ProjectionScope clip_scope(window.capture)`（使私有图 clip 激活走原生私有激活路径，不进入 OAR 替换）。
   这两个作用域必须覆盖私有壳**激活 + 63595 调用**全程，直到函数退出前才析构（`window.armed` 保持 `false`，`capture_clip` 不捕获、不写 playback trace）。
3. **加载与匹配**：使用与 `standing_transition_clip` 完全相同的候选路径顺序（race `behaviorGraphs[sex].model`、race `behaviorGraphProjectNames[sex]`、race `rootBehaviorGraphNames[sex]`、stringData 重建路径，最多 4 个候选）和 `load_project (63585, ..., false)` 尝试；匹配条件与 `standing_transition_clip` 相同（`loaded`、`candidate_character.projectData == project`、`shell.projectDBData == source.projectDBData`、`candidate_graph->data == source_graph->data`、`candidate_graph->rootGenerator == source_graph->rootGenerator`、绑定集指针一致）。不匹配的候选立即析构尝试下一个；全部失败返回 `refused`。
4. **不共享校验（黑名单）**：激活前必须确认：
   - `scratch->isolated()`（`holder`、`physicsWorld`、`characterInstance.world` 全空）；
   - 私有 `character.eventQueue` 非空且 `!= original.eventQueue`；`worldFromModel` 非空且 `!= original.worldFromModel`；`poseLocal == nullptr`；骨架与 `setup->data` 与源图相同（只读模板数据允许共享）；
   - 私有 `hkbBehaviorGraph* graph` 非空、`!= source_graph`、等于 `scratch->shell().behaviorGraph`、`== character.behaviorGraph.get()`（确保写 PRNG 的 `character->behaviorGraph` 就是私有图）、激活前 `!graph->isActive` 且 `!graph->activeNodes`；
   - `graph->nodeTemplateToCloneMap` 与 `nodeCloneToTemplateMap` 非空且均 `!= source_graph` 对应表；
   - `graph->pseudoRandomGenerator` 非空且（若源图 `pseudoRandomGenerator` 非空）**不等于源图 PRNG 对象指针**（共享 PRNG 对象将导致污染世界图！）。
5. **模板预检与输入初始化**：
   - 激活前调用 `preflight_authored(window, *graph->rootGenerator)` 填充 `window.authored`（用于 `private_active_nodes` 拒绝共享模板混入私有 activeNodes）并确认 authored 模板树克隆入口全部已审计；失败返回 `refused`。
   - `window.source_words` 绑定源图 `variableValueSet` 的只读 words span。`window.inputs` 按 `Input_Names` 初始化：各槽位 index 取自源图 `stringData->variableNames`（可选的 `bIsInMT` 缺失允许 `-1`，其余必需项缺失返回 `refused`），值取**源图当前观测值**（`Sneak` 与 `Locomotion` 按投影惯例置 `0` 或源图值——为保持初始状态简单确定，本轮冻结：`Sneak`、`Locomotion` 置 `0`，其余 8 项取源图观测值；**不覆盖目标手型**，因为预测函数自己会传入事件）。激活时 `update_active_nodes_thunk` 会把这些输入写入私有 `variableValueSet`（私有 `private_words`），不写源图。
6. **私有壳清理与源图检查顺序**：私有壳在其独立内层作用域或提前释放分支中，于 `RebuildScope` + `ProjectionScope` 仍然存活期间析构（`scratch.reset()`，此时隔离 detour 仍保护私有上下文、字符串引用已在私有壳存活期内释放）；**所有 `SourceControl::finish()` 采样一律发生在私有壳析构完成之后**，确保检查覆盖激活、预测遍历和壳清理全过程。
7. **激活与激活后校验**：调用 `activate (58453)(&character)`。校验：
   - `window.capture.failure` 为空、`graph->isActive`、`active_nodes(*graph)` 非空且 `private_active_nodes` 为真（所有 `nodeClone` 要么非共享模板/源图 clone，要么是跳过检查的 reference wrapper，绝不含源图 `nodeClone`）；
   - 私有 `variableValueSet` words 与源图 `source_words.data()` 不同（确认有独立变量数组）；
   - `window.capture.failure` 为空且 `SourceControl` 激活后检查源图快照未变（否则直接熔断，不调 63595）。
8. **激活后、预测前冻结私有壳状态**：激活完成后不再对私有壳调用 `DispatchEvent`、`UpdateGraph`、`Generate`、`UpdateActiveNodes` 等推进函数；直接调用一次 63595。
9. **析构与 Havok 堆**：沿用 `ScratchShell` 已验证的析构保护（`outer_graph` 未激活/不匹配时走 cold-release 避免 63556 重复 Deactivate，否则交给 63556 正常析构）以及 `AuthoredChildren` 的缓冲释放。注意私有壳可能分配在 `window.heap`（Havok 堆），与 `standing_transition_clip` 保持同一堆上下文。

## 5. Admission、世界图快照与熔断（冻结）

### 5.1 v246 admission（独立于 v243/v245 静态门控）

v243/v244 针对世界图 clone 的 `state-machine-inactive` / `random-transition-event` 规则**不再用于阻断私有壳调用**（因为 63595 写入的是私有壳的 clone 与私有壳 PRNG，不碰这些世界 clone）。`phase=scan` 可在 gate-ok 时继续输出作参考，但仅作信息字段。

私有壳调用的 admission 为纯函数（放入 `native_query_policy.h` 以便离线单测）：

```cpp
PrivatePredictionAdmission admit_private_prediction(bool gate_ok,
    bool baseline_partial, bool world_prng_readable, bool circuit_open);
```

优先级：
1. `!gate_ok` → 调用方在 v242 gate 非 `ok` 时本来就不进入私有壳路径（不会打 scan/call/refused；或按现有 gate 拒绝行处理，不新增重复行）。
2. `circuit_open` → `{false, "circuit-open"}`（进程内熔断已触发，绝不调用）。
3. `baseline_partial` → `{false, "baseline-partial"}`（世界 clone 基线不完整，无法做完整快照证明）。
4. `!world_prng_readable` → `{false, "prng-unreadable"}`（世界 PRNG 不可读，无法做前后比对）。
5. 以上均无 → `{true, "ok"}`。

同时保留源码结构级保障：只有 `admission.admitted == true` 才进入调用代码块。

### 5.2 世界图快照与锁边界（R-4 判据）

- **锁边界**：`predict_on_private_shell` 内部**不持有 `manager->updateLock`**（要求 `GameIsPaused()` 且全部隔离 detour 完好），避免私有壳激活内部取锁时与外层自旋锁嵌套。接线层在 `probe_prediction_call` 中采用**短锁夹逼**：
  1. 在短暂持有 `manager->GetRuntimeData().updateLock` 内完成 `fill_prediction_gate`（gate 非 `ok` 不进入私有壳）、参考 `phase=scan` 扫描、`before` 世界快照采集和 `admit_private_prediction`；随后**释放锁**。
  2. 在释放锁的主线程上调用 `predict_on_private_shell(*graph_ptr, query_event, ...)`（它内部在 `RebuildScope` + `ProjectionScope` + `SourceControl` 下运行，并在函数返回前对 `records` 完成 RAII 清理、在 `scratch` 释放前析构字符串引用）。
  3. 调用返回后重新短暂持有 `runtime.updateLock` 采集 `after` 世界快照并比对。
- **比对内容**：
  1. `world-snapshot-equal`：`same_prediction_state(before, after)` 为真。v246 世界快照包含：主图 `isActive`、`activeNodes` data/size、主图与全部扫描发现关联图的 PRNG（`graph+0x78` 对象 `+4` 的 dword）及可读性、主图 `activeNodes` 中状态机的 `currentStateID`/`nextStartStateIndexOverride`/`randomTransitionEventID`/`isActive`、主图 active clip 的 `animationBindingIndex` 列表、主图 `variableValueSet` words 完整序列。若任一项不同，`changed` 列出 `graph-active`/`active-nodes`/`prng`/`state-machine`/`bindings`/`variable-words`。
  2. `source-control-ok`：私有壳函数内部 `SourceControl` 的 `finish()` 为真（源图 `variableValueSet` words 哈希、activeNodes 字段哈希、事件队列哈希与指针完整性稳定）。
  3. 总 `equal = world-snapshot-equal && source-control-ok`，日志 `phase=snapshot equal=<equal> changed=<...>`；每次实际调用都恰好输出一条 `phase=call` 和一条 `phase=snapshot`（`refused` 不出现 `call`/`snapshot`/`record`）。
3. 额外记录私有图 PRNG 前后 dword（若可读）以及 `private-prng-changed=true/false`。`private-prng-changed=true` 是**允许且预期的现象**（预测消耗私有随机序列），不影响 R-4。

### 5.3 进程内熔断锁存（硬停止的代码级执行）

在 `native_query_probe.cpp` 维护 `static std::atomic<bool> s_private_world_circuit_open{false};`（或普通 `bool`，仅在主线程调用路径读写）。任一已发生的私有壳调用出现 `world_snapshot_equal == false`（含 `SourceControl` 变化或世界 PRNG/active clone 变化）时：

- 将该原子/布尔标志立即置为 `true`（打印 `phase=circuit-open ... changed=<...>`）；对“已尝试进入私有壳构建但提前 `refused`（`called=false`）”的请求，接线层同样对 `before`/`after` 世界快照做比对，若私有壳构建过程引起世界快照不等，也立即触发熔断并记录 `reason=world-snapshot-changed-during-prepare`；
- 后续所有请求即使 gate-ok 也通过 `admit_private_prediction` 拒绝 `circuit-open`，**不再发生任何私有壳调用**；
- 日志打印明确熔断行 `phase=circuit-open`（或 `phase=refused reason=circuit-open`），本轮结果直接判 FAIL。

## 6. 日志格式（冻结）

沿用 `ANIMATION NATIVE PREDICTION` 前缀：

1. `phase=gate`：格式与 v245 一致（gate 非 `ok` 时不进入私有壳路径）。
2. gate-ok 时：
   - 继续输出一条 `phase=scan`（保留 v245 全部扫描参考字段，首字段 `scan-only=false` 并紧跟 `mode=private-shell`，追加 `query-event`、`query-event-id`、`query-source`；`scan` 只作参考，不再输出 `admission-blockers` 里的静态随机事件项对 admission 的影响——即调用由 `admit_private_prediction` 决定）。
   - 若 `admit_private_prediction` 拒绝：输出一条 `phase=refused ... reason=<circuit-open|baseline-partial|prng-unreadable> prediction-called=false`。
   - 若 admission 通过：
     - 若私有壳准备或调用被拒绝（未实际调用 63595）：输出一条 `phase=refused ... reason=private-shell-<detail> prediction-called=false`（`detail` 用下划线连接的小写安全标识，不含空格/引号）。
     - 若实际调用了 63595（恰好一次）：
       - `phase=call ... mode=private-shell prediction-called=true gate-reason=ok event='...' event-id=<n> returned=<bool> count=<n> truncated=<true|false> world-snapshot-equal=<true|false> source-control-ok=<true|false> private-prng-changed=<true|false> elapsed-us=<n>`
       - 若 `world-snapshot-equal=false` 或 `source-control-ok=false`，紧跟一行 `phase=snapshot equal=false changed=<world-prng|world-active|source-words|source-active|source-queue|world-other>`（若两者皆正常可输出 `phase=snapshot equal=true changed=none` 或不输出，契约选定：**每次实际调用都输出一条 `phase=snapshot`**，字段 `equal=<true|false> changed=<...>`，其中 `equal` = `world-snapshot-equal && source-control-ok`）。
       - `phase=record`：最多 16 条，`seq=<i> name='<片段名>' weight=0x........ f1=0x........ f2=0x........ f3=0x........ b0=0x..`（含 `mode=private-shell` 字段；`name` 中非字母数字安全字符统一替换为 `_`）。若 `count > 16` 则 `truncated=true` 且只打前 16 条。
3. 同一请求内私有壳路径的预测日志只能有 `refused` **或** `call`+`snapshot`(+`record`×N)，不得两者皆出现；一旦触发熔断额外打一行 `phase=circuit-open ... changed=<...>`。绝不再走旧的 `32696` 路径：**v243 的旧真实 32696 调用代码、`REL::ID(32696)` 重定位和 `PredictionClipRecord` 已从 `native_query_probe.cpp` 完全删除**，探针只调用 63595。

## 7. 判据与停止规则

本轮只跑 **B 档**：安装干净构建的 v246 DLL，`NativeQueryPredictionProbe=true`、`NativeQueryPredictionGateProbe=true`、`NativeQueryProbe=true`、`DetailedAnimationTrace=true`，`PanelClipProjection=true`（v245 B 档 INI 默认即 `true`，必须保留），`IndependentGraph=off`。

判据：

- **P-1（身份与配置）**：构建身份无 `+dirty`，包含 `v246` 标签；安装 DLL/PDB/INI 哈希与归档记录一致；日志实读 `NativeQueryPredictionProbe=true`、`PanelClipProjection=true`。
- **P-2（隔离与调用完整性）**：
  - 任何 `phase=call` 必须满足 `mode=private-shell`、`prediction-called=true`，且对应唯一一条 `phase=snapshot`；
  - 任何 `refused` 必须满足 `prediction-called=false` 且对应 request 无 `phase=call`；
  - 全日志 `w0=`（旧 32696 记录字段）为 0；探针代码路径对 `REL::ID(32696)` 的引用为 0（实现后用 `rg` 验证）。
- **P-3（R-4 世界图零变化，硬判据）**：所有 `phase=snapshot` 行必须 `equal=true changed=none`；所有私有壳 `SourceControl` `when=after-cleanup` 必须 `outcome=stable`。任一 `equal=false` 即本轮 **FAIL**，且代码必须已触发熔断（后续请求 `refused reason=circuit-open`）。
- **P-4（私有壳可达，L1 硬判据）**：正常装备测试过程中目标操作（右手剑+左手法术 → 左手装备盾）产生的 gate-ok 请求里，至少产生 **1 次实际私有壳调用**（`phase=call mode=private-shell prediction-called=true`）。允许单次私有壳准备失败（记 `phase=refused reason=private-shell-<detail>`，属安全拒绝），但全部 gate-ok 均 `refused`（0 次实际调用）则 P-4 不满足，结论为“私有壳未跑通（未测到 3B）”。
- **P-6（预测有效性，L2 对照层，不替代 P-4 安全判据）**：对有实际调用（`called=true`）的请求，结合 `query-source` 判读：
  - `query-source=panel-event`（如 `WeapOutLeftReplaceForceEquip` 416、`Unequip` 144、`WeapEquip` 2）：离线将 `phase=record` 的 `name`（`hkbClipGenerator` 节点名）与同一 `request` 的 `PANEL CLIP PROJECTION phase=dispatch ... node='...'`、`candidate='...'`（去掉 `.hkx` 路径即节点名）以及 `PANEL CLIP PROJECTION` 输出的片段名对照，并记录 `count`：
    - **L2-CONSISTENT**：至少一条返回 `name` 与同一请求面板投影选出的非循环过渡候选节点名一致（且 `weight` 非零）；这是 3B 预测在私有壳上选片与现有投影相互印证的正证据。
    - **L2-EMPTY**：`returned=false` 或 `count=0`——说明在源图当前 S0 暂停变量下，引擎预测器对该 `query-event` 没有找到权重片段（原因可能是预测器不替我们做装备变量切换或需要虚拟目标变量），**不判 32696/63595 失效，也不判 3B 死刑**，下一步按此结果决定是否加“虚拟目标手型变量”模式。
    - **L2-DIVERGENT**：有非空返回但与该请求私有投影候选均不一致——如实报告名称与权重，进入下轮对照（不单独判 L1 失败）。
  - `query-source=default-object`（回退的 `event`，如 `ShdEquip` 21）：只作引擎默认对象事件对照记录，**不拿它与 `panel-event` 的投影候选强行配对判一致/不一致**。
- **P-5（进程安全）**：`[E]` 0、无 exception/crash/hang；用户上机时若发现游戏画面角色姿态异常、卡死或关包后世界行为异常，立即停止并保留日志（无需用户手动计算哈希，退出后由分析者核对）。

**本轮 L1 通过定义**：P-1、P-2、P-3、P-4、P-5 全部满足（干净构建身份正确、协议与记录自洽、所有调用 `phase=snapshot` 全 `equal=true changed=none` 且 `SourceControl` 全 stable、至少一次实际私有壳调用、0 `[E]`/异常/崩溃且用户未见异常动作）。满足时结论表述为“**3B 私有壳预测调用可达且世界图零污染（L1 PASS）**”，并同时报告 P-6（L2）的 `CONSISTENT / EMPTY / DIVERGENT` 分类；L1 PASS 本身不等于预测片段已验证准确，也不直接宣称 3B 全体验证完成。

**失败分类**：
- P-3 FAIL → 世界图隔离边界仍有漏洞（需分析哪个字段变化，停止世界图预测路线，深入修复隔离或终止 3B 世界对照路线）；
- 仅 `private-shell-*` 拒绝、0 实际调用 → 私有壳准备条件未满足（属安全拒绝，3B 仍未决，按 reason 修隔离前置条件）；
- 有实际调用且 P-3 PASS，但 `ShdEquip` `returned=false` / `count=0` → 私有壳在源图当前初始状态/变量下对该事件的预测本身无结果，下一步排查私有壳初始变量状态（例如是否需要与面板 segment 手型一致）而非世界图安全。

### 停止规则

由于代码已实现**首次世界变化即熔断**，即使操作者未及时停手，后续请求也不会再触发私有壳调用。操作者侧规则仍为：若游戏出现崩溃、挂起、明显异常或连续多次开包后仍未触发 `ShdEquip`，停止并退出游戏交日志分析。正常测试流程同 v245（右手剑+左手法术 → 左手装备盾），一次开包即可采集到包括 `ShdEquip` 在内的多条请求。

## 8. 离线验证与归档要求

- 离线单测（`tests/native_query_probe_test.cpp`）新增 `admit_private_prediction` 用例：
  - 全通过 → `{true, "ok"}`；
  - `circuit_open` → `circuit-open` 且优先于 `baseline_partial` 和 `prng_readable=false`；
  - `baseline_partial` → `baseline-partial` 且优先于 `prng_readable=false`；
  - `prng_readable=false` → `prng-unreadable`；
  - `gate_ok=false` → `gate-not-ok`（防御性分支，若实现含此参数则测之）。
- 保留既有 constraint / policy 单测全部通过（注意 v245 把 `admit_prediction_call` 改成了恒 false scan-only；v246 不再调用该旧函数于真实路径，可保持其单测原样通过，新增独立 `admit_private_prediction` 单测，互不干扰）。
- 实现后需通过 `rg` 确认 `native_query_probe.cpp` 中不再存在 `REL::ID(32696)` 调用。
- 上机后归档到 `docs/diagnostics/native-query-v246-YYYYMMDD/`（原始日志 + 实读 INI + README 判据表，SHA-256 核对），更新 `CHANGELOG.md`、`docs/README.md`、`docs/testing.md`、`docs/native-animation-query-feasibility.md`。
