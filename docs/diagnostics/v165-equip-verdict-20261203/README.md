# v165：Equip 已修好，投影仍 fallback（2026-12-03）

**结论：用户报告的「Equip 用了其他动作」在本版已消失——面板接受 `Animations\mac_equip.hkx` 并解析到 `Smooth Moveset - Mace\Mace Equip Base\mac_equip.hkx`，与世界该播的钉锤动作一致。Unequip 世界侧确认播 `Mac_Unequip.hkx`（`match=equal`），面板播同名 `mac_unequip.hkx` 但 `status=base`（无 OAR 替换）。投影本身仍 `no-standing-equip-activation` fallback，所以正确结果是旧 selector 路径给出的，不是投影。**

## 现场

- 身份 `...-v165-right-equipped-type-20261203-d3637fae05-cl94faaed0c6-20261202T172918Z`。
- 进程 37344 启动、19040 跑多轮装备/卸下。
- 原始面板日志 `CharacterPanel-v165-session.log`（SHA-256 `a6b4008c…ae769b8`）目前未入库，本页保留测试摘录。

## 投影状态

```
phase=setup-ready right-type=4 right-equipped=0
phase=domain setup-ready ... iRightHandEquipped=0 ... currentDefaultState=0 ... iRightHandType=4
phase=dispatch ... right-type=4 right-equipped=4 ... in-mt=0
phase=domain drive-done  ... iRightHandEquipped=4 ... currentDefaultState=0 ... iRightHandType=4
phase=drive-done captured=0 single-play=0 active=97
outcome=fallback reason=no-standing-equip-activation
```

`iRightHandEquipped=4` 与世界的最终值一致。v165 在派发 `WeapEquip` 前就写了 `4`，世界时间线在进入装备态后才采到这次变化。`currentDefaultState` 在驱动前后两个快照里均为 `0`，中间的实际状态机转移待复核。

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

v165 将隔离图的 `iRightHandEquipped` 写入值改为 `weapon_type`（`4`）。隔离图回退后，原有 selector 从装备物品读取武器类型，查到 `Mac_Equip` 并交给 OAR。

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

1. **投影隔离图**。本轮跑完装载、驱动和清理，捕获计数为零。状态机是否进过装备态，以及目标片段是否到达捕获入口，见下方复核步骤。
2. **Equip 播放**：已正确，由旧 selector 路径达成，不依赖投影。
3. **Unequip 播放**：名字正确，缺 OAR 替换 —— 独立问题，与投影无关。
4. `bIsInMT=0` 写入被覆盖回 1（输出型变量，v163 已证）、`IsNPC=0`/`IsPlayer=1` 正常（v164 已证）。

v165 当时建议保留投影的默认关闭配置，并单独检查 Unequip 的 OAR 替换缺失。测试时用下方的诊断配置打开投影。

## `iRightHandEquipped` 原生写入链

静态复核基于仓库的 Skyrim AE 1.6.1170 镜像和同版本地址库。本文代码地址均为 RVA。

- `AE38821`（`0x6C6F30`）在 `0x6C7098` 取出 `FixedStrings+0x3A0` 的变量名，在 `0x6C70A9` 调用 `SetGraphVariableInt`（`AE32886`，`0x54B7B0`）。`AE32932` 遍历图管理器持有的图，`AE63609` 按名字解析变量索引，实际写入指令在 `0xBB683D`。 [固定字符串与 setter 身份](../../behavior-graph-construction-audit.md#audit27)
- 上游经角色的 `ActorState` 子对象（`Actor+0xC0`）调用虚槽 `0x15`（`+0xA8`）。普通角色从该槽进入 `AE38821`。玩家进入 `AE40752`（`0x74E160`），再经 `0x74E1E4` 尾跳到同一实现。

| 路径 | 调用点 | 结果 |
| --- | --- | --- |
| `RightHandWeaponDrawHandler`（`AE42824`） | `0x7B803E` | 传 `1`，经 `AE39196` 取右手装备，再经 `AE14220` 取图使用的类型值。钉锤为 `4`。 |
| `RightHandWeaponSheatheHandler`（`AE42825`） | `0x7B8117` → `AE37169` 的 `0x65D33F` | 传 `0`，将装备值清零。 |
| `Actor::OnItemEquipped`（`AE37373`） | `0x66BA85` | `AE17965` 返回真，且旧类型在 `{1, 2, 3, 4, 5, 6, 7, 10, 12}`、新类型在 `{0, 8, 9, 11}` 时传 `0`。 |
| 其余已确认的清零调用 | `0x65D4BB`、`0x65EC79`、`0x66B3EF`、`0x682E45`、`0x683505`、`0x68881E`、`0x69831D`、`0x733A2E` | 包含 `Set3D`、切换 AI 处理级别、`KillImpl` 和玩家更新中的特定分支。 |
| Papyrus `ObjectReference.SetAnimationVariableInt`（`AE56226`） | `0xA3033B` | 通用按名写入。脚本显式传入 `iRightHandEquipped` 时可以修改它。 |

本次确认了 11 处调用该 `ActorState` 虚槽的位置。对两个原生整数 setter 的直接调用和固定字符串成员的交叉引用中，只找到 `0x6C70A9` 这一个专门按该名字写图的位置。脚本和 MOD 行为图按运行时数据写入的路径仍可能存在。

`Actor::OnItemEquipped` 在 `0x66B96D` 调用 `AE37974`，由 `0x69D188` 更新 `iRightHandType`。空手换钉锤的 `0→4` 会跳过上表的清零分支。v169 的实测写入栈记录了拔出处理器在 `Mac_Equip` 节点出现约 484 ms 后写入 `iRightHandEquipped=4`。v149 的钉锤替换片段在 `0.500` 秒有 `weaponDraw` 标记。 [世界时间线](../panel-equip-projection-20261204/README.md#world) · [v169 写入归因](../v169-writer-attribution-20261203/README.md) · [v149 标记日志](../CharacterPanel-v149-binding-value-proof-20261201.log#L553)

## 测试机复核

诊断 DLL 基于 v165，已完成 Release 构建和离线选片检查，尚未上机。原来的选片结果决定实际播放，第二次隔离图试算的结果只记入日志。

- 本机构建文件 `build/mace-projection-v165-diagnosis/CharacterPanel.dll`。
- 启动身份 `CharacterPanel-scenegraph-v165-mace-fallback-diagnostic-f7b55c6a1d+dirty-cl94faaed0c6-20261203T033138Z`。
- DLL SHA-256 `AFBE7B35C81A096BC7A636BDB1B349F46E99CA4BA70DBD181FEB79BA4CDD47F6`。

### 隔离图 A/B

1. 使用诊断 DLL 和原 v165 测试存档、动画配置。设置 `[Diagnostics] DetailedAnimationTrace=true`，以及 `[Experiment] PanelClipProjection=true`、`IndependentGraph=off`、`DisplayPose=false`，然后重启游戏。
2. 让玩家站立。在暂停背包里打开面板，确认双手空后再装备同一把钉锤 `000139B8`。一次请求即可同时记录基准和符合条件的对照。
3. 保存完整 `CharacterPanel.log`。核对启动的 `SCENEGRAPH BUILD` 身份，按同一个 request 查看 `PANEL MACE DIAGNOSTIC`、`PANEL CLIP PROJECTION` 和 `ANIMATION PANEL`。

`trial=v165` 复现派发前写 `iRightHandEquipped=4`。当基准因无站立装备片段回退，初始装备值和副手值均为 `0`，且清理后源图监测结果是 `stable`，同一次请求会新建隔离实例运行 `trial=hold-initial-right-equipped`。对照在同样三步中给出 `iRightHandType=4`，并将 `iRightHandEquipped` 的输入保持为 `0`。

| 测试信号 | 判读 |
| --- | --- |
| 基准回退、对照捕获站立新节点并输出 `result='Animations\Mac_Equip.hkx'` | 保持 `0` 使这一轮选到目标片段，支持提前写 `iRightHandEquipped` 是回退的触发因素。 |
| 两次均回退 | 先比较 `after-dispatch`、`after-update`、`after-sample` 中 `Default_Behavior` 的实际状态 ID，再核对装备子图、selector 索引及片段 `activation` 的 `mode`。单次播放模式为 `0`。 |
| 基准捕获成功或日志只有基准试算 | 保存完整日志和基准退出原因。对照入口还依赖本段的初始装备值与源图监测条件。 |

### 世界写入栈

在同一存档自然拔出、收起钉锤时，可在调试器观察 `SkyrimSE.exe` 模块基址加 `0x6C70A9`。到达该指令时，`RCX` 是图管理器 holder，玩家对应 `Actor+0x38`，`RDX` 指向变量名，`R8D` 是将写入的整数。记录玩家的写值与调用栈，检查写 `4` 是否来自 `RightHandWeaponDrawHandler`，写 `0` 来自收起处理器或其他清零路径。玩家的 `AE40752` 是尾跳，调用栈可以直接显示上游处理器。诊断 DLL 的隔离图日志用于判定 A/B，世界写入栈需要单独采集。
