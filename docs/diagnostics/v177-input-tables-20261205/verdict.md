# v177 判读：子图从未获得值数组，不是"写错数组"（2026-12-05）

**结论：`weapequip` 子图对象存在且可遍历，但它的 `variableValueSet` 全程为 null。问题不在"投影写私有表、选择器读源表"，而在子图没有被装载成可运行的图。**

这否证了 v177 README 里的方案一前提，也修正了 v176 之后"补输入变量"的方向。

## 证据

日志 [CharacterPanel-v177-input-tables.log](CharacterPanel-v177-input-tables.log)（SHA-256 `a9349e75…7df80`，231,909 B，958 行）。DLL `3bb73054…59081f`，运行时 1-6-1170-0。

### 1. 源图里 `iRightHandType` 已经是 4

```
[16:09:10.345] VARIABLE WRITE name='iRightHandType' value=4 holder=0x2a8dd46a0b8
[16:09:10.345] INPUT TABLE tag=before-dispatch name='iRightHandType'
               private-idx=35 private-value=4  source-idx=35 source-value=4  child-idx=-1
```

`source-value=4` —— **v174 那次的 `source-value=0` 没有复现**。引擎的 `OnItemEquipped` 写入在投影之前就落到了源图（`holder` 即引擎那张表）。因此"投影写私有表 → 选择器读源表 → 看到 0"这条推断在本次运行中不成立：源图本来就有正确的 4。

### 2. 子图存在、可遍历，但没有值数组

```
[16:09:10.345] CHILD SYNC ref=0x2a7343f9d30 child=0x2a735102070 copy-state=0 skipped=not-a-clone
[16:09:10.345] INPUT TABLES tag=after-dispatch ref=0x2a7343f9d30 child=0x2a735102070
               private-words=0x2a773488000 child-words=0x0 source-words=0x2a773303000 child-reads=unknown
[16:09:10.345] INPUT TABLE tag=after-dispatch name='iRightHandType' child-idx=12 child-value=-1
```

四个采样点（`before-dispatch` / `after-dispatch` / `after-update` ×2 / `drive-done`）全部 `child-words=0x0`。

同一个对象在 `SELECTOR WALK` 里被完整遍历：

```
[16:09:10.366] SELECTOR WALK bfr name='WeapEquipBFR' referenced=0x2a735102070 vtable-match=true accepted=true
[16:09:12.125] SELECTOR WALK graph=0x2a735102070 behavior='WeapEquip.hkb' root='WeapEquipRoot'
               visited=82 edges=242 sm=15 msg=15 blend=18 modgen=0 clip=33 bfr=1 selectors=3
```

所以 `+0x50` 指向的是一张**结构完整**的 `hkbBehaviorGraph`，只是它没有 `variableValueSet`。`child-idx=12`（`iRightHandType` 在子图 19 词表里的索引）能读到，说明 `data` → `stringData` → `variableNames` 都在，缺的只是值的数组。

这也解释了 `capture-calls=1 single-play=0`：选择器所在的图不运行，装备 clip 从不激活。

### 3. `copy-state=0` 是 `kDefault`，不是"未初始化"

`extern/CommonLibSSE/include/RE/H/hkbNode.h:47`：

```cpp
enum class CloneState { kDefault = 0, kTemplate = 1, kClone = 2, kShareable = 3 };
```

同一进程里其他 BFR 都是 3：

```
[16:06:10.841] CHILD SYNC ... copy-state=3 skipped=not-a-clone
[16:09:20.069] CHILD SYNC ... copy-state=3 skipped=not-a-clone
[16:09:21.520] CHILD SYNC ... copy-state=3 skipped=not-a-clone
```

只有投影这次派发路径上是 `0`。结合 `UpdateSync`（`0xACCE90`）的判定 `cmp byte [rax+42h], 2 / jne skip`——只有 `kClone(2)` 才转发——`kDefault(0)` 与 `kShareable(3)` 在这个入口上**行为相同：都跳过**。

因此 `copy-state` 在本问题里不是判别关键（v173 已记 `+0x42` 跨对象类型不可靠）。真正的判别是值数组的有无。

## 修正

| 之前的说法 | 现在的事实 |
| --- | --- |
| v177 README 方案一前提：投影写私有表、选择器读源表 | 源图已有 4；子图**没有值表**，无论读哪份都读不到 |
| v176：可写的输入是 `iRightHandType` 等 | 写入落点不是瓶颈；`iRightHandType=4` 在两张表里都已正确 |
| v175：缺变量序列 | 缺的不是变量值，是**子图的运行态** |

`SELECTOR WALK` 的三行 `var=12 value=0` 应这样读：`selector_walk.cpp:374-377` 取的是 `graph.behavior->variableValueSet + 0x10`，即**每张图自己的**数组。子图没有数组，读到的必然是 0，而不是"读到了错误的表"。

## 关于 `copy-state` 的一个疑点

日志里 `phase=source-checkpoint tag=after-dispatch fields-moved='cloneState'`：派发期间**源图**某个 `nodeTemplate->cloneState` 变了。`stable_against` 明确排除这一字段（`Clone_State_Field = 6`），所以源图对账判为 stable。但这说明引擎在派发时确实会改共享节点的 `cloneState`，与"共享 authored root"的结构一致。

## 下一步该查什么

问题收敛为一句：**为什么 `+0x50` 指向的图没有 `variableValueSet`。**

### 已排除：`+0x12E` 子图激活门

历史审计（[续审计六补遗二](../independent-behavior-graph.md)）把"子图不激活"归因到 `graph+0x12E`（`hkbBehaviorGraph::updateActiveNodes`）门未置位——`Update` 内部只有该字节非 0 才调 60079（子图重激活遍历）。

本次核查确认投影**已经置位**：`panel_clip_projection.cpp:1312` 每步 `graph->updateActiveNodes = true;`，而 `extern/CommonLibSSE/include/RE/H/hkbBehaviorGraph.h:81` 明确 `bool updateActiveNodes; // 12E`。所以这道门不是本次失败的原因。

### 剩余候选

1. **值表由 `Activate` 的 60079 遍历分配，而子图不在遍历范围内。** 审计已记 `variableValueSet(+0xD8)` 的分配点"未在短路径出现（在 60079 内部或长路径）"，至今未细读。私有图确实调了 `58453 activate(&character)`，主图拿到了 `activeNodes`（`active=97`），但子图没有值表——说明 60079 要么不遍历 BFR 引用，要么对 `copy-state=0` 的节点跳过。
2. **共享模板不持有值表。** `candidate_graph->rootGenerator == source_graph->rootGenerator`（装载校验强制），`WeapEquip.hkb` 是 `copy=3`。若值表只存在于 clone 上，而私有图复用了源模板，则子图天然没有值表。
3. **60079 的遍历依赖 `nodeTemplateToCloneMap`，而私有图的那张表与源图不同。** 装载校验要求二者不同址；若映射里没有 `weapequip` 的条目，遍历就走不到它。

三者都指向同一个动作：**细读 60079（0xB0FB70）**，确认它如何枚举子图、对 `cloneState` 各值如何处理、以及 `variableValueSet` 在哪里被分配。这是纯静态核查，不需要上机。

## 边界

- 本次运行 `selectors=4`、`graphs=23`，与前次一致，说明 `SELECTOR WALK` 覆盖没有回退。
- `drive-done` 之后 `outcome=fallback reason=no-standing-equip-activation`，与 `child-words=0` 自洽。
- 本结论只覆盖"本次运行"。v174 的 `source-value=0` 差异未解释，可能是装备时机不同；不影响本次判定，但记录在案。
- `+0x12E` 已排除，但**未**核 60079 是否还受其它前置（如 `+0x12D isLinked`）约束。
