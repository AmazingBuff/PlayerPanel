# 世界侧取证：法杖与弩的 Unequip 资产（2026-12-13）

> **2026-12-14 更新**　[探针崩溃隔离条例](#probe-isolation)与[弩卸装播放方向调查](#crossbow-playback)分开执行。下文第一至六节保留 v216 当时的计划和配置，当前复测请关闭两项全局记录。

> 目的：确认 v216 对「法杖/弩的 Equip 与 Unequip 动作相同」的定性。当前证据只有
> **离线 HKX 资产引用**，没有世界侧运行时观测，因此不构成「世界侧也是如此」的结论。
> 本计划只做一件事：让世界图自己报出这两次卸装激活的片段名。

## 一、要回答的问题

| 问题 | 需要的证据 | 当前状态 |
| --- | --- | --- |
| 世界里卸下单手法杖时，世界图激活的片段是不是 `Stf_Equip.hkx`？ | `channel=clips` 出现该名字 | **缺** |
| 世界里卸下弩时，世界图激活的片段是不是 `CrossBow_Equip.hkx`？ | `channel=clips` 出现该名字 | **缺** |

两条都**不开面板**。开面板走投影路径，测到的是面板的私有图（v206 的教训）。

## 二、现有离线证据（为何有此预期）

`build/hkx-audit/0_master_v3.txt` 对实际加载的 `Pandora_Output/0_Master.hkx` 的 dump：

```
CLIP root/.../Weap_Unequip_State/mg/Weap_UnequipRoot/b/WeapDefault_Unequip/H2H_UnequipState/msg
     anim=Animations\Stf_Equip.hkx triggers=3
CLIP root/.../Weap_Unequip_State/mg/Weap_UnequipRoot/b/WeapDefault_Unequip/CrossBow_Unequip
     anim=Animations\DLC01\CrossBow_Equip.hkx triggers=5
```

节点**名字**是 Unequip，引用的**资产**是 Equip。磁盘上不存在 `Stf_Unequip.hkx` 或
`CrossBow_Unequip.hkx`（已用 `find` 在 `E:\SkyrimAE` 全盘确认，排除 Pandora 输出）。

这条只能证明「作者资产这么写」。若某个 OAR 包在运行时按条件替换成别的资产，离线 dump
看不出来。所以需要世界侧实测。

## 三、配置（已由 Agent 改好）

`E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\CharacterPanel.ini`：

| 键 | 值 | 作用 |
| --- | --- | --- |
| `[Experiment] ClipActivateWatch` | `true` | 挂钩 `hkbClipGenerator::Activate`，记录每次激活的真实片段名。`channel=clips` 通道依赖它 |
| `[Experiment] WorldEquipProbe` | `true` | 右手武器类型变化时开一个 6000 ms 的有界窗口 |
| `[Diagnostics] DetailedAnimationTrace` | `true` | 保留既有明细行 |

**已部署 DLL**：`CharacterPanel-scenegraph-v216-retained-left-crossbow-mount-20261213-ba70081ffa+dirty`，
`A5D21A73…`。设置只在 `DataLoaded` 读取一次，**改完必须重启游戏**。

## 四、操作纪律（沿用 v208）

- **一次只做一个操作**，两次操作之间**停 5 秒以上**。窗口 6000 ms。
- **不要开面板**。`classify_world_equip_arm_hands` 在面板打开时返回 `kPanelOpen`，窗口不会开。
- 操作前先让角色处于**收鞘态**（`currentDefaultState=0`，不按 R 拔刀），避免与拔刀态混杂。
- 每个用例前**存档或记住当前装备**，便于复位。

## 五、用例

| # | 前置 | 操作 | 判读 |
| --- | --- | --- | --- |
| 1 | 右手装备**单手法杖**（`StaffRight_Equip` 类），收鞘态 | 在背包/快捷栏卸下法杖，**不开面板** | `channel=clips` 出现 `Animations\Stf_Equip.hkx` → 世界侧确实复用 Equip 资产 |
| 2 | 右手装备**弩**，收鞘态 | 卸下弩，**不开面板** | `channel=clips` 出现 `Animations\DLC01\CrossBow_Equip.hkx` → 同上 |

若用例 1/2 报出的是 `Stf_Unequip.hkx` / `CrossBow_Unequip.hkx`，则 v216 的定性**错误**，
需要改投影侧的 base 选择；届时保留完整窗口日志。

## 六、判读要点

每轮保留以下行（顺序即时间顺序）：

```
WORLD EQUIP actor=... status=window-open ... hand=right event-capture=on
channel=hands t=0 ms right-kind=... left-kind=... first=1
channel=clips t=<ms> ms ring-index=... pre-window=0 graph=0x... name='Animations\Stf_Equip.hkx' clip=0x...
channel=events t=<ms> ms seq=... id=<n>(<name>) in-world-graph=1
```

- `pre-window=0` 表示该激活发生在窗口内（开窗前的残留会被标 `pre-window=1`，不可用作证据）。
- `in-world-graph=1` 表示事件确实落在这个 Actor 自己的图上。
- 同一窗口内的 `channel=clips` 可能混入 idle/locomotion 激活；**只取与卸装同时刻的那几行**。

## 七、结果（v217 run，2026-12-13 01:04）

运行身份 `…-v217-clipwatch-lock-20261213-ba70081ffa+dirty`。`ClipActivateWatch=true` +
`WorldEquipProbe=true`，窗口 6000 ms，`foreign-activations=0`。

> 判据说明：本轮 `pre-window` 标记全部为 `1`，是探针的水位线缺陷（见 §八）。因此下面的
> 结论**只用 `t=` 时间戳与 `channel=draw` 的状态转换**建立因果，不依赖 `pre-window` 字段。

### 7.1 法杖（用例 1）—— **推翻了此前的定性**

窗口 3，右手 type 9→8，法杖**装备**：

```
t=0      currentDefaultState=0                       weapon-state=0 (sheathed)
t=15     StaffRight_Idle.hkx
t=541    currentDefaultState=11   StaffRight_Equip.hkx   ← 装备，魔法域
t=541                                             weapon-state=3 (drawn)
t=871    currentDefaultState=2    StaffRight_Idle.hkx
```

法杖**卸装**：

```
t=2198   currentDefaultState=13   MRh_and_MLh_Unequip.hkx  ← 卸装，魔法域
t=2198                                            weapon-state=0 (sheathed)
t=2411   currentDefaultState=0
```

**世界侧法杖走的是魔法域（`0→11→2` 装备、`13→0` 卸装），激活的是
`StaffRight_Equip.hkx` 和 `MRh_and_MLh_Unequip.hkx`。**

这与 v216 的定性**不同**：面板此前把 type 8 当武器域走 `WeapEquip` / `Unequip`
（`Stf_Equip.hkx`，`outer_state` 10/12），而世界侧走 `Magic_Equip_State`（11）/
`Magic_Unequip_State`（13）。HKX 结构也支持这一点：

```
CLIP …/Default_State/Magic_Equip_State/mg/MagicDualReplace_ForceEquipRoot/…/StaffRightForceEquipState
     anim=Animations\StaffRight_Equip.hkx
STATE …/Default_State/Magic_Equip_State/mg/StaffRight_Equip_State id=8
CLIP …/Default_State/Magic_Unequip_State/mg/MLh_UnequipRoot/…/MRh_and_MLh_Unequip00
     anim=Animations\MRh_and_MLh_Unequip.hkx
```

而 `MRh_and_MLh_Unequip.hkx` 在磁盘上**确实存在**（此前找不到 `Stf_Unequip.hkx` 是因为
找错了名字）。所以「法杖卸装等于装备动作」这个观察，在魔法域路径下不成立——面板之所以
表现成那样，是它选错了域。

**结论：这是面板缺陷，不是原版行为。** type 8 应归入魔法域。

### 7.2 弩（用例 2）—— 确认复用片段名，播放方向待核

窗口 2，右手 type 1→9，弩**装备**：

```
t=0      currentDefaultState=0                       weapon-state=0 (sheathed)
t=505    currentDefaultState=10   CrossBow_Equip.hkx      ← 装备，武器域
t=505                                             weapon-state=2 (drawing)
t=1027                                            weapon-state=3 (drawn)
t=1970   currentDefaultState=1
```

弩**卸装**：

```
t=3433   currentDefaultState=12   CrossBow_Equip.hkx      ← 卸装，同一个资产
t=3433                                            weapon-state=5 (sheathing)
t=4352                                            weapon-state=0 (sheathed)
t=4895   currentDefaultState=0
```

世界侧两个方向记录了相同的原始片段名。离线图中也有下列引用。

```
STATE …/Default_State/Weap_Unequip_State/mg/Weap_UnequipRoot/b/WeapDefault_Unequip/CrossBow_Unequip id=12
CLIP  …/CrossBow_Unequip anim=Animations\DLC01\CrossBow_Equip.hkx triggers=5
```

独立的 `CrossBow_Unequip` 状态可以给同一文件指定不同的播放参数和触发器。v217 没有测量该节点的速度和局部时间，也没有核对最终 OAR 绑定。撤回此前“面板一致、无需修改”的结论，见[第十二节](#crossbow-playback)。

### 7.3 鉴定结论

| 问题 | 世界侧实测 | 定性 |
| --- | --- | --- |
| 单手法杖 Equip/Unequip 动作异常 | 装备 `StaffRight_Equip.hkx`（域 11），卸装 `MRh_and_MLh_Unequip.hkx`（域 13） | **面板缺陷**：type 8 被当成武器域 |
| 面板卸弩时重播装备动作 | 两个方向的原始片段名都是 `CrossBow_Equip.hkx` | **重开**。核对状态 12 的时间方向和收回事件 |

## 八、本轮探针缺陷（已修）

`pre-window` 全部为 `1`。原因：`pre_window_ring` 记的是**环的 length**（256），而判定用
`index < pre_window_ring`；`Activation_Cap` 也是 256，开窗时环已满，于是此后所有下标都
小于水位线，全部被判成 pre-window。

修复（v218）：`Activation` 增加单调递增的 `sequence`，`record` 在锁内赋值；探针改为比较
`entry.sequence <= pre_window_sequence`。索引会被复用，序列号不会。

## 九、下一步（2026-12-14 更新）

域判定已改：v219 起 `e_staff` 归魔法域（`Magic_Equip` 11 / `Magic_Unequip` 13），见 CHANGELOG。
此后面板侧仍然失败（v222–v231），原因在**选中判定**而不在域：

- v230（22:39）与 v231（23:55）两个会话里，法杖装备/卸下都落到 idle 回退
  （`no-standing-equip-activation` / `no-standing-unequip-activation`）；
- v231 会话的行给出原因：每个片段都被 `Default_Behavior` 拦下——过渡进行期间，状态机在
  活跃链上的子节点是过渡效果（`DefaultBlendResetTransition` / `DefaultBlendTransition`），
  不是状态的生成器；面板在事件派发那一帧采集，必然遇到过渡；
- 状态 8 是合成状态（选择器 + 混合），同一帧三个片段都被输出，所以修好过渡边之后还要在
  三个里取一。v232 把过渡边算作选中，并按「经过状态机最少的链」取
  `StaffRight_Equip.hkx`（深度 4；`MLh_Equip.hkx` 5、`MRh_and_MLh_Equip.hkx` 7）。
  **v232 已于 2026-12-14 00:23 上机验证通过**：请求 2 `phase=equip outcome=preferred-base`
  （`StaffRight_Equip.hkx`）、请求 3 `phase=unequip outcome=preferred-base`（`MRh_and_MLh_Unequip.hkx`）；
  同一会话在面板关闭约 3 秒后崩溃，见 §十一。

## 十、面板侧会话日志（本目录存档）

| 文件 | 版本 | sha256 | 结论 |
| --- | --- | --- | --- |
| `CharacterPanel-v230-selected-branch-20261213-2239.log` | v230 | `3663d206…a18f` | 14 请求（7 `Magic_Equip`、6 `Unequip`、1 `MagicForceEquipRight`）全失败；行里没有片段的链，无法判定是哪一项拒绝 |
| `CharacterPanel-v231-selected-path-20261213-2355.log` | v231 | `1b240869…f06` | 7 请求（4 `Magic_Equip`、3 `Unequip`）全失败；23 行 `not-selected` 全部 `active=1`、`parents=1`、`blocked-by='Default_Behavior'` |

判读入口：`grep -a "PANEL CLIP PROJECTION" <日志> | grep -a "phase=not-selected"`。


## 十一、2026-12-14 00:23 崩溃诊断（v232）

### 11.1 事实

| 项 | 读数 |
| --- | --- |
| 异常 | `EXCEPTION_ACCESS_VIOLATION`，读 `0x0`（`rbx=0`，`mov rbp,[rbx]`） |
| 故障地址 | `SkyrimSE.exe+02F77A6` = `REL::ID(20122)+0x76`（PDB 里该函数只有匿名名 `TESObjectREFR::sub`，CrashLogger 按地址拼成 `sub_2F77A6`；`SkyrimSE.pdb` 随 CrashLogger 附带，符号可直接核对） |
| 线程 | 25220，`BSJobs::JobThread`（作业线程，非主线程/渲染线程） |
| 调用链 | `TESObjectREFR::sub_2F7730` ← `RunOneActorAnimationUpdateJob+0x6e`（41453）← `FUN_140cf7af0` ← `FUN_140cf76b0` ← `FUN_140cf77b0` ← `Job_Actor_animation` ← `FUN_140cf6150` ← `StartAddress_0` ← KERNEL32/ntdll |
| 对象 | `RSP+68` = `Character*` "Scrap" `[FF00715A]`（`HLIORemi.esp`），父 cell `Folgunthur01`（`0x00015280`） |
| 面板帧 | **无**。整条栈上没有 `CharacterPanel.dll` |
| 进程运行时长 | 1:41（本会话），崩溃于面板关闭（00:23:26.690）后约 2.5 秒（00:23:29） |

### 11.2 崩溃函数在做什么

符号来自随 CrashLogger 附带的 `SkyrimSE.pdb`（GUID `E1EF81D9-BB8B-4E9D-B236-5C3281C51561`）；反汇编来自解包镜像 `SkyrimSE.original.exe.unpacked.exe`（SHA-256 `843823c1…a2b`）：

```
1402f7736  mov rsi, [rcx+0x68]        ; refr->loadedData（PDB 字段名 loadedData，偏移 104）
1402f773a  test rsi, rsi ; je ret
1402f7743  cmp dword [rsi+0x10], 0    ; 列表长度
1402f7752  cmp dword [rsi], 0         ; BSTSmallArray 的 local/heap 位
1402f7778  ...                          ; 逐元素遍历（8 字节指针）
1402f77a6  mov rbp, [rbx]              ; ← 崩溃点：元素指针为 0
1402f77a9  movss xmm0, [rbp+8]         ; 读元素 +0x08 的 float
1402f77ae  subss xmm0, <常量>          ; 减去固定量
1402f77be  ja  0x1402f7870             ; 结果 >0 → 保留，下一个元素
1402f7827  call BSTArray::RemoveElements ; 结果 <=0 → 从数组移除
```

现场可确认 `rbx=0`，故障指令读取了空地址。反汇编显示该路径遍历引用上的倒计时数组。没有转储可核实数组和槽位当时的内容，无法据此判断空地址来自释放、未初始化、并发修改或其他原因。

调用者 `RunOneActorAnimationUpdateJob`（PDB 确认）是引擎为**每个 actor** 排的动画更新作业。它在 `GetGlobalTimeMultiplier` 之后依次调用同族的 `TESObjectREFR::sub_2F75F0`、`TESObjectREFR::sub_2F7730`（本节这个）和 `TESObjectREFR::sub_2F78B0`；`2F78B0` 里能看到 `TESObjectREFR::SetupAnimationUpdateDataForReference` 同区块的 `BSAnimationUpdateData` 构造。

### 11.3 优先检验新增探针是否引入崩溃

**待验证假设 H1**　启用 `ClipActivateWatch`、`WorldEquipProbe` 中的一项或两项，会使关面板后同签名崩溃更易发生。两者都能观察玩家以外的行为图。记录器只做观察也可能改变线程时序或竞争共享内存。先隔离探针，再判断投影和第三方插件的影响。

- [v232 启动日志](CharacterPanel-v232-transition-edge-20261214-0023.log#L40)确认两项均开启。00:23:26.697 关面板触发 6000 ms 窗口，最后一条采样在 2519 ms，未见该窗口的关闭摘要。[崩溃日志](crash-2026-12-14-00-23-29-v232.log#L52)显示引擎作业线程在更新角色动画。栈上没有面板帧、对象为 Scrap，只限制当时的直接调用链，无法排除之前或其他线程上的影响。
- 此前记录的 12-13 02:08:18 事故同为 Scrap、Folgunthur、`RunOneActorAnimationUpdateJob`、同一函数内的 `+02F77A9`，早于 v232 选片改动。该次原始日志及同进程构建身份未随本目录归档，不能仅由 DLL 版本号或相邻会话确定其精确构建和开关。12-13 00:47 在片段记录器内的 `c0000374` 堆损坏另计，v217 为片段容器加了锁。
- [事件记录器](../../../src/animation/behavior_graph/world_equip_probe.cpp#L438)的 `armed/count/rows` 由全局派发回调及开窗、关窗代码共享，未见同步保护。若调用重叠，存在竞争风险。尚未证明这次事故发生过并发写入或越界。
- [片段采样](../../../src/animation/behavior_graph/world_equip_probe.cpp#L593)每帧读取[整份快照](../../../src/animation/oar/clip_activate.cpp#L470)，只跳过开窗前的序号。关面板后的 828 条 `channel=clips t=` 记录仅有 8 种 `(ring-index, graph, name, clip)` 组合，另有 95 条 `status=truncated`。重复打印会增加负载、遮住后续事件。行数不能当作激活次数，截断也不能证明内存损坏。

### 11.4 其他待排查因素

- **最具体的第三方候选是 Precision 2.0.4**，理由不是"也在动画路径上"这么泛：
  - 它在 `Character`/`PlayerCharacter` 的 vftable `0x79` 装钩子（`Precision/src/Hooks.h:18-24`），钩子里按 hitstop 缩放 `a_data.deltaTime`（`Precision/src/Hooks.cpp:146-154`）；
  - 崩溃作业在调用崩溃函数**之后**紧接着调用的 `TESObjectREFR::sub_2F78B0`，其反汇编里正是 `call *0x3c8(%rax)` 与 `call *0x3f8(%rax)`——`0x3c8/8 = 0x79`，即这个被 Precision 接管的虚槽；
  - 该函数的入参 `a_data` 就是本作业刚在 `sub_2F75F0`/`sub_2F7730` 里摸过的那份动画更新数据；`2F78B0` 开头还写线程局部状态（`gs:[..]`、`movl $0x3a`）。
  - 它源码里的 `RELOCATION_ID(40436, 41453)` 只是**未被使用的地址声明**（AE 41453 正是崩溃栈上 `RunOneActorAnimationUpdateJob` 的 ID），没有装钩子；本机加载的是 `mods/Precision/SKSE/Plugins/Precision.dll`（sha256 `b4ab4a5a…`），仓库内无本地 fork 产物。
  - 这仍不等于因果：Precision 的钩子只在 `bEnableHitstop` 且该 actor 有 hitstop 记录时缩放 `deltaTime`，不会写 `loadedData` 数组。它更像"在同一个作业里改共享输入"，而数组损坏来自别处。
- **其余候选（同会话加载列表）**：`FollowerParkour`（随从专用动画）、`BehaviorDataInjector`（向行为图注入数据）、`AnimationMotionFix`、`AnimationQueueFix`、`loki_DynamicAnimationCasting` 3.2.3、`po3_AnimObjectSwapper`，以及 Remiel 本体/ESO Scrap replacer 的骨架与生物动画替换。

<a id="probe-isolation"></a>

### 11.5 上机测试条例（新增探针与崩溃隔离）

每次加入或扩大探针后，若出现新的崩溃，先保留故障进程的日志、INI 和构建身份。把新增记录路径列为待检验因素。功能验收与稳定性分开记账，探针开启时的功能通过不能替代关闭探针的稳定性回归。

**固定条件**　沿用同一份 v232 DLL、同一存档、模组顺序、Scrap 在场的 Folgunthur 场景，保持 `PanelAnimationMode=equipment`、`PanelClipProjectionShell=separate`、`PanelClipProjectionModeGate=looping` 和 `DetailedAnimationTrace=true`。每次完全退出并重启游戏，按启动日志核对 `SCENEGRAPH BUILD`、三个开关和安装结果。仓库默认 INI 关闭投影，不可直接代替本次配置。

**复现步骤**　左手保留法术，右手从剑换至法杖，卸下、装回、再卸下、再装回。每步等面板回到待机。最后持杖关面板，立即转身、后退并走动至少 10 秒，覆盖原 6 秒窗口。每轮重新从相同存档起步，不覆盖原档。不要把弩用例混入本轮。

| 组别 | PanelClipProjection | ClipActivateWatch | WorldEquipProbe | 目的 |
| --- | --- | --- | --- | --- |
| A 首测 | true | false | false | 保留投影，关闭两项记录。12-14 部署记录为此配置，待启动日志确认 |
| B | true | true | false | 对比 A，单独观察全局片段记录 |
| C | true | false | true | 对比 A，观察世界采样和派发事件记录，片段记录关闭 |
| D | true | true | true | 原事故配置，检查两项同时运行时的影响 |
| E | false | false | false | 若 A 复现，对比 A 隔离投影及其钩子 |
| F | 插件禁用 | — | — | 若 E 仍复现，用原生背包完成相同换装，记录没有面板预览这一差异 |

[安装顺序](../../../src/main.cpp#L52)决定 A 和 C 仍有投影用的 Activate 钩子。`ClipActivateWatch=false` 只停止常规激活后的 [record](../../../src/animation/oar/clip_activate.cpp#L306)。C 可能报告钩子已安装，不能据此认为有片段记录。A 和 B 应有 `WORLD EQUIP probe=off`，C 和 D 需确认 `event-channel=dispatch-58377`。F 通过模块清单确认 DLL 未加载。

**执行与判读**

1. 先跑 A。计划每个启用的组做 3 次独立冷启动，记实测分母。若某组崩溃，立即保存该轮日志并暂停该组，避免启动覆盖现场。原 D 会话单列为历史样本。配置不符、场景缺失或观察未完成且无崩溃的轮次标为无效。
2. 若 A 未复现，只报“本组 0/N”。有必要且能安全复测时，再做 B、C，最后视需要做 D，每次与 A 比较。只在 B 或 C 复现时优先审查对应路径，仅 D 复现时检查组合时序。修复或更换 DLL 后另建批次，重新跑 A。日常回归结束恢复 A，勿常开全局探针。
3. 若 A 同签名复现，说明关闭两项记录仍可触发，按 E、F 继续隔离。若 F 仍复现，再逐个隔离第三方因素。任一组单次成败都不能独立归因或排除整个插件。
4. 同签名要求同一运行时、同一动画作业调用链、同一函数内 `+02F77A6` 或 `+02F77A9`，并核对 Scrap 身份和场景。其他崩溃单独记录。保留每轮构建标识、开关实值、组号、关面板与故障时间、窗口状态、观察秒数、结果及对应 CharacterPanel 和 CrashLogger 日志。无转储时将内存损坏来源保留为未知。

- **崩溃现场约束**：`CrashLogger.ini` 里 `Crash Log Write Minidump = false`，本次事故无转储可做对象级取证；若下一步仍需内存证据，开启该项后复现一次（转储 500 MB–2 GB，需用户同意）。

<a id="crossbow-playback"></a>

## 十二、弩卸装时重播装备动作（2026-12-14，调查中）

用户确认卸下弩时人物又做了一遍装备动作。本节限定为站立、面板 `equipment` 模式、投影开启、从弩直接变为空手。替换成另一件装备会走另一条分支。v232 归档的五个投影请求都是法杖，不能用来签收弩。

### 12.1 播放方向在哪一步丢失

1. [双手归一化与卸装路由](../../../src/animation/behavior_graph/panel_clip_projection_policy.h#L72)把两槽同一把弩转成右手图类型 12、左手空。纯移除先以 `WeapEquip` / `WeapEquip_Out` 预置就绪态 1，再派发 `Unequip` 进入外层状态 12。预置期间采集未开启，单看预置事件不能判为又请求了一次装备。
2. [站立装备节点](../g5-transition-probe-v5-20261119/hkx/weapequip_weap_equip_subtree.txt#L153)与[卸装节点](../g5-transition-probe-v5-20261119/hkx/0_master_default_state_subtree.txt#L304)都引用 `Animations\DLC01\CrossBow_Equip.hkx`。卸装节点进入时发出 `BeginWeaponSheathe` 和 `bowReset`，片段内的 `weaponSheathe` 在 0.533 秒，`Unequip_Out` 在 0 秒，均为绝对片段时间。若时间从末端递减，顺序正好是先收回、后退出。转储没有给出该节点的 `playbackSpeed`。
3. [投影返回值](../../../src/animation/behavior_graph/panel_clip_projection.cpp#L2154)只保留片段名，生成器的播放速度、起点、裁剪及触发器都没有交给控制器。[投影打开时](../../../src/animation/controller.cpp#L1115)只查询该 base，修改 [legacy 候选名](../../../src/animation/action.h#L154)不会改变这条路径。
4. [控制器接收片段](../../../src/animation/controller.cpp#L1400)后读取最终绑定动画的 [annotationTracks](../../../src/animation/event_clock.cpp#L10)，从 0 启动时钟。[当前片段](../../../src/animation/controller.cpp#L1562)与[混出片段](../../../src/animation/controller.cpp#L1578)都把递增经过时间传入[姿态采样](../../../src/animation/clip.cpp#L121)。非循环采样到末帧就停。同一绑定会沿同一方向播放，动作标签 `e_unequip` 不会改变采样方向。
5. [挂点切换](../../../src/animation/idle_policy.h#L131)在卸装时寻找动画注释 `weaponSheathe`，找不到便取片尾。图节点触发器与 HKX 动画注释是两份数据。若只反转姿态，仍可能延迟切换，并通过[事件时钟](../../../src/animation/controller.cpp#L1515)把装备注释交给 DAC。

### 12.2 离线复现与时间交叉检查

在 `7f78c98` 上用 MSVC `/std:c++latest /W4 /WX` 编译临时离线程序。输入取自 [10-23 的 request 14](../CharacterPanel-animation-repair-20261023-2253.log#L16355)，Gunslicer 站立替换长 1.4667 秒，记录到 `BeginWeaponDraw`、`weaponDraw`、`FootScuffLeft`、`FootScuffRight` 四条注释，时间分别为 0、0.5333、1、1.167 秒。把同一组数据分别交给仓库的 `equipment_route`、`transition_base_candidates`、`weapon_handoff` 和 `EventClock`。从 0 开始，每次推进 0.25 秒，最后一步截到片尾。

| 输入 | 路由 / 外层状态 | 传给采样器的时钟读数（秒） | 切换依据 |
| --- | --- | --- | --- |
| 空手 → 弩 | WeapEquip / 10 | 0 → 0.25 → 0.50 → 0.75 → 1 → 1.25 → 1.4667 | weaponDraw，0.5333 |
| 弩 → 空手 | Unequip / 12 | 0 → 0.25 → 0.50 → 0.75 → 1 → 1.25 → 1.4667 | duration-end，1.4667 |

两次回调都按上面的顺序交出四条装备注释。此试验复现了**相同绑定下时钟方向相同、卸装切换落到片尾**，未运行游戏、OAR、DAC 或骨骼采样。

第 7.2 节的 v217 读数还提供了一个独立检查。按进入状态至 `weapon-state` 改变计算，装备为 1027 − 505 = **522 ms**，卸装为 4352 − 3433 = **919 ms**。卸装状态共 4895 − 3433 = **1462 ms**。若以这段时长近似片长，按单位速度反放，则到达 0.533 秒触发点约需 1462 − 533 = **929 ms**，与观测差 10 ms。正放到同一触发点只需 533 ms。用历史替换片长计算则为 933.4 ms。不同会话的绑定与计时起点没有逐帧配对，故反放是优先验证的假设，不能写死速度或毫秒数。

### 12.3 最小上机验证（复用已有记录，不安装新钩子）

与第 11.5 节稳定性测试分进程。两次都保持 `ClipActivateWatch=false`、`WorldEquipProbe=false`，使用相同角色、同一把弩和同一套 OAR 配置。

**世界侧**　使用已有的 [F7 时间线](../../../src/animation/behavior_graph/source_timeline.cpp#L361)。单独启动一次，以下为此前该角色使用的配置。

```ini
[Experiment]
IndependentGraph=off
PanelClipProjection=false
ClipActivateWatch=false
WorldEquipProbe=false
SamplingLiveness=off
SourceTimeline=on
SourceTimelineGraph=DefaultFemale
SourceTransientWatch=false
SourcePoseCapture=true
```

第三人称站立，弩已装备且处于收起状态。面板外按一次 F7，等基线建立，做一次游戏内拔出、收回，各等回到稳定状态，20 秒窗口内不开面板。保留 `graph-census` 选中的第三人称项目名，`DefaultFemale` 只适用于该项目。若出现 `selector-miss-fallback`，先更正选择再测。

- 用本轮首条 `name='currentDefaultState'` 的索引追踪后续无名称行，分别定位 `0→10→1` 与 `1→12→0`。[两次进入状态的快照](../../../src/animation/behavior_graph/source_timeline_policy.h#L257)可读 `pose-snapshot clip name='CrossBow_Equip.hkx' time=... speed=... enforced=...`。以 `clock-sample` 中同一片段至少两个不同时间点复核方向。[已有其他装备的样本](../CharacterPanel-v135-f7-world-pose-20261128.log#L1501)展示了字段格式。
- 若 10 的速度为正且时间递增，12 的速度为负且时间递减，支持反放。若 12 同样正向，回查实际绑定、裁剪、状态混合及事件来源，暂缓反转。快照缺失、同名片段无法区分、速度与时钟矛盾、窗口被取消或丢样，均记为证据不足。

**面板侧**　重启恢复第 11.5 节 A 组，`SourceTimeline=off`、`SourcePoseCapture=false`。从空手装备弩，等进入待机后卸到空手。按 request 对照 `phase=dispatch`、`phase=unequip outcome=preferred-base`、`query-hands=previous`、`ANIMATION PANEL … accepted action=3` 的 original / bound、`ANIMATION HANDOFF`、`ANIMATION ANNOTATION`、`POSE SAMPLE profile=crossbow` 和清理后的 `source-control`。同名 base 仍需核对两个方向最终绑定。若实际请求为 action=2 或回退 idle，先调查路由与选片。

**修复验收**　确认反放后按实际选中节点携带播放参数，保持事件经过时间单调，分别核对当前和混出姿态的采样方向、收回时机及 DAC 事件。卸装不能再次派发 `BeginWeaponDraw` / `weaponDraw`，模型切换一次并平滑回到空手待机。对照弓、单手武器和法杖的独立卸装片段，禁止将所有卸装统一反转。

<a id="private-clip-clock"></a>

### 12.4 v233 私有图播放时间取证（待上机）

本轮仅记录私有图实际选到的节点，沿用 v232 的选片、三次更新和清理流程。投影仍返回文件名，面板实际显示仍使用控制器时钟。v233 的测试结果不能代替 v232 的崩溃隔离对照。

**运行**　先按 §12.3 留下世界侧时间线并另存日志。退出游戏，换成面板配置，确认启动标识含 `v233-private-clip-clock-20261214`，`PANEL CLIP PROJECTION hooks=installed` 和 `WORLD EQUIP probe=off`。仅改已有 INI 的对应键，保留其余设置。

```ini
[Animation]
PanelAnimationMode=equipment

[Diagnostics]
DetailedAnimationTrace=true

[Experiment]
PanelClipProjection=true
PanelClipProjectionShell=separate
PanelClipProjectionModeGate=looping
IndependentGraph=off
DisplayPose=false
SourceTimeline=off
SourcePoseCapture=false
ClipActivateWatch=false
WorldEquipProbe=false
```

面板内从空手装备弩，等进入待机，卸至空手，等回到待机。再用弓做一组独立卸装片段的对照。保留完整日志。按 `actor + request + slot` 分组，核对 `action`、`node-id`、`base`、原有 `phase=depth` 和最终 `ANIMATION PANEL` 的绑定。相同名称的多个 slot 需分别检查。仅在 `kept=true ambiguous=false` 且源图清理后为 `stable` 时分析选中的片段。

| `phase=playback` 的 `when` | 采样范围 | 判读 |
| --- | --- | --- |
| `before-activate` | 事件派发时，原生 Activate 之前 | 检查 speed、start、mode、裁剪量和触发器。此时已可能同步过变量绑定，不能单凭该行认定 HKX 文件里的初值 |
| `after-activate` | 同一次原生 Activate 返回后 | 检查速度、初始 local、control 和触发器变化 |
| `after-update-1` / `after-update-3` | 第 1 / 3 次显式更新返回后、采样生成前 | 对比同一活跃克隆的 local 与 control-local。第 2 步也检查节点连续性 |

**有效性**　每次请求仅跟踪派发当轮通过模式筛选的片段，最多 24 个。预置就绪态和后续新激活的片段不产生新追踪。每个时间点最多复制 8 个触发器。`triggers=已复制/总数`，总数为 -1 表示无法验证数组，数量不齐时不可推断缺少事件。`events` 按 `事件ID@片段秒数/相对片尾/非循环/来自注释` 排列，事件 ID 需结合所属图的事件表解释。

- `control=bound` 表示看到了默认控制器、绑定和可读的动画头，仍需检查时长和时钟。它不能证明该资源等于面板最终的 OAR 替换。`absent`、`unverified`、`unbound`、`binding-unavailable` 分别表示无控制器、类型或内存未验证、无绑定、无法读取绑定或动画。此时不能用默认的 0 推断片长。
- `phase=playback-summary` 的 `trend` 只比较激活后、第 1 步、第 3 步的 local。节点离开活跃集或再次激活后停止追踪，缺样为 `incomplete`。非有限值为 `invalid`，持平为 `held`，先升后降或先降后升为 `nonmonotonic`。缺样、持平和循环回绕均不能证明播放方向。
- 若世界和私有图都显示装备为正速递增、卸装为负速递减，且控制器时钟同步，优先验证如何把原生时钟用于最终绑定。若仅世界侧反放，先核对私有图的模式、激活前后速度、初始时间和绑定。若私有图没有有效控制器或节点提前退出，先查激活隔离与资源生命周期，暂停延长私有图寿命。

在日志目录可用以下 PowerShell 命令提取本轮关键行。

```powershell
Select-String -LiteralPath .\CharacterPanel.log -Pattern 'SCENEGRAPH BUILD|EXPERIMENT setting (PanelClipProjection|ClipActivateWatch|WorldEquipProbe)|WORLD EQUIP probe=|PANEL CLIP PROJECTION .*phase=(playback|depth|source-control|equip |unequip )|ANIMATION (PANEL|HANDOFF|ANNOTATION)'
```

<a id="crossbow-draw"></a>

## 十三、弩 Equip 跳过右手（v233b，待上机）

**现象与证据**　用户观察到弩从背部直接跳到左手。[历史日志 request 14](../CharacterPanel-animation-repair-20261023-2253.log#L17079)中 `weaponDraw` 后模型直接从 `WeaponBow` 切到了 `SHIELD`。同次装备的 [WEAPON 轨道](../CharacterPanel-animation-repair-20261023-2253.log#L17115)在运动。旧挂点选择只区分背部和最终持握节点，弩被归入了普通弓的路径。v216 改过背部挂点优先级，未改变取出后的目标。

**改动**　[挂点策略](../../../src/animation/idle_policy.h#L101)在 `weaponDraw` 后使用副本中的 `WEAPON`。若缺少注释，沿用既有片长中点回退。进入同一请求的弩待机时，[挂点交接](../../../src/character/scene_graph.cpp#L540)使用当帧两个节点的变换，随动作一起混合到 `SHIELD`，保留原模型偏移。优先使用已有混合时长，零时长时沿用面板的 0.3 秒回退。此交接时机是本次实现选择，尚未测得独立的原生换手事件。若副本缺少右手挂点或绑定未映射该节点，则保留旧的左手路径。

**复测**　沿用 §12.4 的面板 INI，确认启动标识含 `v233b-crossbow-draw-20261214`。本项只需面板侧，保留两个全局记录器关闭。

1. 空手进入面板，装备弩，等动作与待机混合结束。检查背部取出、随右手移动、架到左手三段是否连续。不得闪回背部或在换手帧突跳。
2. 对照同一模型的 `SCOPY MOUNT-SWITCH`。在 `weaponDraw` 附近从背部切到 `WEAPON`（`draw-weight=1`），在进入待机的混合结束时切到 `SHIELD`（`draw-weight=0`）。`SCOPY MOUNT-MAP` 仅记录复制时的最终挂点。若换装中重捕获，按 `capture` 分开检查。
3. 对照普通弓仍直接进 `SHIELD`。弩取出中换成另一件装备，不得让旧模型随新动作继续交接。已持弩重开和 `mt_idle` 模式不应触发右手取出。卸装反放另按 §12 验证。

[策略用例](../../../tests/animation_controller_test.cpp#L190)覆盖了事件边界、双槽、待机混合与中断。v235 移除了交接混合（`blend_draw_mount` 与 `crossbow_draw_mount_test.cpp` 一并删除）；可逆播放的镜像用例并入 `animation_controller_test.cpp` 的 `reversed_transition_mirrors_its_annotations_and_samples`。
