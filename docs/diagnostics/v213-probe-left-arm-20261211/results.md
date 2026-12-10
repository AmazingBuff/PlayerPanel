# v213 取证结果：左手 / 火把 / 盾（2026-12-11）

> 运行身份 `…-v213-probe-left-arm-20261211-2d2a965b5b-…`。12 个世界侧窗口，1 个 panel-close。
> 本轮修正了 v209–v212 一直误判的根因：**世界侧开窗只看右手**，左手变化从不触发窗口。

## 一、根因修正

v209–v212 读到「左手 = Spell / `iLeftHandType=9` / `FormType=22`」时，我判成分类逻辑错误。
实际是**窗口抓错了时刻**：那些行来自 `trigger=panel-close`，记录的是面板关闭那一瞬的左手——
正是存档里带着、后来才卸掉的 `Candlelight`。

```
01:44:26.416 hand=right
   hands t=0 R=empty L=spell lftype=22 lname='Candlelight'
   hands t=2084 R=empty L=empty
```

`Candlelight` 是法术，不是火把。分类逻辑一直是对的。

v213 给 `classify_world_equip_arm_hands` 加了左手分支后，12 个窗口全部正常开启，
`left-name` 直接给出了物品名。

## 二、实测结果（全部 `in-world-graph=1`，按 `t` 排序）

### 火把装备走 `torchEquip`(203)

```
01:44:37.558 hand=left
   hands t=0 R=empty L=torch lftype=31 lname='Torch'
   state t=0 → 0
   events: t=33 id=203(torchEquip)
```

**这是 `torchEquip` 的首次实证。** 起始态 `0`，`t=33` 派发 `203`。
注意 `currentDefaultState` 保持 `0` —— 火把不进 `Weap_Equip_State`。

### 左手盾装备走 `WeapOutLeftReplaceForceEquip`(416)

```
01:45:07.175 hand=left  L=shield lname='Banded Iron Shield'  events: 无
01:46:58.581 hand=left  L=shield lname='Banded Iron Shield'
   state: t=0 →1, t=18 →10, t=896 →1
   events: t=12 id=416(WeapOutLeftReplaceForceEquip)
```

第一次装盾（01:45:07）没有事件——那时 `currentDefaultState` 是 `0`。
第二次（01:46:58）起始态 `1`，走了 `416`，轨迹 `1→10→1`。

### 左手卸装走 `WeapSoloEquip`(20)

```
01:46:06.944 hand=left  L=empty
   state: t=0 →1
   events: t=11 id=20(WeapSoloEquip)
```

卸火把和卸盾都走 `20`，三次一致。

## 三、完整映射表（世界侧实测）

| 场景 | 起始态 | 事件 | 轨迹 |
| --- | --- | --- | --- |
| 左手空 → 火把 | 0 | **`torchEquip`(203)** | `0→0` |
| 左手空 → 盾 | 0 | **无事件** | `0→0` |
| 左手空 → 火把 | 1 | `WeapOutLeftReplaceForceEquip`(416) | `1→10→1` |
| 左手空 → 盾 | 1 | `WeapOutLeftReplaceForceEquip`(416) | `1→10→1` |
| 左手火把/盾 → 空 | 1 | **`WeapSoloEquip`(20)** | `1→1` |

**`ShdEquip`(21) 仍未出现。** 装盾走的是 `416`（拔刀态）或不开窗（收鞘态）。

## 四、与现有 `equipment_route` 的对照

| `equipment_route` 分支 | 实测 | 结论 |
| --- | --- | --- |
| `incoming_left && (weapon_hand(left) \|\| (left == e_shield && current[Right_Hand].form))` → `WeapOutLeftReplaceForceEquip` | 装盾走 `416` | **方向正确**，但条件里的 `current[Right_Hand].form` 与实际不符——实测右手空手时也走 `416` |
| `!right.form && remove_left && left == e_shield` → `ShdEquip` | 卸盾走 `WeapSoloEquip`(20) | **错误**，应改为 `WeapSoloEquip` |
| `!right.form && remove_left && left == e_torch` → `torchUnequip` | 卸火把走 `WeapSoloEquip`(20) | **错误**，应改为 `WeapSoloEquip` |
| `incoming_left && !current[Right_Hand].form && left == e_torch` → `torchEquip` | 装火把走 `torchEquip`(203) | **正确** |

## 五、需要修改的代码

1. **卸盾**：`ShdEquip` → `WeapSoloEquip`
2. **卸火把**：`torchUnequip` → `WeapSoloEquip`
3. **装盾**：去掉 `current[Right_Hand].form` 条件（实测右手空手也走 `416`）

第 3 条需谨慎：v207 的 `00:25:49` 是「右手有武器 + 左手装盾」走 `416`，
本轮 `01:46:58` 是「右手空手 + 左手装盾」也走 `416`。两次一致，可以去掉该条件。

但 `01:45:07` 那次「右手空手 + 左手装盾 + 起始态 0」没有事件——说明收鞘态装盾
可能由别的路径处理（不走 `Weap_Equip_State`）。这条需要再确认一次才能动代码。
