# 站立装备投影测试归档

2026-12-04。覆盖 PlayerPanel `oar-idle3` 的 v151–v175，运行目标为 Skyrim AE 1.6.1170。实测钉锤为 `000139B8`。世界侧取证观察玩家第三人称源图，面板侧在暂停背包内求站立装备片段。`4/0` 等简写依次表示 `iRightHandType` 和 `iRightHandEquipped`。

后续 v176–v197 的世界拔刀时间线、投影回退读数及反汇编对照见[后续归档](../panel-equip-projection-20261206/README.md)。

<a id="verdict"></a>
## 截至 v175 的结论

- **普通选片链已证可用，钉锤投影仍待验证。** v159 在原角色站立和潜行两个请求中都捕获到站立 `DG_1hmEquip`。v160 移除末尾复查后返回了 `1HM_Equip.hkx`，因此证明了派发、捕获、站立父链判定及返回原项目 base 的链路。在钉锤测试里，这个 base 导致 OAR 查询到剑替换。v165 起面板由旧 selector 返回 `Mac_Equip`，OAR 命中 Smooth Moveset 的钉锤替换。投影仍回退。 [v159 捕获](../v159-clip-captured-20261203/README.md) · [v160 正控](../v160-clip-vs-world-20261203/README.md) · [v165 播放结果](../v165-equip-verdict-20261203/README.md)
- **持续失败发生在首个可用候选进入收集器之前。** v157、v158、v173、v174 的摘录均有 `capture-calls=1 single-play=0`。该计数表示投影的普通 clip 回调收到一次激活，`mode` 检查拒绝了该对象。读取 `animationName` 与验证站立父链都在检查之后。驱动结束仍无候选便返回 `no-standing-equip-activation`。这些记录没有激活的原名，因此保留两种解释，原生选中了别的片段，或者已选中 `Mac_Equip` 但采集规则拒收。 [捕获与收集代码](../../../src/animation/behavior_graph/panel_clip_projection.cpp) · [回退调用](../../../src/animation/controller.cpp)
- **最有区分力的版本对照是 v160 → v161。** 两版 `setup-ready` 都读到 `4/0`。派发写入从 `1/1` 变为 `4/1`，只有右手类型赋值改变。日志从捕获 `1HM_Equip` 变为 `captured=0 single-play=0`。v165 把装备值改为 `4` 后依然回退。根图读回 `4` 只证明赋值落地，实际还需观察选择器 `+0x58` 和 `+0x59`。 [v161 实现变更的恢复基线](#retired)
- **世界在 `4/0` 时已激活 `Mac_Equip`。** `iRightHandEquipped` 的按名写入比该轮节点出现晚约 484 ms。历史投影把 `1` 或 `4` 提前写入。保留 `0` 的诊断对照已经准备，仓库还没有该对照的实机结果。 [写入归因](../v169-writer-attribution-20261203/README.md) · [复核步骤](#retest)

<a id="rounds"></a>
## 逐轮记录

| 版本 | 构建或变更 | 实测和归档结论 |
| --- | --- | --- |
| v151 | `535aa92` | 首次站立装备在进入投影日志前崩溃。`58341` 被误当作深克隆入口，崩溃栈为 `58341+0xDE → 60121+0x1E1 → 57620+0x60`。`58315` 的错误返回签名也在这一轮查出。回滚 v150。 [崩溃判读](../v152-projection-crash-20261201/README.md) |
| v152 | `b48e15d` | 改为 `63555` 构造、`63585` 装载。三个请求 3、6、9 都报 `project-load-unavailable detail='DefaultFemale'`。源工程的 `behaviorPath` 为空，拼接候选与裸名称退化成同一个字符串。原始日志可复核三次返回，面板随后沿既有动画路径继续。 [原始日志](../CharacterPanel-v152-projection-fallback-20261201.log) |
| v153 | `45ab223` | 首个 race 路径 `Actors\Character\DefaultFemale.hkx` 装载成功，随后检查因共享 `rootGenerator` 返回 `loaded-graph-not-private`。在冷图上调用 `63556 → 58331` 时访问空 `activeNodes`，崩溃于 `0xAB1FC3`。回滚 v150。 [崩溃判读](../v153-projection-teardown-crash-20261201/README.md) |
| v154 | `39b8a60`、`9447fb1` | 隔离图方案允许共享作者树，区分冷释放和已激活停图。实机五次请求都在钩子自检处报 `hooks-unavailable-or-changed`。Reference Pose 的预期 ID 写成 `58533`，真值为 `58538`（`0xAC1C60`）。本轮没有装载图。 [自检判读](../v154-isolated-graph-hooks-20261202/README.md) |
| v155 | `ec062d9` | 钩子和项目装载通过。三个请求 2、6、10 都因 `BillyysGroup_Root` 枚举数量超过 512，在作者图预检报 `unsupported-authored-node detail='child-limit'`。冷释放正常，源图快照为 stable。 [预算判读](../v155-authored-walk-20261202/README.md) |
| v156 | `5ac45a1`，构建 `44a342fbfb` | 子节点上限升至 32768。作者图为 35447 节点，最宽节点 `1HM_AttackBehavior` 有 2878 子节点。首次完成装载、激活、派发和停图。三个请求 2、6、9 均报 `no-standing-equip-activation`。请求 2 从 `0/0` 起步，派发写入 `4/4`。请参阅 [首次完整路径](../v156-first-projection-path-20261202/README.md) 和下方的源快照核对。 |
| v157 | `ac3aef8` | 加入分阶段计数和快照。派发使活动集 `97→111`，之后三次裸 `58329` 更新采样均为 `111`。记录到 `capture-calls=1 single-play=0`。四次构造和析构成对，壳地址相同来自栈槽复用。 |
| v158 | `15d2d81` | 装备两次，世界源姿态为站立与潜行。换用 `63602 → 63587 → 63581` 配方并置活动节点更新标志后，首帧 `111→97`。派发仍写 `4/4`，捕获计数仍为 `1/0`。这轮修正了已观测的步进差异。旧报告对两个右手变量语义的推断由世界侧证据更新。 |
| v159 | `039731a`，构建 `ca3eb23d5d` | 装备前 seed 改为源图读数，派发同时改为 `1/1`。站立与潜行的两个请求在 `dispatch step=0` 都捕获 `DG_1hmEquip`，`standing-state=0 new-active=true`。首帧 `112→97` 后，末尾复查丢弃已收集的片段，返回 `projected-clip-no-longer-active`。 [判读](../v159-clip-captured-20261203/README.md) |
| v160 | `ab72124` | 移除末尾复查，`1/1` 在派发时捕获剑片段并返回 `preferred-base`，源图快照 stable。面板命中 Gunslicer 的剑替换。世界同一把钉锤用的是 `Mac_Equip`。 [正控](../v160-clip-vs-world-20261203/README.md) |
| v161 | `90ae8a7` | 两次装备请求。派发只把右手类型从 `1` 改到 `4`，装备值仍为 `1`。派发后的活动数从 v160 的 `112` 变为 `111`，捕获从 `1` 变为 `0`。站立钉锤路径少一层 Dynamic Grip 状态机，节点数差一不能单独识别选中的叶。 |
| v162 | `e698878` | 三次请求 2、6、9。十个域变量均存在。`setup-ready` 和 `drive-done` 都读到 `iState=0 currentDefaultState=0 bIsInMT=1 iRightHandType=4`，`iRightHandEquipped` 从 `0` 变为 `1`。此轮未逐阶段读实际状态机 ID。 |
| v163 | `351cd74` | 两次尝试在派发前写 `bIsInMT=0`，读回起初为 `0`，结束又为 `1`。静态绑定来自 `MT_Behavior_State.isActive`。钉锤捕获仍为零。 [读数与绑定](../v163-mt-not-a-gate-20261203/README.md) |
| v164 | `8ce49b7` | 请求 3、7 首尾均为 `IsNPC=0 IsPlayer=1 iIsPlayer=0`。`IsNPC == 0` 属于 `1→10` 的另一条边。站立钉锤的右手槽位 `4` 由 HKX 枚举和世界读数确认。 |
| v165 | `d3637fa` | 投影派发写 `4/4`，驱动末尾 `captured=0 single-play=0 active=97`，回退原因仍为 `no-standing-equip-activation`。两次 Equip 都由旧 selector 与 OAR 正确播放 Smooth Moveset 钉锤。三次 Unequip 的基础名字与世界一致，面板记录为 `status=base`，缺少 OAR 替换属于另一项待查。 [播放与复核](../v165-equip-verdict-20261203/README.md) |
| v166 | `9118273` | 源图增量记录取到了暂停的背包快照。该窗口无法支持“世界不激活 `Mac_Equip`”。同时发现三帧稳定门会漏短暂节点，增量预算与变量账本耦合。 |
| v167 | `adeec04` | 将节点增量预算拆出，DLL `73FE0245…15f05`。这一版本的公开记录用于确认仪器修复，世界激活的有效重测见 v168。 |
| v168 | `3c55f68` 及测试构建 | 按帧比较节点并挂载 `AE32886`。实机先装备钉锤，关背包后拔出。23:23:23.759 新增 15 个节点含 `Mac_Equip`。写入探针能见变量变更，调用栈地址因 ASLR 和返回地址起点问题全零。 [世界实测](../v168-world-probe-20261203/verdict.md) |
| v169 | `6416c6d` | 调用栈按加载后的模块地址输出 RVA。装备物品时已写 `iRightHandType=4`。拔刀时 `Mac_Equip` 先出现，拔出处理器约 484 ms 后写 `iRightHandEquipped=4`，并刷新右手类型。 [写入栈](../v169-writer-attribution-20261203/README.md) |
| v170 | `7af10c2` | `UpdateSync` 探针只输出 `kClone` 分支，世界这轮零条符合条件。此计数只能说明探针门没命中。 |
| v171 | `8871c87` | 为未走克隆分支的引用增加日志。实测七条 `copy-state=3 skipped=not-a-clone`。对应世界采样里，`WeapEquipBFR` 和 `WeapEquip.hkb` 出现于 `Mac_Equip` 激活附近。反汇编澄清了被跳过的调用及实际取值路径，见 [子图取值](#native)。 |
| v172 | `4fd6297` | 追加派发前后对 BFR 引用目标自身 `variableValueSet` 的采样。运行结论由修正了引用匹配后的 v173 提供。 |
| v173 | v172 探针的参考节点修订 | 派发前无 `WeapEquipBFR`。派发后引用地址与 `SELECTOR WALK… referenced` 一致，目标自身值表为空。投影仍是 `capture-calls=1 single-play=0`，最终回退。单次 `copy-state=0` 读数无法与 v171 世界侧的 `3` 等同，随后移除了该读数。 |
| v174 | `c5ae369` | 首帧采样确认 BFR 已从活动集消失。活动数 `97→111→97→97→97`，派发后短暂存在 BFR。根图域快照首尾 `currentDefaultState=0 bIsInMT=1`，捕获 `1/0`，最终 `no-standing-equip-activation`。没有实际状态 ID、有效选择器索引或过滤前片段名。 |
| v175 | `eb1ee8d`、`4157c44` | 文档判读轮。引用 463 变量图的零事件记录，把世界端推为纯变量驱动。652 变量图原始日志记录到世界的 `WeapEquip(2)`，因此撤回该外推。没有新增实机结果。 [世界事件记录](../CharacterPanel-g6con-evidence-20261122.log#L74) |

v156 的请求 2 报源图快照 changed。v157 拆分七个字段后，四次请求只有首轮的 `cloneState` 变化，模板指针、克隆指针、owner、活动标记、`userData` 和节点 ID 保持一致。v158 将该位单列，快照记录为 stable。历史实现先检查候选名为空的返回条件，之后才以 `SourceControl.finish()` 决定是否接受有效候选。不能用这次快照变化来解释无候选的回退。冷释放和已激活停图在已覆盖的请求中完成。

### 关键捕获摘录

v157 的快照保留了活动集不变时的捕获计数。v158 换用帧驱动后首帧采到 `97`，计数仍是 `1/0`。

```text
v157  setup-ready active=97 right-type=0
v157  dispatch right-type=4 right-equipped=4
v157  step=0 active=111 captured=0
v157  step=1 active=111 captured=0
v157  step=2 active=111 captured=0
v157  step=3 active=111 captured=0
v157  drive-done steps=3 captured=0 armed=true capture-calls=1 single-play=0 active=111
v158  setup-ready active=97
v158  dispatch active=111
v158  step=1 active=97
v158  step=2 active=97
v158  step=3 active=97
```

v173 在派发后识别到了正确的 BFR。v174 在首帧采样时已经找不到该对象。两轮都有 `capture-calls=1 single-play=0`。

```text
v173  before-dispatch status=no-reference-node active=97
v173  after-dispatch ref=0x204345f9d30 ref-name='WeapEquipBFR'
v173  after-dispatch status=child-unavailable ref=0x204345f9d30 child=0x20435302070 copy-state=0
v174  before-dispatch status=no-reference-node active=97
v174  after-dispatch ref-name='WeapEquipBFR' child=0x295350c2070 values=null
v174  after-update-1 status=no-reference-node active=97
```

<a id="world"></a>
## 世界侧时间线

| 证据 | 结果 |
| --- | --- |
| 早期 `SourceTimeline`，钉锤 `000139B8`，空左手 | `03.651` 类型 `0→4`。`07.525` 读到 `IsEquipping 0→1` 与 `currentDefaultState 0→10`。`07.707` `bIsInMT 1→0`，`08.019` 右手装备值 `0→4`，`08.037` `bAttached 0→1`。`08.440` 读到 `currentDefaultState 10→1`，`08.643` `IsEquipping 1→0`。这是变量时间线，节点激活证据来自下两轮。 |
| v168 的活动节点 | 背包装备时先写类型 `4`，约七秒后在世界拔出，`23:23:23.759` 新增节点包含 `WeapEquipBFR → WeapEquip.hkb → WeapEquipRoot → Weap_Equip_MSG → MacEquipMSG → Mac_Equip`。 |
| v169 的写入栈 | `18.155` 新增节点含 `Mac_Equip`，同帧观测到 `IsEquipping=1` 和 `currentDefaultState=10`。`18.331` `bIsInMT 1→0`。`18.639` `RightHandWeaponDrawHandler` 刷新右手类型并写装备值 `4`，距节点出现约 484 ms，变量探针随后采到该变化。 |
| 历史事件正控 | v54 旧窗口监测 463 变量图，记录 `events=0`。后来的 652 变量源图两次收到 `WeapEquip(2)`，随后观测到 `0→10`，收鞘也记录了 `Unequip(144)`。 [463 变量图](../CharacterPanel-g3be1-event-capture-20261031-1631.log#L52) · [652 变量图](../CharacterPanel-g6con-evidence-20261122.log#L74) |

`Actor::OnItemEquipped` 中 `0x66B96D` 调用 `AE37974`，`0x69D188` 写 `iRightHandType`。`0x66BA85` 是同一函数中的条件清零调用。拔出处理器的 `0x7B803E` 经 `AE38821` 在 `0x6C70A9` 按名写入 `iRightHandEquipped`，最终由 `0xBB683D` 同步写字数组。运行摘录及实际调用栈保留在 [v169 写入归因](../v169-writer-attribution-20261203/README.md) 和 [静态写入链](../v169-writer-attribution-20261203/write-path-static.md)。

<a id="native"></a>
## 原生状态转移与选片

1. **装备转移。** `AE58377`（`0xAB58A0`）按事件 ID 分发。九状态 `Default_State` 在运行时对应 `Default_Behavior`。从 MT 状态 `0` 收到 `WeapEquip(2)`，目标是 `Weap_Equip_State(10)`。该边为 `cond=null flags=0x100`。`0xADB482` 比事件 ID，`0xADB4EC/0xADB4F6` 跳过条件。转移选定后，`0xADCF81→0xADE750` 可按 `syncVariableIndex` 更新图变量，`0xADF129` 写状态机自身 `currentStateID(+0x80)`。v174 没采该实例的同步索引及实际状态 ID。历史候选只注入事件，第一个采样点就有 `default=10`。 [状态表](../g5-transition-probe-v5-20261119/hkx/0_master_default_state_subtree.txt#L16) · [事件回放原始日志](../CharacterPanel-g3bf-full-replay-20261031-2138.log#L111)
2. **子图取值。** `0xACCD4F` 检查 BFR 的 `+0x50` 引用，`0xAB211D` 枚举引用图的 `rootGenerator`。`0xAE50B2/0xAE50B6/0xAE50CB` 读取 `ctx.behavior`、`ctx.character->behaviorGraph` 和角色根图 `variableValueSet`。`0xAE5155/0xAE5161` 取当前 owner 和根图的 `variableIDMap`，`0xB048E0` 映射后从根值数组取词。因此子图自身 `variableValueSet=null` 仍可在根图上下文求值。`0xACCE90` 对 `copyState=2` 调用的 `0xAB4290` 查的是 `nodeCloneToTemplateMap(+0xE8)`，该调用不构成复制变量的证据。
3. **站立钉锤路径。** `WeapEquipRoot` 的普通装备态是 `3`，`iSyncIdleLocomotion=0` 和 `iIsInSneak=0` 依次取站立、非潜行分支。`Weap_Equip_MSG` 由 `iRightHandType` 绑定 `+0x58`，`0xAE911E` 保存生效索引到 `+0x59`，`0xAE9288` 使用生效索引枚举活动子节点。右手槽位 `4` 下有 12 个左手槽位，均引用 `Animations\Mac_Equip.hkx`。同名资源也出现在其他父链。 [站立分支](../g5-transition-probe-v5-20261119/hkx/weapequip_weap_equip_subtree.txt#L6) · [钉锤槽位](../g5-transition-probe-v5-20261119/hkx/weapequip_weap_equip_subtree.txt#L114)
4. **激活与采集。** 活动节点重建在 `0xAD6F3D` 同步绑定，在 `0xAD6F4E` 调节点的 `Activate`。普通 clip 的入口为 `0xACD750`，`animationName` 位于 `+0x48`，`mode` 位于 `+0x72`。投影 `capture_clip` 先计数后按 `kModeSinglePlay=0` 筛选，再读原名。候选存在时才验证活动父链与唯一的站立 base。 [捕获和验收](../../../src/animation/behavior_graph/panel_clip_projection.cpp)

本节原生地址均为 AE 1.6.1170 的 RVA，基于仓库 [原始游戏镜像身份](../../../asset/README.md) 和同版地址库。`bIsInMT` 的 v163 读数说明该槽在求值中会被覆盖。旧 652 变量普查中，`IsEquipping` 与 `currentDefaultState` 的 `FLAG_OUTPUT` 都为零，因此该位不能独立判定读写方向。依据状态机字段、绑定方向及实际读写位置定位。 [变量普查](../../independent-behavior-graph.md#c-vc1-candidate-census)

<a id="retest"></a>
## 最小实机复核

复用相同存档、装备项目和第三人称图。双手空、站立静止，背包暂停时用右手装备 `000139B8`。`PanelClipProjection=true`，`IndependentGraph=off`，`DisplayPose=false`，`DetailedAnimationTrace=true`。保留完整 `CharacterPanel.log`，按 build ID、actor、request 配对。世界对照在关背包后拔出同一把钉锤。

| 采样点 | 需要的实际读数 |
| --- | --- |
| 派发前与派发返回时 | 私有 `Default_Behavior.currentStateID(+0x80)`，待处理转移，BFR 是否进入活动集。 |
| 派发内选择器以及第一次 update | 所属子图的局部索引、映射后的根图右手值、`Weap_Equip_MSG+0x58/+0x59`。 |
| 每次普通 `Activate`，在 `SinglePlay` 检查之前 | `animationName`、节点名或 ID、owner、`mode`、绑定索引与阶段。 |

若记录 `Mac_Equip` 且 `mode!=0`，可定位为采集拒收。若记录其他片段，按实际状态和生效索引查分歧。若记录 `Mac_Equip` 且 `mode=0`，继续对应活动节点、站立父链和唯一候选的结果。已备诊断 DLL 能记录过滤前名字与模式，并在相同状态下比较 `4/4` 与 `4/0`，完整复核口径见 [v165 A/B](../v165-equip-verdict-20261203/README.md#测试机复核)。其选择器诊断原来记录 `+0x58`，要对照生效索引还需取 `+0x59`。

<a id="builds"></a>
## 构建与留存证据

- 该批构建记录使用 CommonLibSSE `94faaed0`（v11）。`0775de9` 曾误带 `92a4f91b5`（v17），出现 `REX/LOG.cpp` C2665，并改动 `hkbVariableBindingSet::Binding` 及 `hkbCharacterSetup` 布局。`9447fb1` 恢复了 v11。构建使用 VS 内置 CMake 4.3.1-msvc1，离线测试基线为 selector 10、torch/shield 7、mapping 3、projection 2 例。离线通过只说明相应策略和布局检查通过。
- v165 当轮安装 DLL 为 `F0DD6F93426D4D06F2F4FDD4280B4DBD0C2B234D71468C4415FA9C1011BDE696`，配置为 `PanelClipProjection=true`、`IndependentGraph=off`、`DisplayPose=false`、`DetailedAnimationTrace=true`、`ClipActivateWatch=true`、`SourceTimeline=false`。v174 测试机记录 DLL `82F340D2…0d528bc`，另开启 `SourceChildSyncProbe`、`SourceVariableWriteProbe`、`SourceNodeTrace`、`SourceTimeline=on`。v175 仅有文档变更。历史备份及哈希全表可在恢复基线的 `docs/build.md` 中查阅。
- 本批工作树中完整的投影原始日志是 [v152](../CharacterPanel-v152-projection-fallback-20261201.log)（621,762 字节）。工作树 SHA-256 为 `F2B4A31493CA2F3843AD3C83F5BC49E88A7CBC60B57EFDB8E5C18B879EB1FE53`。v157、v158、v168、v169、v173、v174 等证据来自历史文档的日志摘录。v166 的无效采集原始日志未入工作树，本次清理的是它的旧方案与判读。v152 的原始装载证据、G6 世界事件日志和历史 HKX 转储可直接复核。

<a id="retired"></a>
## 过期材料与恢复

恢复基线为 `4157c44014f97a6eddc34d13570013a232e45290`。下表是归并后从工作树移除的 Markdown。每个路径均可从该版本或对应 Git blob 读取，包括旧的诊断口径和当时记录的日志片段。

| 原路径 | 归并依据 | Git blob |
| --- | --- | --- |
| `docs/diagnostics/v157-diagnostics-verdict-20261202/README.md` | 旧驱动与捕获计数已收录，同址复用及源快照的证据边界已更新。 | `a08a073c89537e45dc50c54d6d2f9c01c0d73d9e` |
| `docs/diagnostics/v158-drive-recipe-20261202/README.md` | 帧驱动对照已收录，武器类型和装备值的旧解释已被世界实测替代。 | `90e61a29996501b1f5e215fb9c56bd14b8a92636` |
| `docs/diagnostics/v161-weapon-type-verdict-20261203/README.md` | 保留 v160/v161 的单变量对照，状态机根因仍待验证。 | `b11d5972f02c7aab1ffbcaa0b54d79fe95ba82c2` |
| `docs/diagnostics/v162-domain-dump-verdict-20261203/README.md` | 保留首尾读数，撤回用这两个采样点判定整个状态机过程的推断。 | `7fbe70373a6bb917a11e32464f1afba93647f1a6` |
| `docs/diagnostics/v164-player-flags-verdict-20261203/README.md` | 保留玩家标记，撤回把状态 1 的条件套到状态 0 的推断。 | `d3da040fcb7900f98fbed515f599e6442966c885` |
| `docs/diagnostics/v166-source-node-trace-20261203/README.md` | 旧源图节点探针方案已被逐帧对照和独立预算取代。 | `57aacef5ed20d16df94a802158351aca5d1672f3` |
| `docs/diagnostics/v166-source-node-trace-20261203/verdict.md` | 暂停窗口的世界负结果失效，有效的探针故障记录已收录。 | `6cc4e6f0eb53f5043f3fa98b07a9b12e025c4752` |
| `docs/diagnostics/v168-world-probe-20261203/README.md` | 采集方案已执行，保留后续世界实测和写入归因报告。 | `bde5ab7a8a54f006af3666a67f831cee591dcb99` |
| `docs/diagnostics/v170-child-sync-probe-20261204/README.md` | 子图同步探针设计已被原生绑定读取路径取代。 | `a166ee30e8f347dac52654ef57c5b6b806f6ad43` |
| `docs/diagnostics/v170-child-sync-probe-20261204/verdict.md` | 零输出记录已收录，旧变量复制解释已撤回。 | `c8697f458dfd01c8240d82f3d45615681da893b4` |
| `docs/diagnostics/v170-child-sync-probe-20261204/verdict-v171.md` | 七条跳过记录和世界激活时序已收录，旧数组归属推断已撤回。 | `c28ddfb013bedcaffcff58f9fbc89e98f52176b5` |
| `docs/diagnostics/v172-path-one-check-20261204/README.md` | 读子图自身值表的方案已被根图绑定取证取代。 | `7ddbda1e0824deb4edb8e42b3a29a6c6f190487f` |
| `docs/diagnostics/v172-path-one-check-20261204/verdict.md` | 首轮 BFR 采样的空值与激活计数已收录。 | `e295427437321798ea2851729b7ea7b74a25a140` |
| `docs/diagnostics/v172-path-one-check-20261204/verdict-v174.md` | 首帧活动集和模式计数已收录，撤回以首尾读数判断整个状态机过程的推断。 | `4edf169c2482f452b5674cec82fc1fbfc2b7b1a7` |
| `docs/diagnostics/v175-path-a-20261204/README.md` | 将历史事件负结果外推到真实装备路径的结论已撤回。 | `0792059948004aaa052a29733a2421e832992950` |
| `docs/diagnostics/world-equip-truth-20261203/README.md` | 有效的时间线已收录，后续运行确认了节点激活和具体写入方。 | `f2a93ef48031e8e8da44bc7dd79dafaadc4006aa` |
| `docs/session-summary-20261203.md` | 逐轮结果、构建依赖、播放结果与开放项已并入本归档。 | `33d7975b9beb8b2443448fe5edd471e1dea6d794` |

从仓库根目录只读查看原件。

```powershell
git show '4157c44014f97a6eddc34d13570013a232e45290:docs/diagnostics/v172-path-one-check-20261204/verdict-v174.md'
```
