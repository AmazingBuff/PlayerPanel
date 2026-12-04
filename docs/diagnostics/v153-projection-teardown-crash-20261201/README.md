# v153 站立装备投影第二轮：装载成功，teardown 崩溃（2026-12-01）

**结论：v153 的 race 候选修复完全生效——`63585` 第一次装载成功（`Actors\Character\DefaultFemale.hkx`）。但紧接着走 fallback，`ScratchShell` 析构销毁一张"装载成功却从未激活"的图，`63556 → 58331` 在 `activeNodes == null` 上崩溃。这正是 G1 审计（2026-10-28）早已判为 NO-GO 的操作。**

## 现场

- 身份 `CharacterPanel-scenegraph-panel-clip-projection-v153-race-paths-20261201-45ab223656-cl94faaed0c6-20261201T145158Z`。
- 站位、暂停背包、右手装备单手武器。进程存活 1:32。
- 产物：`crash-2026-12-01-23-00-51.log`（完整原始文件未随仓库归档） · `CharacterPanel-v153-crash-20261201.log`（完整原始文件未随仓库归档）。

## 日志：装载第一次成功

```
[23:00:51.560] PANEL CLIP PROJECTION actor=00000014 request=3 posture=standing phase=paths
               sex=1 behavior-path='' project-name='DefaultFemale' candidates=3
[23:00:51.569] PANEL CLIP PROJECTION ... phase=load-try 1/3
               source=race-bg-model path='Actors\Character\DefaultFemale.hkx' outcome=accepted
[23:00:51.569] PANEL CLIP PROJECTION ... phase=equip outcome=fallback reason=loaded-graph-not-private
```

三件事同时得到确认：

1. **v152 的 fallback 根因诊断正确**：`behavior-path=''`、`project-name='DefaultFemale'`，与判读完全一致。
2. **race 字段是正确路径**：第 1 个候选 `race->behaviorGraphs[sex].model` 就被接受，路径 `Actors\Character\DefaultFemale.hkx`。v153 的候选序列修复有效。
3. **新失败点在装载之后**：`loaded-graph-not-private`。我的校验是 `rootGenerator == 源的 rootGenerator` 即拒——而 G1 审计记录过"加载器把项目级生成器树作为共享数据借给候选"，所以**共享 rootGenerator 是正常现象，不是错误**。这条校验写错了。

## 崩溃栈

```
[0] 0x7FF6EFA51FC3  SkyrimSE.exe+0AB1FC3  movsxd r15,[rax+0x08]   rax=0  → 58331+0x53
[1] 0x7FF6EFB4D324  SkyrimSE.exe+0BAD324  nop                     → 63556+0x64
[2] CharacterPanel.dll!standing_equip_base  panel_clip_projection.cpp:538
[3] controller.cpp:1050  AnimationController::request
```

地址库解析：`58331` = `0xAB1F70`，崩溃点 `0xAB1FC3` = **+0x53**；`63556` = `0xBAD2C0`，栈帧 `0xBAD324` = **+0x64**。两帧精确咬合。

`58331` 是 `hkbBehaviorGraph::Deactivate`。按 G1 审计的指令级记录，它在先做 `mov rax,[rcx+0x98]`（`activeNodes`）后**直接** `movsxd r15,[rax+8]`——**对 `activeNodes` 没有任何空检查**。本次栈正是 `rax=0` → 读 `0x8`。`RSP+90` 的 `hkbCharacter*` 是私有壳，与其吻合。

## 根因：踩了 G1 审计早已判 NO-GO 的两条

`docs/independent-behavior-graph.md` 的 [G1 遗留一](../independent-behavior-graph.md#g1-遗留一装载图停用销毁2026-10-28-审计判定-no-go) 在 2026-10-28 就写清了：

**① 未激活的图不能销毁**

> `hkbBehaviorGraph::Deactivate` … 先 `mov rax,[rcx+0x98]`（`activeNodes`）再 `movsxd r15,[rax+8]`：**对 `activeNodes` 没有任何空检查**。G1b v3 的崩溃就是这一步（从未激活的图 `activeNodes=0`），指令级原因在此确认。

以及 `independent_graph.cpp:1813-1818` 的现成契约：

> a loaded graph **cannot be destroyed while unactivated** — the destructor's `hkbBehaviorGraph::Deactivate` dereferences the null `activeNodes` — so the assembled candidate is kept alive by an owning smart pointer that is never released

我的 `ScratchShell` 析构写的是"若 `graph->isActive && graph->activeNodes` 才 Deactivate，然后无条件 `63556` 销毁"。但 `63556` 自己内部会走 `58315` 构造 context 再调槽 7——**`isActive=false` 时 `activeNodes` 为空，它照样进去崩**。我那道 `if` 只挡住了自己那次直接调用，挡不住析构里面的。

**② 候选与源共享 `rootGenerator`，销毁有污染源图的风险**

> 三份日志里候选与源的 `root-generator` 是同一个指针…加载器把项目级生成器树作为共享数据借给候选，激活时才建自己的活动节点数组。Deactivate 的循环正好走 `activeNodes` 条目并对部分条目回调——若任一条目指向共享模板而非克隆，就会改到源图的状态。…**在"活动节点条目是否为克隆"取证之前，正常存档上不做销毁实验。**

G1 的结论：**"崩溃可复现、可放弃；源图被污染会跟着存档走。"**

## 与本轮的因果关系

`loaded-graph-not-private` 触发提前返回 → `ScratchShell` 析构 → 销毁未激活的装载图 → 崩。

换句话说：**v153 把装载修对了，于是第一次真正走到 teardown，就撞上了 G1 早就标记的那颗雷。** 之前两轮都没走到这里（v151 崩在克隆、v152 崩在装载），所以这个已知问题一直没被触发。

## 状态

- **安装位已回滚到 v150**（DLL `747D251C…` = 崩溃前一贯的已知良好版本），**`PanelClipProjection=false`**。可以正常游玩。
- 回退来源：`dist/v152-load-recipe-20261201/CharacterPanel-pre.*`。
- v153 不再部署。

## 要接着做必须先解决的事

按 G1 审计留下的门槛，继续这条线需要先回答：

1. **装载成功但未激活的图，能否安全销毁？** G1 的答案是不能（空 `activeNodes`），且给出了"永不释放"的既有做法。若沿用该做法，投影每做一次装备就泄漏一张图——但投影是每次换装都要跑的，不像 G1 候选那样每进程一次。**这是与 G1 场景的根本区别，必须单独裁定。**
2. **`rootGenerator` 共享是否意味着销毁会污染源图？** G1 明确要求先取证"活动节点条目是否为克隆"。
3. **能否不解构、`BShkbAnimationGraph` 用栈存储但让引擎不认领？** 需要确认 `63556` 是否有可跳过的替代前缀，或改成先 Activate 再 Deactivate 的配对路径（但那又要求激活成功，需要整条 `58453`/`58329` 链先跑通）。

这三条都不是改几行代码能定的，且第 2 条一旦判断错，污染会进存档。
