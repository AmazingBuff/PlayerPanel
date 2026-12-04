# v169 判读：写入方归属与真实时序（2026-12-03）

**结论**。背包内装备钉锤时，`Actor::OnItemEquipped` 的类型刷新写入了 `iRightHandType=4`。世界拔刀时 `Mac_Equip` 先出现在活动集，`RightHandWeaponDrawHandler` 约 484 ms 后再次写入类型 `4`，并写入 `iRightHandEquipped=4`。

## 采集

- 日志 `CharacterPanel-v169-writer.log`（完整原始文件未随仓库归档）（SHA-256 `ef4cfee2…288eb9`，106,975 B）。
- v169 DLL（`95D6361A…`），`SourceVariableWriteProbe=true`、`SourceNodeTrace=true`、`SourceTimeline=on`。
- 探针安装：`VARIABLE WRITE probe=installed address=0x7ff6b001b7b0 watched=10`。
- 窗口：`window-open` 于 `23:41:14.297`，20 秒，`words=652 nodes=106`（正确的角色图）。

## 写入方归属

含 `0xCED9DD` 的行需要查看其后的栈项来定位上游调用者。`frames-rva[0]` 也可直接给出调用点的返回地址，例如 `0x69D18D` 和 `0x6C70AE`。

### 背包内装备（`23:41:04.499` / `04.542`）

```
iRightHandType value=4 frames-rva=[0xced9dd,0x6cc01c,0x0,…]
iRightHandType value=4 frames-rva=[0x69d18d,0x66b972,0xced9dd,0x7364e0,0x7217c9,0xbcce24]
iRightHandType value=4 frames-rva=[0xced9dd,0xbcce24,0xbcbb65,0x647758,0x0,…]
```

`0x66B972` 是 `Actor::OnItemEquipped`（`AE37373`，`0x66B8A0`）调用 `AE37974` 后的返回地址。`0x69D18D` 对应 `0x69D188` 处的类型写入调用。`0x66BA85` 是同一函数中的条件清零调用。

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

该行给出卸下时的类型清零和探针采得的调用栈。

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

投影派发前把两项都设为 `4`。世界选中 `Mac_Equip` 时的值为 `4/0`，两者的差异是装备值写入时机。后续反汇编已经确认普通变量绑定读角色根图值表。是否因提前写入而走到其他片段，还需对照实际选择器生效索引和过滤前的激活记录。 [当前判定和对照步骤](../panel-equip-projection-20261204/README.md#retest)
