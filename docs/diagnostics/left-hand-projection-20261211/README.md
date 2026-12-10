# 左手域投影结论（2026-12-11）

> 本文替代原先的 v214 取证计划。那份计划排了一轮「收鞘态装盾」取证，但 v213 已经覆盖了
> 那些用例，且原计划提出的改法基于一个错误前提。本文记录实测数据和由此得到的正确结论。

## 一、v213 完整读数（全部 `in-world-graph=1`）

| 时间 | 起始态 | `bIsInMT` | 左手 | FormType | 名称 | 世界侧事件 |
| --- | --- | --- | --- | --- | --- | --- |
| 01:44:26 | 0 | 1 | spell | 22 | `Candlelight` | （无） |
| 01:44:37 | **0** | 1 | torch | 31 | `Torch` | **`torchEquip`**(203) |
| 01:44:49 | 0 | 1 | empty | -1 | | （无） |
| **01:45:07** | **0** | 1 | **shield** | 26 | `Banded Iron Shield` | **（无）** |
| 01:45:23 | 0 | 1 | empty | -1 | | （无） |
| 01:45:49 | **1** | 0 | torch | 31 | `Torch` | `WeapOutLeftReplaceForceEquip`(416) |
| 01:46:06 | 1 | 0 | empty | -1 | | `WeapSoloEquip`(20) |
| 01:46:30 | 1 | 0 | torch | 31 | `Torch` | `WeapOutLeftReplaceForceEquip`(416) |
| 01:46:45 | 1 | 0 | empty | -1 | | `WeapSoloEquip`(20) |
| 01:46:58 | **1** | 0 | **shield** | 26 | `Banded Iron Shield` | `WeapOutLeftReplaceForceEquip`(416) |
| 01:47:11 | 1 | 0 | empty | -1 | | `WeapSoloEquip`(20) |

`ShdEquip`(21) 全程未出现。

## 二、世界侧规律

| 语境 | 装火把 | 装盾 | 卸装 |
| --- | --- | --- | --- |
| **收鞘态**（`currentDefaultState=0`，`bIsInMT=1`） | `torchEquip`(203) | **无事件** | **无事件** |
| **拔刀态**（`=1`，`bIsInMT=0`） | `WeapOutLeftReplaceForceEquip`(416) | `WeapOutLeftReplaceForceEquip`(416) | `WeapSoloEquip`(20) |

收鞘态下只有**装火把**派发事件；盾的装与卸、火把的卸，都不派发任何事件
（窗口内 `total=45 in-world-graph=0`，全部是 NPC 图的噪声）。

## 三、关键约束：投影图的语境恒为收鞘态

`equipment_route` 的 `outer_state` 是**投影图要进入的目标状态**（10/11/12/13），
不是世界侧起始态。私有图每次请求都从 `currentDefaultState=0` 开始，
所以投影侧对应的世界语境**恒等于收鞘态**。

因此世界侧「拔刀态走 `416` / `WeapSoloEquip`」的结论**不能搬到投影**：

| 世界侧语境 | 事件 | 投影可用性 |
| --- | --- | --- |
| 收鞘态装火把 | `torchEquip`(203) | **可用**：投影设 `bIsInMT=1`（`left_state=e_torch`），与 wildcard 条件 `bIsInMT==1` 吻合 |
| 收鞘态装盾 | 无事件 | **不可用** |
| 收鞘态卸装 | 无事件 | **不可用** |
| 拔刀态装/卸 | `416` / `20` | **不可用**：投影图从 0 开始，不是拔刀态 |

## 四、由此得到的改法

原计划（卸盾/卸火把改 `WeapSoloEquip`）是错的——那是拔刀态行为，投影表达不了。

正确的做法是让投影在无对应事件时**诚实回退**，而不是派发引擎在该语境下不用的假事件：

| 场景 | 应做 |
| --- | --- |
| 收鞘态装火把 | 保持 `torchEquip` |
| 装盾 | 返回 `nullopt` → 走「当前装备待机」回退 |
| 卸盾 | 返回 `nullopt` → 同上 |
| 卸火把 | 返回 `nullopt` → 同上 |

## 五、为什么这比派假事件好

v205 上机已经证明：派发引擎不用的假事件会导致 `Weap_Equip_MSG found=0`，
投影抓不到任何 clip，最终仍然落到 `no-standing-*-activation` 回退——只是多花了一次
私有图构建和驱动。

直接返回 `nullopt` 走待机回退，效果相同但省掉一整轮无效驱动，日志也更诚实
（`phase=transition outcome=idle`，而不是假装试过）。

## 六、若要让左手域真正可投影

需要让私有图能进入拔刀态（`currentDefaultState=1`）再派发。这要求：

1. 私有图初始化时把 `currentDefaultState` 预置为 `1`
2. 确认 `bIsInMT` 相应置 `0`
3. 重新取证拔刀态下各事件的可用性

这是另一个量级的工作，不在当前范围内。
