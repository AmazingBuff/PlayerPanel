# 诊断证据保留与恢复

## 原生动作驱动层（AE 1.6.1170，v236 后静态调查）

[面板动作编排与原生动画查询可行性](../native-animation-query-feasibility.md)　面板决定顺序，每段按指定装备上下文与世界侧同意图动作配对。[M2 卸剑](../native-animation-query-feasibility.md#m2)验证真实右手已空时能否先收剑再接左手法术待机。A、B 与保留私有图的方案分开判定，尚待上机。

[从装备变化到行为图事件](native-action-driver-ae1170/README.md) · [调用点清单](native-action-driver-ae1170/sites.tsv)。已找到引擎查询动作事件名的独立路径。尚待核对实际加载的 IDLE 条件与暂停时的历史装备状态。未改变插件行为。

[阶段 1 离线审计（默认对象 67/68/81/82 · IDLE 获胜树 · A/B 路径 · 条件依赖 · 离线负例）](native-query-stage1-20261219/README.md)　实际加载顺序下的 226 条获胜 IDLE（5 个插件覆盖）；A 路径事件解析签名/所有权与资源 ID 列表；B 路径 `UtilsClipData+0x18` 为单字节非 float（`0x53FE91`/`0xBC7412`）且 `GetClipInfo` AE relocation=0；八类离线负例已落地为 `src/animation/native_query_policy.h` + `tests/native_query_policy_test.cpp`（10 用例通过）。静态审计，未上机。

[上机采集清单（阶段 0 参照 + 阶段 2 指定上下文）](native-query-stage1-20261219/ONSITE-capture-list.md)　M2（W0/W1/W2/P）、M3 弩对照的采集步骤与字段；阶段 2 的 2a–2d 虚拟上下文实验表与判据；每组归档/回传要求。

[M2/M3 上机运行记录（2026-12-19，v239）](native-query-onsite-20261219/README.md)　面板侧 M2（剑+左法术→空→剑→空）与 M3（空手→弩→空手）已采：M2 两次卸剑均为 `1HM_Unequip`→`MLh_Idle`、无左手法术 Equip；M3 弩卸装 `speed=-1`/`reversed=true`、挂点 `WEAPON→WeaponBow→WEAPON`；0 条 `[E]`。**世界侧 W0/W1/W2 未采**（`SourceTimeline=off`）；§7 阶段 2 只记录探针（`NativeQueryProbe`，仅调用 43645）已上机两轮（§10/§11），阶段 3A 资源查询探针（`NativeQueryResourceProbe`，43625）第一轮已采集（§13）：19 条 `phase=result` 全 `queried=false count=0`，0 条 gate/exception，v240 drawn 修复已验证；补采（§14，2026-12-20 18:11–18:23，70 请求、2 次 F7 世界窗口）：182 条 `phase=result` 中 3 条 `queried=true count=1`（dobj=81 `ShdEquip`/`torchEquip`），179 条仍 `queried=false count=0`（dobj=67/68 全未命中）；`101-weapon-state=5` 首次出现 12 条，drawn 三源 0 不一致，v239 左臂层 18 composed+2 layer-refresh 无异常。**阶段 3A 第二轮探针（诊断+dump+合成手型矩阵，commit `081b583`）已构建并部署、等待上机**：新增 `NativeQueryMatrixProbe=true`、`phase=diag`（project/event `_data`、`db=0x3138D58`、`data-global=0x3138E90`、32665 `map-hit/records/record-ptr/record-hit` 与桶/哨兵自检）、每项目一次 `phase=project-dump` 与 0..12 全网格 `phase=matrix*`（169 次/组合、每会话上限 12 组合，见 §15）；离线反查 §14 两条命中为 `shd_blockidle.hkx`/`tor_idle.hkx`（待机 clip，非 equip 片段）。

## 上机测试条例与当前调查（2026-12-14）

- [上机测试任务归档](game-tests-20261214/README.md)　[Markdown 清单](game-tests-20261214/CHECKLIST.md) · [离线交互清单](game-tests-20261214/CHECKLIST.html) · 6 份 INI 样例及测试包校验值。7 组 27 项，待上机。
- [v234 原生行为图与面板并行对照](v234-native-shadow-20261214/README.md)　保留实际显示的 OAR 动画，另行比较常驻候选图的状态、时钟和局部姿态。默认关闭，待上机。
- [新增探针与崩溃隔离](world-staff-crossbow-20261213/README.md#probe-isolation)　新增探针后发生崩溃时先做关闭记录、保留功能的对照。按组记录构建、实测开关、复现次数和故障签名，单次未复现不能排除关联。
- [弩卸装重播装备动作](world-staff-crossbow-20261213/README.md#crossbow-playback)　撤回“同名即动作一致”的结论。已有离线时钟复现，待关闭两个全局记录器后用 F7 核实状态 12 的播放方向。

## 弩挂点与反向播放修复（2026-12-17，v235，已上机验证）

**[v235 验证记录](world-crossbow-v235-20261217/README.md)**：2026-12-16 会话留下的两处弩缺陷——Equip 末尾翻转（v233b 的 `WEAPON→SHIELD` 交接混合）与 Unequip 正向重播（`CrossBow_Unequip` 原生 `speed=-1`）——已在 v235 修复。2026-12-17 01:05–01:08 会话日志 `43e5cf73…d30cc2` 确认：挂点只有 `WEAPON→WeaponBow→WEAPON`、无 `SHIELD`；`request 11/12` 卸装 `reversed=true`、镜像注释 `weaponSheathe@0.933`/`BeginWeaponSheathe@1.467`、`SCOPY WEAPON state=hidden`；0 条 `[E]`。复核发现左手保留法术时卸剑和卸斧误播装备片段。

**[v236 左手保留法术时卸下单手武器](v236-retained-spell/README.md)**　左手法术分支在 v237 日志中有卸剑和卸钉锤的记录。

**[v237 左手保留物品时卸下右手武器](v237-retained-left-unequip/README.md)**　上机记录覆盖法术、盾牌、火把。剑和钉锤 11 次进入状态 12，右手法杖 1 次进入状态 13。发现盾剑卸装替换、历史挂点和法杖配火把姿态问题。

**[v238 卸装查询与法杖持火把复测](v238-unequip-staff-torch/README.md)**　校正收鞘阶段、延后 IED 接口初始化、区分火把左臂片段并调整左手杖待机候选。已上机（2026-12-19）：IED 历史挂点 available、盾+剑卸装 Smooth 替换通过、法杖+火把 TOR_Idle 左臂层生效；发现右手法杖+左手法术缺 `MLh_Idle` 左臂层。

**[v239 左手法术左臂层](v239-left-spell-arm-layer/README.md)**　左手法术/卷轴对右手单手武器、法杖、法术待机合成 `MLh_Idle` 左臂层（`panel_left_arm_bases`），火把层与过渡行为不变。离线测试通过，待上机。

## 左手域投影结论（2026-12-11，取证完成、路由已按此修改）

**[结论](left-hand-projection-20261211/README.md)**：左手段/盾/火把的世界侧事件已全部实测。v213 的完整读数：

| 语境 | 装火把 | 装盾 | 卸装 |
| --- | --- | --- | --- |
| **收鞘态**（`currentDefaultState=0`，`bIsInMT=1`） | `torchEquip`(203) | **无事件** | **无事件** |
| **拔刀态**（`=1`，`bIsInMT=0`） | `WeapOutLeftReplaceForceEquip`(416) | `WeapOutLeftReplaceForceEquip`(416) | `WeapSoloEquip`(20) |

`ShdEquip`(21) 全程未出现。**关键约束**：`equipment_route` 的 `outer_state` 是投影图的目标状态，而私有图每次从 `currentDefaultState=0` 开始，所以投影语境恒等于收鞘态——世界侧「拔刀态走 416/20」的结论搬不过来。由此，装盾与所有卸装应返回 `nullopt` 走待机回退，只有装火把保留 `torchEquip`。**`e33dab0` 已按此修改**：`ShdEquip`/`torchUnequip` 两个分支和装盾的 `current[Right_Hand].form` 前置条件全部删除，未匹配的组合落 `equipment-route-unavailable` / `unequip-route-unavailable` 并进入当前装备待机。

### 取证过程（v206 → v213，含三次撤回）

| 版本 | 修的问题 | 结果 |
| --- | --- | --- |
| v206 | 首轮探针（右手 + 事件通道） | 误用面板触发，结论错误，**已撤回** |
| v207 | 逐帧双手采样、panel-close 补字段 | 世界侧操作，`416`/`20`/`205` 首次出现 |
| v208 | 事件派发当刻打时间戳 | 确证 `417` 用于拔刀态换武器 |
| v209 | 拒绝重叠开窗（14 开 8 关 → 全关） | 暴露手部分类缺陷 |
| v210/v211/v212 | 手部分类三次尝试 | 均失败，但 `left-name` 诊断暴露真因 |
| **v213** | **世界侧开窗只看右手 → 加左手分支** | **真因**：v209–v212 的「左手=Spell」是 `panel-close` 抓到的 `Candlelight` 法术快照 |

**方法论教训**（两次）：① 取证必须用被观测的那条路径本身——用面板改装备测世界侧，测到的是投影。② 探针报出的异常值先怀疑采样时刻，再怀疑分类逻辑。

## 法杖装备/卸下投影与 Scrap 崩溃诊断（2026-12-13 → 12-14，v230→v232）

[v232 记录](world-staff-crossbow-20261213/README.md)中，右手法杖 3 次装备、2 次卸装均选中并接受对应片段。同一会话关面板约 2.5 秒后在 Scrap 的动画更新作业中崩溃。栈上没有面板帧，仍需隔离全局记录路径。两项探针已按部署记录关闭，待重启核对。

## 世界侧装备事件取证（2026-12-10 → 12-11，v206/v207）

**[结果与更正](v206-world-probe-20261210/results.md)**：为投影的左手段/盾/火把/卸装路由取证「引擎在世界侧派发哪个事件」。v206 首版误用面板触发（`trigger=panel-close`），得出「左手/盾/火把事件不派发」的错误结论，**已撤回**。v207 改为世界里直接操作并逐帧采样双手，实测：

| 场景 | 世界侧事件 | 轨迹 |
| --- | --- | --- |
| 收鞘 → 右手装武器 | `WeapEquip`(2) | `0→10` |
| 右手持武器时左手装盾 | `WeapOutLeftReplaceForceEquip`(416) | `0→10→1→10` |
| 左手单独卸盾 | `WeapSoloEquip`(20) | `0→10→1` |
| 卸火把 | `torchUnequip`(205) | — |
| 空手 → 法术 | `Magic_Equip`(208) | `0→11→2` |
| 卸装 | `Unequip`(144) | `10→1→12→0` |

**仍开放**：`417` 的触发条件（两次观测都在起始态 `1`，但窗口混杂多操作，需干净复测）；`ShdEquip`/`torchEquip` 未观测到。探针事件通道为 `hkbBehaviorGraph` 虚表槽 6（ID 58377），`channel=events` 直读实参，id 结论不受采样缺陷影响。

## 站立装备投影（2026-12-08 → 12-09，已闭环）

**[排查总结](panel-equip-ab-20261208/projection-line-summary.md)**：这条线卡住的是两个互不相关的缺陷。完整证据链见 [A/B 判读](panel-equip-ab-20261208/README.md) 与 [clip 模式取证](panel-equip-ab-20261208/clip-mode-origin.md)。排查与扩域进度见 **[投影扩域当前状态](panel-equip-ab-20261208/expansion-status.md)**（右手单手 1–4 已实机闭环、13 槽映射、下一步排序）。

| # | 缺陷 | 根因 | 修复 |
| --- | --- | --- | --- |
| 1 | 状态回退 `10 → 0` | `63602` 尾段作用在**壳**上；投影把同一个已加载壳传给两个参数，导致尾段复位真实图（活动集 `111→97`、队列清空） | v202 定位 / v203 设为默认（`63555` 空壳 + `pipeline(&shell, &graph)` + `63556`） |
| 2 | 采集拒收 `captured=0` | 采集门只收 `kModeSinglePlay`，而实际加载的 `Pandora_Output/0_Master.hkx` 里站立装备片段本就全是 `MODE_LOOPING`（仅弩为 0） | v204 放宽为「single-play 或 looping」，保留站立父链/唯一候选校验 |

**最终读数**：`trail='0->10' outcome=held`、`captured=1 single-play=1`、`phase=equip outcome=preferred-base base='Animations\Mac_Equip.hkx'`，产品侧 `accepted → Smooth Moveset - Mace\Mace Equip Base\Mac_equip.hkx status=replacement`，零 `[E]`、源图 `stable`。**三武器复核（2026-12-10）**：同会话跑剑/匕首/斧五轮全部 `preferred-base` + `status=replacement`（`1HM_Equip` / `Dag_Equip` / `Axe_Equip`），右手单手 type 1–4 全部闭环；剑走 `Weap_Readied_State(1)` 属正常完成，不是回退。详见 [Weap_Equip_MSG 槽表](panel-equip-ab-20261208/weap-equip-msg-slots.md)。

## 站立装备投影 A/B 逐轮记录（2026-12-08，历史）

[`iRightHandEquipped` 的 4/0 与 4/4 两组](panel-equip-ab-20261208/README.md)：新增 `[Experiment] PanelClipProjectionEquipped` 开关、`Default_Behavior` 状态机实例采样（`+0x80`/`+0x102`/`+0x7C`）、两级 selector 请求/生效索引（`+0x58`/`+0x59`）、`kModeSinglePlay` 检查前的 clip 原名与 mode。三轮实测（v198/v199 两组）落定：两级 selector 解析为 `4 → 0` 与世界一致、外层进入 `Weap_Equip_State(10)` 后首步更新回退（`trail='0->10->0'`）、`Mac_Equip.hkx` 以 `kModeLooping(1)` 到达采集入口被模式门丢弃；**4/0 与 4/4 的投影记录归一化后仅 `dispatch` 与 `drive-done` 两行不同，预写 `iRightHandEquipped` 既非回退原因也非模式来源，已排除**。**v200（`v200-substep-20261209-af8027da38`）上机定案**：首步四个边界 `instance` 指针全程不变（`instances='1==='`），`10 → 0` 只发生在 `63602` 内部这一区间，同区间队列头也改变（`path=same-instance-wrote queue-changed=1`）；`previousStateID` 六个采样点恒为 `0` 且 HKX 中状态 `10` 的两条出口都通向 `1`，故这不是沿边转移而是 `63602` 内零时间更新/队列清理造成的复位。**v201（`v201-queue-content-20261209-d6206bd22e`）run1 推翻了队列假设**：清队列前一刻环内有 16 条事件（`8160,1098,306,8098,656,367,96,1186,543,8484,371,332,19,8098,665`，基本是进入 `MT_Behavior_State(0)` 与 `Weap_Equip_State(10)` 的 ENTER 事件全集），**`holds-weap-equip=0`**，且逐个核对 HKX 后没有任何一条能触发九状态机的 `10 → 0`（通向 `0` 的唯一边是 `ReanimateExit(1066)`，不在队列中）。故清队列是 `63602` 的正常收尾，不是回退原因。**v202（`v202-pipeline-shell-20261209-b59e660409`）run1 确认了两参形态是回退原因**：`63602` 保持 `r13`=壳、`rsi`=目标图分离，`+0x243` 写在壳上、目标图取自 `[r13+0x208]`；投影自 v158 起传同一个对象给两个参数。改用 `separate`（`63555` 构造空壳 → `pipeline(&shell, &graph)` → `63556`）后，`after-pipeline` 仍是 `state=10 nodes=111`、队列未清，`substep-summary path=held states='10>10>10>10'`，`sm-summary trail='0->10' outcome=held`，且 `bIsInMT` 由 `1` 变 `0`（与世界侧 G6 时序一致）；`shared` 组则是 `state=0 nodes=97`、队列清空、`trail='0->10->0'`。**v203 已把 `separate` 设为默认**（解析、初始化、回退与 INI）。**回退缺陷已修复**，`captured=0`/`prefilter-modes='1'` 仍在，`kModeLooping` 模式门是与回退独立的下一项。**模式门的离线取证**（[clip-mode-origin.md](panel-equip-ab-20261208/clip-mode-origin.md)）：直接读实际加载的 `Pandora_Output/0_Master.hkx`（12,951,504 B，modlist 第 28 行优先级最高），`Mac_Equip.hkx` 在站立选择器 `WeapRightReplaceDefault_ForceEquipState/msg`（n=13）里**就是 `MODE_LOOPING`**；同一资产在移动路径的另一父链下是 `MODE_SINGLE_PLAY`，说明模式是每个 `hkbClipGenerator` 节点各自声明、不是文件属性。站立单手装备族（匕首/斧/钉锤/2HC/弓）全部 `MODE_LOOPING`，只有弩是 0——**采集门的 `kModeSinglePlay` 判据与作者资产冲突**，**v204 已按此实现并闭环**：`[Experiment] PanelClipProjectionModeGate` 默认 `looping`；run1 得到 `captured=1 single-play=1`、`phase=equip outcome=preferred-base base='Animations\Mac_Equip.hkx'`，产品侧 `accepted … → Smooth Moveset - Mace\Mace Equip Base\Mac_equip.hkx status=replacement`，零 `[E]`、源图 `stable`。**站立装备投影线四个环节（状态机/采集/取名/产品交接）全部走通。**归档 `dist/v198-equiv-ab-20261208/`、`dist/v199-sm-mode-20261208/`、`dist/v200-substep-20261209/`、`dist/v201-queue-content-20261209/`、`dist/v202-pipeline-shell-20261209/`、`dist/v203-separate-default-20261209/`、`dist/v204-mode-gate-20261209/`。

## 站立装备投影与世界侧拔刀（2026-12-07）

[v176–v197 实测与反汇编对照](panel-equip-projection-20261206/README.md)记录世界侧在 `4/0` 激活 `Mac_Equip`、面板投影首步更新回退及下一轮采样点。

## 站立装备投影测试归档（2026-12-04）

[测试结果 v151–v175](panel-equip-projection-20261204/README.md)记录早期基础设施回退、剑片段正控和钉锤模式拒绝。退役文档的原路径、Git blob 与恢复命令见[过期材料与恢复](panel-equip-projection-20261204/README.md#retired)。

## 待上机测试

- [ ] **原生 clip 激活取名（2026-11-30）**。用 OAR 现有 `Activate` hook 和 PlayerPanel 的 F7 采样，对照同一把单手剑站立时的首次及重复拔出。按 [上机步骤与判读](../oar-hooks.md#native-clip-activation-test) 保留同一会话的两个日志。

> **2026-11-28 v132 复测注记**。v131 上机（[日志](CharacterPanel-v131-handoff-20261128.log)）后修复两项并部署 v132（`2523fdb`，身份见 [build.md](../build.md#v132-scale-section-20261128-已构建已部署待上机)）：①弓 equip 的 scale 段裁剪（预期 `reason=scale-track-section … transform-tracks=97 skipped=145`，接受 Gunslicer 资产而非回退 base）；②火把卸到空手的左臂 0.3 s 混合下限（`POSE SAMPLE blend=0.3000`）。以下弓 Equip 项的回退判据按 v132 语义改写，其余照旧。

<a id="equipment-model-handoff"></a>

**面板换装动作与模型交接**

沿用 v130 的模组配置，保持背包暂停，设置 `IndependentGraph=off`、`DisplayPose=false`、`DetailedAnimationTrace=true`。

- [ ] **弓 → 单手斧＋火把**。先让面板显示弓，再换到右手斧、左手火把。确认 `transition=equip form=1h query-hands=current`，依次接受 `1hm_equip.hkx`、Smooth Axe Start、Smooth Axe Loop，左臂使用 `Tor_1HMPose`。火把若在下一次装备更新才出现，确认斧头动作继续播放，`weaponDraw` 和 `Smooth_Loop` 仍按顺序转发。基础 Equip 回退也要通过这组判据。 [v130 对照](CharacterPanel-v130-trackdiag-20261127.log#L20366)
- [ ] **单手斧 → 空手**。等面板上出现手持斧，再卸下。确认 `SCOPY WEAPON ... state=retained`，斧头随 Unequip 的手部动作保留。到 `ANIMATION ANNOTATION ... event='weaponSheathe'` 的当帧，该斧应变为 `state=hidden`。随后换成空手副本。若加载的 Unequip 缺少该注释，核对 `ANIMATION HANDOFF ... source=duration-end`，模型应保留到动作结束。 [v130 对照](CharacterPanel-v130-trackdiag-20261127.log#L22960)
- [ ] **Unequip 中途装备另一把武器**。卸下斧头，在 `weaponSheathe` 之前装备一把剑。确认新装备请求到来时旧斧变为 `state=hidden`，当帧、后续采集和新武器 Equip 中均不会再显示旧斧。确认新武器执行自己的 Equip 和待机链路。若旧请求使用过 IED 历史挂点，同时核对 `cleared=equipment-change`。

<a id="axe-equip-draw-side"></a>

- [x] **单手斧 equip 抽刀侧与游戏世界不一致——2026-11-29 用户确认关闭（v137，`20b14bf`）**
  - **最终根因（两层）**。①世界的行为图（Smooth 补丁后的 0_master）按武器类型路由 equip：生成器引用 `Animations\Axe_Equip.hkx`/`Axe_Unequip.hkx`（匕首 `Dag_*`）——F7 源时间线抓到世界 equip 实际播放 clip 名 = `Axe_Equip.hkx`（[v135-f7-world-pose](CharacterPanel-v135-f7-world-pose-20261128.log)）。面板此前查通用 `1hm_equip.hkx`，同一个 OAR 层给出不同答案（Smooth 1hm Equip Base 左腰拔；左手法术时 DAR 16031907 背拔）。②v136 把 typed 名字加进了查询列表但没加进 OAR 缓存种子列表 `panel_base_animation_names()`——缓存条目按种子预建、`resolve()` 只解析命中种子键的表条目 → 缓存无条目 → `find` 落空回落（[v136-axe-retest](CharacterPanel-v136-axe-retest-20261129.log)：查询行 bases 含 `Axe_Equip.hkx` 而接受行仍 `1hm_equip.hkx`）。③v137 把 policy 移至 action.h 并将六个 typed 名字补进种子列表。
  - **判定证据（[v137-axe-final](CharacterPanel-v137-axe-final-20261129.log)）**。斧 equip 接受行 `original='Animations\axe_equip.hkx'` → `…Smooth Moveset - Axe\Axe Equip Base\Axe_equip.hkx`（`status=replacement`，右腰拔 = 世界资产）；unequip `original='Animations\axe_unequip.hkx'` `status=base`——世界同样播 `Axe_Unequip.hkx`（F7 实证），两侧一致。用户目视确认 2026-11-29。
  - **历史假设存档**：v133 的"原版 typed 名（`1HM_EquipAxe` 等）"理论已证伪——该补丁图运行时不问这些名字（F7 实锤），由上述最终根因取代；以下旧判据文本保留不改写。
  - **旧判据（v133，已被取代）**。离线行为图 dump 证明原版图按武器类型引用 `1HM_EquipAxe.hkx`/`1HM_EquipDagger.hkx`/`1HM_EquipMace.hkx`（unequip 同理），没有任何 OAR 包发布这些名字的替换资产 → 世界播**原版 typed 资产**；面板此前查询通用 `1hm_equip.hkx`，命中 Smooth `1hm Equip Base`（左腰拔）→ 分歧。v133 把 typed base 前插进单手 equip/unequip 查询（equip 用当前右手武器类型、unequip 用被移除武器），pending 效果刷新复用原解析 base 名。面板侧历史事实（[v131 日志](CharacterPanel-v131-handoff-20261128.log) request=5）：面板 OAR 查询命中 `Smooth Moveset - 1hm\1hm Equip Base\1hm_equip.hkx`（`variant='none'`），背挂/双持/盾类候选全被 `IED_GearNode*` 条件拒绝。

<a id="cs-hair-self-shadow"></a>

- [x] **不同地点开背包时，面板头发亮度不同——2026-11-28 用户 A/B 实测确认，后置到渲染线**
  - **结果**。关闭 Community Shaders Hair Specular 的 `Enable Screen-Space Self Shadow` 后两地亮度差消失；差异确由头发自阴影采样游戏场景深度引起。修复方向（面板原生绘制被 CS 接管 / 深度绑定策略）归入后续渲染工作包，本项不再阻塞。原始判据文本保留不改写。
  - **待验证假设**。面板的原生材质绘制可由 Community Shaders 接管。若头发实际启用了 Hair Specular 自阴影，它可能采样游戏场景深度，把背景物体算成头发的遮挡。当前面板的深度纹理用于自身的遮挡测试。 [CS 着色器接管](https://github.com/community-shaders/skyrim-community-shaders/blob/v1.9.1/src/Hooks.cpp#L145-L190) · [自阴影计算](https://github.com/community-shaders/skyrim-community-shaders/blob/v1.9.1/features/Hair%20Specular/Shaders/Hair/Hair.hlsli#L237-L268) · [CS 深度绑定](https://github.com/community-shaders/skyrim-community-shaders/blob/v1.9.1/src/State.cpp#L1048-L1049) · [面板深度设置](../../src/render/dx11/d3d11_util.cpp#L440)
  - **A/B 对照**。记录 Community Shaders 版本和 Hair Specular 设置。若已启用 `Enable Screen-Space Self Shadow`，在原先一亮一暗的两个地点各开一次背包。临时关闭这一个开关后，在同样两处各复测一次。四次用同一发型、装备和取景，在相近的待机姿势下截图。同一地点的两次尽量使用相同的游戏时间和天气。 [测试开关](https://github.com/community-shaders/skyrim-community-shaders/blob/v1.9.1/src/Features/HairSpecular.cpp#L65)
  - **记录**。保留四张截图和对应的 `CharacterPanel.log` 时间点。启用 `DetailedAnimationTrace=true` 可用 `SCOPY PLACEMENT` 对照面板锚点。另核对 `CP-LIGHT` 是否有 `ledger shell dropped`，以及开包前是否已重新取到三个灯光条目。
  - **判据**。关闭后若两个地点的亮度差明显缩小，说明自阴影参与了差异。要确认遮挡来自游戏场景，需核对头发绘制时实际采样的深度纹理，CS 1.9.1 对应 `t17`。若差异仍在，记录脸部或装备是否也随地点变亮变暗，用于判断场景环境光和面板灯组的影响。

<a id="stock-dac-inventory-loop"></a>

- [ ] **原版 DAC 能否在暂停的背包内自行推进 Smooth Start → Loop**
  - **对照档**。两档都保留原版 DAC、Smooth Moveset、OAR、原始角色效果观测及预览查询的驱散修正。A 档走现有链路。B 档关闭 PlayerPanel 的待机预置和 HKX 注释转发，继续推进预览时钟和查询 OAR。现有 INI 没有对应开关，需在上机前准备能切换两档的测试构建。
  - **操作**。两档分别从同一存档开始，使用相同的模组配置，并设 `IndependentGraph=off`、`DisplayPose=false`、`DetailedAnimationTrace=true`。打开背包并换成弓，保持菜单暂停，至少等过 Start 片段上的 `Smooth_Loop` 注释时点（v130 的弓为 2.333 秒）。记录换装前后 `802`、`804` 是否有未驱散实例，以及面板的 DAC 调用和 `ANIMATION PANEL … accepted` 选片序列。 [v130 弓换装基准日志](CharacterPanel-v130-trackdiag-20261127.log)
  - **判据**。A 档先复现 Start → Loop。B 档要确认面板的两条主动调用均未执行，并观察到同一次换装中原始角色新出现未驱散的 `802`，随后面板接受 Loop，整段发生在关闭背包前。入场就有的 `802` 或直接选中 Loop 不能证明相位推进。
  - **结果用途**。B 档在菜单内始终未产生新的有效 `802`，说明这次场景仍需要主动推进相位。若 `802` 已产生但 Loop 未选中，检查 OAR 的拒绝条件。B 档复现完整链路时，再评估这次覆盖的武器族能否省去主动转发。

<a id="ied-unequip-placement"></a>

- [ ] **IED 旧挂点用于 Unequip，并在结束或再次装备时清除**
  - **准备**。使用带 IED 历史挂点兼容的构建，设置 `IndependentGraph=off`、`DisplayPose=false`、`DetailedAnimationTrace=true`。装备一把已知 IED 挂点的单手斧，再打开背包。启动日志应有 `OAR IED historical placement available`。
  - **正常卸下**。卸下斧头并让 Unequip 播完。确认该次查询的 `OAR IED PLACEMENT ... source=historical` 记录了卸下前的武器 FormID、手位和挂点。随后确认同一请求出现 `cleared=unequip-complete`。记录最终接受的 Unequip 片段，后续待机应使用当前装备上下文。
  - **中途换装**。重新装备斧头并复现历史挂点读取。在 Unequip 播完前装备另一把武器。确认新请求记录 `cleared=equipment-change`，其 Equip 和后续待机均使用新装备，旧斧的挂点没有再用于新请求。若这一轮没有读到历史挂点，保留日志用于定位，清理验证仍待复现。

<a id="bow-equip-track-mapping"></a>

- [x] **弓 Equip 轨道回退与手部姿势——2026-11-28 v135 关闭**
  - **结果**。v135（`995d05c`，resolver 内部夹取）后面板接受 Gunslicer `Bowow_equip.hkx`（`ANIMATION PANEL … status=replacement`、`asset ready mapping=identity-clamped-overflow tracks=116`），目视与游戏世界一致（用户确认）。世界侧证据：用户在世界拔弓后 1 秒内开包，`ANIMATION WORLD` 快照 3 行 `oar-path='…Gunslicer Animations OAR\Bowow_equip.hkx'` ——世界 equip 资产即 Gunslicer，与面板同一资产。v130 报告的错位根因（写 per-component scale）由 d15cb3d 关闭，v132/v134 的回退/裁剪路线撤销，最终形态 = [audit25](../../behavior-graph-construction-audit.md#audit25) 恒等夹取。
  - **判据原文保留**（历史不改写）：
  - 保留 v130 使用的 Gunslicer 和 Smooth 配置。开启 `DetailedAnimationTrace=true`，保持 `DisplayPose=false`，在背包里切换为弓。
  - 同一装备请求应记录 `SCOPY PUPPET resolve … reason=scale-track-section`（`hkx-tracks=242`、`skeleton-bones=116`、`transform-tracks=97 skipped=145`），`ANIMATION PANEL` 接受 Gunslicer `Bow\bow_equip.hkx` 且 `status=replacement`（v131 及以前为回退 base；v132 起走 transform 前缀）。若出现 `reason=unmapped-track-overflow`，说明 mask 布局判读失败，保留日志定位。
  - 观察整段 Equip 的左右手、前臂和弓挂点，并确认随后回到待机。分别记录动作是否变形和 Smooth Start → Loop 是否发生。 [v130 对照与修复范围](equip-track-overflow-20261126/README.md)
  - **同片段旋转和平移对照**。保留同一份 Gunslicer 资源和骨架配置，开启 OAR。在 `IndependentGraph=off`、`SourceTimeline=off`、`SamplingLiveness=on`、`K5FullSample=true` 的测试档里，关背包，按 F7 开启源图捕获，然后让原始角色拔弓。保存 OAR 实际替换路径、源侧 CPK5 捕获及日志。先核对绑定表与片段时钟，再把同一时点的原生姿势与 v130 的 `POSE MAP`、`incoming-local` 对照。原生混合与 IK 参与的帧需结合其输出阶段判读。 [源图采集入口](g5-ver-formal-20261122/README.md)

<a id="idle-loop-20261123"></a>
## C-IDLE v1 契约（2026-11-23，2026-11-25 关闭：定为已知限制）

产品缺陷 `idle-start-replay` 的预注册契约：[idle-loop-contract-20261123](idle-loop-contract-20261123/README.md)。取证依据 `CharacterPanel-animation-repair-20261023-2253.log` 的 31 次时钟边界决策（20 `accepted-same-asset` / 11 `accepted-handover`）与 `variant_state.h` 静态审计（`dwell`/`seek_dwell` 零调用点）。判据 CI-P1..P8 + CI-R1，**从未实现**（契约已按方向 C 关闭，判据文本保留不改写）。**2026-11-23 离线证伪**：§二 方向（接线 `dwell()`）被引擎无关实验推翻——`dwell()` 会让待机永久卡在入口段；根因改由 DAC 裁定通路追溯（Start/Loop 由 DAC 标记经 `HasMagicEffect` 判决）；已确证：`Smooth_loop` 施法完成（rev 4→5）后边界重查仍 `accepted-same-asset`，三个候选断点未验证。见契约 §7.3–7.4；回归护栏 `tests/idle_dwell_policy_test.cpp`（7 例）。

**2026-11-24 上机取证**：[v127 记录](idle-loop-v127-session-20261124/README.md) · 日志 [CharacterPanel-g6idle-displaypose-off-20261124.log](CharacterPanel-g6idle-displaypose-off-20261124.log)（1,424,942 B，`a2c6cebb…`）。两条独立结论：①**`DisplayPose` 决定面板动画来源**——`true` 走候选图 `poseLocal`（不含 OAR 替换，显示原版动作）、`false` 走控制器合成（显示 Smooth 动作），证据为 `reason=boundary` 计数 0 vs 36；②**Start 驻留缺陷在 v126 上复现**——5 族 36 次边界中 `2hm` / `2hw Axe` / `1hm`（换装后）连续驻留 `* idle Start`，用户目视一致。**撤回**契约 §7.6 的 priority 归因（同一标记状态下 1hm 选 Loop2、2hm 选 start，两种 priority 方向都解释不通）；**保留** `801` 常驻（20/20 快照，`805` 出现 0 次）。修复三方向（A 面板侧驻留 / B 补派 off / C 记录限制）均未验证。

**2026-11-25 正常游玩相位采样（C-WORLD v1）**：[契约](world-phase-probe-contract-20261125/README.md) · [run 1 判读](world-phase-20261125/README.md) · 日志 [CharacterPanel-worldphase-run1-20261125.log](CharacterPanel-worldphase-run1-20261125.log)（103,124 B，`8dcfe5f7…`）。新增只读逐帧探针 `WorldPhaseProbe`（复用 `smooth_marker_report()`，250 ms/行，面板外亦可采样）后实测：**`801`(`mag_start on`) 在正常游玩中同样不被清除**——722 行采样中 `phase=both` 401（801 与 802 并存）、`unknown` 297、`start` 24、**`loop` 0**；两次拔刀时间线同构（`start` 约 3 秒 → `both` 持续到收刀）。按契约 §三 预注册规则裁定：**世界与面板的 `801` 状态一致，"卡 Start"不能用"面板缺清 801 机制"解释**。据此**否决方向 B**（补派 `sp_start off` 会创造世界不存在的状态）；方向 A 的依据变为"修正 OAR 在面板上下文中的判定差异"，需先解释差异来源；方向 C 依据增强。**边界**：探针只测标记、不测 OAR 选择结果，故不能据此断言面板行为正确——世界与面板在 `both` 状态下选择不同这一点仍待解释。**2026-11-25 收尾**：C-IDLE 契约按方向 C **关闭并定级为已知限制**（[契约 §十](idle-loop-contract-20261123/README.md)），否决方向 B、不实施方向 A；重启所需的唯一实质问题与最小取证已记录。安装位配置清理为 `DetailedAnimationTrace=false` + `WorldPhaseProbe=false`（INI `ecb2f912…`），保留 `DisplayPose=false`（面板显示 Smooth 动作）。

<a id="verification-instrument-retirement-20261126"></a>
## 独立行为图探针退役（2026-11-27）

已退役源图事件与变量写入探针、旧帧跟踪、固定时间采样和已完成的候选姿势与片段探针。仍可用的独立图功能、配置变化及清理前的源码版本见[退役记录](verification-instrument-retirement-20261126/README.md)。

<a id="equip-track-overflow-20261126"></a>
## 弓 / Axe equip 姿态错位取证（2026-11-26）

[离线取证](equip-track-overflow-20261126/README.md) · [v130 上机步骤](equip-track-overflow-20261126/v130-run.md)。用户报告背包内切至**弓**或 **Axe** 时，Equip 动画期间部分骨骼出现错误矩阵。

**离线结论**：HKX 解包显示 Gunslicer 的 `Bow/bow_equip.hkx` 有 **242** 条原始变换轨、`Sword/1hm_equip.hkx`（Axe 走这条）有 **156** 条，而骨架只有 **116** 根骨；其他模组同名 `bow_equip.hkx` 均为 99 轨。所有资产（含正常的）`transformTrackToBoneIndices` 都为空，故 `identity-unverified` 是常态。运行时按 `min(track_count, bone_count)` 截断成 116，把前 116 条轨道当 116 根骨骼写入 → 错位。

**已排除**：`Belly`/控制骨解析失败（未解析项是跳过，不写矩阵）、名字映射错（`POSE MAP` 自洽）、mask 过滤（`e_full_body` 放行）。

**v130 诊断**：`asset ready` 增加 `hkx-tracks` / `skeleton-bones`，确认引擎实际读到的原始轨道数；已部署，待上机。

<a id="v128-dac-dispel-20261126"></a>
## v128 DAC 驱散修正上机（2026-11-26）

[判读](v128-dac-dispel-20261126/README.md) · 日志 [CharacterPanel-v128-dispel-20261126.log](CharacterPanel-v128-dispel-20261126.log)（3,027,659 B，`5b3aac23…`）。构建 `…-v128-dac-dispel-20261126-3e61d42b61-…-20261126T142302Z`（DLL `164EACEA…` / PDB `8ADC5234…` / INI `91ACF06F…`），首行 `SCENEGRAPH BUILD` 核对一致。

**结果**：10 个 request / 27 次面板选择中 **8/8 可判定武器族完成 Start → Loop**，含 v127 记录为「卡 Start」的 `2hm`、`2hw Axe`、换装后 `1hm`；法杖族 idle 走空 `logical`（原版 `staffright_idle.hkx`）不可判定。

**判据修订（重要）**：部署时预注册的 `cause=effect-correction-change` 本轮 0 次，经代码复核该字段对「修正是否生效」无鉴别力——managed 效果被驱散时同时退出 signature（只哈希 `managed && !dispelled`）并进入 corrections，那一步必报 `effect-signature-change`。改用 `ANIMATION PANEL` 选择序列。**未证**：修正无独立日志点，改善属相关性；`both` 状态下 OAR 上下文分歧仍未解释；最小取证方案（给排除分支加门控日志）记在判读 §4.3，本轮未实施。

**运维事实**：部署前的 v126 回退备份随整个 `dist/` 目录丢失且 git 无法恢复（`/dist/` 被忽略）；`build/Release/` 现为另一未记录产物 `9736D324…`。详见判读 §六。

<a id="g6-20261123"></a>
## G6 运行日志与契约索引（2026-11-22/23）

G6 四轮（G6-A 生命周期 → CON v1 证伪 → CON v2 两域 → CON v3 三域）的契约目录与运行日志，判定入口见 [C-G6 v1](g6-contract-20261122/README.md) 与 [C-G6-CON v3](g6-con-v3-contract-20261122/README.md)。日志字节数与 SHA-256 均为工作树（CRLF）身份。

| 轮次 | 构建 | 契约目录 | 运行日志（字节 / SHA-256） |
| --- | --- | --- | --- |
| G6-A run 1 | v123 | [g6-contract-20261122](g6-contract-20261122/README.md) §九 | [CharacterPanel-g6-candidate-20261122-2236.log](CharacterPanel-g6-candidate-20261122-2236.log)<br>1,695,086 / `2f7bd373b8856c1442c1270d79120cb017285d3dd3d4acc6663b0625ab51f5f1` |
| G6-A run 2（P2 域切换） | v123 | 同上 §十 | [CharacterPanel-g6-candidate-20261122-2nd.log](CharacterPanel-g6-candidate-20261122-2nd.log)<br>746,140 / `0831cb2fcf8b6d6714311b305e44c9b12d7cab485b5c240e01c0dec79f7c3a3d` |
| CON v1 run 1（仅变量，证伪） | v124 | [g6-con-contract-20261122](g6-con-contract-20261122/README.md) | [CharacterPanel-g6con-20261122.log](CharacterPanel-g6con-20261122.log)<br>1,434,993 / `e427897f606b0c45878053bf3c8e0c8ce2ba746c88f86aea2703d184cb6ddd61` |
| CON v2 run 1（两域成立） | v125 | [g6-con-v2-contract-20261122](g6-con-v2-contract-20261122/README.md) | [CharacterPanel-g6conv2-20261122.log](CharacterPanel-g6conv2-20261122.log)<br>1,625,435 / `dda1713eaba829ba72a3f98af36502d200f8595b7bbf7554eaccdcc91c6b39af` |
| CON v3 run 1（三域成立） | v126 | [g6-con-v3-contract-20261122](g6-con-v3-contract-20261122/README.md) | [CharacterPanel-g6conv3-20261123.log](CharacterPanel-g6conv3-20261123.log)<br>1,755,832 / `a248a4bb2f5a4b23f6ebb2a888a5bba8de9bfe73be335defd9ba87a88ba81fc2` |

魔法域取证会话（`SourceEventCapture=on` 源侧档）的事件名落定记录于 [C-G6-CON v2 §九](g6-con-v2-contract-20261122/README.md)，其日志并入上表 v2 轮次目录；该会话无独立归档日志。

<a id="retired-20261118"></a>
## 2026-11-18 退役与恢复

测试状态以[测试结果总览](test-results-20261118.md)为入口。7 份会话总结已并入总览，6 份已被有效重跑覆盖的无效或不完整日志从工作树移除。逐轮结果仍可在下表对应的证据入口查看。

固定恢复基线为 `f937d350c518092bb5d4efd8b4759d335ffecb67`。下表以 `docs/diagnostics/` 为路径前缀，Git blob 是仓库内容身份。日志另记清理前工作树字节数与 SHA-256。

| 原会话总结 | 归并入口 | Git blob |
| --- | --- | --- |
| `session-summary-20261114.md` | [控制 B 与 K1 普查](test-results-20261118.md#g5-qualification) | `e52df5d8d61252d6532f77e1691be6a4a1d7f447` |
| `session-summary-20261114-k2c1c2.md` | [资源与初态资格](test-results-20261118.md#g5-qualification) | `7c1e36a1243c1112de7c4714dc9efde93543b102` |
| `session-summary-20261114-k6.md` | [K5/K6 仪器资格](test-results-20261118.md#g5-qualification) | `93cc57c27c2afa8f415a2e93a8f70733cee4852c` |
| `session-summary-20261115-gate4-cal2.md` | [CAL2 与门 4](test-results-20261118.md#calibration) | `5dfde78fa979fd4ccaf20b5120095377f7083401` |
| `session-summary-20261115-cal1b.md` | [CAL1 与门 4 冻结](test-results-20261118.md#calibration) | `51210cf8f0e6f47a96c7feb35b24693c32292045` |
| `session-summary-20261115-track2.md` | [Track 2 同资源资格](test-results-20261118.md#g5-qualification) | `cc773254d2e619df1eb02dda9a44955d4de1d900` |
| `session-summary-20261117-g5-state.md` | [门 5 与状态探针](test-results-20261118.md#formal) | `faef9ea1435a18da05d8221f0b4cd80b72a67403` |

| 原日志 | 退役依据 | Git blob | 工作树字节数 / SHA-256 |
| --- | --- | --- | --- |
| <a id="retired-g3-v40"></a>`CharacterPanel-g3a-v40-hotkey-20261029-0021.log` | F7 落入重捕获分支，没有时间线样本。v41 修正并通过。 [试验记录](../build.md#v41-f7-gated-on-the-panel-state-2026-10-29) | `0f77589ff1442eeba1aa1572764a3fa576a876bd` | 4,035 / `e6c623a76eaddc68b0458d99d0163be632b303e1a102e280c38fe09d97a15eb3` |
| <a id="retired-g4-v64"></a>`CharacterPanel-g4c1-attempt1-source-identity-20261102-2321.log` | v64 首个采样帧因图身份不一致中止，未取得正控。 [试验记录](../independent-behavior-graph.md#c-g4-c1-concurrent-events) | `535d72f0961540995e93b9aa8a4b702c177385c2` | 137,183 / `f296c34815aa8d12fb96f95f6794944fd47c8fc5ee9e47873899b5328a3cd3f9` |
| <a id="retired-g4-v65"></a>`CharacterPanel-g4c1-attempt2-wrong-graph-20261102-2338.log` | v65 观察到错误图，正确源图由后续轮次验证。 [试验记录](../independent-behavior-graph.md#c-g4-c1-concurrent-events) | `9ada5f0f74ea5b630bae08aa3e26f9ce196f5846` | 137,435 / `8a47831169ede2f5f86d4971b0bdce0b1c09e02bf792028569ee8e1c3b517399` |
| <a id="retired-g4-v69-single"></a>`CharacterPanel-g4c1-v69-attempt1-single-dispatch-20261104-2336.log` | v69 首轮缺卸下配置，只有一次派发。第二轮覆盖双派发并通过。 [试验记录](CharacterPanel-g4c1-v69-attempt2-two-dispatch-20261105-0001.log) | `4240c40e9a3678b8c0aff82fe042411581fe775b` | 58,897 / `0bfa8712910619b1a30e37d1b22528de46a0f9bac66d400e21e894ef3aab5926` |
| <a id="retired-k1-v101a"></a>`CharacterPanel-g5k1-source-census-v101a-run1-20261114-1420.log` | 8 次上限在装备段耗尽，未覆盖卸下。局部资源读数已登记，v101b 通过完整普查。 [试验记录](g5-k1-census-20261114/README.md) | `65773785562ebec4288ff6b0becdbd2c7c115300` | 89,988 / `75bc8c3bf36da3ecee9e1885e0a1f03b0b8e51efcda4ea3ed29812c0e459c843` |
| <a id="retired-track2-run0a-2"></a>`CharacterPanel-g5track2-census-inject-run2-20261115-0054.log` | Track 2 的 Run 0a 第二次测试场景不符且有 4 个面板窗口，未进入批次。第三次通过。 [试验记录](g5-track2-20261114/README.md) | `7e10f031c4949733a9ac8f543420c0eb02a4e46c` | 218,278 / `1ea1b1ba86aea126ee37b6fe55e93f8a3fa6e0d2998f2844f9a7ea5a6b0d914f` |

从仓库根目录只读查看原件，例如下列命令。若需要恢复日志字节，按 Git blob 和工作树换行规则分别核对。

```powershell
git show 'f937d350c518092bb5d4efd8b4759d335ffecb67:docs/diagnostics/CharacterPanel-g4c1-attempt2-wrong-graph-20261102-2338.log'
```

## 2026-11-04 历史记录

更新：2026-11-04。G1/G2 有界通过，G3-A 与 G3-B/F 相位回放保留；G4 A/B 保留、C 与旧 typed-setter 零读数受 [audit30](../behavior-graph-construction-audit.md#audit30) 仪器缺陷影响，修复后待重跑。v67/v68 已有源采样入口活性和多个采样 tid 的记录，但 **E1 完整证据未闭合**；63856 是场景应用入口，不能称 poseLocal 末写或输出完成。本轮修复跳板、多生产者传送和关闭对账，尚未部署/上机，详见 [E1 当前边界](../independent-behavior-graph.md#g5-e1-evidence-repair)。最新记录安装 v68，最近记录 INI dormant，本轮未重验安装。E1 剩余完成点/寿命/同代快照仍需取证，E2/E3 尚未开始；G5 门 1 NOT_READY、未冻结/未通过，G6 待验，装载 teardown NO-GO。

## 本次退役范围与理由

只从工作树移除下列四份 S4/S5 settled-variable 负运行日志；其写入成功但相位不动的结果已有日期摘要，后续 A1/S6/F 已解释并验证成功事件路线。共 **289,377 个 CRLF 工作树字节（约 283 KiB）**；Git 历史未清除，不隐藏复制、不合成新日志。退役不撤销负结果，也不把曾经的假说升级为当前机制结论。

不可变恢复提交：`ae5dac28356d0ebb1a5fd754ddb4882a8dae26f3`。删除前逐份校验工作树 SHA-256/字节数、该提交中的 blob/OID、LF blob SHA-256/字节数，以及工作树只做 CRLF→LF 后与 blob 完全相等。

## 原工作树身份（CRLF）

| 文件 | 字节 | SHA-256（完整） |
| --- | ---: | --- |
| [CharacterPanel-g3bs4-r1-bequipequip-20261031-1645.log](#g3bs4-r1) | 72,238 | `685ed235ad76e53569cfa120ce74db5a3cefc02781e8b5978c4cff3138d6f319` |
| [CharacterPanel-g3bs4-r2-isunequipping-20261031-1707.log](#g3bs4-r2) | 72,231 | `985f210e7b799db013ab2a3c92d24f490b64d3c272f044c0773d17f43566598e` |
| [CharacterPanel-g3bs4-r3-pitchmanualoverride-20261031-1739.log](#g3bs4-r3) | 72,261 | `54436ac55a7ed5c89dc03d05136f58dd3473adf80792d9e8b77d08874bd52beb` |
| [CharacterPanel-g3bs5-two-write-20261031-1753.log](#g3bs5) | 72,647 | `c387aa9a319bf8b477b400847a9d1fe701aa107d530e191e2124a62dc2fc5c1d` |

## 不可变 Git blob 身份（LF）

| 文件 | 字节 | SHA-256（完整） | Git blob OID（SHA-1） |
| --- | ---: | --- | --- |
| [CharacterPanel-g3bs4-r1-bequipequip-20261031-1645.log](#g3bs4-r1) | 71,875 | `26de0f7a07c0b02eb9329e0fce8ba224f525fc038399cb813cb63fb16cb42fe1` | `55b6f8f45da4ef92b2ad908ba6683d277d7df557` |
| [CharacterPanel-g3bs4-r2-isunequipping-20261031-1707.log](#g3bs4-r2) | 71,868 | `06f5eea504d9cc96d226d2b413ad5120b9eeb19f3c7a8967e2134171914baee8` | `c31b605242e010068c49439d6463c529692d7eb4` |
| [CharacterPanel-g3bs4-r3-pitchmanualoverride-20261031-1739.log](#g3bs4-r3) | 71,898 | `b11078a5b4648af55b70f43918930f1d282ed52f98393d43cc41ab5886bbc6ba` | `f4c0a443ceeb007e003ae05d0c2611fba3c377d7` |
| [CharacterPanel-g3bs5-two-write-20261031-1753.log](#g3bs5) | 72,281 | `727c3bf970ba4e471f5771798e0e0eade280e8fa6465050c33e5830765fc72e1` | `ad2db9c5dfb8a76a0757773b2dca905035bc947e` |

CRLF 工作树与 LF Git blob 是两套不同字节身份。`git show` 查看原 blob；将来 checkout/restore 时 Git 的换行转换或终端重定向可能改变字节哈希，不可拿 LF 哈希直接校验 CRLF 文件，也不可将 OID 当 SHA-256。

## 逐轮结果与稳定入口

<a id="g3bs4-r1"></a>
### S4 r1：bEquipUnequip（2026-10-31 16:45，v55）

[日期摘要](../independent-behavior-graph.md#c-g3b-s4-unequip-variable)：settle 第三次复现，target49/settled63、nodes111；BOOL setter true、readback1，121 点保持1，但 default 恒1、nodes111、运动119/119、source-drift=none。只否定该时机的单变量写入。

<a id="g3bs4-r2"></a>
### S4 r2：IsUnequipping（2026-10-31 17:07，v55）

[日期摘要](../independent-behavior-graph.md#c-g3b-s4-unequip-variable)：settle 第四次复现；BOOL 写成功/读回1且121点保持1，default1/nodes111、运动119/119、source-drift=none。镜像变量的该时机单写未触发卸下；17:01 未开面板会话不构成判定。

<a id="g3bs4-r3"></a>
### S4 r3：PitchManualOverride（2026-10-31 17:39，v55）

[日期摘要](../independent-behavior-graph.md#c-g3b-s4-unequip-variable)：settle 第五次复现，类型实测 BOOL；写成功/读回1且121点保持1，default1/nodes111、运动119/119、source-drift=none。三名单写阶梯全负，按预注册停止，不证明所有外部输入无效。

<a id="g3bs5"></a>
### S5：两写合取（2026-10-31 17:53，v57）

[日期摘要](../independent-behavior-graph.md#c-g3b-s5-two-write)：settle 第六次复现（target49/settled63、default1/nodes111）；先 INT32 iRightHandEquipped=1，再 BOOL bEquipUnequip=1，setter 均 true、readback 均1且121点持久，default1/nodes111、source-drift=none。只否定该时机两写合取；后续成功事件路线见 [S6](../independent-behavior-graph.md#c-g3b-s6-unequip-event-retry)/[F](../independent-behavior-graph.md#c-g3b-f-full-replay)。

## 只读恢复查看

从仓库根目录执行以下命令可查看每份不可变 LF 原文，不修改 HEAD、index 或工作树：

```powershell
git show 'ae5dac28356d0ebb1a5fd754ddb4882a8dae26f3:docs/diagnostics/CharacterPanel-g3bs4-r1-bequipequip-20261031-1645.log'
git show 'ae5dac28356d0ebb1a5fd754ddb4882a8dae26f3:docs/diagnostics/CharacterPanel-g3bs4-r2-isunequipping-20261031-1707.log'
git show 'ae5dac28356d0ebb1a5fd754ddb4882a8dae26f3:docs/diagnostics/CharacterPanel-g3bs4-r3-pitchmanualoverride-20261031-1739.log'
git show 'ae5dac28356d0ebb1a5fd754ddb4882a8dae26f3:docs/diagnostics/CharacterPanel-g3bs5-two-write-20261031-1753.log'
```

## 继续保留的关键证据

- 所有崩溃日志、关键通过/边界和原视觉证据均保留；没有执行其它日志删除。原始日志应与匹配工件/设置及[日期运行记录](../independent-behavior-graph.md#verification-matrix)一起判读。
- E1/E2/E3 保留源观察路由及负结果的边界，防止把“未观察”推广为全路由不存在；[S6](CharacterPanel-g3bs6-unequip-event-retry-20261031-2123.log)/[F](CharacterPanel-g3bf-full-replay-20261031-2138.log)保留正确事件与完整相位回放的直接证据。
- G4 [A](CharacterPanel-g4a-oar-context-20261031-2258.log)/[A2](CharacterPanel-g4a2-clip-identity-20261031-2330.log)/[A3](CharacterPanel-g4a3-scan-anchor-20261031-2345.log)、[A/A v1](CharacterPanel-g4b-aa-baseline-20261101-2355.log)/[A/A v2](CharacterPanel-g4b-aa-v2-20261101-2358.log)/[B+C](CharacterPanel-g4bc-run-b-20261101-0028.log)全部保留，供重核明细 cap、numeric72/类型7、关闭的源事件捕获、基线方差和装备族选择范围。
- 更早的144份文档清理有独立的[历史来源/恢复索引](../history-sources.md)，恢复提交不同，不与本次四日志混用。


## C-G5-E1 首轮运行日志（2026-11-04）

> 原件哈希与字段保留；旧 `completion` 实为 63856 应用入口，完整 E1 收官解释已撤回。当前修复与补证要求见 [E1 边界](../independent-behavior-graph.md#g5-e1-evidence-repair)。

- [CharacterPanel-g5e1-liveness-first-20261104-0010.log](CharacterPanel-g5e1-liveness-first-20261104-0010.log)（221,958 字节，SHA-256 b5318dcb1e56bd625914b179f2467c6bd23cb60216e2279062572fe1a61bf6d6）：v67 SamplingLiveness=concurrent 窗口，00:12:00.333 武装、00:12:20.345 到期（995 帧）。判读、计数与两条独立事实见[首轮运行](../independent-behavior-graph.md#c-g5-e1-run1)；原文保留，不改写。

- [CharacterPanel-g5e1-liveness-on-mode-20261104-0021.log](CharacterPanel-g5e1-liveness-on-mode-20261104-0021.log)（5,669 字节，SHA-256 c0a07a8559c2729611e7c521a98c56905bd10fc4f242ee164f03991d16bc7635）：v67 SamplingLiveness=on，游玩态 F7 窗口 19.99 s / 748 帧，引擎本地循环调用 63589 共 161,006 次、`flag=0`。判读见[补充运行 A](../independent-behavior-graph.md#c-g5-e1-run2)。

- [CharacterPanel-g5e1-liveness-v2-resumed-20261104-0031.log](CharacterPanel-g5e1-liveness-v2-resumed-20261104-0031.log)（291,454 字节，SHA-256 603115178c0dc56747e2dcc78dd0aa5c9b0955ac5ab08395e3e7f7f5730e3d6e）：v68 concurrent + resumed 窗口，display 段 461 帧后转段、resumed 段 10.03 s；pinned-engine=411、completions-pinned=411、`threads=7`、`flag=0`。判读见 [v2 运行](../independent-behavior-graph.md#c-g5-e1-run3)。

## C-G5-E1 修复版首轮运行日志（2026-11-04，v69）

- [CharacterPanel-g5e1-v69-repair-run1-20261104-2307.log](CharacterPanel-g5e1-v69-repair-run1-20261104-2307.log)（323,130 字节，SHA-256 f00960a725415822753e028a6c9923acc434574ada62ba299fa9f9e3edf07294）：v69（修复版首次上机）`SamplingLiveness=concurrent` 窗口，23:05:37.167 武装、23:05:57.167 到期（1040 帧，`reason=expired`，无转段）。新字段与关闭对账行完整：`eligible=recorded=drained=2628 missing=0 contention/full-dropped=0 transport-complete=yes`。判读见 [v69 首轮](../independent-behavior-graph.md#c-g5-e1-v69-run1)：修复版传送/对账在其覆盖范围内成立，但窗口未转段、对 Q2 无效（按预注册规则记"未检验"）。

- [CharacterPanel-g5e1-v69-repair-run2-resumed-20261104-2315.log](CharacterPanel-g5e1-v69-repair-run2-resumed-20261104-2315.log)（261,457 字节，SHA-256 ddede89bb2fefe4d835cb24bb5674c387d8d1a282ac13a2773273fa98eb629ef）：v69 两段窗口完整轮，23:15:28.432 转段（display 225 帧）、23:15:38.437 关闭；resumed 段 `pinned-engine=408` 全部 `caller=0xba3f6e`、6 工作线程、788/788 全配对、对账恒等式全零缺口。判读见 [v69 第二轮](../independent-behavior-graph.md#c-g5-e1-v69-run2)：修复版 E1 取证缺口（入口活性 + 配对 + 对账）闭合；运行后部署 INI 已恢复 dormant `27f481f5…`。

## C-G4-C1 修复版重跑日志（2026-11-04/05，v69）

- [原日志归档](README.md#retired-g4-v69-single)（58,897 字节，SHA-256 0bfa8712910619b1a30e37d1b22528de46a0f9bac66d400e21e894ef3aab5926）：修复版 58377 观察器首次过 C1 窗口（`calls=42/other-graph=42`、`events=0`、`display-close`），但 INI 派生漏掉卸下切片两键，回放只有一次 `WeapEquip` 派发、收于 readied 姿态——仪器有效、形状不完整，不构成 C 判据。判读见 [build.md attempt 1](../build.md#v69-g5e1-clean-rebuild-2026-11-04)。
- [CharacterPanel-g4c1-v69-attempt2-two-dispatch-20261105-0001.log](CharacterPanel-g4c1-v69-attempt2-two-dispatch-20261105-0001.log)（75,607 字节，SHA-256 06a743c820475631b4224e54a12cba1f2edf0ad973cdf13bd5eb8a6917f4f699）：INI 补齐 `CandidateUnequipProbe=true` + `CandidateUnequipEvent=Unequip` 后的完整两注入轮——判据 1–6 全部成立（`calls=64/other-graph=64`、源图 `events=0`、`ring-dropped=0`、`reason=display-close`），`drive-done`/`unequip-done` 六哈希第九次逐位复现（修复版仪器上第一次）。**G4-C 据此在修复版仪器上重新关闭**；判读见 [C-G4-C1 修复版重跑](../independent-behavior-graph.md#c-g4-c1-concurrent-events)。运行后 INI 恢复 dormant `27f481f5…`。

## G5-E1 v3 运行日志

- [CharacterPanel-g5e1-v70-v3-run1-20261105-2152.log](CharacterPanel-g5e1-v70-v3-run1-20261105-2152.log)（377,591 字节，SHA-256 e07e71e89017a4ef152bb518aa1f953adf485ce6daba5a352ad577ff8cfed9fa）：v70（三钩子首版）`SamplingLiveness=concurrent` 两段窗口，21:52:28.309 武装、21:52:33.692 转段（display 178 帧）、21:52:43.712 关闭（560 帧）。返回侧 hook 对 81,034 次 63856 调用全部触发、源图 383/383 同线程配对；但 `apply-paths` 全部 unclassified（R2 硬停），另有三处仪器缺陷。判读与四处修复见 [v3 §十一](../independent-behavior-graph.md#c-g5-e1-v3)；修复版 v71 记录见 [build](../build.md#v71-g5e1-v3-fix1-2026-11-06)。原文保留，不改写。
- [CharacterPanel-g5e1-v71-v3-run2-20261106-2223.log](CharacterPanel-g5e1-v71-v3-run2-20261106-2223.log)（391,487 字节，SHA-256 2a64e0a3647db5c00cec9ae52d23b40287aae7010ad011841c8befe229c894cf）：v71（v3 修复版）两段窗口，22:23:07.995 武装、22:23:15.151 转段（display 273 帧）、22:23:25.155 关闭（696 帧、resumed 10.004 s）。`apply-paths` 五路径对账 89,437 且 `un=0`，`apply-completions=63568:424` = `pinned-apply-entries`，`in-flight-max=1`、`count-over-capacity=0`、`pose-stable=yes`、`fill==cap==116` —— **R1–R7 全部满足**。判读见 [v3 §十二](../independent-behavior-graph.md#c-g5-e1-v3)；运行后 INI 恢复 dormant `27f481f5…`。
- [CharacterPanel-g5e2-a-v72-run1-20261107-2224.log](CharacterPanel-g5e2-a-v72-run1-20261107-2224.log)（392,225 字节，SHA-256 68ec7d180ec7e40f34e2588b95bf6eeace9cc9bc3eafb100e6d8dfe8919f653a）：v72（E2-A 首版）两段窗口，22:24:23.693 武装、22:24:29.572 转段（display 234 帧）、22:24:39.578 关闭（609 帧）。E1 v3 判据复现（`un=0`、376/376 配对、`fill==cap==116`）；E2-A `e2a-frames=0`（槽计数为 0、无原始值可查）。判读与 v73 诊断修复见 [E2 §九](../independent-behavior-graph.md#c-g5-e2)、[build](../build.md#v73-g5e2-a-2026-11-07)。原文保留，不改写。
- [CharacterPanel-g5e2-a-v73-run2-20261108.log](CharacterPanel-g5e2-a-v73-run2-20261108.log)（393,202 字节，SHA-256 bb22593e87e2a15871ab0967dbfc8a3bd9a064fde4b3449fe43a2a9d883d0423）：v73（E2-A 诊断版）两段窗口，22:31 关闭。`e2a` 行给出全部 276 帧 `n=0 clamped=116 slot0=116 slot1=0 w=1.000000` —— 源图整段走 fallback 分支，且计数被空槽1 卡死。E1 v3 判据再次复现（362/362、`un=0`、`p63563=9,102`）。判读与 v74 修复见 [E2 §十](../independent-behavior-graph.md#c-g5-e2)、[build](../build.md#v74-g5e2-a-2026-11-07)。原文保留，不改写。
- [CharacterPanel-g5e2-a-v74-run3-20261108.log](CharacterPanel-g5e2-a-v74-run3-20261108.log)（393,344 字节，SHA-256 abb82652b0884fd3a741fce272768f96fcdc108baffce42d13cb22179006e621）：v74（槽作用域计数）两段窗口，22:39 关闭。E2-A 首次真正比对：352 帧 / 40,832 轨、`e2a-failed=5,838`（285,824 分量的 2.04%）、`max-delta` 最高 2.0，约 130 个可见帧完全匹配；`e2a-main-frames=0`（全 fallback）。E1 v3 第四次复现（352/352、`un=0`、`p63563=8,851`）。判读与 v75 归因见 [E2 §十一](../independent-behavior-graph.md#c-g5-e2)、[build](../build.md#v75-g5e2-a-2026-11-07)。原文保留，不改写。
- [CharacterPanel-g5e2-a-v75-run4-20261108.log](CharacterPanel-g5e2-a-v75-run4-20261108.log)（394,000 字节，SHA-256 822c7e8f9c4482f6de03404cacaeb17bd22cc852c3d9f72761c3e07d19023707）：v75（归因版）两段窗口，22:56 关闭。354 帧全 fallback；`e2a-failed=9,223`、`fail-frames=260`、**`fail-ik=260`**、**`ik-ready=354`**（失败帧与 IK 门全开完全重合）；每帧 21–26 个失败、`max-delta≈0.1795`；4 条样本全在 track=6。判读与 v76 修复见 [E2 §十二](../independent-behavior-graph.md#c-g5-e2)、[build](../build.md#v76-g5e2-a-2026-11-07)。
- [CharacterPanel-g5e2-a-v77-run5-20261108.log](CharacterPanel-g5e2-a-v77-run5-20261108.log)（345,300 字节，SHA-256 dc9bf10b957ab9189055eec2352465996ba416c5f8d7df8abbad7050c6061d7c）：v77（真 58423 门）路 A 会话，00:30:07 arm、00:30:13 转段（display 321 帧）；日志在 00:30:18 截断（游戏提前退出，**无关闭行**）。195 条 `e2a` 明细的 `ik=[mode:1 count:116 global:1 root:1]` **全部一致**，101/195 帧 `mix-failed=0`。**路 A 据此关闭**：58423 门结构性恒开（`record+0x2e` 硬编码 1、全局字节无写入）。判读见 [E2 §十四](../independent-behavior-graph.md#c-g5-e2)。
