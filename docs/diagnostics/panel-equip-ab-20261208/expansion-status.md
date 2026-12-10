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
| 右手持武器，左手空手换匕首或盾牌 | 使用左手装备路径，右手武器保持原挂点 |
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
| 移除左手单持武器、双手武器、弓或弩 | 进入 `12`，检查实际原始片段。弩的归档卸装分支引用了 `CrossBow_Equip.hkx` |
| 移除单独的左手或右手法术，或同时移除两手法术 | `unequip-prime state=2 armed=false`，进入 `13`，检查对应手的原始片段 |
| 移除单独持有的火把或盾牌 | 派发部件退出事件，图有可确认的独立过渡时使用该片段 |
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

## 三、尚未解决的

| 项 | 状态 | 需要的动作 |
| --- | --- | --- |
| 弓（7）/法杖（8）/弩（9）落在哪个槽 | 未知 | 展开 `msg[1]` `Weap_EquipBehavior` 子图，或确认 `msg[6]`/`msg[7]` 的归属 |
| `DG_2HM_Equip/State1` 的 `ManualSelectorGenerator247`（n=5） | 只展开 `msg[0]` | 继续 dump |
| 左手段 `1HMForceEquipDefaultState` 的 9 状态表细节 | 部分展开 | Dagger/Axe/Mace/Shield 四个状态是共享 clip 对象，需 `obj` 回溯 |
| 卸装 `temp00`（n=9）的 9 个子项 | dedupe 折叠 | 需对象地址或定向 dump |
| 左手段与卸装是否值得扩 | **未评估** | 两者都要改入场条件（`previous_hands[0]` 与 `!unequip`），成本高 |

## 四、已发现但未修的缺陷

`substep-summary` 的 `path` 把「离开 state 10」一律记为 `same-instance-wrote`，无法区分：

| 离开到 | 含义 | 出现场合 |
| --- | --- | --- |
| `1` `Weap_Readied_State` | **正常完成** | 剑（`request=3`，`captured=6`） |
| `0` `MT_Behavior_State` | **回退** | v200/v201/v202 的所有失败轮 |

前几轮都是离开到 0，所以没暴露。下次改版应把判据按目标状态拆开，命名也要改（`same-instance-wrote` 对"完成"是误称）。

## 五、下一步建议

| 顺序 | 任务 | 工作量 | 风险 |
| --- | --- | --- | --- |
| 1 | 弓/法杖/弩（type 7/8/9） | 改两处边界值 | 低——仍走 selector 槽 |
| 2 | 双手（5/6） | 读 `DG_2HM_Equip` 2 状态机 | 中 |
| 3 | 左手段 | 改入场条件 + 换采样模型 | 高 |
| 4 | 卸装 | 改入场条件 + 三层嵌套定位 | 高 |

**先做 1**：唯一还能保持零结构改动的扩域。前置是先确认弓/弩的槽位归属（见 §三第一行）。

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
