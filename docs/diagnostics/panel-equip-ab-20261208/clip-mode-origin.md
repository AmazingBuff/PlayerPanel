# `Mac_Equip.hkx` 的 `mode=1` 是作者资产设定（2026-12-09 离线取证）

> 回答 v202 遗留的问题：投影采集门只接受 `kModeSinglePlay(0)`，而 `Mac_Equip.hkx` 以 `mode=1(kModeLooping)` 到达。是投影把它改坏了，还是模板本来如此？

## 一、方法与身份

直接读**实际加载**的行为图，不用归档副本。

| 项 | 值 |
| --- | --- |
| 文件 | `E:\SkyrimAE\mods\Pandora_Output\meshes\actors\character\behaviors\0_Master.hkx` |
| 大小 | 12,951,504 B |
| 为什么是这个 | `profiles/AE/modlist.txt` 第 28 行 `+Pandora_Output`，优先级最高；BFCO 的 `0_master.hkx`（12,391,008 B）被它覆盖 |
| 工具 | `build/hkx-audit/HkxDump`（HKX2E），本轮给 `CLIP` 行补了 `mode=` 字段（`hkbClipGenerator.mode`，HKX 偏移 114，枚举 `PlaybackMode`） |
| 产物 | 15,552,461 B 的文本 dump，含 10,668 个 `CLIP` 与 79 个被引用子图 |

`mode` 是 HKX 里的**序列化字段**，不是运行时状态——所以这个读数就是作者写进资产的值。

## 二、结论

**`Mac_Equip.hkx` 在站立装备选择器里就是 `MODE_LOOPING`。** 投影没有改它。

站立选择器 `WeapRightReplace_ForceEquipStanding/WeapRightReplaceDefault_ForceEquipState/msg`（`n=13`）的全部子项：

| 片段 | mode |
| --- | --- |
| `Dag_Equip.hkx` | 1 `MODE_LOOPING` |
| `Axe_Equip.hkx` | 1 `MODE_LOOPING` |
| **`Mac_Equip.hkx`** | **1 `MODE_LOOPING`** |
| `2HC_Equip.hkx` | 1 `MODE_LOOPING` |
| `Bow_Equip.hkx` | 1 `MODE_LOOPING` |
| `DLC01\CrossBow_Equip.hkx` | 0 `MODE_SINGLE_PLAY` |

同一份 dump 里 `Mac_Equip.hkx` 出现三次，mode 并不统一：

| 父链 | mode |
| --- | --- |
| `WeapRightReplace_ForceEquipStanding/…/msg`（站立） | **1** |
| `WeapForceEquip_Locomotion3rdP/msg/b/msg/State3/b/State3`（移动，左手段 `State3/b` 的第二级选择器） | **0** |
| `WeapForceEquip_Locomotion3rdP/msg/b/msg/msg`（移动，顶层） | **1** |

**同一资产在不同父链下 mode 不同**，说明这不是"文件属性"，而是**每个 `hkbClipGenerator` 节点各自声明的播放模式**。站立路径用 `MODE_LOOPING` 是作者的选择，不是缺陷。

## 三、这对投影意味着什么

v202 修好回退后，投影停在：

```
sm-summary  trail='0->10'  outcome=held
capture-calls=1  single-play=0  captured=0  captured-names='Animations\Mac_Equip.hkx'  prefilter-modes='1'
```

即：状态机正确地留在 `Weap_Equip_State(10)`，`Mac_Equip` 也确实到了采集回调，唯一被拒的原因是 `mode != kModeSinglePlay`。

**采集门的判据与作者资产冲突。** `kModeSinglePlay` 这个条件当初的假设是"装备动作是一次性的"，但真实资产里站立单手装备族（匕首/斧/钉锤/2HC/弓）**全部**标 `MODE_LOOPING`，只有弩是 0。所以：

- 该门不是"筛掉错误片段"的有效判据——它只会在钉锤/斧/弓等常见武器上失败，在弩上通过。
- 它挡住的不是"循环播放的待机片段"，而是作者标为 loop 的装备片段。

**建议的修法**：把采集门从"必须是 `kModeSinglePlay`"改为"是 `kModeSinglePlay` 或 `kModeLooping`"，其余判据（站立父链、唯一候选）保持不变。理由：

1. 装备片段本身带 `weaponDraw` / `BeginWeaponDraw` 注释（v199 日志里 `Mac_equip.hkx` 有 `event='weaponDraw'` `annotation-time=0.500`），播完由注释驱动交接，不依赖 loop 标志结束。
2. 面板最终只取**片段名**去查 OAR，不自己驱动这个 clip 的播放；`mode` 不影响取名结果。
3. 保留 `kModeUserControlled(2)` / `kModePingPong(3)` 的拒绝，它们确实不是装备动作的常见形态。

**不做的事**：不要去"修正"资产里的 mode。它由 Pandora 生成、由用户安装，改它等于改别人的模组，而且站立/移动两条路径本来就该不同。

## 四、复现命令

```bash
cd build/hkx-audit
dotnet build HkxDump/HkxDump.csproj -c Release
dotnet HkxDump/bin/Release/net10.0/HkxDump.dll \
  "E:/SkyrimAE/mods/Pandora_Output/meshes/actors/character/behaviors/0_Master.hkx" \
  /tmp/master_modes.txt \
  "E:/SkyrimAE/mods/Pandora_Output/meshes/actors/character/behaviors"
grep "Mac_Equip.hkx" /tmp/master_modes.txt
```

`HkxDump` 的 `CLIP` 行本轮新增 `mode=<值>(<枚举名>)`；`PlaybackMode` 定义在 `HKX2-Enhanced-Library/HKX2/Autogen/Enums/PlaybackMode.cs`。

## 五、边界

- 只读了 `Pandora_Output` 这一份。若用户更换行为框架（例如改用 BFCO 原版或 Nemesis），站立选择器的 mode 需要重新取证。
- dump 覆盖 `0_Master.hkx` 及其 79 个被引用子图；未被引用的文件没有检查。
- 本结论说明"资产里是 loop"，不说明"运行时这个 clip 会一直循环"——投影只取名字，不驱动它。
