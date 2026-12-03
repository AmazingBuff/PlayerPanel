# v169 判读：写入方归属与真实时序（2026-12-03）

**结论：`iRightHandType=4` 有两处写入方。背包内装备经 `Actor::OnItemEquipped`（`0x66BA85`）写入，这一笔决定选择器行为；世界拔刀时 `RightHandWeaponDrawHandler`（`0x7B803E`）再写一次，属确认刷新，晚于 `Mac_Equip` 节点激活约 484 ms。**

## 采集

- 日志 [CharacterPanel-v169-writer.log](CharacterPanel-v169-writer.log)（SHA-256 `ef4cfee2…288eb9`，106,975 B）。
- v169 DLL（`95D6361A…`），`SourceVariableWriteProbe=true`、`SourceNodeTrace=true`、`SourceTimeline=on`。
- 探针安装：`VARIABLE WRITE probe=installed address=0x7ff6b001b7b0 watched=10`。
- 窗口：`window-open` 于 `23:41:14.297`，20 秒，`words=652 nodes=106`（正确的角色图）。

## 写入方归属

`frames-rva[0]` 恒为 `0xced9dd`，是该函数内部的返回点（`AE32886` 之后），**不是调用者**。真正的调用方在 `frames-rva[1]` 起。

### 背包内装备（`23:41:04.499` / `04.542`）

```
iRightHandType value=4 frames-rva=[0xced9dd,0x6cc01c,0x0,…]
iRightHandType value=4 frames-rva=[0x69d18d,0x66b972,0xced9dd,0x7364e0,0x7217c9,0xbcce24]
iRightHandType value=4 frames-rva=[0xced9dd,0xbcce24,0xbcbb65,0x647758,0x0,…]
```

`0x66b972` 落在 `Actor::OnItemEquipped`（`0x66BA85`）区域内——与 v165 判读的静态结论一致。

### 世界内拔刀（`23:41:18.639`）

```
iRightHandType      value=4 frames-rva=[0xced9dd,0x7b7fd7,0x6b19b9,0x6b1990]
iRightHandType      value=4 frames-rva=[0xced9dd,0x74e192,0x7b80ad,0x6b19b9,0x6b1990]
iRightHandEquipped  value=4 frames-rva=[0x6c70ae,0x74e192,0x7b8044,0x6b19b9,0x6b1990,0x69f4c8]
```

`0x7b7fd7` / `0x7b80ad` / **`0x7b8044`** 全部落在 `RightHandWeaponDrawHandler`（静态调用点 `0x7B803E`，v165 判读已定位）内。`iRightHandEquipped` 的 `frames-rva[0]=0x6c70ae` 正是那个已确认的按名写入点。

### 卸下（`23:41:07.027`）

```
iRightHandType value=0 frames-rva=[0xced9dd,0x6cc96b,0x6ca1ce]
```

`0x6ca1ce` 与 `OnItemEquipped` 的清零分支吻合。

## 真实时序（决定性）

| 时刻 | 事件 | tsc |
| --- | --- | --- |
| `18.155` | `IsEquipping 0→1`，`currentDefaultState 0→10`，**新增 15 节点含 `Mac_Equip`** | 18027362005539 |
| `18.639` | `iRightHandType=4`（draw handler）、`iRightHandEquipped=4` | 18029439021537 |

**节点激活早于 draw handler 的写入约 484 ms。**

因此拔刀路径的正确因果是：

1. **背包装备时** `OnItemEquipped` 写入 `iRightHandType=4` —— 这一笔是选择器行为的决定因素
2. **世界拔刀时** 选择器读到已就位的 4，`Mac_Equip` 激活
3. **拔刀过程中** draw handler 再写一次 4，属确认/刷新，不参与本次选择

## 对投影的含义

投影目前的形态（派发 `WeapEquip` 前写 `iRightHandType=weapon_type`）**在原理上是正确的**——它模拟的正是第 1 步。

但 v161 观察到「写 4 反而不捕获」（`captured=0`）。结合本轮的时序证据，最可能的解释是：**写入后没有让值在图变量槽里真正落地，选择器在同一更新序列内读到了旧值**。世界侧不存在这个问题，因为它的写入比事件早数秒，中间经过大量正常帧。

这是下一步要验证的具体点，不是「要加两次 update」这种形式化改动，而是**确认 `AE32886` 的写入何时反映到 `hkbVariableValueSet`**——本轮的写入行已证明它落在 `holder` 指向的图管理器上，接下来需对照 `variableValueSet` 的读侧时点。

## 与 v168 结论的关系

v168 已确认世界内拔刀确实激活 `Mac_Equip`（`copy=1`，父链 `WeapEquipRoot → Weap_Equip_MSG → Mac_Equip`）。本轮补上了写入方与时序，两者一致：**背包装备写类型、世界拔刀激活 clip，是两个相隔数秒的独立步骤。**

## 日志格式提示

`frames-rva[0]` 恒为 `0xced9dd`（setter 内部返回点）。判读调用方一律从 `frames-rva[1]` 起，不要误读 `[0]`。
