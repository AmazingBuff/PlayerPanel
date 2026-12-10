# v208 第三轮取证：`417` 触发条件 + `torchEquip`

> 前两轮见 [v206/v207 结果](results.md)。v208 只修了一个探针缺陷：**事件时间戳**。
>
> 前两轮事件在窗口关闭时才打印，全部 `t=6000`，只能按 `seq` 排序。这足以命名 id，
> 但无法判断「哪个事件推动了哪次 `currentDefaultState` 转移」。v208 改为**派发当刻打时间戳**。

## 一、v208 改了什么

| 项 | v207 | v208 |
| --- | --- | --- |
| 事件时间 | 窗口关闭时刻（全 `t=6000`） | 派发当刻（`t=16` / `t=1612` …） |
| `seq` | 有 | 保留（同毫秒时仍可排序） |
| 其余通道 | — | 不变 |

DLL：`c62c99a1…daa03a1`，身份 `…-v208-probe-event-time-20261211-f237b92abe-…`。
INI 保持 `WorldEquipProbe=true` + `DetailedAnimationTrace=true`。

## 二、为什么需要这一轮

v206 与 v207 各有一次 `417(WeapOutRightReplaceForceEquip)`，两次的 `currentDefaultState`
**起始值都是 `1`**（拔刀态），而私有图每次请求都从 `0` 开始：

| 轮次 | 时间 | 起始态 | 轨迹 | 事件 |
| --- | --- | --- | --- | --- |
| v206 | 00:10:11 | 1 | `1→10→1` | `417` |
| v207 | 00:26:18 | 1 | `1→10→1→10→1→12→0` | `417` → `torchUnequip` → `416` → `Unequip` |

两次都**混了多个操作**，无法单独归因。若「拔刀态换武器走 `417`」成立，
v205 第 1 条的修复（只在 `previous_right == e_magic` 时用 `417`）对这种情况不完整。

另外 `ShdEquip`(21) 与 `torchEquip`(203) 至今**从未观测到**——v207 里装盾走的是 `416`。

## 三、操作纪律（这一轮最关键）

**每条用例之间必须停 5 秒以上**，一次只做一个操作。窗口是 6000 ms，停 5 秒能保证
两个操作不落在同一窗口。

**不要开面板**。面板是暂停 UI，走的是投影路径，测不到世界侧（v206 的教训）。

| # | 前置 | 操作 | 要回答 |
| --- | --- | --- | --- |
| 1 | 收鞘态（`currentDefaultState=0`），右手持剑 | 只换一次武器（剑→斧） | `WeapEquip`？起始态 `0`？ |
| 2 | **拔刀态**（按 R 拔出，`=1`），右手持剑 | 只换一次武器（剑→斧） | **`417` 还是 `WeapEquip`？起始态 `1`？** |
| 3 | 收鞘态，右手空手，左手空手 | 只把火把装到左手 | **`torchEquip`(203) 是否出现？** |
| 4 | 收鞘态，右手空手，左手持火把 | 只卸掉火把 | `torchUnequip`(205)？ |
| 5 | 收鞘态，右手空手 | 只把盾装到左手 | `ShdEquip`(21) 还是 `416`？ |

用例 **1 vs 2** 是本轮的核心对照：同操作、不同起始态，事件 id 与起始态直接对比。

## 四、判读

每轮保留：

```
status=window-open … hand=… event-capture=on
channel=words t=0 ms name='currentDefaultState' … value=<起始态> first=1   ← 首值
channel=hands t=0 ms right-kind=… left-kind=… first=1
channel=events t=<派发时刻> ms seq=… id=<n>(<名字>) … in-world-graph=1
channel=events t=<派发时刻> ms seq=… id=<n>(<名字>) … in-world-graph=1
channel=words t=<后续时刻> ms name='currentDefaultState' … value=<新值>
status=window-close hand=… event-rows=…
```

判读顺序：

1. 看 `channel=words` 的 `currentDefaultState` **首值** → 确定起始态
2. 看 `channel=events` 里 `in-world-graph=1` 且 `t` 在起始态之后的第一条 → **就是答案**
3. 若同一窗口出现多条，用 `t` 排序后对照 `currentDefaultState` 的变化时刻

## 五、成功标准

| 用例 | 判据 |
| --- | --- |
| 1 | 起始态 `0`，事件 `WeapEquip`(2) |
| 2 | 起始态 `1`，事件 id **决定 `417` 是否需要保留在 `equipment_route`** |
| 3 | `torchEquip`(203) 出现 → 现有分支正确；不出现 → 需改用实测事件 |
| 4 | `torchUnequip`(205) |
| 5 | `ShdEquip`(21) 出现 → 现有分支正确；只出现 `416` → 需修 |

## 六、这一轮不改代码

只取证。`equipment_route` 的左手/火把/盾分支在 id 落定前不动——
v206 的教训是：先改代码再取证，会拿错误结论去改正确的逻辑。
