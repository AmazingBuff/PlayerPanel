# `Weap_Equip_MSG` 13 槽完整映射（2026-12-10，`name=` + `obj=` 双重确认）

> 这是批次 1（扩域）的直接依据。所有结论来自实际加载的 `weapequip.hkx`，`HkxDump` DUMP-VERSION 4（`obj=` + `name=`）。

## 一、先纠正一个关键误解

**dump 的路径名 ≠ 运行时节点名。**

| dump 路径 | 运行时 `name` | `obj` |
| --- | --- | --- |
| `WeapEquip/WeapEquip_StandingState/Weap_EquipDefaultState` | **`Weap_Equip_MSG`** | `037a2443` |
| `…/WeapForceEquip_Locomotion3rdP/msg[5]/b` | **`Weap_Equip_MSG`** | `037a2443` |

两条路径指向**同一个对象**。投影按 `candidate->name == "Weap_Equip_MSG"` 查找，因此匹配的是这个对象——与 v204 运行时 `found=1 requested=4 effective=4 generators=13` 完全一致。

此前把 `WeapRightReplaceDefault_ForceEquipState`（`00670cb3`）当成投影目标，以及"投影 selector 里没有 `Mac_Equip`"的判断，都是**路径名误导**。加上 `name=` 后不再有歧义。

## 二、`Weap_Equip_MSG`（`obj=037a2443`，n=13，绑定 `iRightHandType`）槽表

全部 13 个槽都已用 `obj` 回溯实证：

| 槽 | `obj` | `name` | n | 说明 |
| --- | --- | --- | --- | --- |
| `msg[0]` | `0133d767` | `H2HEquipMSG` | 12 | 空手族 |
| `msg[1]` | `022a0f89` | `Weap_EquipBehavior` | — | 装备行为子图 |
| `msg[2]` | `02c1e18c` | `DagEquipMSG` | 12 | 匕首 |
| `msg[3]` | `01fde5d8` | `AxeEquipMSG` | 12 | 单手斧 |
| **`msg[4]`** | **`009cbbea`** | **`MacEquipMSG`** | **12** | **钉锤（v204 已验证）** |
| `msg[5]` | `0007625d` | `H2H_Equip` | — | 空手 clip（直接引用，非选择器） |
| `msg[6]` | `033df5cd` | `DG_MeleeStaff_Locomotion` | 5 | 法杖 / 双持握法 |
| `msg[7]` | `02449d0b` | `1HM_Locomotion_BFR` | — | 移动行为引用 |
| `msg[8]`–`msg[12]` | `02baa053` | `WeapEquip_LocomotionBlend` | — | **同一对象重复五次** |

**注意两处修正**：`msg[1]` 不是 `StateMachine1181` 而是 `Weap_EquipBehavior`；`msg[5]` 是直接引用的 `H2H_Equip` clip，不是选择器。

### 二级选择器 `MacEquipMSG`（`obj=009cbbea`，n=12，绑 `iLeftHandType`）

| 槽 | `obj` | `name` | mode | 说明 |
| --- | --- | --- | --- | --- |
| `msg[0]` | `01d3b638` | `Mac_Equip` | LOOPING | 单手钉锤 |
| `msg[1]` | `03f58ae3` | `Mac_Dual_Equip` | LOOPING | 双持钉锤 |
| `msg[2]`–`msg[4]` | `03f58ae3` | `Mac_Dual_Equip` | LOOPING | 同上（复用） |
| `msg[5]` | — | `DG_2HM_Equip` | — | **2 状态状态机（`iDynamicGripMode`）** |
| `msg[6]` | `033df5cd` | `DG_MeleeStaff_Locomotion` | — | 选择器 n=5 |
| `msg[7]` | `02449d0b` | `1HM_Locomotion_BFR` | — | 移动引用 |
| `msg[8]`–`msg[11]` | `02baa053` | `WeapEquip_LocomotionBlend` | — | 同一对象复用 |

**`msg[5]` 是双手分支**：`DG_2HM_Equip` 的 `State0` = `2HM_Equip`（`obj=03c040e2`），`State1` = `ManualSelectorGenerator247`（n=5，绑 `iRightHandEquipped_DG`）。

**所以双手（type 5/6）不需要新域——它已经在 `Weap_Equip_MSG → MacEquipMSG → msg[5]` 这条链内**，只是需要读一个 2 状态机而不是 `+0x58` 索引。

**`iRightHandType` 的值直接选槽**：4 = 钉锤 → `msg[4]` → `MacEquipMSG`。这与 `RE::WEAPON_TYPE` 的枚举值一致（`kOneHandSword=1` … `kOneHandMace=4`）。

## 三、批次 1 的真实工作量：**已经覆盖，无需扩域**

对照投影的入口条件：

```cpp
weapon_type >= kOneHandSword(1) && weapon_type <= kOneHandMace(4)
```

| 武器 | type | 槽 | 投影现状 |
| --- | --- | --- | --- |
| 剑 | 1 | `msg[1]`（`DG_1hmEquip` 族） | ✅ 在范围内 |
| 匕首 | 2 | `msg[2]`（`DagEquipMSG`） | ✅ 在范围内 |
| 斧 | 3 | `msg[3]`（`AxeEquipMSG`） | ✅ 在范围内 |
| 钉锤 | 4 | `msg[4]`（`MacEquipMSG`） | ✅ **已验证** |

**结论：批次 1（右手单手全武器类型）不需要改代码。** 现有入口条件已覆盖 1–4，selector 按 `iRightHandType` 自动选到对应槽。

### 实机验证（2026-12-10，五轮全部闭环）

| 请求 | 武器 | type | 投影 `base` | 产品侧 OAR 替换 |
| --- | --- | --- | --- | --- |
| 3 | 剑 | 1 | `1HM_Equip.hkx` | `Smooth Moveset - 1hm\1hm Equip Base\1hm_equip.hkx` |
| 5 | 匕首 | 2 | `Dag_Equip.hkx` | `Smooth Moveset - Dagger\Dagger Equip Base\dag_equip.hkx` |
| 7 | 斧 | 3 | `Axe_Equip.hkx` | `Smooth Moveset - Axe\Axe Equip Base\Axe_equip.hkx` |
| 9 | 斧 | 3 | `Axe_Equip.hkx` | 同上（重复） |
| 11 | 匕首 | 2 | `Dag_Equip.hkx` | 同上（重复） |

五轮全为 `phase=equip outcome=preferred-base reason=original-project`，产品侧全部 `status=replacement`，零 fallback。**右手单手 1–4 全部闭环。**

### 剑的行为与其他三种不同（但正常）

`request=3` 是唯一走到 `trail='0->10->1'`、`captured=6` 的一轮：

```
1HM_Equip.hkx          SINGLE_PLAY   ← 装备动作
MLh_Idle.hkx           LOOPING
1HM_Idle.hkx           LOOPING
SCAR_1hmReadyDummy.hkx SINGLE_PLAY
```

`10 → 1` 是进入 `Weap_Readied_State`，即**装备完成后的正常落位**，`previous=10` 正确记录来源。钉锤/匕首/斧停在 `10` 是因为装备片段还在播；剑的 `1HM_Equip` 较短，首步内已切到后续 idle。

`MLh_Idle` 与 `SCAR_1hmReadyDummy` 说明剑的槽（`msg[1]` = `Weap_EquipBehavior`）内部是行为子图，不是单一 clip——与匕首/斧/钉锤的 `n=12` 选择器结构不同，但**结果正确**。

### 由此发现一个小缺陷

`substep-summary` 的 `path` 判据把「进入后离开」一律记为 `same-instance-wrote`，无法区分：

- 离开到 **1**（`Weap_Readied_State`）= 正常完成
- 离开到 **0**（`MT_Behavior_State`）= 回退

v200/v201/v202 那些失败轮次都是离开到 `0`，而剑这轮是离开到 `1`。两者被同一标签掩盖。判据应改为按目标状态区分，命名也应从 `same-instance-wrote` 改为更准确的形式。

真正需要扩的是 **type 5–8 与左手段**，而那已经属于批次 2/3。

## 四、批次 2 的真实边界

| 武器 | type | 走哪 | 需要的改动 |
| --- | --- | --- | --- |
| 双手剑 | 5 | `StateMachine1181` 的 `2HM_Equip` | 入口放宽 + 状态机采样 |
| 双手斧 | 6 | 同上 | 同上 |
| 弓 | 7 | `msg[7]` 区域 | 入口放宽 |
| 法杖 | 8 | `msg[6]`（`DG_MeleeStaff_Locomotion`） | 入口放宽 |
| 弩 | 9 | `CrossBow_Equip` | 入口放宽 |

**注意**：双手（5/6）走的是 `StateMachine1181`（4 状态、`iDynamicGripMode`），不是普通 selector 槽。这需要读状态机而非 `+0x58` 索引——与域 C（左手）是同一类改动。

## 五、由此得到的实施先后

| 批次 | 内容 | 工作量 | 风险 |
| --- | --- | --- | --- |
| ~~1~~ | 右手单手 type 1–4 | **零改动** | — |
| 1' | 入口放宽到 type 7/8/9（弓/法杖/弩） | 改两处边界值 | 低（仍走 selector 槽） |
| 2 | 双手 5/6 | 读 `MacEquipMSG/msg[5]` 的 `DG_2HM_Equip`（2 状态） | 中 |
| 3 | 左手 / 卸装 | 改入口 + 换采样模型 | 高 |

**下一步应该是 1'**：把 `weapon_type <= kOneHandMace` 放宽，并补 `kStaff`/`kBow`/`kCrossbow` 的槽位验证。这是唯一还能保持"零结构改动"的扩域。

## 六、仍然未知

13 个槽的内容已全部钉死（§二），不需要再猜。剩下的是**跨 selector 的映射**：

- **弓（7）/弩（9）落在哪个槽**：`Weap_Equip_MSG` 的 13 槽里没有专门的弓/弩槽；它们很可能在 `Weap_EquipBehavior`（`msg[1]`）内部。需要单独 dump 该子图。
- ~~双手（5/6）的状态映射~~ —— **已解决**：`MacEquipMSG/msg[5]` 是 `DG_2HM_Equip`（2 状态），`State0` = `2HM_Equip` 直接覆盖双手剑/斧。
- **`DG_2HM_Equip/State1` 的 `ManualSelectorGenerator247`（n=5）**：绑 `iRightHandEquipped_DG`，5 个子项只展开了 `msg[0]`（`1HM_1stP_Run`，第一人称跑步），其余未展开。

这些仍用 `name=` + `obj=` 逐个钉。**不要在没钉死前改代码。**

## 七、复现

```bash
cd build/hkx-audit
dotnet HkxDump/bin/Release/net10.0/HkxDump.dll \
  "E:/SkyrimAE/mods/Pandora_Output/meshes/actors/character/behaviors/weapequip.hkx" \
  weapequip_named.txt \
  "E:/SkyrimAE/mods/Pandora_Output/meshes/actors/character/behaviors"
grep "name=Weap_Equip_MSG" weapequip_named.txt
```

`obj=` 解对象身份，`name=` 解运行时命名。两者缺一都会得出错误结论——本文 §一 就是反例。
