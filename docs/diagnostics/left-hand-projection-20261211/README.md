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

## 二、世界侧事件观测

| 语境 | 装火把 | 装盾 | 卸装 |
| --- | --- | --- | --- |
| **收鞘态**（`currentDefaultState=0`，`bIsInMT=1`） | `torchEquip`(203) | **未捕获** | **未捕获** |
| **拔刀态**（`=1`，`bIsInMT=0`） | `WeapOutLeftReplaceForceEquip`(416) | `WeapOutLeftReplaceForceEquip`(416) | `WeapSoloEquip`(20) |

这些收鞘用例中只捕获到装火把的 `torchEquip`。装盾、卸盾和卸火把的窗口均未捕获到玩家第三人称图的事件。探针在检测到装备变化后开窗，因此该结论只覆盖开窗后的派发。

## 三、面板投影的起始状态

`equipment_route` 的 `outer_state` 指定采集片段时匹配的外层状态。火把在 `0` 内切换子状态，武器和法术的过渡使用 `10/11/12/13`。私有图从 `currentDefaultState=0` 启动，盾和火把的装卸请求使用这个收鞘语境。武器和法术的卸装可先通过原生事件进入就绪态。

## 四、面板路由

| 收鞘场景 | 面板行为 |
| --- | --- |
| 右手空，单独装火把 | 以 `bIsInMT=1` 派发 `torchEquip`，采集到可信过渡片段时交给 OAR，否则进入火把待机 |
| 只在左手装盾，或单独卸盾、卸火把 | 刷新装备模型，直接进入当前装备待机。单独装完火把立即卸掉，也会发起新的待机请求 |
| 同一右手武器保留，仅装卸左手火把 | 刷新模型和火把姿势，右手单手武器使用独立火把左臂层 |

装盾或单独卸配件可用同一请求的 `equipment-route-unavailable` 或 `unequip-route-unavailable`、`phase=transition outcome=idle`、`SCOPY CAPTURE … outcome=accepted` 和 `ANIMATION PANEL … accepted` 的待机动作（`action=0` 或 `1`）核对。

## 五、单独验收右手保留武器的混装

开启 `PanelAnimationMode=equipment`、`PanelClipProjection=true` 和 `DetailedAnimationTrace=true`。固定右手为同一把单手剑，分别只操作左手。

- 空手 ↔ 盾牌。核对盾牌模型显示和移除、右手武器挂点，以及当前装备待机。
- 空手 ↔ 火把。核对火把模型、`ANIMATION TORCH … outcome=layer-refresh` 和左臂姿势。中途操作时核对正在播放的右手武器动作。
- 盾牌 ↔ 火把。核对配件模型和左臂姿势切换，以及右手武器挂点。

上述组合已覆盖离线路由测试。模型、挂点和播放效果待游戏内验收。

## 六、若要让左手域真正可投影

需要让私有图能进入拔刀态（`currentDefaultState=1`）再派发。这要求：

1. 私有图初始化时把 `currentDefaultState` 预置为 `1`
2. 确认 `bIsInMT` 相应置 `0`
3. 重新取证拔刀态下各事件的可用性

这是另一个量级的工作，不在当前范围内。
