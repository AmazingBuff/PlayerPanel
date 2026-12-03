# A 的结论：真实装备流程不经事件驱动（2026-12-04）

**结论：投影 `dispatch(WeapEquip)` 走的是 `REL::ID(58377)`（`hkbBehaviorGraph::handleEvent`），而 2026-10-31 的 E2 探针已判明「真实装备/卸下流程不经 58377 可见的事件驱动」。世界侧是引擎直接写图变量、状态机按变量条件转移。所以投影不该派发事件，该复刻变量序列。**

## 查证过程

### 1. 外层 `Default_State` 的状态清单

`0_master_v3.txt:8697` 起，`SM root/Root/mg/msg/msg/msg states=68 startStateId=14`。68 个直接子 state 里与装备相关的：

| id | 名称 |
| --- | --- |
| 14 | `Default_State`（startStateId） |
| 42 | `toForceEquipState` |
| 10 | `FullBodyPlayerIdles` |
| 12? | `Weap_Equip_State` / `Weap_Unequip_State`（属 `Default_State` 内层的另一个 SM，见 `9224`/`8953`） |

`8836` 的 `WeapEquip → toState=10` 属于 **内层 `MT_Behavior_State`**（`SM ... states=9 startStateId=0`，`8829` 行），不是外层 68-state 机。两个 `state 10` 不是同一个。

### 2. `currentDefaultState` 的绑定方向

完整非去重 dump（12 GB，6100 万行）里 `member=currentStateId var[113]=currentDefaultState` 共 **342 处，全部在 `DragonRider_State/mg`**（骑龙状态机，5 states）。**没有一处绑到外层 `Default_State`。**

其余用法：
- `11271`：`hkbManualSelectorGenerator::selectedGeneratorIndex ← var[113]`（读）
- `10911-10914` / `77146-77150`：`EXPR[(currentDefaultState < 10) || ...]` 等转移条件（读）

所以 var 113 是**输出型**（由某个 kSet 写），但显式绑定只落在骑龙机上；外层机怎么写它无法从 HKX 绑定确定——推测是引擎按变量名硬编码写入。

### 3. 决定性证据：历史 E2 判读

`docs/independent-behavior-graph.md:2565`（2026-10-31）：

> **真实装备/卸下流程不经 58377 可见的事件驱动**……引擎代码直接写图变量、状态机按变量条件转移

同段：

> v52 的 `WeapEquip` 注入能推进候选装备相位（事件触发入口存在，但真实流程不走它）

`2240` 行表格也记着：**Bool/Int typed setter 调用 = E2 零调用（双图在门）；装备态写也不走此路径**。

而投影的核心动作正是：

```cpp
static const REL::Relocation<DispatchEvent> dispatch{ REL::ID(58377) };
dispatch(graph, scratch->context(), &event);   // event.id = WeapEquip(2)
```

**投影走的是一条真实世界不走的入口。**

## 世界侧真实序列（v169 实测，23:41:18）

```
18.155  IsEquipping        0→1
18.155  currentDefaultState 0→10
18.331  bIsInMT            1→0
18.645  iRightHandEquipped 0→4
18.668  bAttached          0→1
19.075  IsAttackReady      0→1, bVoiceReady 0→1, currentDefaultState 10→1
19.103  bAttached          1→0
19.285  IsEquipping        1→0
```

全部是**变量写入 + 状态机按条件自行转移**，没有事件派发的痕迹。

## 投影缺什么

投影只写 10 个 `Input_Names`（`iIsInSneak`/`iSyncIdleLocomotion`/`iRightHandType`/`iRightHandEquipped`/`iLeftHand*`/`iMagicEquipped`/`bMLh_Ready`/`bMRh_Ready`/`bIsInMT`）。世界侧那套域变量：

| 变量 | 世界 | 投影 |
| --- | --- | --- |
| `IsEquipping` (110) | `0→1→0` | **从不写** |
| `currentDefaultState` (113) | `0→10→1` | **从不写**（输出型） |
| `bIsInMT` (200) | `1→0` | 写 0 但被图覆盖回 1（v163 已证） |
| `bAttached` (126) | `0→1→0` | **从不写** |
| `IsAttackReady` (38) | `0→1` | **从不写** |
| `bVoiceReady` (70) | `1→0→1` | **从不写** |
| `iRightHandEquipped` (179) | `0→4`（晚 0.49s） | 提前写 4 |

## 结论与建议

**A 的答案：不要在 `WeapEquip` 事件路径上补条件，因为那条路径本身不是世界侧走的路。**

正确的复刻对象是「变量序列 → 状态机按条件转移」：

1. **去掉（或保留但不依赖）`dispatch(WeapEquip)`**
2. **按世界时序写入域变量**：`IsEquipping=1`、`bAttached`、`bIsInMT` 等，让状态机的条件转移自己发生
3. `currentDefaultState` 是输出，不写；它是转移的**结果**，不是前置条件

但这与 v163 的教训冲突：写 `bIsInMT=0` 被图覆盖回 1（它是 `MT_Behavior_State::isActive` 的 kGet 输出）。同理 `currentDefaultState` 也是输出。所以「写变量」这条路对**输出型变量**无效，只能对**输入型**写。

因此需要再区分：世界侧 `0→10` 的触发变量里，哪些是输入型（可写），哪些是输出型（只能等图自己更新）。这正是 G6-CON v1 当年判过「仅同步终值变量不触发转换链」的那道题。

**下一步建议**：先做一次离线分类——把世界侧那 8 个变化变量按 `hkbVariableInfo::RoleFlags` 的 `FLAG_OUTPUT` 分成输入型/输出型，再决定投影该写哪几个。这仍是零运行风险。

## 证据文件

- `0_master_v3.txt`（dedupe，8697/8829/8836/11271/11607/9224 行）
- `0_master_full.txt`（完整非去重，12 GB；本次仅用于 grep `var[113]` 绑定，已停止写入）
- `docs/independent-behavior-graph.md:2240, 2565`（E2 / E1 历史裁定）
- v169 世界侧日志 `docs/diagnostics/v169-writer-attribution-20261203/CharacterPanel-v169-writer.log`
- v174 投影日志 `docs/diagnostics/v172-path-one-check-20261204/CharacterPanel-v174-sample.log`
