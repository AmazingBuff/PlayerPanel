# 站立装备投影与世界侧拔刀测试

2026-12-07。汇总 `oar-idle3` 的 v176–v197 测试记录，并与 `main` 上的 Skyrim AE 1.6.1170 反汇编对照。实测钉锤为 `000139B8`。`4/0` 依次表示 `iRightHandType=4`、`iRightHandEquipped=0`。 [来源提交](https://github.com/AmazingBuff/PlayerPanel/commit/025d06725f8e543cb92e29548be3a27a9794df67) · [v151–v175 归档](../panel-equip-projection-20261204/README.md)

**当前结论。** 正常拔刀时，世界图在 `4/0` 下激活了 `Mac_Equip`。面板投影仍返回 `no-standing-equip-activation`。v191 记录到派发后短暂的装备状态词，以及首步更新后装备引用脱离活动集。站立选片链在 `4/0` 和 `4/4` 下的静态推导相同，提前写入的运行期影响见[变量依赖](#right-hand-equipped-dependency)与[实机对照](#retest)。

<a id="world"></a>
## 世界侧轨迹

v196 在关闭面板、右手装备变化成立时开启 6000 ms 观察窗口。下列时刻相对于开窗。探针在 post-UI 帧中输出图变量、已记录的激活和 `ActorState::GetWeaponState()`，同一时间戳表示落在同一次采样，帧内调用顺序仍需用事件和写入点取证。 [v196 读数](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v197-world-timeline-20261206/README.md#L5) · [采样代码](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/src/animation/behavior_graph/world_equip_probe.cpp#L822)

| 时刻 | 世界图变量与武器状态 | `Activate` 采样 |
| --- | --- | --- |
| 0 ms | `4/0`，`IsEquipping=0`，`currentDefaultState=0`，`sheathed` | — |
| 714 ms | `IsEquipping=1`，`currentDefaultState=10`，`drawing` | `Mac_Equip` 两次，归属图 `0x22535002070`、`0x2253594B470`，同帧还有 `MT_Idle` |
| 1221 ms | `iRightHandEquipped=4`，`drawn` | — |
| 1619 ms | `currentDefaultState=1` | `1HM_Idle`、`SCAR_1hmReadyDummy` |
| 1835 ms | `IsEquipping=0` | — |
| 5628 ms | `currentDefaultState=12`，`sheathing` | `Mac_Unequip` 两次 |

`iRightHandEquipped` 到 `4` 比 `Mac_Equip` 晚 **507 ms**。v169 也记录过约 **484 ms** 的间隔，并将较晚的写入定位到 `RightHandWeaponDrawHandler`。`iRightHandType=4` 关面板时已经就位，提供装备态内右手分支的输入。 [v169 写入栈](../v169-writer-attribution-20261203/README.md) · [静态写入链](../v169-writer-attribution-20261203/write-path-static.md)

v191 的世界活动集直接读到 `Weap_Equip_MSG[4] → MacEquipMSG[0] → Mac_Equip`。v192–v195 在过滤漏项中仍见到 `Mac_Equip`。v195 同一个钉锤节点的 `hkbNodeInfo::behavior` 与激活上下文记录的图地址一致。v196 开窗时记录全部图身份，环内 `seen=39 recorded=39 recorded-dropped=0`。活动集与图归属可用于关联角色和片段，按根图身份预筛或从采样帧临时建集合均曾漏掉激活。 [选择器读数](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v192-clip-attribution-20261206/README.md#L5) · [归属地址对照](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v196-no-filter-20261206/README.md#L5)

<a id="native"></a>
## 反汇编与 HKX 对照

以下地址为 AE 1.6.1170 的 RVA。游戏镜像与地址库的身份、完整的原生路径见 [镜像说明](../../../asset/README.md)及[原生状态转移与选片归档](../panel-equip-projection-20261204/README.md#native)。

1. **转移入口。** `AE58377`（`0xAB58A0`）分发 `WeapEquip(2)`。九状态 `Default_State` 的 `MT_Behavior_State(0) → Weap_Equip_State(10)` 边为 `cond=null flags=0x100`，`0xADB482` 匹配事件 ID，`0xADB4EC/0xADB4F6` 跳过条件求值。边位于内层 14 状态机标题之前，属于九状态机内状态 `0` 的转移表。`IsNPC == 0` 属于另外的 `1 → 10` 边。早期 652 变量源图日志两次记录 `WeapEquip(2)`，随后采到 `0 → 10`。 [状态 0 的边](../g5-transition-probe-v5-20261119/hkx/0_master_default_state_subtree.txt#L16) · [目标状态与后续转移](../g5-transition-probe-v5-20261119/hkx/0_master_default_state_subtree.txt#L399) · [世界事件原始日志](../CharacterPanel-g6con-evidence-20261122.log#L74)
2. **状态变量与内部状态。** 转移路径经 `0xADCF81 → 0xADE750` 使用 `syncVariableIndex(+0x7C)` 解析根图词槽，`0xADE79D` 写同步值。`0xADF129` 写状态机内部 `currentStateID(+0x80)`，`0xADF137` 写包含索引和 entered 位的 `currentStateIndexAndEntered(+0x102)`。v191 的 `currentDefaultState=10` 是图变量读回，实际写入者及当前九状态机实例的同步索引仍待对照。 [原生转移归档](../panel-equip-projection-20261204/README.md#native)
3. **子图取值与站立分支。** BFR 引入 `WeapEquip.hkb` 的节点。`0xAE5080` 从 `ctx.character->behaviorGraph` 取根图值表，经当前 owner 和根图的 `variableIDMap` 将局部索引映为根词槽。`Weap_Equip_MSG` 的 `iRightHandType` 在子图为 `12`，在本次根图为 `35`。BFR 目标自身空值表的日志只反映该对象自身。站立装备路径还要经 `WeapEquipRoot` 的普通装备态和 `iSyncIdleLocomotion=0`、`iIsInSneak=0` 两级。 [根图绑定路径](../panel-equip-projection-20261204/README.md#native) · [站立子树](../g5-transition-probe-v5-20261119/hkx/weapequip_weap_equip_subtree.txt#L6)
4. **生效索引与激活。** `0xAE911E` 把生效索引写入 `+0x59` 的单字节，`0xAE9288` 读该字节枚举子节点。旧探针从 `+0x58` 读 `int32` 得到的 `1028` 含相邻字节。`updateActiveNodes` 的递归在 `0xAD6F3D` 同步绑定，再在 `0xAD6F4E` 调节点的 `Activate`。普通 clip 的 `Activate` 为 `0xACD750`，可从 `+0x48` 和 `+0x72` 取原名及播放模式。投影回调先按 `kModeSinglePlay` 过滤，再读原名。收集器随后校验活动父链和站立分支，控制器用取得的基础片段名查询 OAR。 [采集代码](../../../src/animation/behavior_graph/panel_clip_projection.cpp#L663) · [回退与 OAR 入口](../../../src/animation/controller.cpp#L1064)

<a id="right-hand-equipped-dependency"></a>
### `iRightHandEquipped` 提前写入的影响

`RightHandWeaponDrawHandler` 传入拔出标记，经 `AE38821` 取实际右手武器的图类型，通过 `FixedStrings+0x3A0` 指定 `iRightHandEquipped`，最后由 `0xBB683D` 写一个 `int32` 图变量。在本次根图中，`iRightHandType` 和 `iRightHandEquipped` 分别是槽 `35` 和 `179`，即变量值数组基址的 `+0x8C` 和 `+0x2CC`。这两个槽号对应归档项目，实机须按变量名确认。 [写入链](../v169-writer-attribution-20261203/write-path-static.md) · [v176 根图变量普查](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v176-var-role-classification-20261205/README.md#L35)

| 原生读写点 | 选片时的含义 |
| --- | --- |
| `0xB0490A` → `0xB04A02` → `0xB04A25` | 读 `Binding::variableIndex(+0x1C)`，结合 owner 和根图映射解析出 `R14D`，据此定位根图值数组中的单个 `int32` 槽。 |
| `0xB04D50` / `0xB04D53` → `0xB050BE` | 直接标量成员的实际偏移是 `memberOffset - 1`。日志的 `member-offset=0x59` 对应写入选择器的 `+0x58`，写入宽度为一个字节。 |
| `0xAE95A4` → `0xAE911E` / `0xAE914F` → `0xAE9288` / `0xAE9294` | 读 `+0x58` 的请求索引，按子节点数限幅，在 Activate 或 Update 时将生效索引写到 `+0x59`。活动子节点枚举以该字节索引生成器数组。 |

已核对的父链中，`RootBoneSwitch_MSG` 读 `iRightHandType`，`DualWieldShieldBoneRootMSG` 读 `iLeftHandType`。进入 `Weap_Equip_State(10)` 的 `WeapEquip(2)` 边为 `cond=null`。抵达站立装备子树后，`Weap_Equip_MSG` 读 `iRightHandType`（子图 `12` → 根图 `35`），`MacEquipMSG` 读 `iLeftHandType`（子图 `13`）。在状态、父链、映射和左手类型 `0` 相同的前提下，静态代入 `4/0` 与 `4/4` 都得到 `Weap_Equip_MSG[4] → MacEquipMSG[0] → Mac_Equip`。 [主图绑定日志](../CharacterPanel-v138f-crash-20261130.log#L83) · [站立子树](../g5-transition-probe-v5-20261119/hkx/weapequip_weap_equip_subtree.txt#L14) · [钉锤左手子槽](../g5-transition-probe-v5-20261119/hkx/weapequip_weap_equip_subtree.txt#L114)

`0_Master` 的六个 `iRightHandEquipped` 绑定可由 v138f 日志定位到 `JumpStanding_MSG`、`JumpFast_MSG`、`JumpFall_MSG`、`JumpLand_MSG`、`JumpFallDirectional_MSG`、`JumpLandDirectional_MSG`。如果读取该槽的选择器处于活动路径，且新旧索引指向不同的生成器，`hkbManualSelectorGenerator::Update` 在 `0xAE91B6` 设置根图 `updateActiveNodes(+0x12E)`，图在 `0xAB1DF2` 调用 `0xB0FB70` 重建活动集。这个机制可解释间接影响。站立钉锤投影是否遇到这种重建，仍待同一请求的运行期对照。

<a id="projection"></a>
## 投影回退的证据

v190 的投影摘录在 `step=0` 附近读到 `currentDefaultState=0`、`IsEquipping=0`。v191 在同样预写 `4/4` 的测试中，派发返回时已经读到两个词的变化。投影输入组写入武器值和姿态等字段，`currentDefaultState` 来自独立读回。 [v190 投影摘录](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v191-per-graph-ring-20261206/README.md#L30) · [v191 投影摘录](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v192-clip-attribution-20261206/README.md#L21)

| v191 采样点 | 私有图读数 |
| --- | --- |
| `dispatch` | 发送 `WeapEquip`，右手 `4/4` |
| `after-dispatch` | `currentDefaultState=10`，`IsEquipping=1`，`active=111` |
| `after-update-1` | `status=no-reference-node`，`WeapEquipBFR` 已离开活动集，`active=97 captured=0` |
| `drive-done` | `currentDefaultState=0`，`IsEquipping=0`，`active=97 captured=0`，随后 `reason=no-standing-equip-activation` |

活动节点数量和图变量采样只能定位装备引用消失的阶段。内部 `currentStateID` 是否进入 `10`、首次更新中是否退出，仍待逐阶段读实例。早期 v157、v158、v173、v174 的摘录均为 `capture-calls=1 single-play=0`，即该次激活经过回调并被模式检查拦下，过滤前的原名待测。v159/v160 的剑片段正控在派发当步就能取名。钉锤复核也以取得有效站立基础片段为成功判据。 [历史捕获结果](../panel-equip-projection-20261204/README.md#verdict)

<a id="retest"></a>
## 下一轮最小复核

同一存档、同一把右手钉锤 `000139B8`、空左手和相同动画项目。面板在暂停背包中按站立状态求值，为两组各新建私有图。`4/0` 复现正常出鞘前的变量值，`4/4` 复现现有投影的提前写入。从派发前到 `drive-done`，每次写输入时都采用该组的 `iRightHandEquipped` 和相同的其他输入。到绑定时再采实际读数。世界对照在关背包后正常拔出同一把钉锤。按 build ID、角色、请求、组别和阶段保留完整日志。 [早期 A/B 测试构建与设置](../v165-equip-verdict-20261203/README.md#测试机复核)

| 采样点 | 读数 |
| --- | --- |
| 派发前、派发返回、首步更新前后 | 九状态 `Default_Behavior` 实例地址、`currentStateID(+0x80)`、`currentStateIndexAndEntered(+0x102)`、`syncVariableIndex(+0x7C)` 映射的根词槽及 `WeapEquipBFR` 活动性。 |
| `Weap_Equip_MSG` 和 `MacEquipMSG` 绑定及生效时 | 记录 owner 和选择器实例，在 `0xB04A02` 读取 `R14D` 最终根槽号及该槽的变量名和实际值。记录 `+0x58` 的请求索引，在生效索引写入后读 `+0x59` 和选中子节点。 |
| 每次普通 `Activate`，模式检查前 | 原始 `animationName(+0x48)`、`mode(+0x72)`、节点 ID、owner 及是否属于站立父链。 |
| 两组活动集出现差异时 | 核对有哪些活动选择器绑定 `iRightHandEquipped`，它们的新旧生成器及是否在 `0xAE91B6` 请求重建。 |

| 两组结果 | 判读 |
| --- | --- |
| 都读根槽 `35` 的 `4`，两级生效索引都是 `4 → 0` | 提前写入保持了这条选片链的直接结果。若仍回退，继续核对原始激活和采集验收。 |
| `Weap_Equip_MSG` 实际读到的根槽是 `179` | 当前私有图的映射与归档项目的绑定路径不同。核对局部 `12`、owner、根图映射和该槽的变量名。 |
| 重复观察到 `4/0` 捕获站立 `Mac_Equip`，`4/4` 回退 | 在此配置下提前赋值能触发回退。用同一请求中最早改变的内部状态、活动节点或过滤前激活定位实际影响。 |
| 两组都原始激活 `Mac_Equip`，但 `mode` 偏离 `kModeSinglePlay(0)` | 钉锤片段已到达采集入口，回退点在播放模式检查。 |

派发前后真实 ID 都是 `0` 时，追踪这次事件命中的状态机和 `0xADF129` 的目标。若读到 `10 → 0`，在首步 `write_inputs → 63602 → 63587 → 63581` 中找第一处变化。若首步后 ID 仍为 `10` 但引用已消失，核对该实例的选中生成器和活动节点重建。若 `Mac_Equip` 通过播放模式过滤仍回退，继续核对活动父链及唯一候选验收。实机成功应同时记录投影返回原项目的站立 `Mac_Equip`、源图快照通过及随后 OAR 的替换结果。 [投影驱动](../../../src/animation/behavior_graph/panel_clip_projection.cpp#L1297)

<a id="rounds"></a>
## 逐轮结果与来源

版本按运行构建编号。后继版本目录常记录前一版的实测，右列链接到该次判读。所有原始报告固定到 `025d06725f8e543cb92e29548be3a27a9794df67`，保留当时假设和探针变化。

| 版本 | 可用结果 | 记录 |
| --- | --- | --- |
| v176 | 离线 HKX 普查。`0_Master` 的 389 个变量、`weapequip` 的 19 个和 `1HM_Behavior` 的 151 个都为 `FLAG_NONE`。方向需追绑定与实际写入点。状态 `0` 的边归属按上文 HKX 路径校正。 | [变量分类](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v176-var-role-classification-20261205/README.md) |
| v177 | 私有表和源表不同址，派发前 `iRightHandType` 都为 `4`。`WeapEquipBFR` 目标声明局部索引 `12`，该对象自身 `child-words=0x0`。 | [三个表的读数](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v177-input-tables-20261205/verdict.md) |
| v178 | `after-dispatch` 的装备 BFR 条目 `unk88=1`、`nodeClone == nodeTemplate`，`cloneState=0`。这组读数对应单个容器条目。 | [活动条目](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v178-unk88-gate-20261205/verdict.md) |
| v179、v179b | 派发后模板侧 `template=106/111`，首步后 `95/97`。v179b 增加源图基线。运行实例分布由 v180 改正采样口径。 | [旧模板计数](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v179-clone-gate-20261205/verdict.md) |
| v180 | 模板和运行实例分开计数。后续报告记有 `inst[clone=106]`，`Mac_Equip` 与 `Weap_Equip_MSG` 存在独立实例；BFR 容器仍可共享。 | [统计口径](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v180-census-split-20261205/README.md) · [实例结果](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v181-reference-children-20261205/verdict.md#L52) |
| v181、v182 | v181 私有图中，两条 BFR 目标 `WeapEquipBFR`、`MT_BehaviorBFR` 分别声明 19、75 个变量，自身值表都为空。v182 增加源图同位置采样，本批留存材料未给出独立的 v182 结果。 | [BFR 对照](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v181-reference-children-20261205/verdict.md) |
| v183 | 跟进 `0xAE5080` 的寻址。源报告把 `[rdx]` 误标为 `hkbNodeInfo`，`main` 的完整入口取到的是 `hkbContext::character`，随后经 `+0x58` 找角色根图。 | [旧寻址记录](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v183-selector-addressing-20261205/README.md) · [根表反汇编](../panel-equip-projection-20261204/README.md#native) |
| v184–v187 | 将探针移到实际的 `Weap_Equip_MSG` 和 `MacEquipMSG`，核查 `character->behaviorGraph` 与绑定描述。v187 的 `WORLD SELECTOR` 和 `ANIMATION PANEL … mac_equip.hkx` 来自面板打开时的采样。 | [探针调用点](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/src/animation/behavior_graph/panel_clip_projection.cpp#L1356) · [采样范围复核](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v188-world-equip-probe-20261206/README.md#L12) |
| v188 | 世界探针首次运行只记录安装和基线，触发忽略了面板内装备，零个 `window-open`。 | [首跑记录](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v189-panel-close-trigger-20261206/README.md#L5) |
| v189 | 按关面板时的右手变化开窗。600 ms 的 settle 快照早于该轮拔刀。 | [触发与快照](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v190-draw-window-20261206/README.md#L17) |
| v190 | 窗口延至 6000 ms。世界活动集在拔刀时出现 `Mac_Equip`，变量走 `0 → 10 → 1`。旧 `IsWeaponDrawn()` 与环的重复计数影响时序与归属。 | [世界与投影对照](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v191-per-graph-ring-20261206/README.md) |
| v191 | 世界 selector 生效字节读到 `4 → 0`。投影派发后图变量到 `10`，首步 `111 → 97`，最后回退。世界 clip 单图过滤漏收。 | [生效索引及投影读数](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v192-clip-attribution-20261206/README.md) |
| v192 | `seen=39 ctx-field=39`，两条 `Mac_Equip` 都记录在单图过滤漏项，图指针不同。 | [激活归属](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v193-graph-set-20261206/README.md#L5) |
| v193 | 首帧固定集合有 3 个图，录 7、漏 8，两条钉锤仍在漏项。输出层还有一处按根图过滤。 | [固定集合](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v194-live-watch-set-20261206/README.md) |
| v194 | 每帧扩展集合到 5 个图，录 8、漏 8，两条钉锤仍在漏项。 | [增量集合](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v195-node-behavior-field-20261206/README.md#L5) |
| v195 | 钉锤的活动条目与激活上下文都记录 `0x1E8B5682070`。该轮 `seen=26`，v190 的 `foreign-activations=1589` 来自重复计数。 | [字段与计数对照](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v196-no-filter-20261206/README.md) |
| v196 | 窗口内按原顺序入环 39 次，环丢弃为 0。得到 `drawing`、`currentDefaultState=10` 和 `Mac_Equip` 的同帧采样。 | [完整时间线](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v197-world-timeline-20261206/README.md) |
| v197 | 文档判读轮，汇总 v196 实测。状态机内部 ID 仍待成对采样。 | [世界侧报告](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/world-equip-behavior.md) |

两份关键实机日志的身份从原报告保留。`CharacterPanel-v191-run.log` 为 262,252 B，SHA-256 `f26a3fab…9cfdfc6`。`CharacterPanel-v196-run.log` 为 184,220 B，SHA-256 `452d9a18…0c6d4cca`。上游 Git 可核对的是报告摘录与截断校验值。v196 的 DLL 标识为 `70551f69…83fbb3c`，报告记载六组离线测试各通过 14、24、8、10、2、7 个用例。 [v191 日志身份](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v192-clip-attribution-20261206/README.md#L7) · [v196 构建](https://github.com/AmazingBuff/PlayerPanel/blob/025d06725f8e543cb92e29548be3a27a9794df67/docs/diagnostics/v196-no-filter-20261206/README.md#L89)
