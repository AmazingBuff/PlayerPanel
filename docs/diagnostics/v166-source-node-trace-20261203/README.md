# v166：世界侧节点增量追踪（2026-12-03）

**目的：拿到「世界装备序列中，行为图 activeNodes 如何一步步加上装备节点」的全量名单。这是投影缺口最后一块未取证的数据——投影图 `captured=0` 有两种可能（没进装备态 / 进了但选择器没选中），节点名单能区分它们。**

## 为什么需要这一轮

v165 之后，投影线的所有其他数据都已就位：

| 已知 | 来源 |
| --- | --- |
| 世界写 `iRightHandType 0→4`、`iRightHandEquipped 0→4` | [世界真值](../world-equip-truth-20261203/README.md) |
| `iRightHandType=4` 就是钉锤分支（13 分支静态枚举） | `weapequip_v3_full.txt:602-619` |
| `WeapEquip → state 10` 在 `Default_State` 上是 `cond=null` 无条件转移 | `0_master_v3.txt:8836` |
| `currentDefaultState`(var 113) 主图内只读不写，是引擎回填 | `0_master_v3.txt:11271,11607` |
| 投影自己的 active set 是 97→111→97，`captured=0` | [v165 判读](../v165-equip-verdict-20261203/README.md) |

**缺的**：世界那 0.5 秒里，active set 具体加了哪些节点。有了它就能回答：世界进 state 10 后是否真的激活了 `Mac_Equip` 的 clip generator、是第几帧、挂在哪个父节点下。投影的对应数据拿同样的判据一比，缺口就精确定位了。

## 本轮配置

```
[Experiment]
SourceTimeline=on
SourceTransientWatch=true
SourceNodeTrace=true      ← 本轮新增
PanelClipProjection=false ← 关投影，避免两个窗口抢同一支图
IndependentGraph=off
[Diagnostics]
DetailedAnimationTrace=true
```

`PanelClipProjection` 必须关闭：投影会自己建私有图并 arm 一个 concurrent 窗口，与本轮的 `on` 世界窗口互斥。

## 一个已纠正的历史结论

`docs/independent-behavior-graph.md:2683` 记载 2026-10-31 的 v56 探针「typed setter 路线判死」。核对该段原文，它挂的是 **REL 63607/63609**（`BShkbAnimationGraph::SetGraphVariableBool/Int`），零命中后自己推断「引擎的装备态写更可能是 manager 层入口 **AE32886** 直接写字数组」——而 `AE32886`（`0x54B7B0`）从未被挂过。

所以该裁定成立的范围只是「不经 63607/63609」，不是「不存在外部写入」。本轮不做写入栈采集（v165 已确认写入时序不是阻塞点：`iRightHandType` 在装备 revision 后 15 ms 就写对了），但这条区分记录在案，供后续需要时引用。

## 采集步骤

1. 用同一个测试存档（钉锤 `000139B8` 未在右手），站立不动。
2. **F7 开窗**（面板外，`on` 生命周期），窗口 20 秒。
3. 在暂停背包里打开面板，确认双手空，装备钉锤。
4. 等约 3 秒，卸下。
5. 再装备一次，等约 3 秒，关闭背包。
6. 保存完整 `CharacterPanel.log`。

若一次窗口不够（装备序列超过 20 秒或需要多轮），重复 F7 即可——每轮窗口独立，日志按 `window-open` / `window-closed` 分段。

## 判读要点

新日志行长这样：

```
SOURCE TIMELINE node-delta kind=added tsc=… index=42 clone=0x… clone-id=1234 template=0x… template-id=1234 copy=1 active-count=120 name='Mac_Equip' template-name='Mac_Equip'
SOURCE TIMELINE node-delta kind=summary tsc=… added=14 removed=11 active-count=120 lines=…
```

三个判据：

| 观察 | 含义 | 下一步 |
| --- | --- | --- |
| `Mac_Equip` 出现在 `kind=added` 里，且 tsc 落在 `currentDefaultState 0→10` 之后 | 世界确实靠状态机进入装备态并激活了钉锤 clip | 投影的驱动配方缺的是「进 state 10」这一步，按 v166 的节点序列对齐重做驱动 |
| `Mac_Equip` 出现，但 tsc 早于 `currentDefaultState 0→10` | clip 由选择器直接激活，不依赖状态机转移 | 投影应在派发前就满足选择器条件，而不是等状态机 |
| 整个窗口都没有 `Mac_Equip` | 世界走的不是 `Mac_Equip` 分支（可能 OAR 在更早层替换） | 转查 OAR 侧的分支决策，投影路线需重新评估 |

特别注意 `copy=` 字段：`2=kClone`。投影的 `preflight_authored` 曾以「节点仍是共享模板」为由拒绝，这个字段能确认世界侧对应节点是不是克隆。

## 构建身份

- 分支 `oar-idle3`，DLL SHA-256 `f0c094bf…159144`，2,192,896 B。
- 离线测试 10+7+3+2+**7**（新增 `source_node_trace_policy_test` 7 例：基线、无变化、新增、移除、重排不算变化、空指针忽略、增删同时）。
- 回退：`dist/v166-source-node-trace-20261203/CharacterPanel-pre.*`（v165 `F0DD6F93…`）+ `CharacterPanel-pre.ini`。
