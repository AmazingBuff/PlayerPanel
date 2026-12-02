# v157 诊断判读：源图安全；无投影片段根因是驱动配方不完整（2026-12-02）

**结论：v156 的三个疑点全部落定。源图没有被污染（只有 `cloneState` 变，六个指针/身份字段全不动）。`private-character` 同址是 `std::optional` 栈槽复用，四次构造与析构严格成对。无投影片段的根因是 `panel_clip_projection.cpp` 用 `REL::ID(58329)` 单步更新图，而 G2 验证过的完整帧驱动是 `63587` 配方 —— 差异导致三次 update 完全不推进活动节点（`active=111` 恒定），也没有任何 clip generator 进入 single-play。**

## 现场

- 身份 `CharacterPanel-scenegraph-panel-clip-projection-v157-diagnostics-20261202-ac3aef808c-cl94faaed0c6-20261202T152241Z`。
- 进程 26196 启动、37020 执行四次装备请求（request 2 / 4 / 8 / 12）。
- 产物：[完整面板日志](CharacterPanel-v157-session.log)（SHA-256 `2d248ecc…3e51b27f`）。

## 一、源图未被污染（门已通过）

逐字段哈希把 v156 的 `outcome=changed` 拆到字段级。四次请求的七个字段里，**`template`、`clone`、`behavior`、`unk88`、`userData`、`id` 六项全部恒定**：

| request | fields-moved | active-count |
| --- | --- | --- |
| 2 | `cloneState` | 106 → 106 |
| 4 | （无） | 106 → 106 |
| 8 | （无） | 99 → 99 |
| 12 | （无） | 84 → 84 |

request 2 的 `after` 哈希 `8823cc4870e543ef` 正是 request 4 的 `before` 哈希，说明 `cloneState` 的变化是一次性的状态落定（引擎在共享节点上写克隆状态位），之后完全静止。

`cloneState` 是 `hkbNode::CloneState`（`kDefault/kTemplate/kClone/kShareable`）的位标记，不是节点指针。**没有任何指针或行为图身份字段被改写，因此没有写进共享模板，源图安全。** G1 审计"源图被污染会跟着存档走"的风险在本轮不成立。

**判据放宽结论**：`SourceControl` 的完整相等比较把 `cloneState` 计为变化，导致 request 2 报 `changed` 从而触发 `source-control-mismatch` fallback。可以把 `cloneState` 从源图稳定性判据中排除，或在比较时单独记录而不否决。

## 二、private-character 同址 = 栈槽复用（非缺陷）

```
request=2  phase=shell this=0x9d9f2fac80 storage=0x9d9f2fac80
request=2  phase=shell-destroy this=0x9d9f2fac80
request=4  phase=shell this=0x9d9f2fac80 storage=0x9d9f2fac80
request=4  phase=shell-destroy this=0x9d9f2fac80
request=8  ...  同址
request=12 ...  同址
```

四次构造与四次析构严格一对一，`this` 与 `storage` 相同。`ScratchShell` 位于 `std::optional` 的栈槽内，同一调用深度每次 `emplace` 复用同一地址是预期行为。**每次都是真实新建、用完即销毁**，与 v156 观察到的 `private-graph` 每次不同一致。

## 三、无投影片段的根因：驱动配方不完整

驱动过程的日志：

```
phase=setup-ready active=97  sneak=0 locomotion=0 right-type=0
phase=dispatch event=WeapEquip id=2 right-type=4 right-equipped=4
phase=step step=0 active=111 captured=0     ← dispatch 让 97→111，事件生效
phase=step step=1 active=111 captured=0     ← update 完全不推进
phase=step step=2 active=111 captured=0
phase=step step=3 active=111 captured=0
phase=drive-done steps=3 captured=0 armed=true capture-calls=1 single-play=0 active=111
```

三个判据各指向同一处：

1. **`dispatch` 生效**：97 → 111，说明 `58377` 事件派发与状态机转移是活的。
2. **`update` 无效**：三次 `58329` 调用后 `active` 恒为 111，没有任何活动节点变化。
3. **`capture-calls=1`、`single-play=0`**：整个驱动期间 clip 捕获钩子只被调用一次，且那次 `clip.mode != kModeSinglePlay`。没有任何 clip generator 被激活为单次播放。

对照 G2 已验证的驱动配方（[drive_step_policy.h](../../../src/animation/behavior_graph/drive_step_policy.h) 的 `drive_graph_step`，被 `independent_graph.cpp:262` 调用）：

```cpp
pipeline(graph);                                                    // 前置管线
graph.characterInstance.behaviorGraph->updateActiveNodes = true;    // 关键标志
record: {dt@+0x00, eye@+0x18, +0x2B=1, +0x2C=1, +0x2E=1};
update(graph, record.data());                                       // 63587 完整帧配方
graph.numAnimBones = graph.characterInstance.numPoseLocal;
generate(graph);                                                    // 63581/63585 采样
```

`independent_graph.cpp:141` 的记录写明：

> Audit 13: 63587 是引擎的完整 per-frame update recipe（ctx build 58315, preupdate 63761, the behavior update through indirect calls, event drain 63583, pose apply 58429, and the numAnimBones/0x245=0x101/0x246 + generatorOutputs-swap bookkeeping）。**v15 用一次直接 63587 调用替换了裸的 58329。**

而 `panel_clip_projection.cpp` 只做了：

```cpp
static const REL::Relocation<UpdateGraph> update{ REL::ID(58329) };
update(graph, scratch->context(), Time_Step);
```

反汇编 `58329`（`0xAB1890`）确认它是 `hkbBehaviorGraph::Update`，入口 `cmp qword [rdx+8], 0; jne`——守卫 `context.behavior` 后直接进入图遍历，**不包含** preupdate 63761、事件队列排空 63583、姿态应用 58429 与生成簿记。

四处缺失：

| 项 | G2 配方 | v157 实现 |
| --- | --- | --- |
| `updateActiveNodes = true` | 显式置位 | **缺失** |
| 更新记录 | 0x30 字节 `{dt, eye, +0x2B=1, +0x2C=1, +0x2E=1}` | **用 `hkbContext` 直调 58329** |
| 完整帧配方 | `63587`（含 63761/63583/58429） | **只有 `58329`** |
| 采样/生成 | `numAnimBones = numPoseLocal` + `generate()` | **缺失** |

`updateActiveNodes` 缺失最直接：引擎只在它为真时才重建活动节点并驱动 clip generator 的激活。不发这个标志，`Update` 只是空转，正好解释了 `active=111` 恒定。

`capture-calls=1` 的那一次调用来自 `dispatch` 内部的路径，其 clip 不是 single-play，所以 `single-play=0`。

## 下一步

把投影的驱动循环换成 G2 已验证的 `drive_graph_step` 形态：置 `updateActiveNodes`、构造 0x30 字节更新记录、调用 `63587`、同步 `numAnimBones` 并调用生成入口。这需要对着 `drive_step_policy.h` 与 `independent_graph.cpp` 的 `frame_pipeline`/`update`/`generate` 三个 lambda 逐个对齐，属于行为改动而非诊断，须单独一轮实现与上机。

**本轮边界**：没有验证 `63587` 在隔离壳上是否通过它自己的门（`+0x110`、`[[+0x110]+0x20]`、`+0x208`、`[[+0x208]+0x12c]`）；G2 的记录提到这些门可能在候选上阻塞，当时的处置是先 pre-registered 再上机。替换驱动配方前应沿用同样的预注册。
