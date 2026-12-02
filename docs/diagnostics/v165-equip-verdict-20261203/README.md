# v165：Equip 已修好，投影仍 fallback（2026-12-03）

**结论：用户报告的「Equip 用了其他动作」在本版已消失——面板接受 `Animations\mac_equip.hkx` 并解析到 `Smooth Moveset - Mace\Mace Equip Base\mac_equip.hkx`，与世界该播的钉锤动作一致。Unequip 世界侧确认播 `Mac_Unequip.hkx`（`match=equal`），面板播同名 `mac_unequip.hkx` 但 `status=base`（无 OAR 替换）。投影本身仍 `no-standing-equip-activation` fallback，所以正确结果是旧 selector 路径给出的，不是投影。**

## 现场

- 身份 `...-v165-right-equipped-type-20261203-d3637fae05-cl94faaed0c6-20261202T172918Z`。
- 进程 37344 启动、19040 跑多轮装备/卸下。
- 产物：[完整面板日志](CharacterPanel-v165-session.log)（SHA-256 `a6b4008c…ae769b8`）。

## 投影状态

```
phase=setup-ready right-type=4 right-equipped=0
phase=domain setup-ready ... iRightHandEquipped=0 ... currentDefaultState=0 ... iRightHandType=4
phase=dispatch ... right-type=4 right-equipped=4 ... in-mt=0
phase=domain drive-done  ... iRightHandEquipped=4 ... currentDefaultState=0 ... iRightHandType=4
phase=drive-done captured=0 single-play=0 active=97
outcome=fallback reason=no-standing-equip-activation
```

`iRightHandEquipped=4` 与 SourceTimeline 采到的世界真值 `0→4` 对齐，写入本身正确。但 `currentDefaultState` 仍全程 0 —— 世界的 `0→10→1` 域迁移没有发生，隔离图不产 clip。

即：**投影不再是「给出错误的名字」，而是「给不出名字」**。它退出后由旧 selector 路径接管。

## Equip 结果（用户报的问题 1：已解决）

```
ANIMATION PANEL ... accepted action=2 original='Animations\mac_equip.hkx'
  bound='data\meshes\...\OpenAnimationReplacer\Smooth Moveset - Mace\Mace Equip Base\mac_equip.hkx'
```

两次请求一致。对比 v160（写 `iRightHandEquipped=1` 时）：

| 版本 | 面板播的 Equip |
| --- | --- |
| v160 | `Gunslicer Animations OAR\Sword\1hm_equip.hkx`（**剑**，错误） |
| v165 | `Smooth Moveset - Mace\Mace Equip Base\mac_equip.hkx`（**钉锤**，正确） |

修正路径：v165 把 `iRightHandEquipped` 从硬编码 1 改为 `weapon_type`(4)，旧 selector 的 `walked`/typed-base 走读据此选中 `Mac_Equip`。**这条正确路径不需要投影成功。**

## Unequip 结果（用户报的问题 2：名字对但无替换）

世界侧（三次，稳定）：

```
CLIP ACTIVATE phase=unequip predicted='Animations\Mac_Unequip.hkx'
  activated='Animations\Mac_Unequip.hkx' match=equal adopt=false
```

面板侧（三次）：

```
ANIMATION PANEL ... accepted action=3 original='Animations\mac_unequip.hkx'
  bound='Animations\mac_unequip.hkx'   ← status=base，无 OAR 替换
```

名字与世界一致（大小写不敏感），但**没有被 OAR 替换**。Equip 的 `mac_equip` 拿到了 Smooth Mace 替换，Unequip 的 `mac_unequip` 没有。可能原因：该 mod 未提供 unequip 变体，或 `hand-override` 的 historical hand 快照让 IED 条件拒绝（v160 曾记录 `IED_GearNodeEquippedPlacementHint ... has no snapshot for a changed historical hand`）。

**更正之前的判断**：v160 说「Unequip 完全错、世界播 H2H_Unequip」是时序态；v161/v163/v165 三轮都稳定 `match=equal` 到 `Mac_Unequip`。世界行为一致，问题只在面板侧缺 OAR 替换。

## 当前状态与剩余项

1. **投影隔离图**：链路全通（钩子/装载/遍历/驱动/拆除/源安全），但缺 `currentDefaultState 0→10→1` 域迁移，产不出 clip。按 G6-CON 的结论这是引擎侧多帧驱动，不是单次写入能补的。
2. **Equip 播放**：已正确，由旧 selector 路径达成，不依赖投影。
3. **Unequip 播放**：名字正确，缺 OAR 替换 —— 独立问题，与投影无关。
4. `bIsInMT=0` 写入被覆盖回 1（输出型变量，v163 已证）、`IsNPC=0`/`IsPlayer=1` 正常（v164 已证）。

## 建议的收敛方向

投影这条线投入了 12 轮（v151–v165），已证实：源图不会被污染、teardown 安全、完整 G2 驱动配方能跑、世界真值已采到。剩下的唯一缺口是 `currentDefaultState` 域迁移，而**用户实际看到的两个播放问题，一个已修好，另一个在 OAR 替换层、不在投影层**。

因此可以合理判定：投影继续投入的边际收益已经很低。建议把 `PanelClipProjection` 关回 false（保留代码与全部证据），把精力转到 Unequip 的 OAR 替换缺失上。这由用户裁定。
