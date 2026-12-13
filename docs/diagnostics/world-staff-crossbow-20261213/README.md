# 世界侧取证：法杖与弩的 Unequip 资产（2026-12-13）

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

### 7.2 弩（用例 2）—— 之前的定性成立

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

**世界侧卸弩激活的确实是 `CrossBow_Equip.hkx`，与装备时同一资产。** 这与 HKX 一致：

```
STATE …/Default_State/Weap_Unequip_State/mg/Weap_UnequipRoot/b/WeapDefault_Unequip/CrossBow_Unequip id=12
CLIP  …/CrossBow_Unequip anim=Animations\DLC01\CrossBow_Equip.hkx triggers=5
```

注意节点名是 `CrossBow_Unequip`、`id=12`，且带 `ENTER id=170(BeginWeaponSheathe)`——它是
一个**独立状态**，只是复用了 Equip 的资产。所以世界侧的「动作相同」是这个资产本身就
没有反向片段（磁盘上没有 `CrossBow_Unequip.hkx`），属于原版事实。

**结论：弩的动作相同是原版行为，面板表现一致，无需修改。**

### 7.3 鉴定结论

| 问题 | 世界侧实测 | 定性 |
| --- | --- | --- |
| 单手法杖 Equip/Unequip 动作异常 | 装备 `StaffRight_Equip.hkx`（域 11），卸装 `MRh_and_MLh_Unequip.hkx`（域 13） | **面板缺陷**：type 8 被当成武器域 |
| 弩 Equip/Unequip 动作相同 | 两个方向都是 `CrossBow_Equip.hkx` | **原版事实**，面板一致 |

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

即：**遍历一个引用挂载的倒计时小数组，逐项把 `[elem+8]` 的浮点值减一个固定量，减到 ≤0 就从数组里删掉**。崩溃时这个数组里存在空元素指针——这是一个已经被释放/从未填好的槽位，属于数据结构已经损坏（或使用方与写入方不同步），而不是本次调用传错了参数。

调用者 `RunOneActorAnimationUpdateJob`（PDB 确认）是引擎为**每个 actor** 排的动画更新作业。它在 `GetGlobalTimeMultiplier` 之后依次调用同族的 `TESObjectREFR::sub_2F75F0`、`TESObjectREFR::sub_2F7730`（本节这个）和 `TESObjectREFR::sub_2F78B0`；`2F78B0` 里能看到 `TESObjectREFR::SetupAnimationUpdateDataForReference` 同区块的 `BSAnimationUpdateData` 构造。

### 11.3 为什么可以排除 v232 与面板代码

1. **没有面板帧**：崩溃在引擎作业线程的原版函数里，面板的任何钩子（`hkbClipGenerator::Activate`、`hkbBehaviorGraph` slot 6）都不在该线程的调用路径上。
2. **对象不是面板对象**："Scrap" 是 Remiel 的自定义随从（`HLIORemi.esp`，FormID `FF00715A`），跑在 `Folgunthur` 地牢里；面板操作的是玩家（`actor=00000014`）。v232 会话日志 2776 行里 `actor=00000014` 出现 1935 次，**没有任何 Scrap/`5308E598`/`FF00715A` 的行**。
3. **同签名早于 v232**：2026-12-13 02:08:18 的崩溃（`crash-2026-12-13-02-08-18.log`）故障点是同一函数 `+02F77A9`（`movss xmm0,[rbp+8]`，`rbp=0x42234783` 垃圾值），调用者同为 `RunOneActorAnimationUpdateJob`，对象同为 Scrap、同为 `Folgunthur`、同为作业线程；栈帧布局也同形（`RSP+8` 都是 `+2F7630` 的返回地址、`RSP+0` 与 `RSP+10` 都是同一个 float 的副本），只是数值不同。
    两次的损坏形态不同：12-13 是 `rbp` 为垃圾值（元素指针指向已释放内存），12-14 是 `rbx=0`（元素指针为空），说明这不是一条稳定的坏指针，而是**同一个数组被并发或悬空访问**的两种表现。
   **时间线上更关键的一点**：12-13 02:08 那次跑的是 v217——当晚 01:04 的世界侧取证就用的是 `…-v217-clipwatch-lock-20261213-…`（§七），而 00:47 的堆损坏（`c0000374`）已由 v217 的互斥锁修掉。
   也就是说，这次同签名崩溃发生在**加锁修复之后**：既不是 00:47 那个双释放，也不是 v232。
   版本号无法用作时间证据：`CMakeLists.txt` 的 `VERSION 1.2.1` 从 2026-10 起未变，两次崩溃日志都只写 `CharacterPanel.dll v1.2.1`；但 12-13 那次会话跑的是 v216–v218 期的构建（同一目录的 §七 世界侧取证就在那时），v232 的过渡边/深度规则当时还不存在。
4. **两次共同点不是面板改动，而是两个常开实验钩子**：两次崩溃的 INI 都是 `ClipActivateWatch=true` + `WorldEquipProbe=true`（2026-12-13 01:00 为世界侧取证打开后一直没关）。`clip_activate::record()` 在跨线程调用（主线程/作业线程/渲染线程）下曾被 `2026-12-13 00:47` 的 `STATUS_HEAP_CORRUPTION` 证明不安全，随后加了 `s_ring_mutex`（v217 修复，见 CHANGELOG）。修复后仍不能排除**另一个**跨线程隐患：`Activation` 里保存裸 `clip`/`graph` 指针，读者（渲染线程 `sample_world_equip`）可能读到已被作业线程回收的对象；不过这只影响日志字段，不写引擎状态。两个钩子本身都是只读的（detour 先调原始函数，record 只读 clip 名、graph 指针），没有任何代码写 `TESObjectREFR` 的 `loadedData` 数组。

### 11.4 结论与判定性测试

- **结论：目前没有任何证据表明 v232 的改动导致这次崩溃。** 崩溃发生在原版角色的动画更新作业里，对象是第三方随从的仆从，同签名在 v232 之前（且已在 v217 加锁之后）就出现过；v232 的代码路径（面板私有图的选择/投影）根本没参与。
- **面板侧已排除的东西**：本仓库没有任何 `Character`/`PlayerCharacter` 的 vtable 写入，也没有任何代码读或写 `TESObjectREFR::loadedData`（`grep -rn "write_vfunc|loadedData" src` 为空）；两个实验钩子只读片段名/事件 id，不改引擎状态。
- **最具体的第三方候选是 Precision 2.0.4**，理由不是"也在动画路径上"这么泛：
  - 它在 `Character`/`PlayerCharacter` 的 vftable `0x79` 装钩子（`Precision/src/Hooks.h:18-24`），钩子里按 hitstop 缩放 `a_data.deltaTime`（`Precision/src/Hooks.cpp:146-154`）；
  - 崩溃作业在调用崩溃函数**之后**紧接着调用的 `TESObjectREFR::sub_2F78B0`，其反汇编里正是 `call *0x3c8(%rax)` 与 `call *0x3f8(%rax)`——`0x3c8/8 = 0x79`，即这个被 Precision 接管的虚槽；
  - 该函数的入参 `a_data` 就是本作业刚在 `sub_2F75F0`/`sub_2F7730` 里摸过的那份动画更新数据；`2F78B0` 开头还写线程局部状态（`gs:[..]`、`movl $0x3a`）。
  - 它源码里的 `RELOCATION_ID(40436, 41453)` 只是**未被使用的地址声明**（AE 41453 正是崩溃栈上 `RunOneActorAnimationUpdateJob` 的 ID），没有装钩子；本机加载的是 `mods/Precision/SKSE/Plugins/Precision.dll`（sha256 `b4ab4a5a…`），仓库内无本地 fork 产物。
  - 这仍不等于因果：Precision 的钩子只在 `bEnableHitstop` 且该 actor 有 hitstop 记录时缩放 `deltaTime`，不会写 `loadedData` 数组。它更像"在同一个作业里改共享输入"，而数组损坏来自别处。
- **其余候选（同会话加载列表）**：`FollowerParkour`（随从专用动画）、`BehaviorDataInjector`（向行为图注入数据）、`AnimationMotionFix`、`AnimationQueueFix`、`loki_DynamicAnimationCasting` 3.2.3、`po3_AnimObjectSwapper`，以及 Remiel 本体/ESO Scrap replacer 的骨架与生物动画替换。
- **判定性测试（需用户下一次开游戏）**：`[Experiment] ClipActivateWatch` 与 `WorldEquipProbe` 已改为 `false`（2026-12-14 部署；设置只在 `DataLoaded` 读取一次，**必须重启游戏**）。重启用同样的流程在 Folgunthur 附近做法杖装备/卸下 + 走动，并把 Scrap 带在身边：
  - 若不再崩溃 → 与这两个实验钩子相关（或与它们的时序有关），面板日常路径（投影钩子）可继续保留；
  - 若仍然崩溃 → 与面板无关。下一步按上面的候选**一次只关一个**：先关 Precision（或把 `bEnableHitstop` 设为 false，若其 INI 提供该开关），再复测同一场景。

> 注意关掉的是什么：`ClipActivateWatch=false` 只停掉 `record()`（跨线程环形缓冲写入，v217 才加锁的那段），
> **`hkbClipGenerator::Activate` 的 detour 本身仍在**——面板的 `PanelClipProjection=true` 通过
> `panel_clip_projection::install()` 以投影模式安装同一个钩子，这是 v232 修好的日常路径；它只调用原始函数并
> 在面板私有图的采集作用域内读片段，不写引擎状态。`WorldEquipProbe=false` 则整个不装 slot-6 事件派发钩子、
> 不开窗口。所以这次测试隔离的正是「跨线程记录 + 全局事件派发钩子」这两块，而保留了投影路径。

- **崩溃现场约束**：`CrashLogger.ini` 里 `Crash Log Write Minidump = false`，本次事故无转储可做对象级取证；若下一步仍需内存证据，开启该项后复现一次（转储 500 MB–2 GB，需用户同意）。
