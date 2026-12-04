# v168 判读：世界内拔刀确实激活 `Mac_Equip`（2026-12-03）

**结论**。游戏世界内拔刀时，`currentDefaultState 0→10` 与包含 `Mac_Equip` 的节点增量在同一采样帧出现。`Mac_Equip` 是 `Weap_Equip_MSG` 下的活动 clip 节点，记录 `copy=1`。这轮探针记录变量变化和节点，世界事件派发的直接证据见[投影测试归档](../panel-equip-projection-20261204/README.md#world)。

## 采集

- 日志 `CharacterPanel-v168-inworld.log`（完整原始文件未随仓库归档）（SHA-256 `232baf99…8c4087`，144,529 B）。
- 身份 `…adeec04de4+dirty`，`SourceVariableWriteProbe=true`、`SourceNodeTrace=true`、`SourceTimeline=on`。
- 探针安装成功：`VARIABLE WRITE probe=installed address=0x7ff6b001b7b0 watched=10`。

## 真实动作序列（用户确认）

| 时刻 | 动作 | 日志证据 |
| --- | --- | --- |
| 23:22:37 | 进入世界 | `DAC old-world sessions discarded world=2`、`SOURCE TIMELINE invalidated reason=world-reset` |
| 23:22:39 | 引擎批量初始化所有角色变量 | 15 个 holder × 3 变量，同毫秒，值全 0 |
| **23:23:16.365** | **背包内装备钉锤（未出鞘）** | `CharacterManager equipment revision=1 equipped=true` + `iRightHandType` 写入 `4` |
| 23:23:16.393 | 面板遍历源图 | `SELECTOR WALK skip … reason=no-iRightHandType`（此刻图里还读不到） |
| 23:23:18.226 | 面板读取到类型 | `SELECTOR WALK detail name='WeapUnequipTypeBehavior' var=35 value=4` |
| 23:23:18.404 | 面板算出名字 | `SELECTOR WALK query type=4 phase=equip first='Animations\Mac_Equip.hkx'` |
| 23:23:22.673 | 关背包，F7 开窗 | `window-open`，probe 读数 `iRightHandType=4` |
| **23:23:23.759** | **世界内按拔刀键** | `IsEquipping 0→1`、`currentDefaultState 0→10`，同一 tsc 新增 15 节点含 `Mac_Equip` |
| 23:23:24.263 | 装备态中段 | `iRightHandEquipped 0→4` |
| 23:23:24.703 | 拔刀完成 | `currentDefaultState 10→1`，新增 32 个 `1HM_Idle`/`1HM_Readied` 节点 |

**关键区分**：`23:23:16` 是「背包内装备」（写入类型），`23:23:23` 是「世界内拔刀」（激活 clip）。两者相隔约 7 秒，中间是正常的游戏帧循环，不是一次请求内的两次 update。

## 拔刀那一帧的完整新增节点（tsc 13416237880472）

```
index=0  Mac_Equip                     copy=1   ← 目标
index=1  MacEquipMSG                   copy=1
index=2  Weap_Equip_MSG                copy=1   ← 选择器（iRightHandType 绑定处）
index=3  Weap_EquipBehavior            copy=1
index=4  WeapEquipBehavior             copy=1
index=5  WeapEquipRoot                 copy=1
index=6  WeapEquip.hkb                 copy=3
index=7  WeapEquipBFR                  copy=3
index=8  bAttachedFalseExpression      copy=1
index=9  weaponDrawEDM                 copy=1
index=10 weaponSheatheEDM              copy=1
index=11 bAttachedModifierList         copy=3
index=12 WeapEquipModifierGenerator    copy=1
index=39 DefaultBlendResetTransition   copy=2
index=96 Pitch_Adjustment_Mag_Lft_Interupt_EEM  copy=1
```

父子关系与静态 dump 一致：`WeapEquipRoot` → `Weap_Equip_MSG`（`hkbManualSelectorGenerator`）→ `Mac_Equip`。

## 装备物品与拔出武器

背包装备时已写入右手类型 `4`，约七秒后世界内拔出才出现 `Mac_Equip`。后续反汇编确认变量 setter 同步写入，时间间隔来自两次玩家操作。 [变量写入指令](../v169-writer-attribution-20261203/write-path-static.md)

v166 的采样带 `snapshot=paused-source`，不足以判定世界侧激活。逐帧比较及独立的增量预算保留了本轮证据。 [采样修订](../panel-equip-projection-20261204/README.md#rounds)

## 本轮仪器缺陷（v169 已修）

`VARIABLE WRITE` 的 `frames=[0,0,0,0,0,0]` 全零。两个原因：

1. 代码范围硬编码 `0x140000000..0x141800000`，而游戏经 ASLR 装载在 `0x7ff6…`，所有候选被过滤；
2. `_AddressOfReturnAddress()` 指向自身返回槽，扫描起点偏移错误。

修复：范围改取 `REL::Module::segment(REL::Segment::textx)`，直接调用者用 `_ReturnAddress()`，日志输出**相对 RVA**（`frames-rva=[…]`）以便与静态调用点对照。离线 8 例覆盖地址范围判定。

## 后续写入取证

[v169](../v169-writer-attribution-20261203/README.md) 修正了 RVA 记录，并查到了类型刷新和装备值写入的调用点。
