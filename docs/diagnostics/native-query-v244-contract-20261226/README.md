# v244 预注册 · 3B 预测调用扩大扫描（C-3B-SCAN v1，2026-12-26）

**状态：代码已实现；离线单测通过（constraint 15、policy 10），干净构建与上机待执行。** 本文冻结 v244 的实验问题、扫描边界、日志和判据。

前置：

- [v243 契约](../native-query-v243-contract-20261226/README.md)（C-3B-PRED v1）冻结了 32696 的调用约定、容器所有权、锁与 R-1..R-6。
- [v243 B 组归档](../native-query-v243-20261226/README.md)：13 条 gate 通过并调用 32696；request 9（`ShdEquip`，event-id 21）`returned=true count=2` 且 `snapshot-equal=false changed=prng`，其余 12 条无返回、无快照变化。按 R-4，该轮 FAIL，安装位已回退 v242。
- [WinDbg 九段判读](../native-query-v242-20261226/windbg-nine-segment-audit.md) §7.2：已审计的深层路径中，唯一从 node/graph 基址写回行为图的分支是 `0xADB6C0 → 0xADECA0`：仅当 `eventID == stateMachine.randomTransitionEventID`（状态机 `+0x70`）时推进 `[graph+0x78]+4` 的伪随机数生成器（PRNG）状态。v243 只检查了 `behavior->activeNodes` 中 `nodeClone` 的 `hkbStateMachine`，没有在该集合发现 event-id 21，因此没有挡住实际命中的分支。

上述事实只说明 **v243 的黑名单扫描范围不足**，尚不能说明目标状态机在哪里，更不能说明 3B 是否可行。v244 要扩大只读扫描，并用同一套硬判据重测，缩小这个不确定性。

## 1. 研究问题与可支持的结论

**问题**：在 AE 1.6.1170、同一候选入口 32696 和当前第三人称装备请求下，命中 PRNG 写分支的状态机，是位于 v243 未扫描的模板生成器树/关联行为图中，还是即使扩大已知拓扑扫描仍不可见？

本轮不是要证明一个数学意义上的“永远不可能”。它最多能把结论落到以下有边界的类别：

| 观测 | 可支持的结论 | 不能据此声称 |
| --- | --- | --- |
| 扩扫在 event-id 21（或其他 gate-ok 事件）发现 `randomTransitionEventID == event-id`，调用被 `random-transition-event` 拒绝 | v243 的漏检至少有一处是扫描范围问题；这条已知 PRNG 写分支可在调用前被定位并阻断。事件 21 在这套扫描模型下不再尝试调用 | “3B 对所有事件、所有入口都不可能”；若其他事件未命中并安全返回，3B 仍有验证价值 |
| 已知拓扑完整扫完、无匹配，调用后 `snapshot-equal=false changed=prng` | 命中节点仍在 v244 的已知拓扑之外（例如未知生成器类型的边、另一条到图/状态机的路径、非模板关联关系），或调用前/调用中另有状态变化；v244 扩大后仍不足，立即停组 | “完全没法通过”；也尚未定位新的真实节点 |
| 出现 `template-scan-truncated`，没有实际调用 | 当前上限/可读性不足以作出判断；需要提高上限或审计新的生成器布局后再测 | “没有匹配”或“3B 不可行” |
| 扫描未截断、无匹配；调用后所有 `snapshot-equal=true`，且 R-1..R-6 通过 | 扩扫后的门控能安全地走到候选调用；v243 的 PRNG 变化未复现。下一步应检查返回记录并做 3B 的预测/当前/世界参照对照 | “3B 已通过”；也不证明所有事件、所有图状态永远不会触发 PRNG 分支 |
| 扫描无匹配但 `template-other>0` | 只覆盖了本文列出的已知生成器拓扑；未知类型节点没有展开。结论必须带上这个证据边界 | “模板树已物理穷举” |

**“完全没法通过”的证明边界**：即使全部 gate-ok 事件都被匹配项拒绝，也只能证明“对这批事件，当前 32696 候选调用会被已知写分支阻断”，不能排除别的查询入口、额外只读复制、或改变调用前提后的方案。是否继续投入 3B，应依据这个受限结论决定，不能把它升级成逻辑不可能。

## 2. 不变原则

- 不修改 32696 的入口、参数、调用线程、锁或容器构造；仍按 C-3B-PRED v1 §2，每个通过 admission 的 `(actor, request, source-generation)` 至多调用一次，不重试。
- 不调用 44448、32693 或 graph 写槽；不为“查清原因”增加任何引擎写操作。新增的模板/克隆读取全部是普通字段读取，不调用被扫描对象的虚函数。
- 保留 v242 gate 与 v243 activeNodes 扫描及其拒绝优先级；原 R-1..R-6 全部沿用，**R-4 仍是硬失败**。
- 任一实际调用出现 `snapshot-equal=false`、崩溃/挂起/exception、世界可见变化、重复调用或非主线程迹象：立即停止该组后续操作，保存日志和现场，不再调用 32696；恢复 v242 安装位，并按[隔离条例](../../testing.md#probe-isolation)登记。不得把“继续采几条看是否复现”作为补救。
- 本轮仍**不判 3B 通过**；通过条件仍是预测 vs 当前片段 vs 独立世界参照。安全调用与预测有用性是两个判据。

## 3. 扩大后的调用前扫描（admission）

### 3.1 保留的 v243 检查

保持 v243 的 gate、`baseline-partial`（`activeNodes` 完整可读且 ≤256）、activeNodes clone 的 `state-machine-inactive` / `random-transition-event`、主图 PRNG 可读性检查（`prng-unreadable`）。

### 3.2 模板生成器树与关联图

在 gate 为 `ok` 后、调用 32696 前，于同一 `runtime.updateLock` 内只读遍历：

1. **主行为图**：manager 的 active graph → `characterInstance.behaviorGraph` → `rootGenerator`（`hkbBehaviorGraph +0x80`）。
2. **关联行为图**：
   - 主图 `activeNodes[i].behavior` 指向、且不等于主图的 `hkbBehaviorGraph`；
   - 遍历过程中从 `hkbBehaviorReferenceGenerator +0x50` 读到、vtable 为 `hkbBehaviorGraph` 的图；
   - 对新发现的每个图读取它自己的 `rootGenerator` 并继续遍历。关联图按图身份去重，不从其他角色或陈旧缓存取指针。
   - activeNodes 作为关联图种子时只读取前 256 项，与 v243 `baseline-partial` 的边界一致；超过时置 `template-truncated=true`，且该请求本就会被 `baseline-partial` 拒绝。
3. 对所有种子根和生成器节点按下列已审计布局展开：

| 节点类型（精确匹配 vtable） | 读取的边 |
| --- | --- |
| `hkbStateMachine` | `+0x90` 的 states 数组，每项 `StateInfo`，generator 位于 `StateInfo +0x58`；同时读取该状态机 `+0x70 randomTransitionEventID` |
| `hkbManualSelectorGenerator` | `+0x48` 的 generators 数组 |
| `hkbBlenderGenerator` | `+0x60` 的 children 数组，每项 generator 位于 `+0x30` |
| `hkbModifierGenerator` | `+0x50` 的 child |
| `hkbBehaviorReferenceGenerator` | `+0x50` 指向的关联 `hkbBehaviorGraph`，按 3.2.2 加种子 |
| `hkbClipGenerator` | 叶子，不展开 |

已知但不在表中的类型以及完全未知的 vtable 不猜测布局，不展开；它们计入 `template-other`，并按 vtable 记录直方图 `template-other-vtables=[0x…:count,…]`。这是明确保留的覆盖边界，因此扫描日志不能把 `template-other>0` 的情况描述成“已穷举整棵物理树”。

### 3.3 上限、去重与“完整”的定义

- 图 ≤32、activeNodes 种子 ≤256、全轮去重后的节点 ≤262,144、边 ≤524,288、任一容器的条目 ≤512。计数只包含本轮扫描，不复用其他帧的缓存。
- 用“节点/图指针已见集合”防环并避免同一模板被多个入口重复扫描；不通过虚函数递归。主图与关联图的重复根只算一次。
- 单次扫描内可缓存 `VirtualQuery` 已确认的连续可读区间，避免对同一内存区域重复查询；缓存只在本次持锁扫描期间有效，不放宽可读判定、不跨请求/帧复用，也不改变触发上限或截断语义。
- 达到任一上限、遇到无法安全读取的非空结构指针/数组、或图根/图 vtable 不自洽，都必须置 `template-truncated=true`；不得静默截断后把剩余部分当作已扫完。
- `template-truncated=false` 的准确含义是：**上述已知类型、上述图集合，在冻结上限内读取完整**；它不等于没有 `template-other` 节点。
- 扫描结果不进入调用前后 `activeNodes`/clone 快照字段本身；但是扫描发现的所有行为图都纳入 PRNG 快照：调用前后读取每个图的 `[graph+0x78] → +4`，任一所列图不可读则拒绝 `prng-unreadable`，任一前后不同都记 `changed=prng`。主图仍沿用 v243 的 `graph-active`、`activeNodes` 与 clone 字段快照。

### 3.4 Admission 规则与优先级

`admit_prediction_call` 增加模板扫描的两个输入：模板匹配、模板截断。拒绝原因按以下顺序确定，保证多条件同时成立时报告最直接的安全证据：

1. v242 gate 的全部原因；
2. `baseline-partial`；
3. `state-machine-inactive`；
4. `random-transition-event`：activeNodes clone **或模板树中任一 `hkbStateMachine`** 的 `randomTransitionEventID == event-id`（适配逻辑将模板匹配并入该输入/policy 输入，但日志 reason 保持此字符串）；
5. `template-scan-truncated`（新增）；
6. `prng-unreadable`。

只要发现模板匹配，即使同时截断也应报告 `random-transition-event`，不能淹没已经找到的确定证据。只有 admission 返回 `ok` 才调用 32696。

## 4. 新日志

仅在 `NativeQueryPredictionProbe=true`、v242 gate 重新求值得到 `reason=ok` 时，每个请求在取得/释放锁后至多输出一行 `phase=scan`（日志在锁外写；字段值在锁内取好）。它位于该请求的 `phase=refused` 或 `phase=call` 之前；gate 不通过的请求不扫描也不输出 `phase=scan`。

```text
ANIMATION NATIVE PREDICTION actor=… request=… source-generation=… phase=scan
  scope=real-actor event='…' event-id=…
  active-machines=… active-event-matches=…
  template-graphs=… template-visited=… template-edges=…
  template-state-machines=… template-event-matches=…
  template-first-match=0x… template-truncated=<true|false> template-other=…
  template-other-vtables=[0x…:count,…] template-other-vtables-truncated=<true|false>
  template-event-ids=[…] template-event-ids-truncated=<true|false> scan-us=…
```

- `active-*` 是 v243 的 activeNodes clone 摘要；`template-*` 只统计第 3 节扩扫。
- `template-first-match`：第一个匹配的模板状态机地址；无匹配为 `0x0`。仅用于离线判读，不参与调用参数。
- `template-other-vtables`：未展开的 vtable 及其节点数，格式 `0x…:count`，输出按 vtable 升序；最多保留最先遇到的 32 种不同 vtable，超过时置 `template-other-vtables-truncated=true`。`template-other` 仍是全部未展开节点数，不因直方图截断而变小。
- `template-event-ids`：模板状态机中读到的非负 `randomTransitionEventID` 去重后升序列表，最多记录 32 个；超过时只列前 32 个并置 `template-event-ids-truncated=true`，但计数/匹配判断仍遍历全部（受节点上限约束）。
- `template-truncated` 按 3.3；`template-other` 是未展开的未知类型节点数。
- 既有 `phase=gate`、`phase=snapshot`、`phase=refused`、`phase=call`、`phase=record` 的字段保持不变；`phase=refused` 的 `reason` 集合增加 `template-scan-truncated`。

## 5. 判据（沿用 C-3B-PRED v1）

| 编号 | v244 判据 |
| --- | --- |
| R-1 身份/配置 | 干净 v244 构建；记录 DLL/PDB/INI/EXE 的 SHA-256；启动日志实读开关符合档位 |
| R-2 门控一致 | A 档（`NativeQueryPredictionProbe=false`）无任何 `phase=scan`/`call`；B 档只有 gate `reason=ok` 的请求出现恰好一行 `phase=scan`，并恰好对应一条 `refused` 或一条 `call`；`reason!=ok` 或仅 `intent` 的请求不扫描、不调用 |
| R-3 扫描与调用/记录 | 每条 `phase=scan` 字段齐全且计数自洽（`template-event-matches>0` ⇔ `template-first-match!=0`；仅当不存在更高优先级拒绝（gate、`baseline-partial`、`state-machine-inactive`）时，模板匹配必须报告 `refused reason=random-transition-event`）；`template-truncated=true` 时不得出现该请求的 `call`；只有 admission `ok` 才出现 `phase=call prediction-called=true`；`returned/count/record` 规则同 v243 |
| R-4 快照 | 所有 `phase=call` 的 `snapshot-equal=true changed=none`；任一 `false` 即本轮 FAIL，按停止规则处理 |
| R-5 安全 | `[E]` 0、无 exception/crash；关包后的世界动作相较 v242-B 无新增变化；停止规则未触发 |
| R-6 归档 | 完整 A/B 日志、各自实读 INI、构建/哈希记录放到 `docs/diagnostics/native-query-v244-20261226/`，登记行数和 SHA-256，并逐请求给出扫描/拒绝/调用/结果表 |

注意：**被 `random-transition-event` 或 `template-scan-truncated` 拒绝不是 R-2/R-3 失败**；它正是 v244 要采集的安全门控结果。R-4 只适用于实际发生的调用。

## 6. 上机顺序、A/B 与停止

1. 部署前备份安装位现有 DLL/PDB/INI 与日志；游戏进程必须已退出。备份/恢复记录写入本轮归档。
2. **A 档**：v244 DLL + `NativeQueryPredictionProbe=false`，其余与 v242-B 相同（`DetailedAnimationTrace=true`、`NativeQueryProbe=true`、`NativeQueryPredictionGateProbe=true`）；完成与 v243-B 同类操作，确认 0 条 `ANIMATION NATIVE PREDICTION` 或至少 0 条 scan/call（按 v243 口径记录）。换档彻底重启游戏。
3. **B 档**：同一 v244 DLL，仅把 `NativeQueryPredictionProbe` 改为 `true`；先按已知失败条件复现一次：第三人称、左法术右剑，开包触发 `ShdEquip` / event-id 21 的卸剑请求。等稳定，关包并核对日志中此 request 的 `phase=scan`，确认它被拒绝或安全返回；出现 R-4 false 就停组。
4. 上述单次请求没有触发停止规则，才继续完整矩阵：卸剑 → 装剑 → 再卸剑，每次待机稳定后再等 3 秒；关包观察世界动作 ≥10 秒；再做左盾右剑对照。每个 gate-ok 请求按顺序检查 disposition；若事后发现任一 `snapshot-equal=false`，立刻停止余下操作，不补测。
5. 退出后保存 B 档完整日志和实读 INI；按 §7 判读，不以“未崩溃”替代 R-4。

## 7. 结果登记模板

归档 README 至少包含：

- 构建 label、commit、DLL/PDB/INI/日志字节数与 SHA-256；
- R-1..R-6 表；
- 每个 gate-ok 请求一行：`request / event / event-id / phase=scan 摘要 / refused reason 或 call returned,count / snapshot-equal,changed`；
- 按 §1 选定**一个**受限结论，并注明 `template-truncated`、`template-other` 是否限制了结论；
- 是否回退、证据不足的下一最小动作（若有）。

若出现“扩扫仍未见匹配但 R-4 再失败”，不要立即再放宽调用；先把新失败归档为 v244 FAIL，再针对 `template-other` 类型、关联图发现路径和状态机模板/克隆关系补静态审计与下一份契约。

## 8. 实现与验证范围

- `native_query_policy.h`：admission 增加模板匹配/截断输入（保持 `random-transition-event` 文案），增加 `template-scan-truncated`；离线测试覆盖优先级与新原因。
- `native_query_probe.cpp`：新增有界只读模板扫描，读取主图/关联图根与 §3.2 的五类生成器；保留 activeNodes 扫描；扫描结果只写 `phase=scan`，模板匹配参与 admission；PRNG 前后快照覆盖扫描图集合。
- 不改 32696 调用、容器、锁持有范围或既有日志字段；不新增 INI 键（仍复用 `NativeQueryPredictionProbe`，默认 `false`）。
- 离线编译/测试须无警告通过；提交后以新 label 干净构建，再备份、部署。部署与上机结果分别登记，不能预先写成 PASS。

## 9. v245 跟进

v244-B 的实测结论为 **INCONCLUSIVE**：两次 gate-ok 均 `template-truncated=true`，被 `template-scan-truncated` 拒绝，0 call/snapshot/record（[归档](../native-query-v244-20261226/README.md)）。下一轮固定 scan-only 的局部截断诊断契约见 [v245（C-3B-SCAN-DIAG v1）](../native-query-v245-contract-20261226/README.md)；v245 代码已实现，尚未上机。
