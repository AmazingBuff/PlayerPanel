# v168 判读：世界内拔刀确实激活 `Mac_Equip`（2026-12-03）

**结论：游戏世界内拔刀时，`WeapEquip` 事件在进入 state 10 的同一帧让 `Weap_Equip` 子图激活，`Mac_Equip` 作为新增节点出现（`copy=1` kTemplate，挂在 `Weap_Equip_MSG` 选择器下）。v166 基于暂停态数据得出的「世界不激活 Mac_Equip」结论作废。**

## 采集

- 日志 [CharacterPanel-v168-inworld.log](CharacterPanel-v168-inworld.log)（SHA-256 `232baf99…8c4087`，144,529 B）。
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

## 对「是否两阶段」的回答

**原角色不做两阶段。** 没有「先写类型 + update 一次，再派发 WeapEquip」这种拆解。它的形态是：

```
[背包装备]  写入 iRightHandType=4  →  之后经历数秒的正常帧循环（值自然落地）
[世界拔刀]  WeapEquip 事件 → 子图激活 → 选择器读已稳定的类型 → Mac_Equip
```

间隔来自**真实时间**，不是刻意的两次 update。所以投影不能靠「照抄两阶段」解决问题——它没有数秒可以等，必须让写入在派发前对选择器可见。

## 撤回 v166 的结论

[v166 verdict](v166-source-node-trace-20261203/verdict.md) 基于暂停态（`snapshot=paused-source`）数据，得出「世界不激活 equip clip」「投影路线的图内捕获在原理上覆盖不到钉锤」。**这两条均作废**：暂停态的图不步进，自然不会激活 clip。v166 真正有效的产出是发现并修掉了两个仪器缺陷（delta 预算、settle 单帧盲区）。

## 本轮仪器缺陷（v169 已修）

`VARIABLE WRITE` 的 `frames=[0,0,0,0,0,0]` 全零。两个原因：

1. 代码范围硬编码 `0x140000000..0x141800000`，而游戏经 ASLR 装载在 `0x7ff6…`，所有候选被过滤；
2. `_AddressOfReturnAddress()` 指向自身返回槽，扫描起点偏移错误。

修复：范围改取 `REL::Module::segment(REL::Segment::textx)`，直接调用者用 `_ReturnAddress()`，日志输出**相对 RVA**（`frames-rva=[…]`）以便与静态调用点对照。离线 8 例覆盖地址范围判定。

## 下一步

用 v169 重采一次同样的流程，确认 `iRightHandType=4` 那次写入的 `frames-rva[0]` 落在哪个调用点：

| RVA | 含义 |
| --- | --- |
| `0x7B803E` | `RightHandWeaponDrawHandler`（拔出处理器） |
| `0x66BA85` | `Actor::OnItemEquipped`（装备物品） |
| `0x6C70A9` 区域 | `AE38821` 自身 |
| 其他 | 需对照地址库 |

这决定投影该把类型写入挂在哪个时机——若来自 `OnItemEquipped`，说明类型由装备事件写入，与拔刀事件是两个独立路径，投影必须显式写；若来自 draw handler，则投影可在派发前一次写入并在同一 update 内生效。
