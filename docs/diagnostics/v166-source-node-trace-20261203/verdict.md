> **2026-12-03 更正：本文的「世界不激活 Mac_Equip」「投影图内捕获路线在原理上判死」两条结论作废。** 该轮采集发生在暂停背包内（每行 `snapshot=paused-source`），暂停态的图不步进，自然不激活 clip。世界内重测（[v168 verdict](../v168-world-probe-20261203/verdict.md)）显示拔刀时 `Mac_Equip` 确实作为新增节点出现。本文仍有效的部分是发现并修掉的两个仪器缺陷（delta 预算被变量账本连坐、settle-3 对单帧节点失明）。

# v166 判读：世界装备不激活 `Mac_Equip` 节点（2026-12-03）

**结论：纯世界装备钉锤（面板零参与）时，`0_master` 的 activeNodes 在整个装备态（`currentDefaultState 0→10→1`）里没有出现任何 `*_Equip` clip。卸下时 `Mac_Unequip` 明确出现（`copy=1` kTemplate）。装备名由选择器直接算出、由 OAR 直接加载，不经行为图的状态机激活。这推翻了从 v151 起「投影只需驱动私有图捕获 clip」的前提。**

## 证据

日志 [CharacterPanel-v166-session.log](CharacterPanel-v166-session.log)（SHA-256 `d26e7665…f011d0`，256,231 B），两个 F7 窗口。

### 窗口 2（23:06:51–07:11，纯世界操作，`ANIMATION PANEL` 计数 = 0）

| 时刻 | 变量 | active | 节点增量 |
| --- | --- | --- | --- |
| 01.470 | `IsEquipping 0→1`、`currentDefaultState 0→10` | — | — |
| 01.602 | — | 120 | **缺失（仪器缺陷，见下）** |
| 01.663 | `bIsInMT 1→0`、`bVoiceReady 1→0` | — | — |
| 01.731 | — | 93 | 移除 27 |
| 01.979 | `iRightHandEquipped 0→4` | — | — |
| 02.002 | `bAttached 0→1` | — | — |
| 02.054 | — | 94 | **仅加 `bAttachedTrueExpression`** |
| 02.393 | `currentDefaultState 10→1`、`IsAttackReady 0→1` | — | — |
| 02.504 | — | 123 | 加 30：`1HM_Idle`/`1HM_Readied`/`SCAR_1HM_Ready` 家族 |
| 05.770 | `currentDefaultState 1→12`、`IsUnequipping 0→1`、`bEquipUnequip 0→1` | — | — |
| 05.842 | — | 127 | 加 18：**`Mac_Unequip` + `Mac_UnequipMSG`** |

**装备态整段（01.470–02.393，约 0.92 s）新增节点总数为 1 个，`bAttachedTrueExpression`。**没有任何 `Mac_Equip`、`1HM_Equip` 或其他 equip clip。

全窗口 87 行 delta 中，名字含 `equip`（不区分大小写）且为 clip 的，只有 unequip 一族：

```
2 name='Mac_UnequipMSG'
2 name='Mac_Unequip'
2 name='Weap_Unequip_Standing_Behavior'
2 name='Weap_Unequip_Behavior'
2 name='Weap_UnequipModifierGenerator'
2 name='Weap_UnequipLowerBody'
2 name='Weap_UnequipBlend'
2 name='WeapUnequipTypeBehavior'
2 name='1HM_Unequip_ModifierGenerator'
```

### 窗口 1（23:06:13–33，面板内装备）

面板路径给出的是直接答案，与图无关：

```
SELECTOR WALK query type=4 phase=equip candidates=1 first='Animations\Mac_Equip.hkx'
CLIP ACTIVATE  phase=equip predicted='Animations\Mac_Equip.hkx' observed=none
ANIMATION PANEL ... accepted action=2 original='Animations\mac_equip.hkx'
  bound='...Smooth Moveset - Mace\Mace Equip Base\mac_equip.hkx' status=replacement
```

名字由选择器算出（`SELECTOR WALK`），资源由 OAR 求值后加载（`bound=...status=replacement`）。`CLIP ACTIVATE observed=none` 说明**没有观测到图内 clip 激活**——与世界侧窗口 2 的形态一致。

## 推翻的假设

| 原假设 | 出处 | 本轮结果 |
| --- | --- | --- |
| 世界靠 `Default_State` 的 `WeapEquip → state 10` 转移激活 `Mac_Equip` | build.md v166 段（静态推断） | **否**。转移确实发生（`currentDefaultState 0→10`），但该态内不激活任何 equip clip |
| 投影缺口是「进不了 state 10」 | v165 判读、session-summary | **否**。世界进了 state 10 也没有 equip clip，所以「进去了」不产生目标结果 |
| 装备与卸下是同一套图内路径 | 长期隐含假定 | **否**。卸下走 `Weap_Unequip_State` 且在 activeNodes 里出现 `Mac_Unequip`；装备不出现 |

## 对投影路线的含义

投影从 v151 起做的是「建私有图 → 驱动 → 从 activeNodes 捕获作者 clip 名」。世界侧不产生这个激活，因此这条路**在原理上捕获不到钉锤**。v159 能捕获 `1HM_Equip.hkx` 是因为单手剑那条路径恰好经由 idle 家族触发了图内激活；钉锤不经此路。

正确的目标形态应是：**复刻选择器求值**（`SELECTOR WALK` 已有的能力），而不是复刻图内 clip 激活。当前代码事实上已经这样做了——v165 的正确结果由旧 selector 路径给出，而非投影。

## 仪器缺陷（已在 v167 修复）

`sample_node_delta` 原嵌在 `if (take_line(a_state))` 内，而 `take_line` 受变量账本 800 行预算约束。窗口 2 的变量账本在 01.602 前耗尽，导致 **`count=120`（`currentDefaultState 0→10` 的瞬间）没有 delta 行**——正是唯一可能藏 `Mac_Equip` 的那一帧。

修复（v167，DLL `73FE0245…15f05`）：count 行仍受变量账本预算（耗尽时打印 `ledger=exhausted`），delta 只受自身 20000 行预算与开关约束，两者各自独立。

该帧虽缺失，但不改变本轮结论：02.054 与 02.504 两次完整 delta 覆盖了装备态的其余部分，且 01.731 的「移除 27」说明 01.602 那次是**缩小**而非新增 equip clip 的机会。v167 上机可补齐确认。

## 构建与部署

- v166 DLL `F0C094BF…159144`（采集用），v167 DLL `73FE0245…15f05`（修复后，已部署）。
- 离线 10+7+3+2+7 全过（v166、v167 各跑一次）。
- 归档：`dist/v166-source-node-trace-20261203/`、`dist/v167-node-trace-budget-fix-20261203/`。
- 运行 INI：`SourceTimeline=on`、`SourceTransientWatch=true`、`SourceNodeTrace=true`、`PanelClipProjection=false`、`IndependentGraph=off`。
