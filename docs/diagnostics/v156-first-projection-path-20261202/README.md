# v156 站立装备投影：首次进入完整投影路径，三处新问题（2026-12-02）

**结论：v156 是这条线第一次跑通"钩子 → 装载 → 作者遍历 → 建图 → 激活 → 派发 → 拆除"的全链路。v153 的 teardown 崩溃和 v155 的遍历预算问题都没有复现。但投影片段仍未产出（三次都是 `no-standing-equip-activation`），另有两次异常需要判断：request 2 的源图快照 `changed`、以及 `private-character` 三次同址。**

## 现场

- 身份 `CharacterPanel-scenegraph-panel-clip-projection-v156-authored-walk-budget-20261202-44a342fbfb-cl94faaed0c6-20261202T150621Z`。
- 进程 22376 启动、28000 执行三次装备请求（request 2 / 6 / 9）。
- 产物：[完整面板日志](CharacterPanel-v156-session.log)（SHA-256 `1cf6bfe8…b445f7aa`）。
- 安装：DLL `E0C7BA05…`、PDB `221FA0E2…`，INI 与 v155 相同（`PanelClipProjection=true`、`DisplayPose=false`、`IndependentGraph=off`）。

## 已通过的完整链路

```
[23:10:59.427] hooks=installed activate-route=native-bypasses-oar
[23:12:00.637] request=2 phase=source-control when=before outcome=recorded active-count=106 word-count=652
[23:12:00.637] request=2 posture=standing phase=paths sex=1 candidates=3
[23:12:00.645] request=2 phase=load-try 1/3 path='Actors\Character\DefaultFemale.hkx' outcome=matched
[23:12:00.649] phase=authored-walk outcome=complete nodes=35447 widest-children=2878 widest-node='1HM_AttackBehavior'
[23:12:00.649] request=2 phase=setup source-sneak=0 shared-authored-root=true ... authored-nodes=35447 initial-right=0 target-right=4
[23:12:00.649] request=2 phase=setup-ready active=97 sneak=0 locomotion=0 right-type=0 right-equipped=0
[23:12:00.649] request=2 phase=dispatch event=WeapEquip id=2 right-type=4 right-equipped=4
[23:12:00.649] request=2 phase=cleanup path=active-stop outer-graph=0x26772fcc780
```

三次请求的 `nodes=35447 / widest-children=2878 / widest-node='1HM_AttackBehavior'` 完全一致（同一张作者树，确定性）。

**v155 的预算修正成立**：最宽节点的子节点数是 2878，落在 32768 以内；若仍用 512 必然拒绝。

**v153 的 teardown 崩溃未复现**：`cleanup path=active-stop` 表示走的是激活后热停路径（`63556` 在 `+208` 非空时会调 `Deactivate`，此时图已激活、`activeNodes` 非空）。进程正常结束，无崩溃报告。

## 问题一：无投影片段（功能阻塞）

三次请求全部：

```
phase=equip outcome=fallback reason=no-standing-equip-activation detail=''
```

`collect_standing_clips` 在 `dispatch` 与三次 `update` 后都没有收到任何满足条件的 single-play clip（`clips` 为空时该函数直接返回 true，所以没有 `phase=update` 行，也没有 `phase=dispatch ... base=...` 行）。

**这不是新现象。** G2 v8e（2026-10-24）在同一 `id=2`、同一 `active=97` 的条件下记录过完全相同的形态：

> `inject event='WeapEquip' id=2 result=dispatched`；**状态机真实转移**：活动节点 **97 → 92**、变量集哈希变化；但 gen 元素与姿态哈希仍恒定

即 `WeapEquip` 能让状态机转移，但**没有驱动 clip generator 的 `Activate`**。v8e 当时把这归入"槽 2 输出绑定门"。本轮 `setup-ready active=97` 与 v8e 的"激活后 97 节点"逐位吻合，`initial-right=0 → target-right=4` 的输入写入也正确，说明派发链本身没坏，缺的是"转移之后谁来激活 clip"。

**尚未验证**：本次是否也发生了 97→92 的转移（日志没有活动节点复读行）；`capture_clip` 是否被调用过（`armed=true` 之后是否有 `kModeSinglePlay` 的 clip）；`standing_branch` 是否因 `selected_start` 判据不满足而丢弃了已捕获的 clip。

## 问题二：request 2 的源图快照 changed

```
when=before     active=0x26744e53c80 active-count=106 active-identities=125a7b4feb7dd521
                                                    word-hash=bfb991266dea94b5 queue-header=1e917ad2953bdb39
when=after      active=0x26744e53c80 active-count=106 active-identities=8f9381a4c35cb923
                                                    word-hash=bfb991266dea94b5 queue-header=1e917ad2953bdb39
```

要点：

- `active` 指针未变、`active-count` 未变、`words` 哈希未变、`queue` 头未变；**只有 `active-identities` 变**。
- request 6 与 request 9 的同一比较是 `outcome=stable`（完全逐位相同）。

`active-identities` 哈希覆盖每个 `hkbNodeInfo` 的七个字段：`nodeTemplate`、`nodeClone`、`behavior`、`unk88`、`nodeClone->userData`、`nodeClone->id`、`nodeTemplate->cloneState`。其中 `userData` 是 `hkbNode::Update` 的正常写目标（`userData |= 1`），`cloneState` 也可能被引擎刷新。

**不能据此判定源图被污染**，也不能排除：request 2 是面板打开后的第一次请求，`ANIMATION WORLD snapshot=paused-source` 记录于 23:12:00.636，源图正处在装备切换过程中。需要把哈希拆成逐字段才能定位是哪一个字段变化，以及变化发生在 `dispatch` 之前还是之后。

**这一项必须在继续之前落定**：G1 审计的判词是"崩溃可复现、可放弃；源图被污染会跟着存档走"。

## 问题三：private-character 三次同址

```
request=2 private-character=0x80f41ab100 private-event-queue=0x26772fe9c20 private-graph=0x26772fcc780
request=6 private-character=0x80f41ab100 private-event-queue=0x26772fe9c20 private-graph=0x26773009040
request=9 private-character=0x80f41ab100 private-event-queue=0x26772fe8510 private-graph=0x2677308fcc0
```

`private-graph` 每次不同（三次三个地址），但 `private-character` 三次都是 `0x80F41AB100`，且 request 2/6 的 `private-event-queue` 也相同。

`ScratchShell` 把 `BShkbAnimationGraph` 放在成员数组 `m_storage` 里，对象地址取决于 `std::optional<ScratchShell>` 的栈槽；同一调用深度复用到同一栈地址是**可能的**。`request=6/9` 的 event queue 不同、`request=2/6` 相同，也符合"分配器复用了刚释放的块"。

**尚未验证**：三次请求是否真的新建了三个 shell（`63555` 各调一次），还是 `std::optional::emplace` 复用了同一对象。日志里的 `outer-graph` 三次各不相同（`0x26772fcc780 / 0x26773009040 / 0x2677308fcc0`），与 `private-graph` 一致，说明**图确实每次新建**；`private-character` 同址更可能是栈复用。

## 下一步（按优先级）

1. **问题二先行**：把 `active-identities` 拆成逐字段哈希（`template/clone/behavior/unk88/userData/id/cloneState` 各一个），并在 `dispatch` 前加一次中间快照。若只有 `userData` 变，判定为引擎正常刷新并放宽判据；若 `nodeClone`/`cloneState` 变，立即停止该路线。
2. **投影片段**：在 `update` 循环里补一行活动节点计数（`active=97→?`），确认是否发生 v8e 记录过的 97→92；给 `capture_clip` 加一个"hook 被调用"的计数器，区分"没有 clip 激活"与"捕获被过滤"。
3. **shell 身份**：在 `ScratchShell` 构造与析构各打一次 `this` 指针，确认三次是否真的三次新建。

这三点都是只读诊断，不改判定逻辑，风险可控。
