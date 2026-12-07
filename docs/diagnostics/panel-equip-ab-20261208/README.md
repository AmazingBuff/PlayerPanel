# 站立装备投影 A/B：`iRightHandEquipped` 的 4/0 与 4/4

2026-12-08。实现 [2026-12-07 实机对照](../panel-equip-projection-20261206/README.md#retest)要求的 `4/0` 与 `4/4` 两组。上一轮文档只有结论，产生它的探针代码留在 `oar-idle3`；本轮把该提交并入 `main`（`c084a3e`）后补齐了 A/B 开关和四个采样点。

**要回答的问题。** 世界在 `4/0` 下激活 `Mac_Equip`，投影预写 `4/4` 后回退。静态代入两组得到同一条 `Weap_Equip_MSG[4] → MacEquipMSG[0] → Mac_Equip`，所以差别若存在，只能出现在运行期。

## 结果（2026-12-08 run1，4/4 组）

两轮日志都在本目录：第一轮 `v198` 给出轨迹形状，第二轮 `v199` 补上了缺失的 mode 值。

| 轮次 | 日志 | 字节 | SHA-256 |
| --- | --- | ---: | --- |
| v198 | [CharacterPanel-v198-group44-run1.log](CharacterPanel-v198-group44-run1.log) | 182,205 | `4266A2B0…C6CEEC` |
| v199 | [CharacterPanel-v199-group44-run1.log](CharacterPanel-v199-group44-run1.log) | 182,302 | `B5374615318EC51B4D8C52C11FCAE303FB1EF17503558198CF9696D6EBA58AAD` |

两轮均为 `request=2`、`group=weapon-type`、`right-type=4`、`right-equipped` 预写前 `0`。读数一致：

| 采样点 | 读数 |
| --- | --- |
| `setup-ready` | `state=0`、`state-index=0`、`sync-index=113`、`sync-word=0`、`right-type=4`、`right-equipped=0`、`IsNPC=0`、`IsPlayer=1`、`can-reach-equip=0` |
| `dispatch` | `right-equipped=4`（预写生效） |
| `after-dispatch` | `state=10`、`state-index=2`、`sync-word=10`、`equip-state=1`；`Weap_Equip_MSG requested=4 effective=4`（13 生成器）、`MacEquipMSG requested=0 effective=0`（12） |
| `after-update-1` | `state=0`、`sync-word=0`，活动节点 `111 → 97`，两个 selector 均离开活动集 |
| `drive-done` | `capture-calls=1 single-play=0`、`captured=0` |
| `sm-summary` | `entered=1 exited=1 trail='0->10->0' outcome=rolled-back`、`captured-names='Animations\Mac_Equip.hkx'`、**`prefilter-modes='1'`** |
| 清理后 | `source-control outcome=stable`、106 活动节点、`word-hash=28c7328f…` 前后一致、仅 `cloneState` 变动 |

**四条定论**

1. **两级 selector 解析结果与世界完全一致**：`Weap_Equip_MSG` 生效索引 `4`、`MacEquipMSG` 生效索引 `0`。选片链没有问题，可以排除。
2. **外层九状态机确实进入了 `Weap_Equip_State(10)`**：`state=10`、`sync-word=10`，`0xADF129` / `syncVariableIndex` 路径走通。
3. **回退发生在此后的第一次 `Update`**：`trail='0->10->0'`，活动节点 `111 → 97`。
4. **回退的直接原因是播放模式**：`Mac_Equip.hkx` 到达 `capture_clip` 时 `PlaybackMode=1`（`kModeLooping`），而采集只接受 `kModeSinglePlay(0)`，因此在门处被丢弃，`captured=0`。

第 4 条是本轮的落点。世界侧同一 clip 在拔刀时以 `kModeSinglePlay` 激活，投影私有图把它按 `kModeLooping` 生成——差异在生成参数，不在选择。

**4/0 组不需要跑。** `setup-ready` 已读到 `right-equipped=0`，即预写前就处于 4/0 起点，A/B 词不是本次回归的自变量。两轮读数完全一致也印证了这一点。

**产品侧未受影响**：投影回退后旧 selector 照常兜底，`ANIMATION PANEL request=2 accepted original='Animations\mac_equip.hkx' → Smooth Moveset - Mace\Mac_equip.hkx`，用户看到的是正确的钉锤动作。

## run1 修正

首版 `phase=sm-summary` 对该请求报了 `outcome=held`，与 `after-update-1` 的 `state=0` 矛盾。原因是退出状态复用了 `last`，而 `last` 只在首次进入前写入，回滚没有覆盖它。`9acb252` 将退出作为独立标志，并新增 `trail`（按访问顺序的去重状态序列）与 `prefilter-modes`（前四个到达回调的 clip 的 `PlaybackMode`，与 `captured-names` 同序）。该请求按新判据应为 `rolled-back`。

## 本轮新增

| 项 | 位置 | 作用 |
| --- | --- | --- |
| `PanelClipProjectionEquipped` 开关 | `config/CharacterPanel.ini`、`src/animation/settings.cpp` | `weapon-type`（默认，4/4）或 `observed`（4/0）。非法值告警并保持默认。 |
| 策略头 | `src/animation/behavior_graph/panel_clip_projection_ab_policy.h` | 模式解析、写入值、状态机与选择器采样的纯函数。 |
| `phase=sm` 采样 | `panel_clip_projection.cpp` | `Default_Behavior` 的 `currentStateID(+0x80)`、`startStateID`、`previousStateID`、`currentStateIndexAndEntered(+0x102)` 拆出的索引与 entered 位、`syncVariableIndex(+0x7C)` 及解析槽值、`isActive`、状态数。 |
| `phase=selector` 采样 | 同上 | `Weap_Equip_MSG` 与 `MacEquipMSG` 的 `+0x58` 请求索引、`+0x59` 生效索引、生成器数、是否变化。 |
| `phase=sm-summary` | 同上 | `entered`/`last`/`exited`/`trail`/`outcome`/`captured-names`/`prefilter-modes`。 |
| 预过滤记录 | `capture_clip` | 在 `kModeSinglePlay` 检查**之前**记录最多四个 clip 的名字与 mode。 |

## 构建

| 轮次 | 身份 | 说明 |
| --- | --- | --- |
| v198 | `v198-equiv-ab-20261208-7f136f824e` | run1 所用版本。 |
| v199 | `v199-sm-mode-20261208-9acb2525b7` | 修正 `sm-summary` 回退判定，新增 `trail` 与 `prefilter-modes`。**当前安装位**。 |

两轮均为干净树、无 `+dirty`。VS 2026 自带 CMake 4.3.1-msvc1，工具集 14.52.37025，configure + build exit 0，无新增告警。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| v198 CharacterPanel.dll | 2,277,888 | `A0127DF91D28AE5E5E80DAD422C4F9DD88CDC46DE2E965D129B49A152552A145` |
| v198 CharacterPanel.pdb | 37,646,336 | `EC05FE66A3C62FEFEA31D7F4B01838056CF4D9E030B0645A8D1AE8CB99BC2F0A` |
| v199 CharacterPanel.dll | 2,278,400 | `7FDBCC655418C3085EF08CD5F793CED74DCB3753FFE42197AFF72D4E861E3C19` |
| v199 CharacterPanel.pdb | 37,662,720 | `D2674D41CBB761AACF885D428581E5C56ECF330BB5A5CAC09609755B399C46BD` |

归档在 `dist/v198-equiv-ab-20261208/`（含 group40/group44 两份 INI，仅 A/B 一行不同）与 `dist/v199-sm-mode-20261208/`。v196 三件套备份在 `dist/deploy-backup-20261208-v196/`，v198 在 `dist/deploy-backup-20261208-v198/`。

离线测试：`panel_clip_projection_ab_policy_test` 12 例、`panel_clip_projection_test` 2 例、`child_sync_probe_policy_test` 24 例、`world_equip_probe_policy_test` 14 例，全部通过。

```powershell
# x64 VS developer shell, MSVC 14.52.37025
cl /nologo /std:c++latest /EHsc /W4 /WX /utf-8 /I src tests/panel_clip_projection_ab_policy_test.cpp `
   /Fobuild/Release/ab.obj /Febuild/Release/ab.exe
./build/Release/ab.exe
```


## 上机步骤

同一存档、同一把右手钉锤 `000139B8`、空左手、相同 OAR 与动画项目。一个游戏进程只跑一组；换组必须重启游戏，因为 A/B 键在启动时读取。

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
| `phase=setup-ready` | `group=`、`right-type=`、`right-equipped=` | `group` 必须与 INI 一致。`right-equipped` 是**预写前**的源图值：`4/0` 组应读到 `0`，`4/4` 组读到 `4`。若 `4/0` 组这里已是 `4`，说明源不在收鞘态，该轮不是干净的一组。 |
| `phase=sm tag=setup-ready` | `state=`、`can-reach-equip=` | 起始态。`can-reach-equip=0` 且 `state=0` 表示停在 `MT_Behavior_State`；按静态表这里无法到达 `Weap_Equip_State(10)`，事件只会推动内层状态。 |
| `phase=sm tag=after-dispatch` | `state=`、`entered=`、`sync-index=`、`sync-word=` | 事件是否把外层状态机推进到 `10`。`sync-word` 与 `currentDefaultState` 应互相印证。 |
| `phase=sm tag=after-update-1` | 同上 | **本轮关键。** v191 在这里看到装备引用脱离活动集。`state` 从 `10` 变回 `0` 即为 `rolled-back`。 |
| `phase=selector` | `name='Weap_Equip_MSG' requested=4 effective=4`、`name='MacEquipMSG' requested=4 effective=0` | 世界侧两级生效索引是 `4 → 0`。若 `4/0` 组得到这对而 `4/4` 组不是，差异就落在选择器层。 |
| `phase=drive-done` 与 `phase=sm-summary` | `outcome=`、`captured=`、`captured-names='…'` | `outcome=held` 且 `captured=0` 说明状态机停在装备态但没选出片段，问题在采集验收；`rolled-back` 说明状态机自己退出了。 |
| `phase=equip` | `outcome=preferred-base base='…'` 或 `reason=no-standing-equip-activation` | 产品结果。`base` 应是原项目的站立 `Mac_Equip`。 |

## 结果判读

| 观察 | 结论 |
| --- | --- |
| `outcome=rolled-back`，`trail='0->10->0'` | **run1 的形状。** 外层进入装备态后被首步更新退出。回退点在此 `Update`，不在 dispatch。 |
| `entered=0`，`state=0` 全程 | 事件路径推不动外层九状态机。与「不经 58377」一致，应转向复刻变量序列。 |
| `captured-names` 含 `Mac_Equip`、`captured=0` | **run1 的形状。** 片段已到采集入口，被 `kModeSinglePlay` 挡下。看 `prefilter-modes` 的实际值。 |
| `captured-names` 不含 `Mac_Equip` | 片段未到达回调，需回到 selector 与父链继续定位。 |
| 遍历结束后 `captured=1` 但 `base` 为空 | 采集通过但候选验收拒绝，检查 `ambiguous-base` 与源图快照。 |

`trail` 用 `->` 连接去重后的状态访问序列；`prefilter-modes` 与 `captured-names` 同序，两者都多项时用 `;` 分隔。若 `prefilter-modes` 显示 `Mac_Equip` 的 mode 不是 `0`（run1 为 `1`，即 `kModeLooping`），回退原因即确定；若恒为 `0` 却仍未捕获，则需核对 `collect_standing_clips` 的父链与站立分支判定。

## 下一步

回退点已定位到播放模式。投影私有图生成 `Mac_Equip` 时用的是 `kModeLooping(1)`，而采集只收 `kModeSinglePlay(0)`。世界侧同一 clip 在拔刀时是 single-play。

候选方案（未实施，需先确认）：
1. **放宽采集判据**：接受 `kModeLooping` 的装备族 clip。风险是循环剪辑的时长与交接口可能与 single-play 不同，需要核对 clip 时钟与源侧一致。
2. **修正生成参数**：让私有图按 `kModeSinglePlay` 生成装备 clip。需要找到生成参数的来源——它在 `hkbClipGenerator` 构造或 `Update` 时由状态机或 clip 数据给出，改动面比放宽采集大。
3. **读节点模板**：`nodeTemplate` 上的原始 `mode` 可能是 `0`，私有副本在克隆时被改写。先比对模板与克隆的 mode 即可判断是「哪个环节改的」，这一步最便宜，建议先做。

同时仍然成立：`sm-summary` 里 `outcome=rolled-back` 说明外层状态机也退了。模式放宽即使让采集通过，`Update` 之后状态机已回 `0`，所以顺序上应先解决「为什么首步更新退出装备态」，再谈 clip 模式。两条线索可能同一个根因——循环模式导致状态机判定该状态已结束并退出。

## 边界

- 复制 `config/CharacterPanel.ini` 到安装位时保留其余键；A/B 键只在 `PanelClipProjection=true` 时生效。
- `observed` 组读的是**源图当前值**，不是常量 0。源未收鞘时该组读到的也是 `4`，两组将不可区分；`setup-ready` 的 `group` 与 `right-equipped` 两字段用于排除这种轮次。两轮 run1 的 `right-equipped=0` 表明它们已处于 4/0 起点，因此 A/B 词不是本次回归的自变量。
- 采样只读。`phase=sm` 与 `phase=selector` 不写游戏内存，只读取状态机与选择器字段。
- 一次会话只装一个 DLL。当前安装位为 v199（`v199-sm-mode-20261208-9acb2525b7`）。
