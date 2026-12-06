# v179 判读：私有图 95% 是 `kTemplate`，不是 equip 特有（2026-12-05）

**结论：`WeapEquipBFR` 拿不到实例不是它被单独排除，而是整个私有图都停在 `kTemplate(1)`。`shared-authored-root=true` 说明私有图复用了源图的 authored 树的同一批节点，激活时只建活动集、不克隆。**

## 证据

日志 [CharacterPanel-v179-clone-gate.log](CharacterPanel-v179-clone-gate.log)（SHA-256 `269f5331…ed20f`，233,014 B）。DLL `30aef220…04b85b`。

```
[17:08:36.078] CLONE GATE tag=after-dispatch active=111 shared-instance=5  default=2  template=106 clone=1 shareable=2
[17:08:36.079] CLONE GATE tag=after-update-1 active=97  shared-instance=2  default=0  template=95  clone=0 shareable=2
[17:08:36.079] CLONE GATE tag=drive-done    active=97  shared-instance=2  default=0  template=95  clone=0 shareable=2
```

同轮 BFR 条目：

```
[17:08:36.078] INPUT TABLES tag=after-dispatch ref-index=7 unk88=1
              node-template=0x237b52b9d30 node-clone=0x237b52b9d30 clone-state=0
[17:08:36.078] PANEL CLIP PROJECTION phase=setup ... shared-authored-root=true ...
```

## 读数

| 量 | after-dispatch | after-update-1 / drive-done |
| --- | --- | --- |
| `active` | 111 | 97 |
| `template=1` | **106（95%）** | **95（98%）** |
| `clone=2` | 1 | 0 |
| `shareable=3` | 2 | 2 |
| `default=0` | 2 | 0 |
| `shared-instance`（clone==template） | 5 | 2 |

### 一、`kTemplate` 是私有图的常态

`template=106/111` 和 `template=95/97` 说明私有图的活动节点几乎全部是 `kTemplate(1)`。`clone=1` 只在 dispatch 那一瞬出现一个，`after-update-1` 就没了。

按 v179 静态事实，`kTemplate(1)` 在四个入口上的行为与 `kDefault(0)` 相同——不建实例、不复制变量、不进释放路径。所以私有图的绝大多数节点没有运行时实例。

### 二、`WeapEquipBFR` 是 `kDefault(0)`，比周围更"原始"

周围是 `kTemplate(1)`，它是 `kDefault(0)`；`shared-instance` 只有 5（dispatch 时）和 2（之后），说明少数条目 `nodeClone == nodeTemplate`，BFR 是其中之一。

它并没有被"单独排除"——按 `template=106` 的比例，**整个图都没克隆**，BFR 只是其中最原始的一个（连 `kTemplate` 标记都没有）。

### 三、`shared-authored-root=true` 解释了原因

私有图的 `rootGenerator` 与源图**是同一个对象**（`panel_clip_projection.cpp:1170` 的装载校验强制要求）。激活只给私有图建了 `activeNodes`（`0x98`/`0xA0`/`0xA8`），节点本身沿用源树的共享实例。

这与 v179 静态读出的构建器路径一致：`0xAD6480` 里 `rsi` 默认就是传入节点（模板），只有 `cloneState == 2` 才换成克隆。共享树上的节点不是 `kClone`，于是全部退回模板。

## 修正

| 之前的说法 | 现在的事实 |
| --- | --- |
| v178：BFR 因为没克隆而拿不到值表 | 方向对，但**不是它一个**：私有图 95% 的节点都没克隆 |
| v179：需要确认 BFR 是否特殊 | **不特殊**。它是 `kDefault`，周围是 `kTemplate`，性质相同 |
| 可能"BFR 被 shared_wrapper 单独排除" | 否。`shared_wrapper` 只影响绑定同步与一条校验分支，不参与克隆决策 |

## 结论的性质

问题从"某个节点为什么没克隆"变成"**私有图为什么整棵树都不克隆**"。

这有明确的结构原因：`shared-authored-root=true` 是装载校验的硬性要求（`candidate_graph->rootGenerator == source_graph->rootGenerator`）。也就是说，私有图在构造上就**不允许**拥有自己的 authored 树——它共享源树，只建活动集。

于是：

- 活动集里的节点是源树的共享实例（`kTemplate`/`kDefault`），没有独立值表；
- `variableValueSet` 只分配给图本身（`Activate` 里 58346），子图不是独立图，没有值表；
- `WeapRightReplace_ForceEquipMSG` 在子图里，读自己那张不存在的表 → 0。

## 下一步的唯一岔路

现在已经不是"修 bug"的层次，而是**架构选择**：

| 方案 | 内容 | 代价 |
| --- | --- | --- |
| **A. 放弃共享树** | 私有图装载时不要求 `rootGenerator` 同址，允许它有自己的克隆树 | 装载校验是 G1 的判据基础（"共享资源同址、可写状态异址"），改它要重开 G1；且克隆整棵树的开销与生命周期未验 |
| **B. 接受共享树，绕开图内选名** | 不依赖子图的值表，改为从源图（世界图）读选名结果，或按 `iRightHandType` 静态查表 | 放弃"独立图真实运作"的产品目标；但零风险，且 v138–v150 已证明静态表在运行时 HKX 上可精确得到（`Mac_Equip` = 索引 4） |
| **C. 只给 BFR 子树建实例** | 让 `WeapEquipBFR` 指向一个有自己值表的子图 | 需要伪造 `cloneState=2` 但不污染源树——而它们共享同一批节点，改一个就是改全部，风险高 |

我倾向 **B**，理由：A 要重开已签收的 G1，C 有源图污染风险且静态事实显示"改 cloneState 会让引擎按克隆去释放"，而 B 能立刻解决面板需要的东西（准确的 clip 名），代价只是放弃一条在架构上本来就被装载校验禁止的路径。

## 产物

- v179 DLL `30aef220…04b85b`（本轮证据）；v179b `2fe6d4f6…4d28ee`（待跑，加了源图基线对比）。
- 回退：`dist/v179b-source-baseline-20261205/CharacterPanel-pre-v179.dll`。

## 未决

- 源图的 `CLONE GATE` 分布尚未测（v179b 加了，需一次实机）。若源图也以 `kTemplate` 为主，则进一步佐证"共享树不克隆"是设计常态而非私有图缺陷。
