# v155 站立装备投影：钩子装上、装载成功、预处理遍历超预算（2026-12-02）

**结论：v155 修好了 v154 的钩子自检，投影第一次真正跑通到作者节点预检这一步。三次装备请求全部在 `preflight_authored` 以 `child-limit` 拒绝，`BillyysGroup_Root`（`hkbStateMachine`）返回的子节点数超过 512 的上限。没有崩溃，源图全部 `outcome=stable`。**

## 现场

- 身份 `CharacterPanel-scenegraph-panel-clip-projection-v155-pose-sync-slot-20261202-ec062d9d42-cl94faaed0c6-20261202T144624Z`。
- 进程 23560 启动、3024 执行三次装备请求（request 2 / 6 / 10）。
- 产物：`CharacterPanel-v155-session.log`（完整原始文件未随仓库归档）（SHA-256 `61fe8b73…853ead0a`）。

## 已通过的门

```
[22:51:11.660] PANEL CLIP PROJECTION hooks=installed activate-route=native-bypasses-oar
[22:52:07.537] ... request=2 phase=source-control when=before outcome=recorded ... active-count=106 word-count=652
[22:52:07.537] ... request=2 posture=standing phase=paths sex=1 behavior-path='' project-name='DefaultFemale' candidates=3
[22:52:07.546] ... request=2 posture=standing phase=load-try 1/3 source=race-bg-model path='Actors\Character\DefaultFemale.hkx' outcome=matched
```

- `hooks=installed`：v154 的 `pose[25]` 修正（`58533`→`58538`）生效，26 条自检全过。
- `load-try ... outcome=matched`：`63585` 装载成功，且 `projectData`/`projectDBData`/`data`/`rootGenerator`/`binding_set` 五项全部与源一致。
- `source-control when=before outcome=recorded`：源图前后快照可用（106 个活动节点、652 个变量字、队列头哈希）。

## 失败点

三次请求的拒绝行完全相同：

```
[22:52:07.546] ... request=2 phase=authored-check status=rejected node='BillyysGroup_Root' node-id=206
               clone-address=0x7ff6c9cd8e50 clone-rva=0xad8e50 reason=child-limit
[22:52:27.227] ... request=6 ... 同一节点，同一理由
[22:52:52.700] ... request=10 ... 同一节点，同一理由
```

随后：

```
phase=equip outcome=fallback reason=unsupported-authored-node detail='child-limit'
phase=cleanup path=cold-release outer-graph=0x1ce73514500
phase=source-control when=after-cleanup outcome=stable ... active-count=106 ... word-hash=9c2ea0e6...
```

**你修好的部分都成立**：`cleanup path=cold-release` 说明未激活壳走的是"先清 graph 引用再 `63556`"的冷路径，没有触发 v153 的 `Deactivate` 崩溃；`source-control outcome=stable` 说明源图的变量字、活动节点身份、队列头在请求前后逐位相同。v153 的那颗雷确实被绕开了。

## 根因

`preflight_authored` 是对作者节点树的 BFS 遍历，每个节点调 `slots[9]`（`GetChildren`）收集子节点再入队。`children.collect()` 要求 `0 <= size <= Authored_Child_Limit`（512），否则返回 false，外层立刻 `child-limit` 拒绝。

用解包镜像反汇编确认 `BillyysGroup_Root` 的真实类型与行为：

| 项 | 证据 |
| --- | --- |
| 类型 | 遍历 `analysis.json` 的 vtable 表，`slot12 == 0xAD8E50` 唯一命中 **`VTABLE_hkbStateMachine`**（vtable `0x1964250`） |
| clone | `0xAD8E50`（ID 59341），分配 `0x108` 字节后跳 `0xAD7740`；在 `Allocating_Clones` 白名单内，clone 本身安全 |
| slot 9 | `0xAD86D0` |
| 语义 | `test dl,1; je 0xAD8746`——**flags bit0（`kActiveOnly`）为 0 时走完整枚举分支**：`cmp [rcx+0x98]` 得到 state 数，`0xAD87D8: jl 0xAD8780` 循环把每个 state 的 `[rdx+0x58]` 子生成器推进 collector |

代码传的 flags 是 **0**（`ChildCollector collector{ &m_children, 0 }`），即"不要只看激活项，枚举全部 state"。一个装了动画 mod 的状态机自然远超 512。

**这不是笔误，是预算与用途的错配**：`window.authored` 的作用是让 `private_active_nodes` 能判断"活动节点是否仍指向共享模板"（是则拒绝，防污染源图），因此遍历**必须覆盖整棵树**，不能因某个状态机子节点多就整体 fallback——否则任何装了动画 mod 的角色都用不了这条路线。

## 修复方向（v156）

保留完整递归遍历，提高每节点上限，并记录真实规模：

- `Authored_Child_Limit` 512 → **32768**。
- `preflight_authored` 成功遍历后新增一行 `phase=authored-walk outcome=complete nodes=N widest-children=M widest-node='…'`，把实际规模打出来，供下一轮定预算。

`Authored_Node_Limit`（262144）保持不变，仍是总量护栏。

## 本轮边界

- 未验证：`preflight_authored` 通过之后的所有环节——`58453 activate`、`WeapEquip` 派发、三次 `UpdateGraph`、clip 捕获与 `standing_branch` 判定、`preferred-base` 选择、`active-stop` 热退出。
- 未验证：`BillyysGroup_Root` 这个状态机在通过遍历后，其子节点是否会触发 `unverified-clone` 或 `intercepted-children`。提高预算只是让遍历走完，不代表后续每一步都合法。
- 未验证：多状态机递归展开后 `window.authored` 的规模是否会让 `private_active_nodes` 的 `contains` 判定产生误拒。
