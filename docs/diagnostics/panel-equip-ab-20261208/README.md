# 站立装备投影 A/B：`iRightHandEquipped` 的 4/0 与 4/4

> **这条线已于 2026-12-09 闭环。** 完整排查总结（两个缺陷、每轮排除项、修复依据）见 [projection-line-summary.md](projection-line-summary.md)；本文保留逐轮原始读数，不改写。

2026-12-08。实现 [2026-12-07 实机对照](../panel-equip-projection-20261206/README.md#retest)要求的 `4/0` 与 `4/4` 两组。上一轮文档只有结论，产生它的探针代码留在 `oar-idle3`；本轮把该提交并入 `main`（`c084a3e`）后补齐了 A/B 开关和四个采样点。

**要回答的问题。** 世界在 `4/0` 下激活 `Mac_Equip`，投影预写 `4/4` 后回退。静态代入两组得到同一条 `Weap_Equip_MSG[4] → MacEquipMSG[0] → Mac_Equip`，所以差别若存在，只能出现在运行期。

## 结果（2026-12-08 run1，4/4 组）

`v198` 和 `v199` 复现了同一条状态轨迹。`v199` 补齐了过滤前的 `mode` 读数。

| 轮次 | 日志 | 字节 | SHA-256 |
| --- | --- | ---: | --- |
| v198 | [CharacterPanel-v198-group44-run1.log](CharacterPanel-v198-group44-run1.log) | 182,205 | `4266A2B0…C6CEEC` |
| v199 | [CharacterPanel-v199-group44-run1.log](CharacterPanel-v199-group44-run1.log) | 182,302 | `B5374615318EC51B4D8C52C11FCAE303FB1EF17503558198CF9696D6EBA58AAD` |

两轮均为 `request=2`、`group=weapon-type`。`setup-ready` 读到 `4/0`，随后实际派发 `4/4`。下表的 `sm-summary` 来自 v199。

| 采样点 | 读数 |
| --- | --- |
| `setup-ready` | `state=0`、`state-index=0`、`sync-index=113`、`sync-word=0`、`right-type=4`、`right-equipped=0`、`IsNPC=0`、`IsPlayer=1`、`can-reach-equip=0` |
| `dispatch` | `right-equipped=4`（预写生效） |
| `after-dispatch` | `state=10`、`state-index=2`、`sync-word=10`、`equip-state=1`。`Weap_Equip_MSG requested=4 effective=4`（13 生成器），`MacEquipMSG requested=0 effective=0`（12）。 |
| `after-update-1` | `state=0`、`sync-word=0`，活动节点 `111 → 97`，两个 selector 均离开活动集 |
| `drive-done` | `capture-calls=1 single-play=0`、`captured=0` |
| `sm-summary` | `entered=1 exited=1 trail='0->10->0' outcome=rolled-back`、`captured-names='Animations\Mac_Equip.hkx'`、**`prefilter-modes='1'`** |
| 清理后 | 两轮都报 `source-control outcome=stable`，各有 106 个活动节点。每轮的 `word-hash` 前后一致，源快照只记录到 `cloneState` 变动。 |

- `4/4` 派发使九状态 `Default_Behavior` 进入 `Weap_Equip_State(10)`，槽 `113` 同步为 `10`。两级选择器的生效索引为 `4 → 0`，与世界侧记录一致。 [v199 状态与选择器](CharacterPanel-v199-group44-run1.log#L194)
- 取名回退的直接原因是模式检查。`Mac_Equip.hkx` 到达 `capture_clip` 时为 `kModeLooping(1)`，采集只接受 `kModeSinglePlay(0)`，因此 `captured=0` 并返回 `no-standing-equip-activation`。旧 selector 随后提供同名基础片段，面板接受 Smooth Moveset 的钉锤替换。 [预过滤与回退](CharacterPanel-v199-group44-run1.log#L213) · [面板接受记录](CharacterPanel-v199-group44-run1.log#L306)
- `10 → 0` 发生在派发返回至首步驱动返回之间。这个区间包含 `63602`、显式 `63587` 和 `63581`，`after-update-1` 的采样还无法指出哪个子调用写回状态或换入了初始化为 `0` 的实例。 [首步回落读数](CharacterPanel-v199-group44-run1.log#L199) · [首步驱动调用](../../../src/animation/behavior_graph/panel_clip_projection.cpp#L1454)

`setup-ready` 的 `0` 只代表预写前的读数；`dispatch` 行才是该组实际写入的值。 [v198 原始读数](CharacterPanel-v198-group44-run1.log#L189)

## 结果（2026-12-08 run2，4/0 组）

`observed` 组用同一份 v199 二进制（`7FDBCC65…1E3C19`）、同一存档与钉锤、同一动画项目，仅把安装位 INI 的 `PanelClipProjectionEquipped` 改为 `observed`（`d4AB94B5…CCD766`）。启动行确认为 `equipped-write=observed`。

| 项 | 值 |
| --- | --- |
| 日志 | [CharacterPanel-v199-group40-run1.log](CharacterPanel-v199-group40-run1.log) |
| 字节 | 319,673 |
| SHA-256 | `4CE0BE64CFE806750FA7767193078C0CC18D8C8FC7DB8362AF2E26C7A29CA7F3` |
| 请求 | `request=2`、`request=5`，两轮都报 `group=observed` |

`request=2` 的 38 条 `PANEL CLIP PROJECTION` 记录与 4/4 轮的同一请求段做地址/哈希归一化后 diff，**只有两行不同**，且正是自变量本身：

| 行 | 4/4 | 4/0 |
| --- | --- | --- |
| `phase=dispatch` | `right-equipped=4` | `right-equipped=0` |
| `phase=domain tag=drive-done` | `iRightHandEquipped=4` | `iRightHandEquipped=0` |

其余读数逐位相同，`request=5` 也复现同一形状：

| 采样点 | 4/0 组读数 |
| --- | --- |
| `setup-ready` | `state=0`、`sync-index=113`、`sync-word=0`、`4/0`、`IsNPC=0` |
| `after-dispatch` | `state=10`、`state-index=2`、`sync-word=10`；`Weap_Equip_MSG 4→4`、`MacEquipMSG 0→0` |
| `after-update-1` | `state=0`、`sync-word=0`，活动节点 `111 → 97`，两 selector 离开活动集 |
| `sm-summary` | `entered=1 exited=1 trail='0->10->0' outcome=rolled-back`、`captured-names='Animations\Mac_Equip.hkx'`、**`prefilter-modes='1'`** |
| `phase=equip` | `outcome=fallback reason=no-standing-equip-activation`；随后旧 selector 兜底 `SELECTOR WALK query type=4 first='Animations\Mac_Equip.hkx'` → `ANIMATION PANEL … status=replacement bound='…Smooth Moveset - Mace\Mace Equip Base\mac_equip.hkx'` |
| 清理后 | 两请求均 `source-control outcome=stable`、106 活动节点、`word-count=652` |

**判读：`iRightHandEquipped` 的提前写入（4/4 对 4/0）既不是状态回退的原因，也不是 `kModeLooping` 的来源。** 该词从投影缺陷候选中排除；剩余的候选（首步驱动中的实例替换、`0xBB4CBC` 置位后的队列清理）都是纯执行路径问题，与输入词组合无关，下一轮只需打一条路径。

两轮各 14 条 `[W]`，内容逐条相同（Studio 灯光账本与 DAC 惰性自标记子集限制），与投影无关。

## run1 修正

首版 `phase=sm-summary` 对该请求报了 `outcome=held`，与 `after-update-1` 的 `state=0` 矛盾。原因是退出状态复用了 `last`，而 `last` 只在首次进入前写入，回滚没有覆盖它。`9acb252` 将退出作为独立标志，并新增 `trail`（按访问顺序的去重状态序列）与 `prefilter-modes`（前四个到达回调的 clip 的 `PlaybackMode`，与 `captured-names` 同序）。该请求按新判据应为 `rolled-back`。

## 本轮新增

| 项 | 位置 | 作用 |
| --- | --- | --- |
| `PanelClipProjectionEquipped` 开关 | `config/CharacterPanel.ini`、`src/animation/settings.cpp` | `weapon-type`（默认）写目标武器类型，`observed` 沿用预先读到的装备值。测试钉锤时前者为 `4/4`，预先读到 `0` 时后者为 `4/0`。 |
| 策略头 | `src/animation/behavior_graph/panel_clip_projection_ab_policy.h` | 模式解析、写入值、状态机与选择器采样的纯函数。 |
| `phase=sm` 采样 | `panel_clip_projection.cpp` | `Default_Behavior` 的 `currentStateID(+0x80)`、`startStateID`、`previousStateID`、`currentStateIndexAndEntered(+0x102)` 拆出的索引与 entered 位、`syncVariableIndex(+0x7C)` 及解析槽值、`isActive`、状态数。 |
| `phase=selector` 采样 | 同上 | `Weap_Equip_MSG` 与 `MacEquipMSG` 的 `+0x58` 请求索引、`+0x59` 生效索引、生成器数、是否变化。 |
| `phase=sm-summary` | 同上 | `entered`/`last`/`exited`/`trail`/`outcome`/`captured-names`/`prefilter-modes`。 |
| 预过滤记录 | `capture_clip` | 在 `kModeSinglePlay` 检查**之前**记录最多四个 clip 的名字与 mode。 |

## 构建

| 轮次 | 身份 | 说明 |
| --- | --- | --- |
| v198 | `v198-equiv-ab-20261208-7f136f824e` | run1 所用版本。 |
| v199 | `v199-sm-mode-20261208-9acb2525b7` | 修正 `sm-summary` 回退判定，新增 `trail` 与 `prefilter-modes`。4/4 与 4/0 两组共用该二进制。 |
| v200 | `v200-substep-20261209-af8027da38` | 首步子边界采样：`phase=substep` 四个边界 + `phase=substep-summary` 判定路径。 |
| v201 | `v201-queue-content-20261209-d6206bd22e` | `phase=substep` 追加环内事件 ID、三读数与 `holds-weap-equip`；run1 排除了队列清理。 |
| v202 | `v202-pipeline-shell-20261209-b59e660409` | `[Experiment] PanelClipProjectionShell` A/B：`shared` / `separate`。run1 `separate` 确认两参形态消除回退（`path=held`、`trail='0->10'`、`bIsInMT 1→0`）。 |
| v203 | `v203-separate-default-20261209-1df6096a97` | 把 `separate` 设为默认（解析、初始化、回退与 INI 全部）。 |
| v204 | `v204-mode-gate-20261209-041348ba7a` | 采集门改为接受 `single-play` 或 `looping`（`[Experiment] PanelClipProjectionModeGate`，默认 `looping`）。**当前安装位**。 |

四轮均为干净树、无 `+dirty`。VS 2026 自带 CMake 4.3.1-msvc1，工具集 14.52.37025，configure + build exit 0，无新增告警。注意 `PATH` 上的 CMake 3.31 不认识 `Visual Studio 18 2026` 生成器，构建需用 VS 自带的 4.3（`Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe`）。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| v198 CharacterPanel.dll | 2,277,888 | `A0127DF91D28AE5E5E80DAD422C4F9DD88CDC46DE2E965D129B49A152552A145` |
| v198 CharacterPanel.pdb | 37,646,336 | `EC05FE66A3C62FEFEA31D7F4B01838056CF4D9E030B0645A8D1AE8CB99BC2F0A` |
| v199 CharacterPanel.dll | 2,278,400 | `7FDBCC655418C3085EF08CD5F793CED74DCB3753FFE42197AFF72D4E861E3C19` |
| v199 CharacterPanel.pdb | 37,662,720 | `D2674D41CBB761AACF885D428581E5C56ECF330BB5A5CAC09609755B399C46BD` |
| v200 CharacterPanel.dll | 2,285,056 | `D19158DA1AFD2B05E8D0A7E7D514A1EA36EC1513F2361C7EC8B0828F63A00AD7` |
| v200 CharacterPanel.pdb | 37,736,448 | `6BDCC472D7E6129A39DCC1C022080E0EDF10A97DCB84BBDA328BD0812C4C44FD` |
| v201 CharacterPanel.dll | 2,286,592 | `88F343EAF706392C47FD38E2C3DC6FA6B5A6B592EB63E3B68390C7A54BF6DAAD` |
| v201 CharacterPanel.pdb | 37,761,024 | `87A4E49280569CBE036FD6B9BA49974EA5DEE65EAAB4CB2D026A3F03BCF67749` |
| v202 CharacterPanel.dll | 2,286,592 | `36F664F03A937B893638179D2A1FACC103A30C6DDE83924FD2DAD2E9B85D422E` |
| v202 CharacterPanel.pdb | 37,818,368 | `6838A02594AE7BBA57CA843EE096D2AFFEC8E49BD1D9DAEEB80167BE1F0728C` |
| v203 CharacterPanel.dll | 2,286,592 | `49B694701611A9C65B5E13BB4BF057C173945A847816BA9E3B1E6FC0057C6DBA` |
| v203 CharacterPanel.pdb | 37,818,368 | `6838A02594AE7BBA57CA843EE096D2AFFEC8E49BD1D9DAEEB80167BE1F0728C` |
| v204 CharacterPanel.dll | 见 `dist/v204-mode-gate-20261209/` | `4590B7E8E56AC64FDD82A0B3E7762DB40397014703ED071A2F15BAEFAC46D65B` |
| v204 CharacterPanel.pdb | 37,851,136 | `1BDAEAE588175672771E4B13A2DFC8C9EE2AB93D0BEC4353210DEE31C67932AA` |

归档在 `dist/v198-equiv-ab-20261208/`（含 group40/group44 两份 INI，仅 A/B 一行不同）、`dist/v199-sm-mode-20261208/`、`dist/v200-substep-20261209/`、`dist/v201-queue-content-20261209/` 与 `dist/v202-pipeline-shell-20261209/`（含 `CharacterPanel-separate.ini`）。v196 三件套备份在 `dist/deploy-backup-20261208-v196/`，v198 在 `dist/deploy-backup-20261208-v198/`，v199 在 `dist/deploy-backup-20261208-v199/`，v200 在 `dist/deploy-backup-20261209-v200/`，v201 在 `dist/deploy-backup-20261209-v201/`，v202 在 `dist/deploy-backup-20261209-v202/`，v203 在 `dist/deploy-backup-20261209-v203/`。

离线测试：`panel_clip_projection_ab_policy_test` 30 例（v204 新增 3 例覆盖模式门）、`panel_clip_projection_test` 2 例、`child_sync_probe_policy_test` 24 例、`world_equip_probe_policy_test` 14 例，全部通过。

```powershell
# x64 VS developer shell, MSVC 14.52.37025
cl /nologo /std:c++latest /EHsc /W4 /WX /utf-8 /I src tests/panel_clip_projection_ab_policy_test.cpp `
   /Fobuild/Release/ab.obj /Febuild/Release/ab.exe
./build/Release/ab.exe
```


## 上机步骤

同一存档、同一把右手钉锤 `000139B8`、空左手、相同 OAR 与动画项目。A/B 键在启动时读取，切换组别后重启游戏。

**两组的公共设置**（`Data/SKSE/Plugins/CharacterPanel.ini`）：

```ini
[Experiment]
PanelClipProjection=true
PanelClipProjectionEquipped=weapon-type   ; 第 1 组；第 2 组改成 observed
IndependentGraph=off
DisplayPose=false

[Diagnostics]
DetailedAnimationTrace=true
```

启动日志必须出现 `EXPERIMENT setting PanelClipProjection=true equipped-write=weapon-type`（或 `=observed`）。出现 `invalid Experiment.PanelClipProjectionEquipped` 说明拼写有误，该轮不能算作对照。

**单组操作**

1. 载入存档，确认右手未装备钉锤。
2. 站定，打开暂停背包，等面板出现。
3. 装备钉锤（`000139B8`）。
4. 观察面板装备预览，再等它交接到待机。
5. 关闭背包，确认源角色恢复正常站立姿态。
6. 退出游戏，改 `PanelClipProjectionEquipped`，重启，用相同存档重复一次。

**日志按 `actor` 与 `request` 配对**，同一请求内必须找到下面各行。

| 阶段 | 记录 | 判读要点 |
| --- | --- | --- |
| `phase=setup-ready` | `group=`、`right-type=`、`right-equipped=` | 核对组别和预写前的私有图读数。两组可从相同的 `4/0` 起点开始。 |
| `phase=dispatch` | `event=`、`right-type=`、`right-equipped=` | 按实际读数分组，`weapon-type` 为 `4/4`，`observed` 且观察值为 `0` 时为 `4/0`。 |
| `phase=sm tag=setup-ready` | `state=`、`can-reach-equip=` | 以 `state=` 记录真实起点。`can-reach-equip` 来自代码内固定的 `{1, 12}` 列表，v199 已实测 `0 → 10`。 |
| `phase=sm tag=after-dispatch` | `state=`、`entered=`、`sync-index=`、`sync-word=` | 事件是否把外层状态机推进到 `10`。`sync-word` 与 `currentDefaultState` 应互相印证。 |
| `phase=sm tag=after-update-1` | 同上 | 采样点在首步完整驱动之后。`state` 从 `10` 变回 `0` 即为本轮观测到的 `rolled-back`。 |
| `phase=selector` | `name='Weap_Equip_MSG' requested=4 effective=4`、`name='MacEquipMSG' requested=0 effective=0` | 逐级比较请求索引和生效索引，世界侧生效索引为 `4 → 0`。 |
| `phase=drive-done` 与 `phase=sm-summary` | `outcome=`、`captured=`、`captured-names='…'`、`prefilter-modes='…'` | `outcome` 给出状态轨迹，预过滤名称和模式用于核对片段是否到达采集入口。 |
| `phase=equip` | `outcome=preferred-base base='…'` 或 `reason=no-standing-equip-activation` | 产品结果。`base` 应是原项目的站立 `Mac_Equip`。 |

## 结果判读

| 观察 | 结论 |
| --- | --- |
| `outcome=rolled-back`，`trail='0->10->0'` | 外层进入装备态，首步驱动结束时已回到 `0`。4/4 与 4/0 都是这个形状，所以该形状不能再用预写词解释；判据已改为看 `phase=substep-summary` 的 `path=`。 |
| `phase=substep-summary path=same-instance-wrote` | **v200 run1 的形状。** 同一 `nodeClone` 提交了 `0`，且 `queue-changed=1` 说明清队列分支在 `63602` 内命中。 |
| `path=same-instance-wrote` 且 `queue-changed=0` | 同实例被写回但队列没动 → 追该实例的事件排干路径，不是清队列。 |
| `path=instance-replaced` | 活动树重建换了实例并从 `startStateID=0` 启动。核对 `states`/`instances` 首次出现 `!` 的边界，再追谁置了 `updateActiveNodes`。 |
| `path=held` 与 `phase=sm` 的 `trail` 矛盾 | `substep` 采样在 `sm` 之前，检查两者之间是否还有一次重建。 |
| `entered=0`，采样的 `state` 均为 `0` | 核对事件是否到达目标状态机，以及派发窗口内的状态写入。 |
| `captured-names` 中的 `Mac_Equip` 对应 `prefilter-modes='1'`，`captured=0` | 片段已经到达回调，播放模式检查拒收。 |
| 预过滤记录里没有 `Mac_Equip` | 先核对回调次数与记录上限，再追选择器和活动父链。 |
| `captured=1` 但 `base` 为空 | 继续核对 `collect_standing_clips` 匹配的新激活节点和站立父链。 |

`trail` 用 `->` 连接采样中的状态变化。`prefilter-modes` 按 `captured-names` 的顺序打印。v199 仅有一次采集回调，名称和模式可直接配对。

<a id="first-state-zero"></a>
## 定位首步写回状态 `0`

AE 1.6.1170 的原生调用和仓库中的独立图均以 `63602(空临时壳, 目标图)` 进入每帧管线。投影把同一个已加载的私有壳传给两个参数。`0xBB62AE` 检查首参的 `behaviorGraph(+0x208)`，空壳经 `0xBB62B6` 跳过更新尾段。已加载私有壳到达 `0xBB6378`，先置 `updateActiveNodes(+0x12E)`，随后在 `0xBB63B8` 调用 `63587(dt=0)`。投影还会显式调用 `63587(dt=1/60)`，再调用 `63581` 采样。 [镜像身份](../../../asset/README.md) · [独立图的两参调用](../../../src/animation/behavior_graph/independent_graph.cpp#L239) · [投影驱动](../../../src/animation/behavior_graph/panel_clip_projection.cpp#L1454)

`63602` 在 `0xBB4CBC` 把首参 `+0x243` 置 `1`。内部零时间更新完成后，`63583` 在 `0xBB04AE` 读此标志，置位时由 `0xBB04B7` 和 `0xBB04BB` 清除事件队列的游标和计数。普通分支从 `0xBB0512` 调用 `0xAB30E0`，后者把队列事件交给 `0xAB58A0` 派发。

### v200：子边界采样（2026-12-09 已实现并部署）

4/0 组排除了输入词，剩下两个机制需要不同的修法，因此 v200 在**首步内部**按四个边界采样外层 `Default_Behavior`：

| 边界 | 位置 |
| --- | --- |
| `before-pipeline` | 进入 `63602` 前 |
| `after-pipeline` | `63602` 返回后（含其内部零时间 `63587(dt=0)`） |
| `after-engine-update` | 显式 `63587(dt=1/60)` 返回后 |
| `after-sample` | `63581` 返回后 |

每次记录 `nodeClone` 指针、`nodeTemplate`、`currentStateID(+0x80)`、`currentStateIndexAndEntered(+0x102)` 拆出的索引与 entered 位、`isActive`、活动节点数，以及事件队列头 `0x21` 字节的 FNV 哈希。判定按指针身份而非状态词：**同一指针持有 `0` 是提交，不同指针是替换，实例消失是独立结果**。

| 行 | 内容 |
| --- | --- |
| `phase=substep` | 每个边界一行：`tag=`、`idx=`、`instance=`、`authored=`、`state=`、`state-index=`、`entered=`、`nodes=`、`queue=`、`queue-changed=` |
| `phase=substep-summary` | `path=`、`entered-index=`、`exited-index=`、`queue-changed=`、`states='…'`、`instances='…'` |

`states` 用 `>` 连接状态号；`instances` 每个边界一个字符（`1` 基线、`=` 同指针、`!` 不同、`+` 从缺失恢复、`-` 缺失），与 `states` 逐项对齐，所以"状态掉到 0 旁边是 `=` 还是 `!`"直接读得出机制。

| `path` | 含义 | 后续修法方向 |
| --- | --- | --- |
| `same-instance-wrote` | 同一 `nodeClone` 提交 `0` | 追该实例的事件排干（`+0x243` / 清队列分支） |
| `instance-replaced` | 活动树重建换了实例并从 `startStateID=0` 启动 | 追重建触发点与 `0xAD7F70 Activate` 的起始态选择 |
| `instance-absent` | 机器离开活动集 | 核对父链与 `updateActiveNodes` 的重建范围 |
| `held` / `never-entered` | 未观察到回退 / 事件未推动外层 | 回到 `phase=sm` 的起点读数 |

采样只读，仅 `step=1` 执行；后续步保持原单一采样形状。离线策略用例 20 例全过（新增 8 例覆盖判定与格式化）。 [采样实现](../../../src/animation/behavior_graph/panel_clip_projection.cpp) · [策略与用例](../../../src/animation/behavior_graph/panel_clip_projection_ab_policy.h)

### v200 run1 结果（2026-12-09）：`same-instance-wrote`，队列在 `63602` 内改变

v200 上机一次（`request=2`，`group=weapon-type`，`dispatch right-equipped=4`，零 `[E]`）。

| 日志 | 字节 | SHA-256 |
| --- | ---: | --- |
| [CharacterPanel-v200-substep-run1.log](CharacterPanel-v200-substep-run1.log) | 217,242 | `236FE9B88A7B12040248A883FA8673C3EF2C7D267DAC72A8DE0346FF0E89AEB6` |

```
idx=1 before-pipeline       instance=0x307152f8780 state=10 nodes=111 queue=9dcb0f96… queue-changed=0
idx=2 after-pipeline        instance=0x307152f8780 state= 0 nodes= 97 queue=ae0c2fc7… queue-changed=1
idx=3 after-engine-update   instance=0x307152f8780 state= 0 nodes= 97 queue=ae0c2fc7… queue-changed=0
idx=4 after-sample          instance=0x307152f8780 state= 0 nodes= 97 queue=ae0c2fc7… queue-changed=0
substep-summary path=same-instance-wrote queue-changed=1 states='10>0>0>0' instances='1==='
```

**三条结论。**

1. **实例未被替换。** 四个边界都是同一个 `nodeClone=0x307152f8780`，`authored` 也不变，`instances='1==='`。活动节点 `111 → 97` 与 Equipment 引用离开活动集是**结果**，不是"换了实例"。
2. **回退发生在 `63602` 内部。** `10 → 0` 的唯一边界是 `idx=1 → idx=2`，即 `63602` 这一整次调用内，包含它自己的零时间 `63587(dt=0)`。显式 `63587(dt=1/60)` 与 `63581` 都没有再改状态。
3. **同一区间队列头也变了**（`queue-changed=1`）。这与 `63602` 在 `0xBB4CBC` 置首参 `+0x243=1`、随后 `63583` 在 `0xBB04AE` 清游标/计数的路径吻合，是清队列分支命中的**唯一直接签名**。

**`previous=0` 全程不变**（`setup-ready`/`after-dispatch`/`after-update-1`/`after-update`×2/`drive-done` 六个采样点全为 `0`）。HKX 表里状态 `10` 的两条出口（`WeapEquip_Out` 49 与 `WeapEquip_OutMoving` 75）都通向 `1`，不存在通向 `0` 的边；而 `previousStateID` 记录了转移来源、在正常转移时会被写成旧状态，这里始终是 `0`。

因此这不是"状态机沿某条边转移到了 0"，而是 `63602` 内的复位，与 `Weap_Equip_State` 的正常出口无关。

### v201 run1 结果（2026-12-09）：队列里没有 `WeapEquip`，命中也不是它造成的

| 日志 | 字节 | SHA-256 |
| --- | ---: | --- |
| [CharacterPanel-v201-queue-run1.log](CharacterPanel-v201-queue-run1.log) | 218,890 | `569BF4C595C729F27F338E6E14822FBE98B4EB302B6C2E65C37897B6491F0303` |

```
before-pipeline  state=10 queue-count=16 queue-cursor=0 queue-capacity=16
                 queue-ids='8160,1098,306,8098,656,367,96,1186,543,8484,371,332,19,8098,665'
                 holds-weap-equip=0
after-pipeline   state= 0 queue-count= 0 queue-cursor=0 queue-capacity=32   queue-changed=1
after-engine-update / after-sample  同上，无变化
```

**三条新事实，其中第一条推翻了我上一轮的假设。**

1. **队列里没有 `WeapEquip`（id 2）。** `holds-weap-equip=0`。所以"`dispatch` 排入事件、`63602` 清掉它"这条因果链不成立——`dispatch` 之后 `after-dispatch` 读到的 `state=10` 并非经由这个队列。
2. **排队的 16 个是别的事件。** 按 HKX 表：`8160 SBF_DefaultStart`、`1098 MTState`、`306 arrowDetach`、`8098 Collision_RecoilCancelable`（出现两次）、`656 tailMTState`、`367 HeadTrackingOn`、`96 IdleStop`、`543 AnimObjectUnequip`、`371 InterruptCast`、`332 bashExit`、`19 blockStop`、`665 tailCombatIdle`。**这基本就是 enter `MT_Behavior_State(0)` 与 `Weap_Equip_State(10)` 的 ENTER 事件全集**（state 0 的 `1098/306/8098/543` 与 state 10 的 `371/306/332/19/8098` 全在列表里），加上 `SBF_DefaultStart`。它们不是"散落的无关事件"，而是**初始化/进入状态时排队的一批生命周期事件**。
3. **这 16 个里没有一个能触发 `10 → 0`。** 逐个核对 HKX：`332 bashExit` 与 `19 blockStop` 确实有通向 `state 0` 的边，但都不属于九状态 `Default_State`——`19` 那两条属于 `Magic_Behavior_State/b/Magic_Block_State`，`332` 那条属于另一台机器。九状态机通向 `0` 的唯一边是 `WILDCARD … toState=0 eventId=1066(ReanimateExit)`，队列里没有 `1066`。

**因此清队列不是回退的原因。** 队列头改变与状态回退发生在同一区间，但因果方向不成立：队列被清是 `63602` 内部流程的正常收尾（`0xBB63BD` 在 `63587(dt=0)` 返回后把 `+0x243` 复位、`0xBB63C8` 调 `63584` 重置输出计数），而 `10 → 0` 另有来源。

### 新的主嫌疑：投影把同一个壳传给了 `63602` 的两个参数

上一轮记在文档里的调用形态是 `63602(空临时壳, 目标图)`——先把 `RCX/RDX` 记下来：

```
63602 prologue:  mov [rsp+8], rcx   ; 参数 1（壳）
                 mov rsi, rdx       ; 参数 2（目标图）
                 mov r13, rcx       ; 参数 1 留在 r13
  0xBB4CBC:      mov byte [r13+0x243], 1     ; 标志置在被当作"壳"的那个对象上
  0xBB62AE:      cmp qword [r13+0x208], 0    ; 壳的 behaviorGraph 是否已加载
  0xBB6371:      mov rax, [r13+0x208]        ; 取目标图
  0xBB6378:      mov byte [rax+0x12e], 1     ; 置 updateActiveNodes
  0xBB63B8:      call 63587                  ; 零时间更新
  0xBB63BD:      mov byte [r13+0x243], 0     ; 复位标志
  0xBB63C8:      call 63584                  ; 重置输出
```

投影的调用是 `pipeline(&scratch->shell(), &scratch->shell())`——**两个参数是同一个对象**。而已签收的独立图配方是 `s_pipeline(shell, &target)`——**壳与目标图分开**（`shell` 是临时构造的空壳，`target` 是真正驱动的图）。

两者在 `0xBB4CBC` 的语义就分叉了：引擎把 `+0x243` 置在**壳**上，清队列分支读的也是同一个壳；投影把壳和目标图合并后，`+0x243` 与 `+0x12e` 落在同一个对象上，`63587(dt=0)` 在这个对象上跑的零时间更新会按"真实壳"的路径走完整个收尾（含 `63697`、`63584`、以及状态机的复位），而不是按"空壳跳过"的分支。

**下一轮要做的事**：把投影的 `63602` 调用改成已签收的两参形态——临时构造一个空壳，`pipeline(&shell, graph)`，用完销毁——然后看 `10` 是否还回退。这是独立图配方里已经验证过的调用形态，改造成本低、风险小，而且能直接证伪或证实这条假设。

### v202：`63602` 调用形态 A/B（2026-12-09 已实现并部署，待上机）

v201 排除了队列，剩下的结构性差异只有一处：投影把**同一个对象**当作 `63602` 的两个参数。

| 反汇编（AE 1.6.1170） | 语义 |
| --- | --- |
| `0xBB4C50 mov [rsp+8], rcx` / `0xBB4C86 mov r13, rcx` | 参数 1 = **壳** |
| `0xBB4C83 mov rsi, rdx` | 参数 2 = **目标图** |
| `0xBB4CBC mov byte [r13+0x243], 1` | 零时间标志写在**壳**上 |
| `0xBB62AE cmp qword [r13+0x208], 0` | 检查**壳**的图是否已加载 |
| `0xBB6371 mov rax, [r13+0x208]` / `0xBB6378 mov byte [rax+0x12e], 1` | 目标图取自壳 |
| `0xBB63B8 call 63587`（dt=0） | 内部零时间更新 |
| `0xBB63BD mov byte [r13+0x243], 0` / `0xBB63C8 call 63584` | 复位标志、重置输出计数 |

已签收的独立图配方是 `pipeline(shell, graph)`——**空壳与目标图分开**；投影自 v158 起是 `pipeline(&shell, &shell)`。合并后 `+0x243`（壳字段）与 `+0x12e`（图字段）落在同一对象上，本该为"空壳"跳过的分支会用真实图跑完整个尾段。

新增 INI 键：

```ini
[Experiment]
PanelClipProjectionShell=shared    ; shared（默认，现状）| separate（独立图配方）
```

`shared` 保持 `pipeline(&shell, &shell)`；`separate` 走 `63555` 构造空壳 → `pipeline(&empty_shell, &shell)` → `63556` 销毁。

判读：`phase=dispatch` 与 `phase=substep-summary` 都打印 `pipeline-shell=`。两组只差这一个键，`substep` 与 `substep-summary` 的行格式不变，可直接对比：

| `pipeline-shell=` 下的 `substep-summary` | 结论 |
| --- | --- |
| `path=held` / `states='10>10>10>10'` | **假设成立**：合并参数导致尾段复位，两参形态修好了它。接着看 `captured` 是否变 1 |
| 仍 `path=same-instance-wrote`、`states='10>0>0>0'` | 调用形态无关，回退另有来源；下一步查 `63587(dt=0)` 内部的状态写入点 |
| 报 `phase=equip reason=...` 之类的新失败 | 空壳路径在本环境不成立，记录具体原因再定 |

### v202 run1 结果（2026-12-09）：两参形态消除了回退，`path=held`

| 日志 | 字节 | SHA-256 |
| --- | ---: | --- |
| [CharacterPanel-v202-separate-run1.log](CharacterPanel-v202-separate-run1.log) | 43,436 | `36E0ED32013680CDEBE8EB966B12D15C41919B1494FCA2A7158A35530AD15E40` |

`request=2`，`pipeline-shell=separate`，`dispatch right-equipped=4`，零 `[E]`。

```
idx=1 before-pipeline      instance=0x22097bb28c0 state=10 nodes=111 queue=36061a63… count=16
idx=2 after-pipeline       instance=0x22097bb28c0 state=10 nodes=111 queue=36061a63… count=16  ← 关键：63602 返回后仍是 10
idx=3 after-engine-update  instance=0x22097bb28c0 state=10 nodes=112 queue=30772ebe… count=0   changed=1
idx=4 after-sample         instance=0x22097bb28c0 state=10 nodes=112 queue=30772ebe… count=0
substep-summary path=held queue-changed=1 pipeline-shell=separate states='10>10>10>10' instances='1==='
```

**与 v201（`shared`）逐点对照：**

| 边界 | v201 `shared` | v202 `separate` |
| --- | --- | --- |
| `after-pipeline` | `state=0`、`nodes=97` | **`state=10`、`nodes=111`** |
| 队列（`after-pipeline`） | 已清空（`count=0`，容量 16→32） | **未清（`count=16`，保持容量 16）** |
| `after-engine-update` | `state=0`、`nodes=97` | `state=10`、`nodes=112` |
| `sm-summary` | `trail='0->10->0' outcome=rolled-back` | **`trail='0->10' outcome=held`** |
| 后续步 | 一直 `state=0`、`nodes=97` | 全程 `state=10`，`nodes` 112/114/112 |
| `bIsInMT`（`drive-done`） | `1`（未变） | **`0`**（与世界侧 G6 时序一致） |

**结论：`63602` 的两参形态是回退的直接原因。** 把同一个已加载壳传给两个参数时，`+0x243`（壳字段）与 `+0x12e`（图字段）落在同一对象上，`63602` 的尾段在 `63587(dt=0)` 返回后把 `0xBB63BD` 复位标志、`0xBB63C8` 调 `63584`，同时清空事件队列、拆解活动集（`111 → 97`），并把状态机推回 `0`。改用空壳 + 目标图分离后，尾段只作用在空壳上，真实图的状态与活动集都保住了。

**新增旁证**：`bIsInMT` 从 `1` 变为 `0`，与世界侧 G6 记录的"`currentDefaultState` 进入 `10` 后约 0.2 s 清 `bIsInMT`"一致。此前 `shared` 形态下该词全程为 `1`——这说明两参形态不只是避免了破坏，还恢复了域同步的正常行为。

**仍未闭合的部分**：`capture-calls=1 single-play=0`、`captured=0`、`prefilter-modes='1'` 与 `shared` 完全相同，`phase=equip` 仍回退。状态机停在 `10` 但采集不到 `kModeSinglePlay` 的 `Mac_Equip`——这就是 [取名路径的处理依据](#取名路径的处理依据) 一节里的模式问题，现在已经与回退彻底分离，是两个独立缺陷。

### v204 run1 结果（2026-12-09）：投影闭环，`captured=1` + `preferred-base`

| 日志 | 字节 | SHA-256 |
| --- | ---: | --- |
| [CharacterPanel-v204-mode-gate-run1.log](CharacterPanel-v204-mode-gate-run1.log) | 44,739 | `8B9DD5CD755BF8789A19AC42D61FCA789AE30FB4C1706004D5B1E54CA31545E9` |

`request=2`，三个键均为修好的形态（`separate` / `looping`），零 `[E]`，源图 `outcome=stable`。

```
substep-summary  path=held  states='10>10>10>10'  instances='1==='  queue-changed=1
sm-summary       trail='0->10'  outcome=held  captured=1  capture-calls=1  single-play=1
                 mode-gate=looping  captured-names='Animations\Mac_Equip.hkx'  prefilter-modes='1'
phase=equip      outcome=preferred-base  reason=original-project  base='Animations\Mac_Equip.hkx'
```

**投影线四个环节全部走通：**

| 环节 | 读数 |
| --- | --- |
| 状态机 | `trail='0->10' outcome=held`，全程 `state=10`（v202 修好） |
| 采集 | `captured=1 single-play=1`（v204 修好；此前恒为 0） |
| 取名 | `base='Animations\Mac_Equip.hkx'`，`reason=original-project` |
| 产品侧 | `ANIMATION PANEL … accepted action=2 original='Animations\mac_equip.hkx' → Smooth Moveset - Mace\Mace Equip Base\Mac_equip.hkx` `status=replacement` |

投影返回的原项目 base 与面板最终接受的 OAR 替换**同一路径族**，后续 idle 交接也正常（`Mace Non-Combat idle Start` → `idle Loop`）。`prefilter-modes='1'` 保留，但已不再阻断——这正是 v204 放宽的那一项。

### v204：采集门放宽（2026-12-09 实现并验证）

[clip-mode-origin.md](clip-mode-origin.md) 证明站立选择器里的装备片段本来就被标成 `MODE_LOOPING`，所以采集门的 `kModeSinglePlay` 判据筛错了属性。v204 把它改为：

```ini
[Experiment]
PanelClipProjectionModeGate=looping    ; looping（默认，接受 single-play 与 looping）| single-play（旧的严格门）
```

`kModeUserControlled(2)` 与 `kModePingPong(3)` 仍然拒绝；站立父链校验与唯一候选校验不变——它们才是真正区分"正确片段"的判据。

判读（`path=held` + `mode-gate=looping` 是前提，二者都在日志里）：

| `sm-summary` | 结论 |
| --- | --- |
| `captured=1`，`phase=equip outcome=preferred-base base='Animations\Mac_Equip.hkx'` | **v204 run1 的形状。** 选片链、状态机、采集、取名全部走通；产品侧替换为 `Smooth Moveset - Mace\Mace Equip Base\Mac_equip.hkx` |
| `captured=1` 但 `base` 报 `ambiguous-base` | 候选不唯一（父链上还有别的装备 clip），需要收窄站立父链判据 |
| `captured=1` 但 `phase=equip reason=base-unavailable` | 取名成功但原项目没有该 base 片段，核对 `base_animation` 查询 |
| 仍 `capture-calls=1 single-play=0` | 门没生效或 `Mac_Equip` 没到回调，核对 `mode-gate=` 与该行 `prefilter-modes` |

### v204 三武器验证（2026-12-10）：右手单手 1–4 全部闭环

| 日志 | 字节 | SHA-256 |
| --- | ---: | --- |
| [CharacterPanel-v204-three-weapons-run1.log](CharacterPanel-v204-three-weapons-run1.log) | 142,099 | `30181262E405E59205CDE54C3C775F5B085401EA5FC71E6BA3F58397C7AC3CE8` |

同一次会话跑剑/匕首/斧/斧/匕首五轮（`request=3/5/7/9/11`），全部 `preferred-base`：

| 请求 | 武器 | type | `trail` | `captured` | 投影 `base` | 产品侧 |
| --- | --- | --- | --- | --- | --- | --- |
| 3 | 剑 | 1 | `0->10->1` | 6 | `1HM_Equip.hkx` | `Smooth Moveset - 1hm\1hm Equip Base\1hm_equip.hkx` |
| 5 | 匕首 | 2 | `0->10` | 1 | `Dag_Equip.hkx` | `Smooth Moveset - Dagger\Dagger Equip Base\dag_equip.hkx` |
| 7 | 斧 | 3 | `0->10` | 1 | `Axe_Equip.hkx` | `Smooth Moveset - Axe\Axe Equip Base\Axe_equip.hkx` |
| 9 | 斧 | 3 | `0->10` | 1 | `Axe_Equip.hkx` | 同上 |
| 11 | 匕首 | 2 | `0->10` | 1 | `Dag_Equip.hkx` | 同上 |

**剑是唯一走到 `10 → 1` 的一轮**（`Weap_Readied_State`，装备完成后的正常落位，`previous=10` 正确）。它 `captured=6`，除 `1HM_Equip` 外还采到 `MLh_Idle` / `1HM_Idle` / `SCAR_1hmReadyDummy`——因为剑的槽 `msg[1]` 是行为子图 `Weap_EquipBehavior`，不是单一 clip 选择器。结构不同，结果同样正确。

**由此暴露一个小缺陷**：`substep-summary` 的 `path` 把「进入后离开」一律记为 `same-instance-wrote`，无法区分离开到 `1`（正常完成）与离开到 `0`（回退）。前几轮的失败都是离开到 `0`，剑这轮是离开到 `1`。判据需要按目标状态区分。

### 已排除与仍开放的汇总

| 候选 | 状态 |
| --- | --- |
| 输入词（`iRightHandEquipped` 4/4 vs 4/0） | **排除**（v199 4/0 组） |
| 实例替换 | **排除**（v200/v201，指针全程不变） |
| 选择器选错叶 | **排除**（`Weap_Equip_MSG 4→4`、`MacEquipMSG 0→0`，与世界一致） |
| 队列清理丢掉 `WeapEquip` | **排除**（v201：队列里根本没有 id 2，且无一条 `10→0` 边可被这批事件触发） |
| `63602` 的两参调用形态 | **确认是回退原因**（v202 `separate`：`path=held`、`trail='0->10'`、`bIsInMT 1→0`） |
| 播放模式门（`kModeLooping` vs `kModeSinglePlay`） | **已修复**（v204：`captured=1`、`preferred-base`、产品侧替换一致） |

### v201：清队列前的内容（2026-12-09 已实现并部署，待上机）

v200 把机制锁在 `63602` 内的清队列分支上，v201 直接在 `phase=substep` 行里打印那个环的内容，不再需要新钩子或调试器——因为 `before-pipeline` 采到的就是清除前一刻的队列。

布局取自 AE 1.6.1170 反汇编（未加密镜像，RVA）：

```
63583 0xBB04AE  cmp  byte ptr [rcx+0x243], 0    ; 63602 在 0xBB4CBC 置的 shell 标志
63583 0xBB04B7  mov  qword ptr [rbx+0x0C], 0    ; 游标 := 0
63583 0xBB04BB  mov  dword ptr [rbx+0x14], 0    ; 计数 := 0
58344 0xAB3150  movsxd rdx, [rbx+0x0C]          ; 排干: 游标
58344 0xAB3154  mov  rax, [rbx]                 ;       数组基址
58344 0xAB315B  movups xmm0, [rax+rcx*8]        ;       元素 0x18 字节, index*3*8
58344 0xAB3168  cmp  eax, [rbx+8]               ;       容量, 环绕
58344 0xAB3174  dec  dword ptr [rbx+0x14]       ;       计数--
58344 0xAB3189  mov  eax, [rsp+0x20]            ;       元素 +0x00 = 事件 ID
```

即：数组基址 `+0x00`、容量 `+0x08`、游标 `+0x0C`、计数 `+0x14`，元素 stride `0x18`（`hkbEvent`：`{u32 id, u32 pad, hkRefPtr payload, hkbNode* sender}`），事件 ID 在元素 `+0x00`。

新增字段（追加在 `phase=substep` 行末尾）：

| 字段 | 含义 |
| --- | --- |
| `queue-count` / `queue-cursor` / `queue-capacity` | 环头三读数 |
| `queue-ids='2,49'` | 按游标顺序的实际事件 ID 列表 |
| `queue-truncated` | 环内条目超过 16 条保留上限 |
| `queue-implausible` | 头部不自洽（游标越界/计数超容量），此时不读元素 |
| `holds-weap-equip` | 列表里是否含事件 ID `2`（`WeapEquip`） |

读取有界（≤16 条）且先校验头部；不自洽时只报 `queue-implausible=1` 而不解引用。

判读：`before-pipeline` 的 `holds-weap-equip=1` 即证明投影的 `dispatch` 把事件排进队列、而 `63602` 的零时间更新在同一个调用里把它清掉——这是"状态先到 `10` 再被复位"的完整因果。若为 `0`，则队列里是别的事件，需按 `queue-ids` 的实际值回头查是谁推进去的。

### 取名路径的处理依据

`hkbClipGenerator::Clone` 在 `0xACE3EE` 进入复制构造，`0xACD537` 执行 `memcpy(dst+0x58, src+0x58, 0x1C)`，保留其中的 `mode(+0x72)`。投影钩子在当次原生 `Activate` 前读到 `mode=1`。

**那个 `mode=1` 已离线定案是作者资产设定**，见 [clip-mode-origin.md](clip-mode-origin.md)：直接读实际加载的 `Pandora_Output/0_Master.hkx`，站立选择器 `WeapRightReplaceDefault_ForceEquipState/msg` 的 13 个子项里 `Mac_Equip.hkx` 就是 `MODE_LOOPING`，与匕首/斧/2HC/弓同族，只有弩是 `MODE_SINGLE_PLAY`；同一资产在移动路径的另一父链下是 `MODE_SINGLE_PLAY`——所以模式是每个 `hkbClipGenerator` 节点各自声明的。

因此**采集门的 `kModeSinglePlay` 判据与作者资产冲突**，应在下一轮放宽为"`single-play` 或 `looping`"，保留站立父链与唯一候选判据。不要反过来去改资产里的 mode：它由 Pandora 生成、属于用户的模组，且站立/移动两条路径本来就该不同。 [投影 Activate 钩子](../../../src/animation/oar/clip_activate.cpp#L267) · [世界采集字段](../../../src/animation/behavior_graph/world_equip_probe.cpp#L380)

## 边界

- 复制 `config/CharacterPanel.ini` 到安装位时保留其余键；A/B 键只在 `PanelClipProjection=true` 时生效。
- `observed` 沿用预先读取的装备值。观察值为 `4` 时两组实际派发相同，保留 `dispatch right-equipped=0` 的 `observed` 轮次才能与 `4/4` 比较。
- 采样只读。`phase=sm`、`phase=selector` 与 `phase=substep` 不写游戏内存，只读取状态机、选择器与队列头/环内事件 ID。
- 一次会话只装一个 DLL。当前安装位为 v204（`v204-mode-gate-20261209-041348ba7a`），三个实验键的默认都已收敛到修好的形态：`PanelClipProjectionShell=separate`、`PanelClipProjectionModeGate=looping`。`shared` 与 `single-play` 仅用于复现旧缺陷。
- v200 的 `phase=substep` 只在 `step=1` 打印，每次请求 4 行 + 1 行 `substep-summary`，不会因多次请求撑大日志。队列读取是同一批采样的附带字段，不增加行数。
