# 投影扩域：当前探查状态（2026-12-10）

> 一份给下次接手用的状态快照。回答三个问题：**已经确证了什么、还缺什么、下一步做什么**。
>
> 证据文档：[排查总结](projection-line-summary.md)（已闭环的两个缺陷）、[扩域规格](expansion-spec.md)（逐域参数）、[槽表](weap-equip-msg-slots.md)（`Weap_Equip_MSG` 13 槽）、[clip 模式取证](clip-mode-origin.md)。

## 双手装备投影实现与上机判据

面板把换装前后的左右手 FormID 交给私有行为图。同一件双手武器在面板快照中占两个槽，图输入按一个右手武器处理。同 FormID 的两把单手武器保留为双持。图使用自己的事件表和手部类型，OAR 查询使用实际装备的物品与关键词。[投影入口](../../../src/animation/controller.cpp) · [事件规则](../../../src/animation/behavior_graph/panel_clip_projection_policy.h)

在 AE 1.6.1170 的测试配置中开启 `PanelClipProjection=true`，使用默认的 `PanelClipProjectionShell=separate` 和 `PanelClipProjectionModeGate=looping`。默认 INI 继续关闭实验。以下为扩域上机用例，v204 的既有实测见下文。

开启投影后，装备和卸装的过渡片段只使用私有图返回的原始 base。保留过渡与效果重查时继续用同一个 base。OAR 替换缺失或加载失败时可播放该 base。投影无候选、候选歧义或原始片段不可用时进入当前装备的待机。可开启 `DetailedAnimationTrace=true`，核对过渡请求的 `ANIMATION QUERY … bases=` 只有一个值，失败请求记录 `phase=transition outcome=idle`。

| 用例 | 预期 |
| --- | --- |
| 右手原地装备剑、匕首、斧或钉锤，左手保持现状 | 保持 v204 的基础片段与 OAR 替换 |
| 右手持武器，左手空手换匕首 | 使用左手装备路径，右手武器保持原挂点 |
| 只在左手装盾 | 刷新盾牌模型并进入当前装备待机。[有右手武器的情形单独验收](../left-hand-projection-20261211/README.md#五单独验收右手保留武器的混装) |
| 两手分别从空手装备法术，再试右手法术与武器互换 | 空手走 `Magic_Equip`，直接替换使用相应的单手事件 |
| 双手剑、双手斧、弓、弩、左右手法杖 | 核对图词、实际 clip 和对应装备动作，弩图输入为 `12` |
| 单独拿起火把、右手武器加左手火把 | 独立装备片段须能在图中确认，原版火把使用既有待机或左臂层 |
| 太刀、刺剑、矛或戟，搭配对应 OAR 包 | 核对实际 FormID 和条件所选的替换；自定义事件与变量需要对应行为图证据 |

每轮保留 `phase=dispatch`、`phase=sm-summary`、`phase=equip`、`ANIMATION PANEL … accepted` 和 `phase=source-control`。成功用 *preferred-base* 与最终播放记录共同判定，源图快照应为 *stable*。单纯离开装备态进入就绪态会记为 *settled-after-entry*。

### 卸装投影

纯移除装备时使用卸装前的左右手类型。武器和法术分别通过原生图事件进入就绪态 `1` 和 `2`，再派发 `Unequip` 到 `12` 或 `13`。采集从就绪后的活动节点开始，OAR 用卸装前的 FormID 查询替换。[世界侧事件](../g6-con-v2-contract-20261122/README.md) · [HKX 状态表](../g5-transition-probe-v5-20261119/hkx/0_master_default_state_subtree.txt)

| 用例 | 预期 |
| --- | --- |
| 移除右手剑、匕首、斧或钉锤，左手空手或保留法术 | `unequip-prime state=1 armed=false`，派发时保留卸装前的右手类型，进入 `12` |
| 移除左手单持武器、双手武器或弓 | 进入 `12`，检查实际原始片段 |
| 弩卸至空手 | 进入 `12`。按[弩卸装专项](../world-staff-crossbow-20261213/README.md#crossbow-playback)逐项对照播放方向、最终绑定、收回时机、事件与待机。仅选中 `CrossBow_Equip.hkx` 不足以通过 |
| 移除单独的左手或右手法术，或同时移除两手法术 | `unequip-prime state=2 armed=false`，进入 `13`，检查对应手的原始片段 |
| 移除单独持有的火把或盾牌 | 刷新模型，直接进入当前装备待机 |
| 双持中只移除一件，或武器与法术混持时只移除左手 | 当前缺少可靠的单手卸装事件证据，记录 `unequip-route-unavailable` 并进入当前装备的待机 |

以 `phase=unequip outcome=preferred-base`、`query-hands=previous` 和最终 `accepted action=3` 判定链路是否跑通。记录原图 `outcome=stable`。一轮同时出现新装备时仍按换装路线求值。

## 一、已闭环：右手单手装备（type 1–4）

五轮实机（剑/匕首/斧/斧/匕首）全部 `preferred-base` + 产品侧 `status=replacement`，零 fallback。

| 武器 | type | 选择器槽 | 投影 `base` |
| --- | --- | --- | --- |
| 剑 | 1 | `msg[1]` `Weap_EquipBehavior`（行为子图） | `1HM_Equip.hkx` |
| 匕首 | 2 | `msg[2]` `DagEquipMSG` | `Dag_Equip.hkx` |
| 斧 | 3 | `msg[3]` `AxeEquipMSG` | `Axe_Equip.hkx` |
| 钉锤 | 4 | `msg[4]` `MacEquipMSG` | `Mac_Equip.hkx` |

**零代码改动**：入口条件已是 `kOneHandSword(1) … kOneHandMace(4)`，`iRightHandType` 自动选槽。

## 二、已确证的离线事实

### 2.1 运行时名 ≠ dump 路径名（最重要的方法论纠正）

| dump 路径 | 运行时 `name` | `obj` |
| --- | --- | --- |
| `WeapEquip/WeapEquip_StandingState/Weap_EquipDefaultState` | `Weap_Equip_MSG` | `037a2443` |
| `…/WeapForceEquip_Locomotion3rdP/msg[5]/b` | `Weap_Equip_MSG` | `037a2443` |

两个路径是**同一对象**。任何按 dump 路径名去对应运行时节点的推断都会出错——本轮就因此得出过两个错误结论（"投影用了别的 selector"、"投影 selector 里没有 Mac_Equip"）。

### 2.2 `Weap_Equip_MSG`（`obj=037a2443`，n=13，绑 `iRightHandType`）13 槽

| 槽 | `obj` | `name` | 说明 |
| --- | --- | --- | --- |
| 0 | `0133d767` | `H2HEquipMSG` | 空手族（n=12） |
| **1** | **`022a0f89`** | **`Weap_EquipBehavior`** | **剑（行为子图）** |
| 2 | `02c1e18c` | `DagEquipMSG` | 匕首（n=12） |
| 3 | `01fde5d8` | `AxeEquipMSG` | 斧（n=12） |
| 4 | `009cbbea` | `MacEquipMSG` | 钉锤（n=12） |
| 5 | `0007625d` | `H2H_Equip` | 直接引用的 clip |
| 6 | `033df5cd` | `DG_MeleeStaff_Locomotion` | 法杖/握法（n=5） |
| 7 | `02449d0b` | `1HM_Locomotion_BFR` | 移动引用 |
| 8–12 | `02baa053` | `WeapEquip_LocomotionBlend` | **同一对象复用五次** |

### 2.3 `MacEquipMSG`（`obj=009cbbea`，n=12，绑 `iLeftHandType`）关键槽

| 槽 | `name` | mode | 说明 |
| --- | --- | --- | --- |
| 0 | `Mac_Equip` | LOOPING | 单手 |
| 1 | `Mac_Dual_Equip` | LOOPING | 双持 |
| **5** | **`DG_2HM_Equip`** | — | **2 状态机（`iDynamicGripMode`），`State0` = `2HM_Equip`** |
| 6 | `DG_MeleeStaff_Locomotion` | — | n=5 |
| 8–11 | `WeapEquip_LocomotionBlend` | — | 复用 |

**双手（type 5/6）已在这条链内**，只需读 2 状态机而非 `+0x58` 索引。

### 2.4 三个 `Mac_Equip` 是三个独立对象

| 位置 | `obj` | mode |
| --- | --- | --- |
| 站立强制替换 `msg[4]` | `01d3b638` | LOOPING |
| 移动 `State3/b/State3` | `00eb249a` | SINGLE_PLAY |
| 移动 `msg[4]/msg[1]` | `03f58ae3` | LOOPING |

mode 是**每个 `hkbClipGenerator` 节点各自声明**的。clip 收集必须**按名字**，不能按对象身份——同名片段在私有图里确实有多份。

### 2.5 双 `2HW_Equip` 不是歧义

`msg[6]/msg[0]`（LOOPING）与 `msg[6]/msg[4]`（SINGLE_PLAY）是不同对象、不同槽。生效索引一次只指向一个，`ambiguous-base` 风险不成立。

## 三、已实现、待上机验收（2026-12-10）

> 本节已改写。此前这里列的是「尚未解决、按风险排序去实现」；四个 2026-12-10 提交（`0bd65ed` / `f89ddad` / `f5a56bd` / `a072840`）把下列域**全部实现**了，所以现在的缺口从「写代码」变成「上机验收」。逐域用例表见文首两节。

| 域 | 实现 | 上机状态 |
| --- | --- | --- |
| 右手单手（type 1–4） | v204 已闭环 | **已验收**：五轮全 `preferred-base`，零 fallback |
| 弓（7）/法杖（8）/弩（9） | `equipment_route` 走 `WeapEquip`，`graph_hands` 把弩归为占双手 | 待上机 |
| 双手（5/6） | `occupies_both_hands` 让双手武器只占一个图槽；同 FormID 双持仍保留两槽；换装事件已修正为 `WeapEquip`（v205） | 待上机 |
| 左手盾和火把 | 收鞘态保留单独装火把的 `torchEquip`，只装盾或单独卸配件时刷新模型并切到当前待机 | **路由已调整，待上机**；判据见 [左手域投影结论](../left-hand-projection-20261211/README.md) |
| 法术 | `Magic_Equip` / `MagicForceEquip{Right,Left}`；空手→法术 `0→11→2` 已实测 | **事件已证实**，投影侧待上机 |
| 卸装 | `Unequip` 经 `WeapEquip` / `Magic_Equip` 预置到 `12` / `13` | 待上机 |
| 单件卸装 / 混持只卸左手 | 无可靠事件，记 `unequip-route-unavailable` 并进待机 | 待上机（预期路径，非缺陷） |
| `PanelAnimationMode=mt_idle` | 新待机模式 + 收鞘挂点 + 换武器保留 | 待上机 |

> **2026-12-11 更正（两次）**：① 本表曾依据 v206 写「左手/盾/火把事件世界侧不派发」，**已撤回**——
> v206 操作全经面板（`trigger=panel-close`），测到的是投影。② v209–v212 读到「左手 = Spell /
> `FormType=22`」时判成分类缺陷，也是错的——那是 `panel-close` 抓到的 `Candlelight` 法术快照，
> 真因是世界侧开窗只看右手（v213 修）。**世界侧事件现已全部实测**，详见
> [左手域投影结论](../left-hand-projection-20261211/README.md)。
>
> 盾和火把使用私有图的收鞘起始态 `0`。`equipment_route` 的 `outer_state` 用于匹配采集时的外层状态。
> 只装盾或单独卸配件时路由返回 `nullopt`，单独装火把时仍使用 `torchEquip`。

仍未闭合的**离线事实**（不影响已实现路径，只在需要新证据时才要）：

| 项 | 状态 | 需要的动作 |
| --- | --- | --- |
| 弓/法杖/弩具体落在 `Weap_Equip_MSG` 哪个槽 | 未知 | 展开 `msg[1]` `Weap_EquipBehavior` 子图，或确认 `msg[6]`/`msg[7]` 归属；仅用于核对日志，选择器已能自动选槽 |
| `DG_2HM_Equip/State1` 的 `ManualSelectorGenerator247`（n=5） | 只展开 `msg[0]` | 需要更细的 2HM 分支证据时再 dump |
| 左手段 `1HMForceEquipDefaultState` 的 9 状态表细节 | 部分展开 | Dagger/Axe/Mace/Shield 是共享 clip 对象，需 `obj` 回溯 |
| 卸装 `temp00`（n=9）的 9 个子项 | dedupe 折叠 | 需对象地址或定向 dump |

## 四、已修：`substep-summary` 的判据（2026-12-10，v205）

旧判据把「离开转换态」一律记为 `path=same-instance-wrote`，因此**无法区分完成与回退**——两者都在同一个 `nodeClone` 上提交，只是目标不同：

| 离开到 | 含义 | 出现场合 |
| --- | --- | --- |
| `1` `Weap_Readied_State` | **正常完成** | 剑（`request=3`，`captured=6`） |
| `0` `MT_Behavior_State` | **回退** | v200/v201/v202 的所有失败轮 |

v205 起按目标状态判：`is_completion_successor` 采用 v5 HKX dump 的 Default_State 转移表（`10 → 1`、`11 → 2` 或 `1`、`12`/`13 → 0`），日志改为 `path=same-instance-completed` / `path=same-instance-reverted`，并新增 `exited-state=` 与 `completed=`。同一个状态号在不同域含义相反——`0` 完成卸装、回退装备——所以判据必须按域取，不能只看离开。

这对本轮验收直接有用：卸装域正常完成就是 `12 → 0`，若沿用旧判据会被误记成「回退」。

## 五、下一步

**2026-12-14 补充**　先按[新增探针与崩溃隔离条例](../world-staff-crossbow-20261213/README.md#probe-isolation)独立复测稳定性。弩专项与稳定性分开采集，勿为弩测试开启 `ClipActivateWatch` 或 `WorldEquipProbe`。下表保留扩域时的历史计划。

实现阶段结束，接下来是**上机验收**，不是继续写代码。

| 顺序 | 任务 | 判据 |
| --- | --- | --- |
| 1 | 右手单手回归（剑/匕首/斧/钉锤） | 保持 v204 的 `preferred-base` + `status=replacement`；`substep-summary` 出现 `path=same-instance-completed exited-state=1` |
| 2 | 双手（5/6）、弓、弩、双手法杖 | 图词与 `graph_hands` 归一化一致；弩图输入为 `12` |
| 3 | 左手武器与法术，盾和火把 | 核对左手武器与法术的事件。盾和火把按[混装验收](../left-hand-projection-20261211/README.md#五单独验收右手保留武器的混装)核对模型、待机和右手挂点 |
| 4 | 卸装 | `phase=unequip outcome=preferred-base`、`query-hands=previous`、`accepted action=3`；`path=same-instance-completed exited-state=0` |
| 5 | 单件卸装 / 混持只卸左手 | 记 `unequip-route-unavailable` 并进当前装备待机（**预期行为**，不是失败） |
| 6 | `PanelAnimationMode=mt_idle` | accepted idle 的 original base 是 `MT_Idle.hkx`；换武器出现 `outcome=model-refresh`；`SCOPY SHEATH` 报挂点 |

每轮保留 `phase=dispatch`、`phase=sm-summary`、`phase=equip`/`phase=unequip`、`ANIMATION PANEL … accepted`、`phase=source-control` 五类行；源图应为 `stable`。

上机前必须先把构建标签从 `v204-mode-gate-20261209` 改掉（本轮用 `v205-both-hands-20261210`），否则新代码的日志会与 v204 混在一起。部署位的 INI 目前没有 `PanelAnimationMode` 键，等价于 `equipment`；要测 mt_idle 需手动加键。

## 六、工具与复现

`HkxDump`（`build/hkx-audit`，gitignore 范围）已升到 DUMP-VERSION 4：

| 字段 | 作用 |
| --- | --- |
| `obj=<8hex>` | 对象身份（`RuntimeHelpers.GetHashCode`，引用哈希） |
| `name=<运行时名>` | 节点自身 `name` 字段，解"路径名 ≠ 运行时名" |
| `msg[i]` 路径 | 子生成器按索引命名，区分槽位 |

```bash
cd build/hkx-audit
dotnet HkxDump/bin/Release/net10.0/HkxDump.dll \
  "E:/SkyrimAE/mods/Pandora_Output/meshes/actors/character/behaviors/weapequip.hkx" \
  weapequip_named.txt \
  "E:/SkyrimAE/mods/Pandora_Output/meshes/actors/character/behaviors"
```

⚠️ 不要对 `0_Master.hkx` 用 `--full`：12.9 MB 的图会指数爆炸，实测十分钟产出 12.2 GB。dedupe 模式足够。

## 七、安装位

| 项 | 值 |
| --- | --- |
| DLL | `v204-mode-gate-20261209-041348ba7a`，`4590B7E8…46D65B` |
| INI | `PanelClipProjection=true` / `Shell=separate` / `ModeGate=looping` / `Equipped=weapon-type` |
| 备份 | `dist/deploy-backup-20261209-v203/` |
