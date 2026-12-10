# v209 取证结果（2026-12-11）

> 运行身份 `…-v209-probe-no-overlap-20261211-96d28aec1e-…`。2 个窗口，零重叠跳过（`window-open-skipped` = 0）。

## 一、重叠修复生效

14 个窗口全丢 → 本轮 2 个窗口全部正常关闭，`overlapped_opens` 为 0。
说明操作间隔够了。

## 二、暴露了新的探针缺陷：`observe_hand` 认不出火把/盾

`01:05:14` 的 `channel=hands` 行：

```
right-kind=weapon right-type=1 right-form=560c2a4c
left-kind=other  left-type=-1 left-form=00043324
```

**左手 `form=00043324` 是一个真实对象**（Torch01 一类），但 `kind=other` 而不是 `torch`。

`01:05:39` 窗口全程 `R:empty L:empty`，可 `currentDefaultState` 却走了 `0→10→1→12→0`——
说明**装备变化确实发生了，但 `observe_hand` 没识别出来**。

### 根因

`observe_hand` 用 `held->As<RE::TESObjectARMO>()` / `As<RE::TESObjectLIGH>()` 判断类型，
这两个都依赖 RTTI 表。实测返回 false，落到 `kOther`。

**v210 已修**：改用 `held->GetFormType()` 直接读字段：

| FormType | kind |
| --- | --- |
| `Weapon` (0x29) | `weapon` |
| `Armor` (0x1A) | `shield` |
| `Light` (0x1F) | `torch` |

并在 `channel=hands` 行加了 `right-ftype=` / `left-ftype=`，未分类对象会直接报出 FormType 数值。

## 三、世界图上的事件

`01:05:39` 窗口的世界图 `0x21C13F51900` 只有两条：

| t | id | 名称 |
| --- | --- | --- |
| 2380 | 2 | `WeapEquip` |
| 3271 | 144 | `Unequip` |

其余 384 条事件全部 `in-world-graph=0`（NPC 图、第一人称图、其它角色）。

**这两个事件是玩家自己的**，但 `channel=hands` 报 `empty/empty`，所以无法确认它们对应
火把还是盾。这一轮的用例没有产出可归因的数据。

## 四、仍未观测到

`torchEquip`(203) 与 `ShdEquip`(21) —— 这一轮因为 `observe_hand` 的缺陷，窗口没有被
装备变化正确触发（`previous_kind`/`current_kind` 都是 `empty`，不满足
`world_equip_kind_has_equip_event`）。

## 五、下一轮

v210 修好 FormType 后重跑同样的四个用例即可：

| # | 前置 | 操作 |
| --- | --- | --- |
| 1 | 收鞘，双手空 | 只装火把到左手 |
| 2 | 等 8 秒 | 只卸火把 |
| 3 | 等 8 秒，双手空 | 只装盾到左手 |
| 4 | 等 8 秒 | 只卸盾 |

判据：`channel=hands` 应出现 `left-kind=torch` / `left-kind=shield`，
然后 `channel=events` 里 `in-world-graph=1` 的第一条非移动事件就是答案。
