# v161 站立装备投影：写 4 反而不触发，暴露输入集不完整（2026-12-03）

**结论：v161 把 `iRightHandType` 改回 `weapon_type`(=4) 后，投影完全不产生 clip（`captured=0`、`single-play=0`、`active` 停在 111），比 v160 写 1 时更差。这不是"4 是错的"，而是暴露了更根本的差异：世界装备时引擎会写一整套变量并驱动 `currentDefaultState` 跨域（0 → 10 → 1），我们只写了 5 个输入字就派发事件，状态机走到一半就停。**

## 现场

- 身份 `CharacterPanel-scenegraph-panel-clip-projection-v161-weapon-type-20261203-90ae8a77cb-cl94faaed0c6-20261202T162411Z`。
- 进程 11748 启动、31200 执行两次装备请求。
- 产物：[完整面板日志](CharacterPanel-v161-session.log)（SHA-256 `2eb885e9…17c6bdb3f`）。

## 两个写入值的对照

| 版本 | `dispatch` 写入 | dispatch 后 active | captured | single-play | 结果 |
| --- | --- | --- | --- | --- | --- |
| v160 | `right-type=1 right-equipped=1` | 112 | 1 | 1 | 捕获到 `1HM_Equip.hkx`（剑分支） |
| v161 | `right-type=4 right-equipped=1` | 111 | 0 | 0 | **无任何捕获** |

`phase=setup-ready` 两次都是 `right-type=4 right-equipped=0`，即源图在该状态下的真实值是 4。写入 4 与源值一致，但图不产生 clip。

`docs/build.md` 记录 v139–v150 的 selector 路线判据为"`type=4` → `first='Animations\Mac_Equip.hkx'`"，说明 4 确实是钉锤的正确查询值。差别在于那条路线**直接查询 `weapequip.hkx` 子图里的选择器**（`WeapRightReplaceDefault_ForceEquipState`，`iRightHandType` 是它自己变量表的 var[12]），而投影是**驱动整张隔离图**。

## 根本差异：输入集不完整

G6 记录的真实世界装备序列（[independent-behavior-graph.md](../../independent-behavior-graph.md)）：

```
46.634  IsEquipping 0→1、currentDefaultState 0→10、nodes 51
47.945  IsAttackReady 0→1、bVoiceReady 0→1、bMLh_Ready/bMRh_Ready 0→1、
        iState 0→9、currentDefaultState 10→1、nodes 81
53.652  PitchManualOverride 0→1、IsUnequipping 0→1、currentDefaultState 1→12、
        bEquipUnequip 0→1、nodes 82
```

对照 v161 实际写入的变量：

```
sneak=0 locomotion=0 right-type=4 right-equipped=1 left-type=0 left-equipped=0
magic=0 left-ready=0 right-ready=0
```

**世界装备时会写而投影从未写的变量**：

| 变量 | 世界行为 | 投影 |
| --- | --- | --- |
| `currentDefaultState` | 0 → 10 → 1（跨 transient 到 drawn） | **未写** |
| `iState` | 0 → 9 | **未写** |
| `IsEquipping` | 0 → 1（瞬态） | **未写** |
| `bEquipUnequip` | 有 | **未写** |
| `bVoiceReady` / `IsAttackReady` | 0 → 1 | **未写** |

`currentDefaultState` 是 G6-B 收敛验证过的四域签名（0 sheathed / 1 drawn / 2 magic / 11 transient）。装备是一条**跨域状态迁移**，不是单次输入写入加一个事件。

这解释了全部现象：写 1 时状态机能走一小步（到单手剑分支），写 4 时连那一步都走不过去；无论哪种都没有完成 `0 → 10 → 1` 的域迁移，所以装备子树无法稳定展开、clip 也不被激活。

## 方向（下一轮）

按"忠实模仿世界"的目标，差异要查而不是猜。三项只读诊断：

1. **导出隔离图的变量表**：把 `iRightHandType`、`iLeftHandType`、`currentDefaultState`、`iState`、`bEquipUnequip`、`IsEquipping` 在隔离图里的索引与 `setup-ready` 时刻的值全部打出来，确认这些变量在私有图中是否存在、初值是多少。
2. **对照世界的域序列**：世界装备时 `currentDefaultState` 走 0 → 10 → 1。若私有图同一变量当前是 0，则单靠 `WeapEquip` 无法完成到 1 的迁移，需要检查事件后 `currentDefaultState` 是否停在 10。
3. **确认事件与域的关系**：G6-CON 的结论是"仅变量同步被证伪（H-STRUCT，状态机是事件驱动的）"，即光写变量不够、必须派发事件。这轮已有事件，缺的可能是**事件序列**（世界不只发 `WeapEquip`）。

诊断只加日志，不改判定逻辑；等数据齐了再决定补哪些写入或事件。

## 本轮边界

- Unequip 本轮出现 `CLIP ACTIVATE phase=unequip predicted='Animations\Mac_Unequip.hkx' activated='Animations\Mac_Unequip.hkx' match=equal`——**世界卸下钉锤确实播放 `Mac_Unequip.hkx`**。v160 那轮记录的 `H2H_Unequip` 不是每次都出现，说明它属于时序状态而非稳定行为。Unequip 的"完全错"需要重新取证，不能沿用 v160 的判断。
- 未验证 `iLeftHandType` / `iLeftHandEquipped` 在真实左手装备时的取值。
- 未验证 `weapon_type` 在剑（1）、匕首（2）、战斧（3）上是否同样不触发；本轮只测了钉锤。
