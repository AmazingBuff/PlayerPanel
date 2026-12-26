# v245 预注册 · 3B 扩大扫描安全诊断轮（C-3B-SCAN-DIAG v1，2026-12-26）

**状态：已上机（2026-12-26），协议判据 PASS；结果归档见 [native-query-v245-20261226](../native-query-v245-20261226/README.md)。** 本文冻结 v245 的 scan-only 诊断目标、扫描范围、日志和判据。本版 admission 永不返回 `admitted=true`；拒绝原因严格按冻结优先级，只有在 gate 至 `prng-unreadable` 均无 blocker 时才落到 `scan-only`。

## 1. 依据与研究问题

- [v244 契约](../native-query-v244-contract-20261226/README.md)（C-3B-SCAN v1）已把扫描扩到模板树，但 [v244-B 归档](../native-query-v244-20261226/README.md) 的总结果是 **INCONCLUSIVE**：request 2（`ShdEquip`，event-id 21）与 request 4（event-id 416）均 gate `reason=ok`、`template-truncated=true`，被 `template-scan-truncated` 拒绝，0 call/snapshot/record。两次 `template-graphs=23`、`template-visited=16506`、`template-edges=18623`，全局预算均远未耗尽。
- v244 日志没有记录是哪一个局部容器、读路径或新增节点类型触发截断，也没有单独记录被截断的具体 actual/limit；`template-other=328` 仍存在。
- **研究问题**：在不调用 32696 的前提下，v245 能否定位 v244 的局部截断源，并把已知模板闭包安全扩到更大的局部容器与 `BSCyclicBlendTransitionGenerator` 稳定 child，使下一轮能依据明确证据决定是否重新讨论调用？

## 2. 冻结的 scan-only 不变量

- `scan-only=true` 是 v245 的编译期常量行为；不新增 INI 键。沿用现有 `NativeQueryPredictionProbe`：为 `false` 时整条探针路径关闭；为 `true` 时只执行既有 gate、只读扫描、调用前只读状态摘要与日志。
- **无论 gate、扫描、blocker 或返回记录为何，v245 都绝不调用 32696**，不得构造 request/out 容器，不得进入 v243/v244 的 `phase=call`、`phase=snapshot`、`phase=record` 路径。也不调用 44448、32693 或任何 graph 写槽。
- 每个 `phase=gate reason=ok` 请求仍只运行一次扫描，并必定以一行 `phase=refused` 结束；本版 admission 永不返回 `admitted=true`。拒绝原因严格按 §5 优先级取第一个成立的 blocker，**只有前面均无 blocker 时才落到 `scan-only`**。无论最终 reason 是哪一项，任何 `prediction-called=true` 或 call/snapshot/record 行都是协议违规，不是实验 FAIL 数据。
- 既有只读调用前检查继续执行，用于计算 blocker 优先级：v242 gate、`baseline-partial`、activeNodes clone 的 `state-machine-inactive`/`random-transition-event`、模板匹配、`template-scan-truncated`、扫描图 PRNG 可读性。由于不调用，不采集调用后快照，也不产生 `phase=snapshot`。
- 32696 调用是否安全、是否会产生 PRNG 写副作用、3B 是否能通过，**都不是本轮可验证的问题**；v245 只收集诊断信息。

## 3. 扫描范围与上限

### 3.1 保留与扩大的已知闭包

保留 v244 的种子与遍历：

- 主行为图 `rootGenerator`（`hkbBehaviorGraph +0x80`）及主图 `activeNodes` 前 256 项引用的关联行为图；
- 递归 `hkbBehaviorReferenceGenerator +0x50` 指向的 `hkbBehaviorGraph`（精确 vtable，去重）；
- `hkbStateMachine`（states `+0x90`，`StateInfo` 的 generator `+0x58`，读取 `randomTransitionEventID +0x70`）、`hkbManualSelectorGenerator`（`+0x48`）、`hkbBlenderGenerator`（`+0x60` / child `+0x30`）、`hkbModifierGenerator`（`+0x50`）、`hkbBehaviorReferenceGenerator`、`hkbClipGenerator` 叶子；
- 节点/图指针去重、扫描期可读区间缓存（只在本轮持锁扫描内有效，不改变可读判定或截断语义）。

新增/调整：

- **局部容器上限**：`hkbStateMachine::states`、`hkbManualSelectorGenerator::generators`、`hkbBlenderGenerator::children` 各自从 512 提高到 **32,768**（沿用 authored-walk 先例）。每个容器独立计数；超过 32,768 时仍只扫描前 32,768 项、置 `template-truncated=true`，并在首个截断详情记录 `actual=<实际 count>`、`limit=32768`。
- **全局预算不变**：图 ≤32、activeNodes 种子 ≤256、全轮去重节点 ≤262,144、边 ≤524,288。任一全局上限或 activeNodes 256 上限触发仍截断并记录 actual/limit。
- **新增精确类型 `BSCyclicBlendTransitionGenerator`**：按 `RE::VTABLE_BSCyclicBlendTransitionGenerator[0].address()` 精确分类，对象读取范围使用编译期 `sizeof(RE::BSCyclicBlendTransitionGenerator)` 与 `readable` 守卫（当前 CommonLibSSE 头冻结关键偏移 `state=0xA8`）。只把稳定 `generator`（`+0x50`）作为一个模板闭包 child，按普通 generator 边入队并受节点/边预算约束；`+0x50` 为空视为无 child、不产生截断，非空但不可安全读取则记 `child-unreadable`。
- BSCyclic 的 `clonedGenerator`（`+0x90`）和 `blendingTransitionEffect`（`+0xA0`）**只读指针做存在性/浅层有效性观测，不加入闭包、不入队、不产生 match/edge、不作为截断原因**。`clonedGenerator` 的 `valid` 仅表示非空、首 qword 可读且非零；effect 的 `valid` 还要求首 qword 精确等于 `VTABLE_hkbBlendingTransitionEffect[0]`。二者生命周期/别名关系未审计，不能假定与稳定 generator 等价。
- 精确类型不在已知表中的 vtable 继续列入 `template-other-vtables`，不猜布局、不递归。未知/opaque 节点及 BSCyclic 未跟随的 cloned/effect 都不在声明的模板闭包内，因此“未截断”不等于物理穷举。

### 3.2 截断原因码（固定、唯一）

所有 `template-truncated=true` 必须归入以下固定码，不允许自由文本或读取节点名称：

| 原因码 | 触发条件 |
| --- | --- |
| `input-missing` | 主行为图为空或对象头不可读 |
| `graph-limit` | 新图加入会使去重图数超过 32 |
| `graph-unreadable` | 非空图指针的对象/vtable 不可读或不是精确 `hkbBehaviorGraph` |
| `graph-root-missing` | 图对象可读但 `rootGenerator +0x80` 为空 |
| `node-limit` | 新节点加入会使去重节点数超过 262,144 |
| `node-unreadable` | 新节点指针的首 qword 不可读 |
| `edge-limit` | 继续跟随边会使边数超过 524,288 |
| `array-over-limit` | state/manual/blender 容器 count 超过 32,768 |
| `array-unreadable` | 容器 owner 所需偏移、count（含负值）、数组指针或数组存储不可安全读取 |
| `entry-unreadable` | StateInfo 或 blender child 对象的所需偏移不可安全读取 |
| `child-unreadable` | modifier/behavior-reference/BSCyclic 的 child 所需 owner 偏移不可安全读取 |
| `behavior-reference-null` | `hkbBehaviorReferenceGenerator +0x50` 为空 |
| `active-over-limit` | 主图 `activeNodes.size() > 256` |
| `active-unreadable` | activeNodes 指针/对象/数组不可读，或其 size 为负 |

同一失败操作只记一次；对同一个超额数组只记一次 `array-over-limit`，继续处理已纳入的前 32,768 项时不得重复记截断。BSCyclic 的 cloned/effect 无效只进观测计数，不产生截断码。

## 4. `phase=scan` 可观测字段

保留 v244 的全部 `phase=scan` 字段（包括 `active-machines`、`active-event-matches`、`template-graphs/visited/edges/state-machines/event-matches/first-match/truncated/other`、`template-other-vtables*`、`template-event-ids*`、`scan-us`），并按以下固定格式增加字段；所有字段在锁内取值、锁外打印，只有 gate `reason=ok` 的请求输出一行。

```text
ANIMATION NATIVE PREDICTION actor=… request=… source-generation=… phase=scan
  scope=real-actor scan-only=true event='…' panel-event='…' event-id=…
  [原有 active-* / template-* / scan-us 字段不变]
  template-truncation-total=…
  template-truncation-counts=<[reason:count,…]|none>
  template-first-truncation-reason=…
  template-first-truncation-owner=0x…
  template-first-truncation-vtable=0x…
  template-first-truncation-graph-index=…
  template-first-truncation-offset=0x…
  template-first-truncation-actual=…
  template-first-truncation-limit=…
  template-first-truncation-pointer=0x…
  template-first-truncation-bytes=…
  template-array-max=[state:…@0x…/0x…,manual:…@0x…/0x…,blender:…@0x…/0x…]
  template-bscyclic=…
  template-bscyclic-stable-edges=…
  template-bscyclic-cloned=<present>/<valid>
  template-bscyclic-effect=<present>/<valid>
  admission-blockers=<[reason,…]|none>
```

定义：

- `template-truncation-total`：本轮所有被拒绝的图/节点/边/容器/条目/读取事件的总次数；`template-truncation-counts` 按上表 14 个固定码各出现至多一项、值为对应次数，按表中顺序输出，零项不列；无截断时分别写 `0` 与 `none`。两者必须满足 sum(counts)==total；`template-truncated == (total > 0)`。
- 首个截断详情：按实际扫描顺序记录第一个截断事件，所有数值字段有界且不需要读取字符串/名称。`owner` 是发生问题的图/节点/容器地址；`vtable` 是 owner 首 qword（不可读则为 0）；`graph-index` 是该 owner 所属图在本次去重图列表中的 0 基下标（不属于具体图或输入缺失时为 `-1`）；`offset` 是发生读取的字段/容器偏移（如 `0x80`/`0x90`/`0x48`/`0x60`/`0x50`/`0x30`）；`pointer` 是失败或越界的子数组/子指针（不适用为 `0x0`）；`bytes` 是尝试守卫/读取的字节数（不适用为 `0`）。
- `actual`/`limit`：上限类原因记录越界后的实际 count/尝试数与固定上限；不可读/空指针类原因记录当时已读到的 count（未知则 0），`limit=0`。无截断时 `template-first-truncation-reason=none`，`graph-index=-1`，其余数值/地址为 0。
- `template-array-max`：分别记录本轮实际读到的 state/manual/blender 容器 count 最大值及达到最大值的 owner/vtable（十进制 count、`0x` 地址；无样本为 `0@0x0/0x0`）。即使该数组随后因超过 32,768 被截断，也先记录实际最大值。
- `template-bscyclic`：精确 vtable 的 BSCyclic 节点数；`template-bscyclic-stable-edges`：从 `+0x50` 实际加入遍历的边数。`cloned=<present>/<valid>` 与 `effect=<present>/<valid>` 分别是存在数/浅层有效数，均只观测、不通往闭包。
- `admission-blockers`：按优先级列出**除固定 scan-only 外**所有已成立的 blocker，`[baseline-partial,…]`，同一 reason 只列一次，顺序固定；无其他 blocker 时写 `none`。它是诊断集合，不改变最终只读拒绝。

## 5. Admission 与拒绝优先级

v245 冻结优先级为：

1. v242 gate 的全部原因；
2. `baseline-partial`；
3. `state-machine-inactive`；
4. `random-transition-event`（active clone 或 v245 已知模板闭包中任一 state machine）；
5. `template-scan-truncated`；
6. `prng-unreadable`；
7. `scan-only`。

实现可给 `admit_prediction_call` 增加固定 `scan-only` 输入/分支，但最终 `admitted` 必须恒为 `false`。`phase=refused.reason` 取第一个成立的 blocker；没有任何先前 blocker 时取 `scan-only`。例如模板匹配且截断时，`admission-blockers=[random-transition-event,template-scan-truncated]` 且 reason 必须是 `random-transition-event`。无论最终 reason 是更高优先 blocker 还是 `scan-only`，任一情况都不调用 32696，且不得出现 call/snapshot/record/prediction-called=true。

## 6. 上机步骤、判据与停止

### 6.1 只跑的 B 档

1. 游戏退出后备份当前安装位三件套和旧日志；记录干净 v245 构建 label、commit、DLL/PDB/SHA-256 与 EXE 哈希。
2. 使用 v244-B 同源 B 档：`NativeQueryPredictionProbe=true`、`DetailedAnimationTrace=true`、`NativeQueryProbe=true`、`NativeQueryPredictionGateProbe=true`；资源/矩阵/时间线等保持关闭。不新增/不期待新 INI 键，完全重启游戏。
3. 第三人称站立，右手保留剑、左手法术；打开面板后在左手装备盾牌（不卸右手剑），触发 `ShdEquip` / `event='ShdEquip'`、`panel-event='WeapOutLeftReplaceForceEquip'`、`event-id=21`。采集到**至少一条**该请求的 gate `reason=ok` 后停止继续操作；本轮不需要 A 档，也不跑完整装备矩阵。
4. 退出并保存完整日志、实读 INI 和构建身份，按 §8 归档。

### 6.2 判据

| 编号 | 判据 |
| --- | --- |
| D-1 身份/配置 | 干净 v245 身份（无 `+dirty`）；EXE、DLL、PDB、INI、日志哈希齐全；启动日志实读 B 档开关及 `NativeQueryPredictionProbe=true` |
| D-2 请求 | 至少 1 条 `phase=gate reason=ok event='ShdEquip' panel-event='WeapOutLeftReplaceForceEquip' event-id=21`，且同一 request 恰有 1 条 `phase=scan` |
| D-3 scan-only 不变量 | 每条扫描行 `scan-only=true`；本版 admission 永不 `admitted=true`；无论 refusal reason 为更高优先 blocker 还是 `scan-only`，全日志 `phase=call`、`phase=snapshot`、`phase=record`、`prediction-called=true` 均为 0，没有 32696 被调用的迹象 |
| D-4 可观测/优先级 | 原字段与 §4 新字段齐全；`template-truncated⇔template-truncation-total>0`、counts 求和=total、首个详情存在/默认值正确；`admission-blockers` 符合实际 blocker，`phase=refused.reason` 为第一个 blocker（如 `baseline-partial`/`state-machine-inactive`/`random-transition-event`/`template-scan-truncated`/`prng-unreadable`），仅当前面均无 blocker 时为 `scan-only`；`scan-us` 存在且为可解析非负整数 |
| D-5 安全/性能 | `[E]` 0、exception/crash/hang 0；世界动作与 v244-B 基线无新增可见异常；`scan-us` 已记录（若为 0 必须如实记录，不隐藏） |
| D-6 归档 | 按 §8 保存日志、INI、构建/哈希与结果登记 |

### 6.3 停止规则

出现任一即立即停止，不再触发请求，保留现场与日志并报告协议/安全问题：

- 任意 `phase=call`、`phase=snapshot`、`phase=record`、`prediction-called=true`，或发现实际调用了 32696；
- 崩溃、挂起、exception、日志 `[E]`，或关包后出现非预期世界可见变化/重复派发；
- `scan-only` 不等于 `true`、同 request 重复 scan/refused、scan 字段缺失或计数不相容、refusal 原因不符合优先级；
- 缺少干净 v245 身份/正确 B 档，或未能采集到目标 `ShdEquip` event-id 21 请求；
- 出现非主线程调用迹象或无法解释的结构读取异常。

达到上述停止条件时本轮不计入四分类；修正/复测后重新归档。

## 7. 结果四分类

仅在 D-1..D-6 通过后，按以下顺序给出唯一主标签。四类都受 scan-only 不变量约束：任何类别都不出现 call/snapshot/record/prediction-called=true；`refused.reason` 始终服从 §5 优先级，只有在没有更高优先 blocker 时才为 `scan-only`。

1. **`TRUNCATION-LOCALIZED`（截断原因明确）**：`template-truncated=true`，但 `template-truncation-total>0`、counts 与首个详情完整且相互一致，足以把截断归到具体固定原因码及 owner/vtable/offset/actual/limit（例：某个 state 容器 `actual=… > 32768`，或具体容器字段不可读）。若没有更高优先 blocker，refusal reason 应为 `template-scan-truncated`；否则为优先级更高的 blocker。这表示根因可定位、可据详情决定下一次安全扩扫；不表示本轮可以调用 32696。
2. **`COMPLETE-MATCH`（已知闭包完整且找到 match）**：`template-truncated=false` 且 `template-truncation-total=0`，`template-event-matches>0`、`template-first-match!=0`；event-id 21 在声明的已知闭包内找到匹配状态机。若没有 `baseline-partial`/`state-machine-inactive` 等更高优先 blocker，refusal reason 应为 `random-transition-event`，不落到 `scan-only`。仍需注明 `template-other`、BSCyclic cloned/effect 及 opaque 覆盖边界，不能宣称物理穷举或已证明调用安全。
3. **`COMPLETE-NO-MATCH`（已知闭包完整但无 match）**：`template-truncated=false` 且 total=0，`template-event-matches=0`、`template-first-match=0x0`；只说明 event-id 21 不在本版已知闭包。若仍有更高优先 blocker（如 `prng-unreadable`），refusal reason 取该项；仅均无 blocker 时为 `scan-only`。未展开的 opaque、cloned/effect 生命周期与未审计路径仍使“32696 无副作用”未获证明。
4. **`TRUNCATED-OR-NEW-GAP`（仍截断或发现新缺口）**：`template-truncated=true` 但首个原因/counts/详情缺失、矛盾或无法定位（包括诊断本身失败）；或观测显示存在未被 v245 闭包覆盖的新类型/路径，足以使“完整”结论不成立。若报告了截断且无更高优先 blocker，refusal reason 为 `template-scan-truncated`；有更高优先项时取更高优先项。应把新缺口与首个截断详情一起归档，不能写成完整无匹配。

若没有任何实际截断而出现未知/未审计类型，第 2/3 类仍只限“已知闭包”；是否升级为第 4 类，必须在归档中写明它是否可能承载 state machine/额外边，不能仅凭 `template-other>0` 自动判 3B 不可行。

## 8. 归档要求

归档目录 `docs/diagnostics/native-query-v245-日期/`，至少包含：

- 原样复制的完整 B 档日志、实读 INI，以及与 v243/v244 同格式的 `.gitattributes`；
- README 的构建 label/commit、EXE/DLL/PDB/INI/日志字节数、行数、SHA-256 和日志起止时间；
- 每个 gate-ok 请求一行记录：event/panel-event/event-id、全部原有与新 scan 字段摘要、首个截断详情、array-max、BSCyclic counts、blockers、最终 refusal reason、`scan-us`；
- D-1..D-6 结果、四分类主标签及选择理由；记录实际 refusal reason 是否符合“第一 blocker，否则 scan-only”；明确 note 本轮无调用、无 snapshot、无 record，不验证 32696 或 3B 通过；
- 日志若触发 §6.3 停止，记录违规/安全项与回退情况，不给四分类结论；
- 下一最小动作：由 `TRUNCATION-LOCALIZED` 的具体原因决定上限调整/布局审计，由 `COMPLETE-MATCH` 决定是否另立调用契约，由 `COMPLETE-NO-MATCH` 决定补审计 opaque/lifecycle，由 `TRUNCATED-OR-NEW-GAP` 决定补诊断契约。

**证明边界重申**：v245 的成功只等于“scan-only 诊断观测完成”。即使完整找到 match、完整无 match 或阻断全部事件，也不能直接证明 32696 可安全调用，更不能证明 3B 对所有入口或未来方案永远不可行。

