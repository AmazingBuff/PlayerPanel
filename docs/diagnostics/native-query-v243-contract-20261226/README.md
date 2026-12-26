# v243 预注册 · 3B 预测调用探针（C-3B-PRED v1，2026-12-26）

**状态：已评审通过（2026-12-26）；已实现（v243，commit `23e640f`，构建 `CharacterPanel-scenegraph-v243-prediction-call-20261226-23e640f1e1-cl94faaed0c6-20261226T065250Z`，离线 `native_query_probe_test` 14/14）；待上机。** 本文登记实验契约（调用对象、前置门、日志、判据与停止规则）；实现说明见 §11。

依据：v242 调用前门控已上机（[归档](../native-query-v242-20261226/README.md)：A 组 0 条、B 组 9/9 条 `phase=gate prediction-called=false reason=ok`）；2026-12-26 的 WinDbg 九段与离线 callee 审计（[判读](../native-query-v242-20261226/windbg-nine-segment-audit.md)）给出了调用约定、容器所有权、锁与共享写边界。这两项是所有“调用 32696/32693”动作的前置。

## 1. 目标与范围

- **目标**：在 v242 gate 通过（`reason=ok`）的同一请求、同一帧内，**至多调用一次** AE 32696（按调用链识别的候选实现，RVA `0x53FD20`；CommonLib `AnimationSystemUtils::GetClipInfo` 家族的候选），用 gate 已解析的 default-object 事件名构造 request，取回返回的 `UtilsClipData`（0x20 字节）记录并逐字段记录原始值。这些记录是之后阶段 3B“预测 vs 当前 vs 世界参照”对照的输入。
- **非目标**：不接管播放和选片，不写变体历史，不派发事件，不改控制器或动作计划；不解释字段语义（`+0x10`/`+0x14` 的 f32 与 `+0x18` 的单字节只记原始位型）；本轮**不判 3B 通过**（需另采 W1/W2 世界参照并做 2a–2d 对照）。

## 2. 冻结的调用契约（审计结论）

| 项 | 冻结值 |
| --- | --- |
| 入口 | AE 32696（RVA `0x53FD20`）：`bool f(rcx=manager, edx=activeGraphIdx, r8=request*, r9=out*)` |
| manager | `source.GetAnimationGraphManager(manager)`（与 v242 gate 同一处）；不跨请求缓存 |
| activeGraphIdx | gate 读到的 `runtime.activeGraph`（AE：`manager+0xB0`；`BSAnimationGraphManager::RUNTIME_DATA` 自 `manager+0xA0` 起：`updateLock` +0xA0、`activeGraph` +0xB0）。**传这个具体下标，不传 -1**（-1 会落到同一字段，等价；协议固定用 gate 的值） |
| request | `BSScrapArray<BSFixedString>` 风格局部容器（+0x08 data、+0x10 size、+0x18 分配器）：零初始化 → `0xCC67E0(req+0x18)` 构造 → `0xCC6860` 预留 1×8 → `0xCC6890(..., size=0, 0x08)` 取槽 → `0xCEC680(slot, &eventName)` 引用复制 |
| 事件名 | gate 解析出的 `event_out`（43645 的 default-object 事件）；不使用 `panel_event` 补值 |
| out sink | 同法局部容器（ClipInfo）：零初始化 → `0xCC67E0(out+0x18)` → `0xCC6860` 预留（0x20 步长，16 条） |
| 返回读取 | `data=[out+8]`、`size=[out+0x10]`；每条 0x20 字节：`[0]=u64`、`[8]=u64`、`[0x10]=f32 位型`、`[0x14]=f32 位型`、`[0x18]=u8`；最多记 16 条，超出 `truncated=true` |
| 清理 | request 每个 8 字节槽、raw sink 每条 0x20 记录、out 每条 0x20 记录 → `0xCEC740`；再 `0xCC7060(container)`、`0xCC6B10(container+0x18)`（与 32696/32693 的清理序列一致） |

**禁止**

- 不调 44448：会写 `[this+0x80]` 缓存，且 `this` 所有者未知。
- 不调 32693：需要未知的 arg1 holder（`[arg1+0x38]` 槽 2 目标地址未定位）。
- 不调 graph vtable 的写槽（槽 4/6 等）；不调 `0xADE960`、`0xAE8510`、`0xAC1660`（63859 路径 `meta+8=0`，本就不会触发）。

## 3. 调用前置门（admission，全部成立才调用）

- 运行时只限 AE 1.6.1170（EXE SHA-256 `c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`）。
- `DetailedAnimationTrace=true`、`NativeQueryProbe=true`、新键 `NativeQueryPredictionProbe=true`（`config/CharacterPanel.ini`，默认 `false`，候选实验专用）。
- v242 gate 重新求值后 `prediction_gate_reason()==ok`（source-current、manager、index、same-graph、third-person、active、project、event-resolved、event-id 有值），且 `partial=false`（activeNodes 完整可读、≤256 个节点）。否则拒绝并记 `baseline-partial`。
- 额外只读安全扫描（有界 ≤256；遍历 `behavior->activeNodes` 的 `nodeClone`，取 vtable == `RE::VTABLE_hkbStateMachine` 的节点）：
  - `isActive`（`+0x88`）`==0` → 拒绝 `state-machine-inactive`（挡住 `0xBC8260` 在 `node+0x88==0` 时走 `0xAC1660 → 0xAC1770 → 虚调用/0xA89450` 的 fallback）。
  - `randomTransitionEventID`（`+0x70`）`== event-id` → 拒绝 `random-transition-event`（挡住 `0xADB6C0 → 0xADECA0` 写 `[graph+0x78]+4` 的 PRNG LCG 状态）。
  - `[graph+0x78]`（`hkbBehaviorGraph::pseudoRandomGenerator`）不可读 → 拒绝 `prng-unreadable`（无法做前后快照比较）。
- 线程/锁：只在现有 `probe_equipment_request` 的调用线程（游戏主线程）内，沿用 v242 gate 的 `BSSpinLockGuard(runtime.updateLock)`（= `manager+0xA0`；63374 内部会再取同一把可重入自旋锁）范围调用；不新建线程，不跨请求或跨帧缓存指针。
- 频次：每个 `(actor, request, source-generation)` 至多 1 次调用；不重试。

审计已确认的本路径写点（上面几条前置的依据）：

- `65237` 递归节点分支的 `[node+0x9C]=1`（`rbx` 为当前节点，读取 `+0x60` 子数组/`+0x68` 数量/`+0x5A` flags 的分支；非顶层 `hkbBehaviorGraph`）受 `ctx+0x0B` 门控；63859 构造的 ctx `+0x0B=0`，不触发。
- `0xADE960`（写 `[stateMachine+0xFC]=-1`）与 `0xAE8510`（写 blender 类 `[node+0x80]` 数组）被 `meta+8`（= `ctx+9 != 0`）门控；63859 的 ctx `+9=0`，不调用。
- 可达深层（`0xBC7080 → 0xBC8260 → 0xADB6C0`）的写只在局部/输出容器、TLS scratch、引用计数、本地 hctx/adapter/meta；唯一 graph 内写是 `0xADECA0` 的 PRNG，且仅在 `eventID == stateMachine.randomTransitionEventID` 分支（上面的 `random-transition-event` 扫描即为此）。
- 尚未审计完：条件对象 `[vtable+0x18]` 虚调用（`0xADAFC0`/`0xADB320`）与 `isActive` fallback 的虚调用目标。本轮以“前置扫描拒绝 + 调用前后快照比较”兜底。

## 4. 调用前后快照（同一锁内）

调用前、调用后各读一次并比较：

- `graph+0x12C`（`hkbBehaviorGraph::isActive`）；
- `behavior->activeNodes` 的 data / size；
- `[graph+0x78]` 指向的 PRNG 状态（`[ptr+4]`）；
- 扫描到的每个 state machine 的 `currentStateID`（+0x80）、`nextStartStateIndexOverride`（+0xFC）、`isActive`（+0x88）、`randomTransitionEventID`（+0x70）。

日志：`ANIMATION NATIVE PREDICTION … phase=snapshot equal=true|false changed=<field,…>`。`equal=false` 即判本轮违规，按停止规则处理。

## 5. 日志（新行；不改既有 gate 行 schema）

| 行 | 触发 | 字段 |
| --- | --- | --- |
| `phase=refused` | 仅在 `NativeQueryPredictionProbe=true` 且 admission 未通过时 | `reason=<baseline-partial\|state-machine-inactive\|random-transition-event\|prng-unreadable\|…>`；每个请求至多一行 |
| `phase=call` | admission 通过、调用 32696 后 | `actor`、`request`、`source-generation`、`event`、`panel-event`、`event-id`、`active-index`、`graphs`、`project`、`gate-reason`、`prediction-called=true`、`returned=<bool>`、`count=<out size>`、`truncated=<bool>`、`snapshot-equal=<bool>`、`elapsed-us=<n>` |
| `phase=record` | `returned=true` 且 count>0，每条一行，最多 16 条 | `seq=<n>`、`w0=0x…`、`w1=0x…`、`f0=0x…`（f32 位型）、`f1=0x…`、`b0=0x..`；只记原始位型，不命名语义 |

- 既有 v242 gate 行（`phase=gate … prediction-called=false`）与 `phase=default-object` 的字段不变；gate 行的 `prediction-called=false` 只描述该行自身没有调用，同一请求的真实调用由 `phase=call prediction-called=true` 表达。
- 记录上限 16 条/调用；`count>16` 时 `truncated=true`，只输出前 16 条。
- `prediction-called=true` 只在确实调用了 32696 之后打印。

## 6. 判据（本轮）

| 编号 | 判据 |
| --- | --- |
| R-1 身份/配置 | 干净构建（label 用真实版本号，不沿用缓存的旧 `v239` 标签）；记录 DLL/PDB/INI/EXE 哈希；启动日志实读开关含 `NativeQueryPredictionProbe=true` |
| R-2 门控一致 | 只有 `reason=ok` 的请求出现 `phase=call`；`reason!=ok` 的请求与仅 `phase=intent`（待机）的请求不调用；对照档（`NativeQueryPredictionProbe=false`）0 行 `phase=call` |
| R-3 调用与记录 | 每个 `phase=call` 有 `returned` 与 `count`；`returned=true` 时按 count 输出 record 行（≤16，多则 `truncated=true`）；`count=0` 是有效结果，单独记录，不视为失败 |
| R-4 快照 | 所有 `phase=call` 的 `snapshot-equal=true`；任一 `false` 判本轮失败并停止 |
| R-5 安全 | `[E]` 0、无 exception/crash；关包后世界动作与 v242-B 对照无新增变化；停止规则未触发 |
| R-6 归档 | 日志 + INI 归档到 `docs/diagnostics/native-query-v243-20261226/`，记录字节数/行数/SHA-256 |

**明确**：R-1..R-6 只回答“32696 能否在 gate 后安全调用并返回记录”，**不构成 3B 通过**。3B 的通过条件仍是 [阶段 3B](../../native-animation-query-feasibility.md#prediction)（预测 vs 当前 vs 世界参照；用于决策的速度、时间和权重字段需经验证；查询不改变世界时钟、图变量、节点、队列、资源绑定或 OAR 变体历史）。

## 7. 停止规则

- 任一：崩溃/挂起/exception；`snapshot-equal=false`；世界可见变化或额外动作；同一请求重复调用；出现非主线程调用迹象 → **立即停止**，保留现场与日志，回退 v242 构建 + v242-B INI，按 [隔离条例](../../testing.md#probe-isolation)处理；不得为补证再调用。
- 上机前备份安装位三件套（DLL/PDB/INI）与旧日志。

## 8. 上机顺序（草案）

1. **单次触发**：同一存档、第三人称站立、左法术右剑，开包卸剑一次 → 查 `phase=call` / `phase=record` / `phase=snapshot` → 无异常才继续。
2. **A/B**：A = v242-B INI + `NativeQueryPredictionProbe=false`；B = 仅把该键改 `true`（其余同 v242-B：`DetailedAnimationTrace=true`、`NativeQueryProbe=true`、`NativeQueryPredictionGateProbe=true`）。操作同 v242：卸剑/装剑/再卸剑（每次等稳定、关包看世界动作）→ 左盾右剑对照。
3. 归档与结果登记。

## 9. 实现范围（评审通过后）

- 新 INI 键 `NativeQueryPredictionProbe=false`（`config/CharacterPanel.ini`）与 settings 读取（`src/animation/settings.{h,cpp}`）。
- policy 新增 admission 拒绝原因（`baseline-partial`、`state-machine-inactive`、`random-transition-event`、`prng-unreadable`）与离线测试。
- `src/animation/native_query_probe.cpp` 新增 `probe_prediction_call()`：gate → 扫描 → 前后快照 → 构造 request/out → 调 32696 → 读回 → 清理 → 日志。
- 32696 与容器 helper（`0xCC67E0`/`0xCC6860`/`0xCC6890`/`0xCC7060`/`0xCC6B10`/`0xCEC680`/`0xCEC740`）按 AE 1.6.1170 已审计地址绑定（`REL::Offset` 或 versionlib ID；helper 无 CommonLib 封装）。
- 离线测试：admission 拒绝原因、记录截断、快照比较、清理顺序（纯离线，不调引擎）。
- 构建/部署照 `docs/build.md`（提交后干净构建；备份 v242；不沿用旧 label）。

**开放项（评审需一并确认）**：容器 helper 无 CommonLib 封装，只能按审计调用序列绑定 AE 1.6.1170 固定地址；深层条件对象虚调用与 `isActive` fallback 未审计完（因此有 §3 的两条扫描与 §4 快照）；`activeNodes` 扫描是否覆盖遍历中遇到的所有 state machine 需评审确认——若不接受，则以“调用前后快照必须相等 + 违规即停”兜底，或先补静态审计再实现。

## 10. 评审问题

1. 是否接受“直接调 32696 + 用引擎容器 helper 构造 request/out”的冻结契约（§2）？
2. 是否要求首次只做单次触发（§8.1），通过后才做 A/B？
3. 安全扫描（`activeNodes` 中的 state machine）是否足够，或加严（如 `partial=false` 且扫描完整才调用）？
4. 日志字段与 16 条上限是否合适？是否需要 `elapsed-us`？
5. 是否等审计开放项（条件对象虚调用、`isActive` fallback、holder/44448 所有者）关闭后再开始实现？

## 11. 实现状态（2026-12-26）

- 代码 `23e640f`：`config/CharacterPanel.ini` 新键 `NativeQueryPredictionProbe=false`；`settings.{h,cpp}` 读取并打印；`native_query_policy.h` 的 `admit_prediction_call()` 与 `PredictionCallRecordLimit = 16`；`native_query_probe.cpp` 的 `fill_prediction_gate`（与 v242 gate 共用的填表函数）、`capture_prediction_call_state`、`probe_prediction_call()`；`tests/native_query_probe_test.cpp` 新增 2 个用例（14/14）。
- 容器：实现用 CommonLib `RE::BSScrapArray<RE::BSFixedString>`（request，1 项）与 `RE::BSScrapArray<PredictionClipRecord>`（out，预留 16）。布局与 32693/32696 的引擎容器一致（allocator @0x00、data +0x08、capacity +0x10、size +0x18；`sizeof == 0x20` 已 `static_assert`）；CommonLib 的 reserve/push_back 完成与 0xCC6860/0xCC6890/0xCEC680 等价的分配/追加/引用计数，未直接绑定这些 helper 的地址。
- 调用：`REL::ID(32696)`；`(manager, activeGraphIdx, &request, &out)`；在 `runtime.updateLock` 的 `BSSpinLockGuard` 内执行 gate → 扫描 → 前后快照 → 32696；日志在释放锁后输出。
- 快照（`capture_prediction_call_state`）：`characterInstance.behaviorGraph->isActive`（+0x12C）、`activeNodes` data/size、`hkbBehaviorGraph::pseudoRandomGenerator`（+0x78）所指对象 `+4` 的 dword（不可读则不调用）、`activeNodes` 中 vtable=`VTABLE_hkbStateMachine` 节点的 `currentStateID`(+0x80)/`nextStartStateIndexOverride`(+0xFC)/`randomTransitionEventID`(+0x70)/`isActive`(+0x88)。**原 §4 的 `graph+0x9C` 系误标**（L882 的 `[rbx+0x9C]` 在递归节点分支，`rbx` 为当前节点，非顶层 `hkbBehaviorGraph`），已从快照与契约删除；该写仍受 `ctx+0x0B` 门控（本路径 0）。
- 日志按 §5：`phase=refused`（gate 原因或 4 个新原因）、`phase=call`（`gate-reason`、`returned`、`count`、`truncated`、`snapshot-equal`、`elapsed-us`）、`phase=snapshot equal=… changed=…`、`phase=record seq=… w0=… w1=… f0=… f1=… b0=…`（原始位型，≤16 行）；`prediction-called=true` 只在确实调用后输出。
- 上机步骤见 `docs/testing.md#v243`；候选 INI 派生自 v242-B（`dist/native-query-v243-20261226/CharacterPanel-v243-{A,B}.ini`，本地产物，不入库）。
- **上机结果（2026-12-26，B 组）：FAIL（R-4）。** 13 条 gate→call；12 条 `returned=false count=0 snapshot-equal=true`；request 9（event-id 21 `ShdEquip`）`returned=true count=2` 且 `snapshot-equal=false changed=prng` —— 命中 §2 摘要里提到的 `0xADECA0` PRNG 分支，而 `activeNodes` 状态机扫描未发现 `randomTransitionEventID == 21`。已回退 v242。详见 `../native-query-v243-20261226/README.md`。

## 12. v244 跟进

针对本轮 FAIL 的扩大扫描契约见 [v244（C-3B-SCAN v1）](../native-query-v244-contract-20261226/README.md)。本轮结论不变；v244 代码已实现但尚未上机，不能写成已验证。
