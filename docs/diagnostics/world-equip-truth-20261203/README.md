# 世界装备序列真值采集（2026-12-03，SourceTimeline transient）

**结论：拿到了从 v151 起一直缺的那份数据。世界装备钉锤时引擎写入 `iRightHandType 0→4` 与 `iRightHandEquipped 0→4` —— 两个变量都写武器类型 4。投影一直把 `iRightHandEquipped` 写成 1，那是从 D3「单手剑」观测搬来的常量，不是通用标志；图因此走了单手剑分支，选出 `1HM_Equip.hkx` 而不是钉锤的 `Mac_Equip.hkx`。**

## 采集配置

- 身份 `...-v164-player-flags-20261203-8ce49b7b62-...`（v164 DLL，未改代码）。
- INI：`SourceTimeline=on`、`SourceTransientWatch=true`、`PanelClipProjection=false`、`IndependentGraph=off`、`SourceTimelineGraph=` 空。
- 原 INI 备份：`CharacterPanel.ini.bak-projection-v164`。
- 产物：[完整日志](CharacterPanel-source-timeline.log)（SHA-256 `b54b4590…6ec6b607`）。

Census 命中正确对象：

```
SOURCE TIMELINE graph-census actor=00000014 found=1 shown=1 selector='' origin=last chosen=0
SOURCE TIMELINE graph-census index=0 name='DefaultFemale' words=652 nodes=106 selected=yes
SOURCE TIMELINE window-open actor=00000014 words=652 nodes=106 seconds=20 mode=transient request=0
SOURCE TIMELINE probe actor=00000014 values='iRightHandType=0 iLeftHandType=0 Is1HM=0 i1HMState=0'
```

`words=652 / nodes=106` 与 G5-E3 v2 登记的正确角色图一致。窗口跑满 20 秒，`lines=47`、无丢弃。

## 装备序列（钉锤 000139b8）

| 时刻 | 变量 | 变化 |
| --- | --- | --- |
| 03.636 | `CharacterManager equipment` | `revision=1 equipped=true` |
| **03.651** | **`iRightHandType` (idx 35)** | **0→4** |
| 07.525 | `IsEquipping` (110) | 0→1 |
| 07.525 | `currentDefaultState` (113) | 0→10 |
| 07.662 | nodes | count=120 |
| 07.707 | `bVoiceReady` (70) / `bIsInMT` (200) / `bIdleBeforeConversation` (589) | 1→0 |
| 07.774 | nodes | count=93 |
| **08.019** | **`iRightHandEquipped` (179)** | **0→4** |
| 08.037 | `bAttached` (126) | 0→1 |
| 08.440 | `IsAttackReady` (38) / `bVoiceReady` (70) | 0→1 |
| 08.440 | `currentDefaultState` (113) | 10→1 |
| 08.461 | `bAttached` | 1→0 |
| 08.643 | `IsEquipping` | 1→0 |
| 08.710 | nodes | count=109 |
| 11.490 | `iRightHandType` | 4→0 |

窗口后段（15.5–16.6 s）是卸下/再装备的一轮，再次出现 `currentDefaultState 1→10→1`、`iRightHandEquipped 4→0` 等对称变化，可作为卸下序列的独立参照。

## 与投影写入的逐项对照

| 变量 | 世界（真值） | 投影当前写法 |
| --- | --- | --- |
| `iRightHandType` | `0→4` | `weapon_type`（=4）✓ |
| **`iRightHandEquipped`** | **`0→4`** | **`1`** ✗ |
| `iLeftHandEquipped` | 本轮空左手，保持 0 | 源值 0 ✓ |
| `currentDefaultState` | `0→10→1`（引擎写） | 从未写，停在 0 |
| `IsEquipping` | `0→1→0` 脉冲 | 从未写 |
| `bIsInMT` | `1→0` | 写 0 但被覆盖回 1（输出型） |
| `bVoiceReady` / `bAttached` / `IsAttackReady` | 各有脉冲 | 从未写 |
| nodes | 106→120→93→94→123→109 | 97→111→97 |

两个最关键的结论：

1. **`iRightHandEquipped` 存的是武器类型，不是布尔标志。** 值 4 = 钉锤。D3 五字集里的 `iRightHandEquipped=1` 是单手剑（type 1）那轮的观测；v159 把它抄成通用常量，导致所有单手武器都被当成剑。这与「Equip 播出了 Gunslicer 剑的动画」完全吻合。

2. **`currentDefaultState 0→10→1` 是引擎在事件之外写的域迁移**，不是 `WeapEquip` 事件的产物（事件在 03.6 附近，域迁移在 07.5–08.4，相隔约 4 秒、多次 nodes 变化）。这解释了 v162/v163 里「事件派发了但域量全静止」：隔离图缺少驱动这一整段迁移的引擎侧输入。

## 修正方向

最小修正：`iRightHandEquipped = weapon_type`（与 `iRightHandType` 一样写 4），替换硬编码的 1。这直接对齐真值，且只改一个常量。

若改完后图仍不产出钉锤 clip，下一层差异就是 `currentDefaultState` 的域迁移 —— 那需要按世界的时序补写 10 再 1，或者补发对应的域切换事件（G6-CON v3 的四域规则），属于更大的行为改动。

## 本轮边界

- 只采集了钉锤（type 4）。剑/匕首/战斧的 `iRightHandEquipped` 真值未采集，但按「存武器类型」的语义应分别为 1/2/3。
- 未采集 `iLeftHandType` / `iLeftHandEquipped` 在左手有装备时的取值；本轮空左手全为 0，D3 记录的 9 是另一套负载。
- 时间线窗口是 `paused-source` 快照，不证明 `Mac_Equip` 的真实绑定；世界选中 `Mac_Equip` 的证据来自 v160 的 `ANIMATION WORLD` 行与本工作区既有的 v139–v150 判据。
