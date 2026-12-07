# 站立装备投影 A/B：`iRightHandEquipped` 的 4/0 与 4/4

2026-12-08。实现 [2026-12-07 实机对照](../panel-equip-projection-20261206/README.md#retest)要求的 `4/0` 与 `4/4` 两组。上一轮文档只有结论，产生它的探针代码留在 `oar-idle3`；本轮把该提交并入 `main`（`c084a3e`）后补齐了 A/B 开关和四个采样点。

**要回答的问题。** 世界在 `4/0` 下激活 `Mac_Equip`，投影预写 `4/4` 后回退。静态代入两组得到同一条 `Weap_Equip_MSG[4] → MacEquipMSG[0] → Mac_Equip`，所以差别若存在，只能出现在运行期。

## 本轮新增

| 项 | 位置 | 作用 |
| --- | --- | --- |
| `PanelClipProjectionEquipped` 开关 | `config/CharacterPanel.ini`、`src/animation/settings.cpp` | `weapon-type`（默认，4/4）或 `observed`（4/0）。非法值告警并保持默认。 |
| 策略头 | `src/animation/behavior_graph/panel_clip_projection_ab_policy.h` | 模式解析、写入值、状态机与选择器采样的纯函数，12 例离线测试覆盖。 |
| `phase=sm` 采样 | `panel_clip_projection.cpp` | `Default_Behavior` 实例的 `currentStateID(+0x80)`、`startStateID`、`previousStateID`、`currentStateIndexAndEntered(+0x102)` 拆出的索引与 entered 位、`syncVariableIndex(+0x7C)` 及其解析槽值、`isActive`、状态数。 |
| `phase=selector` 采样 | 同上 | `Weap_Equip_MSG` 与 `MacEquipMSG` 的 `+0x58` 请求索引、`+0x59` 生效索引、生成器数、是否变化。 |
| `phase=sm-summary` 汇总 | 同上 | 整次请求的 `entered` 次数、末态、判定（`held`/`rolled-back`/`never-entered`/`absent`）、预过滤 clip 名。 |
| 预过滤 clip 名 | `capture_clip` | 在 `kModeSinglePlay` 检查**之前**记录最多四个名字。此前只有 `capture-calls=1 single-play=0` 两个计数。 |

采样点：`setup-ready`、`after-dispatch`、`after-update-1`、`after-update`、`drive-done`。

## 构建

身份 `CharacterPanel-scenegraph-equiv-ab-20261208-c084a3e2ee+dirty-cl94faaed0c6-20261207T171532Z`（`+dirty` 来自本轮尚未提交的源码改动）。VS 2026 自带 CMake 4.3.1-msvc1，工具集 14.52.37025，configure + build exit 0，无新增告警。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,277,888 | `65EF12555B1945BC1CF838B36F62404DCE4B295EEFAAB030FFB9037E046DA144` |
| CharacterPanel.pdb | 37,646,336 | `89A8C8BB48CF7816E726A339B985B863303990EE25352F16A656DED57DB57D39` |
| CharacterPanel-group40.ini | 17,052 | `D4AB94B568C0C6520EC1176589138158…` |
| CharacterPanel-group44.ini | 17,055 | `BB40A9100E66207B5A567AA057AF9D37…` |

归档在 `dist/v198-equiv-ab-20261208/`。两份 INI 除 `PanelClipProjectionEquipped` 一行外逐字节相同（已去掉 CR 后 diff 核对），并已按测试档打开 `PanelClipProjection=true` 与 `DetailedAnimationTrace=true`。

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

| 两组观察 | 结论 |
| --- | --- |
| 两组都 `outcome=never-entered`，`state=0` 全程 | 事件路径推不动外层九状态机。与世界侧「不经 58377」一致，应转向复刻变量序列而非在事件路径补条件。 |
| 两组都 `state=10` 于 `after-dispatch`，`after-update-1` 均为 `0` | 提前写入与回滚无关。回滚由首步更新的其它机制引起（状态机内部转移、活动集重建）。 |
| 仅 `4/4` 组 `rolled-back`，`4/0` 组 `held` 并捕获 | 提前写入是触发条件，与文档记录的 `4/4` 回退一致。 |
| 两组都 `held` 但 `captured=0`，`captured-names` 出现 `Mac_Equip` | 片段已到采集入口，回退点在播放模式或父链验收。`captured-names` 给出确切文件名与数量。 |
| 两组都 `held` 且 `captured=1`，`base` 为空 | 采集通过但候选验收拒绝，检查 `ambiguous-base` 与源图快照。 |

## 边界

- 复制 `config/CharacterPanel.ini` 到安装位时保留其余键；A/B 键只在 `PanelClipProjection=true` 时生效。
- `observed` 组读的是**源图当前值**，不是常量 0。源未收鞘时该组读到的也是 `4`，两组将不可区分；`setup-ready` 的 `group` 与 `right-equipped` 两字段用于排除这种轮次。
- 采样只读。`phase=sm` 与 `phase=selector` 不写游戏内存，只读取状态机与选择器字段。
- 一次会话只装一个 DLL。换组换 INI 时同时确认 DLL 身份戳仍是 `equiv-ab-20261208`。
