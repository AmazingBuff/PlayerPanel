# 站立装备投影扩域：离线实现规格（2026-12-10）

> 目的：把投影从「右手单手装备」扩到其它装备场景。本文只用**离线取证**回答"每个域要改什么"，不含实机结论。
>
> 数据来源：实际加载的 `Pandora_Output/meshes/actors/character/behaviors/0_Master.hkx`（12,951,504 B）与 `weapequip.hkx`，经 `HkxDump` 带 `mode=` 输出（见 [clip-mode-origin.md](clip-mode-origin.md) §四）。

## 零、先泼一盆冷水：扩域不是「放宽入口条件」

代码里 `panel_clip_projection.cpp` 有**约 15 处**写死了单一域：

| 写死的东西 | 位置 |
| --- | --- |
| 事件名 `"WeapEquip"` | `equip_event()` |
| selector 名 `"Weap_Equip_MSG"` / `"MacEquipMSG"` | `sample_selector` / `log_selector_addressing` |
| 目标状态 ID `10` | `Weap_Equip_State_Id` |
| 可达状态集合 `{1, 12}` | `Reachable_Equip_Source_States` |
| 输入槽语义（`iRightHandType` 等） | `Input_Names` |
| `bIsInMT` 预写 | `window.inputs[In_Move_Template]` |
| 单参数 `weapon_type` | `standing_equip_base` 签名 |

所以每个新域都不是"加个 `if`"，而是要**参数化整套**（事件、目标状态、selector 名、可达源状态、输入槽）。下面逐域给出参数。

## 一、先厘清一个容易搞错的层级

`weapequip.hkx` 的 root SM 有 4 个状态：

| state id | 名称 | 含义 |
| --- | --- | --- |
| 3（**startStateId**） | `WeapEquip` | **正常装备**——投影当前走这条 |
| 2 | `WeapRightReplace_ForceEquipRoot` | 强制替换（魔法→武器、双手切换等） |
| 1 | `WeapLeftReplace_ForceEquipRoot` | 左手强制替换 |
| 4 | `MagicWeap_ForceEquipRoot` | 魔法武器强制装备 |

**投影用的 `Weap_Equip_MSG` / `MacEquipMSG` 在 `WeapEquip/WeapEquip_StandingState/Weap_EquipDefaultState` 下。**

而 [clip-mode-origin.md](clip-mode-origin.md) 取证的 `Mac_Equip` 在 `WeapRightReplace_ForceEquipRoot` 下——那是另一个域。

### 对象身份已用地址确认（2026-12-10，DUMP-VERSION 4）

`HkxDump` 补了 `obj=`（`RuntimeHelpers.GetHashCode`，即引用身份哈希）后，这一点已不再需要猜测：

| selector | `obj` | 位置 |
| --- | --- | --- |
| `WeapRightReplaceDefault_ForceEquipState` | `00670cb3` | 站立强制替换域，n=13 |
| **`Weap_EquipDefaultState`（投影实际用的）** | **`037a2443`** | 与 `WeapForceEquip_Locomotion3rdP/msg[5]/b` 同一个对象 |

即：`Weap_EquipDefaultState` 的 `genobj=037a2443`，与移动域 `msg[5]/b` 的 `obj=037a2443` 相等；而它与站立强制替换域的 `00670cb3` **不同**。

**结论（修正了本文早前的猜测）**：`Weap_EquipDefaultState` 与 `WeapRightReplaceDefault_ForceEquipState` **不是同一对象**。投影用的那个 selector 是**移动强制替换域**的对象，被 `WeapEquip` 的站立状态引用。因此「正常装备域」与「右手强制替换域」**不能**按共享 selector 合并处理——它们共用的是移动域那一套。

三个 `Mac_Equip` 也是三个独立对象，同名不同 mode：

| 位置 | `obj` | mode |
| --- | --- | --- |
| 站立强制替换 `…/ForceEquipState/msg[4]` | `01d3b638` | LOOPING |
| 移动 `…/msg[5]/b/msg[1]/State3/b/State3` | `00eb249a` | SINGLE_PLAY |
| 移动 `…/msg[5]/b/msg[4]/msg[1]` | `03f58ae3` | LOOPING |

这再次印证 mode 是每个 `hkbClipGenerator` 节点自己的声明；也说明不能按对象身份筛 clip（同名片段在私有图里有多份），按名字收集才是对的。

## 二、逐域参数

### 域 A：正常装备（现存，已闭环）

| 项 | 值 |
| --- | --- |
| 上游状态机 | 九状态 `Default_Behavior` |
| 目标 state | **10** `Weap_Equip_State` |
| dispatch 事件 | `WeapEquip(2)` |
| selector 链 | `Weap_Equip_MSG`(n=13, `iRightHandType`) → `MacEquipMSG`(n=12, `iLeftHandType`) → 三层 `iDynamicGripMode`(n=5) |
| 可达源状态 | `{1 Weap_Readied_State, 12 Weap_Unequip_State}` |
| 片段 mode | 站立族全 `LOOPING`（仅弩 `SINGLE_PLAY`） |
| 状态 | **已验证闭环** |

### 域 B：右手强制替换

| 项 | 值 |
| --- | --- |
| 上游状态机 | 九状态 `Default_Behavior` |
| 目标 state | **10**（同域 A） |
| dispatch 事件 | `WeapOutRightReplaceForceEquip(417)` 或 `MagicWeap_ForceEquip(666)` 或 `WeapOutLeftReplaceForceEquip(416)` |
| selector 链 | `WeapRightReplaceDefault_ForceEquipState`(n=13, `iRightHandType`) → `/msg`(n=12, `iLeftHandType`) → `/msg`(n=5, `iDynamicGripMode`) |
| 片段 | `H2H_Equip`(SINGLE) `Staff_Idle`(LOOP) `Dag_Equip`(LOOP) `Axe_Equip`(LOOP) `Mac_Equip`(LOOP) `2HC_Equip`(LOOP) `2HW_Equip`(LOOP) `2HW_Equip`(SINGLE) `Bow_Equip`(LOOP) `CrossBow_Equip`(SINGLE) |
| 关键风险 | **已排除**：`2HW_Equip` 的两个副本是不同对象、不同槽位（`msg[6]/msg[0]` `obj=01ead54f` LOOPING，`msg[6]/msg[4]` `obj=00ecd506` SINGLE_PLAY）。生效索引一次只指向一个，`UniqueBase` 不会同时看到两者 |

### 域 C：左手强制替换

| 项 | 值 |
| --- | --- |
| 上游状态机 | 九状态 `Default_Behavior` |
| 目标 state | **10**（同域 A/B） |
| dispatch 事件 | `WeapOutLeftReplaceForceEquip(416)` |
| 目标生成器 | **9 状态机**（不是 selector！）`1HMForceEquipDefaultState`，`startStateId=9`，绑定 `iLeftHandType` |
| 状态表 | `0 1HMForceEquip_Solo` / `1 1HMForceEquip_1HM` / `2 Dagger` / `3 Axe` / `4 Mace` / `8 Staff` / `9 Magic` / `10 Shield` / `11 Torch` |
| 片段 | `1HM_Equip`(SINGLE) `WeapSoloEquip`(SINGLE) `Stf_Equip`(LOOP) `MRh_and_MLh_ForceEquip`(SINGLE) `Shd_Equip_1HMOut`(SINGLE)；Dagger/Axe/Mace/Shield 是**共享 clip 对象**（与右手段同对象） |
| 关键风险 | 目标是**状态机**而非 selector → 现有的 `sample_selector` 结构完全不适用，需要读 `currentStateID` 与状态表映射 |

### 域 D：魔法武器强制装备

| 项 | 值 |
| --- | --- |
| 上游状态机 | 九状态 `Default_Behavior` |
| 目标 state | **10**（`MagicWeap_ForceEquip` 666）或 **11** `Magic_Equip_State`（`MagicForceEquip` 375 / `MagicForceEquipLeft` 475 / `MagicForceEquipRight` 476） |
| selector | `DefaultMagicWeap_ForceEquipStandingState`(n=10, `iRightHandType`) |
| 片段 | `1HM_BoundSwordEquip`(SINGLE) `Bow_BoundBowEquip`(SINGLE) |
| 关键风险 | 目标 state 有两个（10/11），**取决于事件**；且 n=10 不同于 n=13，候选集合完全不同 |

### 域 E：卸装

| 项 | 值 |
| --- | --- |
| 上游状态机 | 九状态 `Default_Behavior` |
| 目标 state | **12** `Weap_Unequip_State`（`Unequip` 144 或 `BoundWeap_Unequip` 982） |
| 目标结构 | 3 层嵌套 SM，`WeapDefault_Unequip`(11 状态) → `temp00`(n=9, **`iRightHandType`**) 是实际 selector |
| 片段（单手） | `1HM_Unequip.hkx` `SINGLE_PLAY` |
| 关键风险 | ① 入口条件现在是 `!unequip`，需整体反转；② `temp00` 的 9 个子项被 dedupe 折叠，需对象地址才能展开；③ 卸装片段的 mode 是 `SINGLE_PLAY`，旧门反而能过——**v204 放宽后没有影响** |

## 三、实现分层建议

按「改动量 × 风险」排序，建议分三批：

### 批次 1（低风险，纯参数化现有单 selector 路径）

| 域 | 理由 |
| --- | --- |
| B 右手强制替换 | 与 A **不共享** selector（§一 已用地址证伪）；但同属九状态机 state 10，事件与 selector 参数可并列配置，改动仍是参数级而非结构级 |

### 批次 2（中等，需改 selector 结构）

| 域 | 需要的改动 |
| --- | --- |
| D 魔法装备 | n=10 的独立 selector；目标 state 按事件二选一 |

### 批次 3（高风险，需换采样模型）

| 域 | 需要的改动 |
| --- | --- |
| C 左手 | 目标是状态机，`sample_selector` 整套要换 |
| E 卸装 | 入口反转 + 三层嵌套定位 + 对象地址展开 |

## 四、两个前置问题：均已解决

### 1. 对象身份 —— 已解决（曾阻塞批次 1）

`HkxDump` 现在对 `STATE` / `GEN` / `MSG` / `CLIP` 都打印 `obj=`（`RuntimeHelpers.GetHashCode`，引用身份哈希，DUMP-VERSION 4）。

结论：`Weap_EquipDefaultState`（`037a2443`）与 `WeapRightReplaceDefault_ForceEquipState`（`00670cb3`）**不是同一对象**；前者与移动域的 `msg[5]/b` 相同。因此域 A、B **不能**按共享 selector 合并——本文早期假设已被证伪。

### 2. 同选择器内同 clip 双 mode —— 已排除（曾阻塞域 B）

`2HW_Equip.hkx` 的两份是**不同对象、不同槽位**：`msg[6]/msg[0]`（`01ead54f`，LOOPING）与 `msg[6]/msg[4]`（`00ecd506`，SINGLE_PLAY）。生效索引一次只指向一个槽，`UniqueBase` 不会同时看到两者，`ambiguous-base` 风险不成立。

**由此得到一条实现约束**：clip 收集必须**按名字**，不能按对象身份去重或过滤——同名片段在私有图里确实有多份，按对象筛会漏（v200 的做法仍是对的）。

## 五、不改代码也能得到的两条结论

1. **卸装不受 v204 影响**：单手卸装片段是 `SINGLE_PLAY`，旧门本来就能过。卸装若要失败，原因不会是模式门。
2. **左手若失败，原因一定不是模式门**：左手片段里 `1HM_Equip` / `WeapSoloEquip` / `MRh_and_MLh_ForceEquip` / `Shd_Equip_1HMOut` 都是 `SINGLE_PLAY`；只有 `Stf_Equip`（法杖）是 LOOP。

## 六、建议的下一步

两项离线前置工作都已完成，扩域可以直接进入实现：

1. ~~给 `HkxDump` 加对象地址~~ —— **已完成**（DUMP-VERSION 4，`obj=`），§一 与 §四.2 的两个歧义均已解开。
2. ~~用 v204 的二进制跑一次左手装备~~ —— **已用代码核实，不必上机**：入口条件是

   ```cpp
   panel_clip_projection_enabled() && !unequip && form == WeaponForm::kOneHanded &&
   previous_hands[0] != observation.hands[0] && weapon_type in [kOneHandSword, kOneHandMace]
   ```

   `previous_hands[0] != observation.hands[0]` 要求**右手**变化。左手换装时 `hands[0]` 不变，因此**根本不进投影**，直接走 `selector_equip_bases`。源码注释也是这么写的：「Left-only transitions still use the typed and generic policy bases」。

   **结论：批次 3 的左手域（C）需要改入口条件，而不只是改 selector 采样。** 同理，卸装（域 E）被 `!unequip` 挡住。

第 2 点改变的是**工作量判断**：域 C 与 E 各自都需要一次入口条件的改动，风险高于批次 1/2。

**下一步的实际起点**：批次 1（域 B 右手强制替换）。它只需要在现有的单 selector 路径上多认几个事件 ID 与一套 selector 名，不改状态机采样模型，也不动入口条件——是风险最低的一次扩域。

## 七、证据与复现

| 文件 | 用途 |
| --- | --- |
| `build/hkx-audit/weapequip_ids.txt` | `weapequip.hkx` 单文件 dump（DUMP-VERSION 4，含 `mode=` 与 `obj=`，本文的对象身份结论全部来自它） |
| `build/hkx-audit/weapequip_modes.txt` | 上一版 dump（含 `mode=` 无 `obj=`，保留作对照） |
| `build/hkx-audit/master_modes.txt` | `0_Master.hkx` 全量 dedupe dump（15.5 MB） |
| `docs/diagnostics/g5-transition-probe-v5-20261119/hkx/0_master_default_state_subtree.txt` | 九状态机与转移表 |
| `docs/diagnostics/g5-transition-probe-v5-20261119/hkx/weapequip_weap_equip_subtree.txt` | `WeapEquip` 子树 |

复现：

```bash
cd build/hkx-audit
dotnet HkxDump/bin/Release/net10.0/HkxDump.dll \
  "E:/SkyrimAE/mods/Pandora_Output/meshes/actors/character/behaviors/weapequip.hkx" \
  weapequip_modes.txt \
  "E:/SkyrimAE/mods/Pandora_Output/meshes/actors/character/behaviors"
```

### 关于 `obj=`

`HkxDump` 的 DUMP-VERSION 4 起对 `STATE` / `GEN` / `MSG` / `CLIP` 打印 `obj=<8 hex>`，取值是 `RuntimeHelpers.GetHashCode`——即时引用身份哈希，非虚方法，因此即使某个类型重写了 `GetHashCode` 也不会把两个不同节点并成一个 id。读法：

| 现象 | 含义 |
| --- | --- |
| 同一 `obj` 出现在两条路径 | **同一个对象**被两个父链引用（如 `Weap_EquipDefaultState` 与移动域 `msg[5]/b`） |
| 不同 `obj`、同名 clip | 两个独立节点，各自声明 mode（如三处 `Mac_Equip`） |
| `GEN … (seen) obj=X` | 该对象此前已输出，`X` 指向首次定义处 |

⚠️ 不要对 `0_Master.hkx` 用 `--full`：本轮实测它在 12.9 MB 图上指数爆炸，10 分钟产出 12.2 GB 后被终止。dedupe 模式足够。
