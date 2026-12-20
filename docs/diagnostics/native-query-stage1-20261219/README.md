# 原生动画查询可行性 · 阶段 1 离线审计（默认对象 67/68/81/82 · IDLE 子树）

日期：2026-12-19。数据源：本机 Skyrim SE AE 1.6.1170 安装（`E:/SteamLibrary/steamapps/common/Skyrim Special Edition/Data`）、MO2 配置 `E:/SkyrimAE/profiles/AE-Track2`（`loadorder.txt` 904 条、`plugins.txt` 819 个启用插件）。脚本与中间产物在 `build/stage1-audit-20261219/`（gitignored）。

## 1. 默认对象索引映射（DOBJ 原始顺序 ≠ CommonLib 枚举）

`Skyrim.esm` 的 `DOBJ`（`FormID 0x31`）`DNAM` 是 303 个 8 字节 `(4 字符 uniqueID, u32 FormID)` 对，顺序与 `CommonLibSSE/include/RE/B/BGSDefaultObjectManager.h` 的 `DefaultObjectID` 枚举**不同**：枚举 67/68/81/82 是 `kActionDraw/kActionSheath/kActionForceEquip/kActionShieldChange`，而 DNAM 下标 67=`AAVR`、68=`AAVI`、81=`AAR2`、82=`AAB1`。按 uniqueID 对应：

| 默认对象（枚举） | 枚举值 | uniqueID | DOBJ DNAM 下标 | FormID | 类型 |
| --- | --- | --- | --- | --- | --- |
| kActionDraw | 67 | `AADR` | 72 | 0x132af | AACT `ActionDraw` |
| kActionSheath | 68 | `AASH` | 73 | 0x46baf | AACT `ActionSheath` |
| kActionForceEquip | 81 | `AAFQ` | 86 | 0x2adf1 | AACT `ActionForceEquip` |
| kActionShieldChange | 82 | `AASC` | 87 | 0x94065 | AACT `ActionShieldChange` |

- 运行时 `BGSDefaultObjectManager::GetObject(DefaultObjectID)`（`extern/CommonLibSSE/src/RE/B/BGSDefaultObjectManager.cpp:35`）按枚举值直接索引 `objects[idx]`（≤182 不偏移；AE 1.7.99+ 对 ≥188 有 +1/+6 偏移，与本组无关），`InitItemImpl` 用 `DEFAULT_OBJECT_DATA` 表的 uniqueID 建映射（`DEFAULT_OBJECT_DATA` 表在解包镜像 `build/g1-audit-20261023/SkyrimSE.original.exe.unpacked.exe` 偏移 ~0x1fd75a4 起，每条 0x18 字节，`uniqueID` 在 +0x0C）。因此"默认对象 67/68/81/82"指枚举值，对应上表 FormID。
- 唯一含 `DOBJ` 的模组是 `CBBE 3BA/3BBB.esp`（`plugins.txt:251` 启用），`DNAM` 仅 16 B（`SAT1=0`、`MHFL=0x1002ecc`），**不覆盖**上述四项。

## 2. 实际加载顺序下的 IDLE 获胜树

按 `loadorder.txt` 顺序重放全部 904 个插件的 `IDLE` 记录（同 FormID 后者覆盖前者），取 4 个 AACT 根及 `ANAM`（父列表，子→父）可达的闭包（根树共 226 条获胜 IDLE 记录，来自 5 个插件：Skyrim.esm、Update.esm、Dawnguard.esm、Dragonborn.esm、SCSI-ACTbfco-Main.esp）。**覆盖发生在官方 DLC 与 BFCO**：

- `Update.esm`：插入 `NonMountedDraw`(0x1000992)/`MountedDraw`(0x100098b)（父 Root 0x132b0）、`NonMountedForceEquip`(0x1000993)/`MountedForceEquip`(0x100098d)（父 ForceEquipRoot 0x2adf2），并覆盖 `ForceEquipWeaponsNotOut`(0xed1)、`ForceEquipRoot`(0x2adf2)、`DrawMagic`(0x89010)、`DefaultDrawWeapon`(0x89011)、`DefaultSheathe`(0x46bb2)。
- `Dawnguard.esm`：覆盖 `WeaponRightHandEquip`(0x2adf4)、`MagicRightHandEquip`(0x2adf3)、`SwimmingForceEquip`(0xff09a)。
- `Dragonborn.esm`：插入 `MC_ForceSheathe`(0x1000952)（父 SheathRight 0x46bb0/PlayerCancelBowAttack 0x46bb1，ENAM `UnequipNoAnim`）。
- `SCSI-ACTbfco-Main.esp`：覆盖**玩家收鞘根子项** `SheathRight`(0x46bb0, EDID `G_SheathRight`)，条件变为 `GetKnockStateEnum==0 && !IsAttacking && !IsSwimming`（f725/f672/f185）；无任何模组覆盖 `ActionDraw`/`ActionForceEquip` 的玩家根或 219 个玩家分支 IDLE。

四棵树节点数（含兽类/生物分支）：ActionDraw 85、ActionSheath 75、ActionForceEquip 339、ActionShieldChange **0**。`ActionShieldChange`(0x94065) 没有任何 IDLE 的 `ANAM` 引用（`Skyrim.esm` 无子 IDLE；模组亦无），该默认对象当前不挂 IDLE 子树。

### 2.1 玩家（人形）分支结构（获胜记录）

**ActionDraw**（0x132af → `DrawSheathRoot` 0x132b0 [Skyrim.esm]）：
- `DrawSheathRoot` 条件：`GetKnockStateEnum==0`(725)、`GetPairedAnimation==0`(313)、`IsBleedingOut==0`(580)
- → `NonMountedDraw` 0x1000992 [Update.esm]：`GetGraphVariableInt(bWantMountedWeaponAnims)==0`(675, CIS1)
  - → `DrawMagic` 0x89010 [Update.esm]：`GetEquippedItemType(right)!=8 && ==9`（597；右手不持杖且为法术）→ ENAM `Magic_Equip`
    - → `DefaultDrawWeapon` 0x89011 [Update.esm]：ENAM `WeapEquip`
  - → `DefaultDrawWeapon` 0x89011 [Update.esm]：ENAM `WeapEquip`
- `MountedDraw` 0x100098b [Update.esm]：`bWantMountedWeaponAnims==1`

**ActionSheath**（0x46baf → `G_SheathRight` 0x46bb0 [SCSI-ACTbfco-Main.esp]）：条件 `GetKnockStateEnum==0 && IsAttacking==0 && IsSwimming==0`
- → `PlayerCancelBowAttack` 0x46bb1 [Skyrim.esm]：`GetIsID==1`(72, p1=7→NPC_? 见注) // `GetAttackState==8 OR ==10`(574) // `GetEquippedItemType(left)==7`(597)
  - → `MC_ForceSheathe` 0x1000952 [Dragonborn.esm]：`IsOnFlyingMount==0`(730) && `GetGraphVariableInt(bWantMountedWeaponAnims)==1` && `GetGraphVariableInt(iRightHandType)!=0` && (`iRightHandType==8 OR ==11`)（675 ×3，CIS1 字符串）
    - → `DefaultSheathe` 0x46bb2 [Update.esm]：ENAM `Unequip`
- → `DefaultSheathe` 0x46bb2 [Update.esm]：ENAM `Unequip`

**ActionForceEquip**（0x2adf1 → `ForceEquipRoot` 0x2adf2 [Update.esm]，条件 `GetPairedAnimation==0`(313)）：
- → `MountedForceEquip` 0x100098d [Update.esm]：`bWantMountedWeaponAnims==1`
- → `NonMountedForceEquip` 0x1000993 [Update.esm]：`bWantMountedWeaponAnims==0`
  - → `ForceEquipWeaponsNotOut` 0xed1 [Update.esm]：`IsWeaponMagicOut==0`(101)
    - → `shieldForceEquip` 0xecf [Skyrim.esm]：`GetEquippedItemType(left)==10`(597) → ENAM `ShdEquip`
    - → `torchForceEquip` 0xed0 [Skyrim.esm]：`GetEquippedItemType(left)==11`(597) → ENAM `torchEquip`
    - → `SwimmingForceEquip` 0xff09a [Dawnguard.esm]：`IsSwimming==1`(185) && `IsWeaponMagicOut==1`(101)
      - → `WeaponRightHandEquip` 0x2adf4 [Dawnguard.esm]：`IsWeaponMagicOut==1` && `GetEquippedItemType(right)!=8`(597) && `GetEquippedItemType(left)==12`(597)
        - → `MagicRightHandEquip` 0x2adf3 [Dawnguard.esm]：`IsWeaponMagicOut==1`
          - → `OnlyLeftHandChangesMagicOut` 0x58db4 [Skyrim.esm]：`GetReplacedItemType(left)==-1 OR ==0`(664)
            - → `LeftMagicForceUnequip` 0x4e213：`GetEquippedItemType(left)==0`(597) → `LeftMagicForceEquip` 0x58db5 ENAM `MagicForceEquipLeft`
            - → `LeftMagicForceEquip` 0x58db5 ENAM `MagicForceEquipLeft`
            - → `OnlyRightHandChangesMagicOut` 0x58db6：`GetReplacedItemType(right)==-1 OR ==0`(664) → `BothHandsChangeMagicOut` 0x58db7 ENAM `MagicForceEquip`
          - → `OnlyRightHandChangesMagicOut` 0x58db6：`GetReplacedItemType(right)==-1 OR ==0` → `BothHandsChangeMagicOut` ENAM `MagicForceEquip`
          - → `BothHandsChangeMagicOut` 0x58db7 ENAM `MagicForceEquip`
        - → `BothHandsChange` 0x58db1 ENAM `WeapOutRightReplaceForceEquip`
        - → `OnlyLeftHandChanges` 0x58db2：`GetReplacedItemType(left)==-1 OR ==0`(664)
          - → `WeapShieldEquip` 0x2baef：`GetEquippedItemType(left)==10` → `ShdEquip`
          - → `TorchEquip` 0x37c56：`GetEquippedItemType(left)==11` → ENAM `torchForceEquip`
          - → `SoloWeapEquip` 0x37b79：ENAM `WeapSoloEquip`
          - → `StaffMagicShieldTorchANDWeapEquip` 0x4e212：`(GetEquippedItemType(left)!=8 && !=1 && !=2 && !=3) OR ==4`（597 ×5）→ ENAM `WeapOutLeftReplaceForceEquip`
          - → `MagicWeaponForceEquip` 0x884ff：`GetReplacedItemType(right)==0`?（706 `HasBoundWeaponEquipped`? 实际 f706=HasBoundWeaponEquipped，p1=1，op0，or=True）→ `BothHandsChange` ENAM `WeapOutRightReplaceForceEquip`
          - → `LeftH2HEquip` 0xd520e：`GetEquippedItemType(left)==0` → `StaffMagicShieldTorchANDWeapEquip`…
        - → `StaffMagicShieldTorchANDWeapEquip` 0x4e212（同上条件）
        - → `MagicWeaponForceEquip` 0x884ff
      - → `WeaponRightHandEquip` 0x2adf4（另一路径）
      - → `MagicRightHandEquip` 0x2adf3（另一路径）
    - → `StaffMagicShieldTorchANDWeapEquip` 0x4e212 [Skyrim.esm]：`(GetEquippedItemType(left)!=8 && !=1 && !=2 && !=3) OR ==4` → ENAM `WeapOutLeftReplaceForceEquip`
  - → `OnlyLeftHandChanges` 0x58db2 / `WeapShieldEquip` / `TorchEquip` 等（同分支复现）
  - → `BothHandsChange` 0x58db1 ENAM `WeapOutRightReplaceForceEquip`
  - → `MagicWeaponForceEquip` 0x884ff → `BothHandsChange`
  - → `LeftH2HEquip` 0xd520e
- 另有 Falmer/生物专用分支（`Falmer1HMSoloForceEquip`、`Falmer1HMShieldForceEquip` 等），人形玩家不命中。

注：`0x46bb1 PlayerCancelBowAttack` 的 `GetIsID` p1=0x7 为引用/参数（不是必查项）；其余 72/574/597 值按 `TESCondition.h` 的 `FunctionID`：72=kGetIsID、101=kIsWeaponMagicOut、185=kIsSwimming、313=kGetPairedAnimation、574=kGetAttackState、580=kIsBleedingOut、597=kGetEquippedItemType、664=kGetReplacedItemType、672=kIsAttacking、675=kGetGraphVariableInt、706=kHasBoundWeaponEquipped、714=kIsBeingRidden、725=kGetKnockStateEnum、730=kIsOnFlyingMount。`GetEquippedItemType` 值 = `WEAPON_TYPE`（0 空手,1 剑,2 匕首,3 斧,4 钉锤,5 双手剑,6 双手斧,7 弓,8 法杖,9 弩）+ 10=盾、11=火把、12..16=法术系、17=卷轴（与 `src/animation/oar/hooks.cpp:426-455` 的 `equipped_type` 一致）。

### 2.2 四个关键条件在树中的分布

| 条件 | 出现次数（操作于玩家分支） | 读什么 |
| --- | --- | --- |
| 101 `IsWeaponMagicOut` | 23 | Actor 武器状态位（当前持出/收鞘） |
| 597 `GetEquippedItemType` | 197 | AIProcess 当前装备槽（左 0 / 右 1） |
| 664 `GetReplacedItemType` | 102 | HighProcessData 两个有符号短整数（旧类型，可能 -1） |
| 675 `GetGraphVariableInt` | 3+8 | 世界图变量（`bWantMountedWeaponAnims`、`iRightHandType`） |
| 72/185/313/574/580/672/706/714/725/730 | 少量 | 其它（GetIsID/IsSwimming/GetPairedAnimation/GetAttackState/IsBleedingOut/IsAttacking/HasBoundWeaponEquipped/IsBeingRidden/GetKnockStateEnum/IsOnFlyingMount） |

## 3. 对阶段 1 的结论与缺口

1. **默认对象 67/68/81/82 的 IDLE 子树已导出**（`build/stage1-audit-20261219/winner_idle_trees.json` + `winner_trees.txt`；原始 `idles_skyrim.pkl`/`tree_ids.json`）。玩家分支只依赖 101/597/664/675 + 少量状态条件。
2. **覆盖来源**：Dawnguard 改写了 `WeaponRightHandEquip/MagicRightHandEquip/SwimmingForceEquip` 条件（把右手 `GetEquippedItemType` 改为 `!=8 && left==12` 等），Update 插入 `NonMountedDraw/NonMountedForceEquip` 等（带 `bWantMountedWeaponAnims` 变量），Dragonborn 插入 `MC_ForceSheathe`；BFCO 覆盖 `G_SheathRight` 根。**任何"只读 Skyrim.esm"的导出都不等于实际加载结果**——阶段 1 必须以获胜树为准。
3. **`GetEquippedItemType` 值域**已对上 `WEAPON_TYPE` + 10/11/12..17 的映射；`GetReplacedItemType` 用左 0/右 1、旧值可能 -1（与文档 §2 一致）。
4. **`ActionShieldChange` 无 IDLE 子树**：该默认对象当前不产生动作事件名（至少 IDLE 侧）。
5. **阶段 1 余项状态**（本轮完成后见 §5–§10）：
   - A 路径 43645/37147/24602 的签名、所有权与调用上下文复核 → §4 已完成；A 资源链 43625/32628/32665/32633/32660/13106/63468 → §8；
   - B 路径 32693/32696 字段/ABI 与 `GetClipInfo` relocation=0 的前置阻断 → §9 已完成（含 `0x53FE91`/`0xBC7412` 单字节写确认）；
   - 离线负例（手序、缺失默认对象、旧值 -1、同名不同项目、多候选、序列、失效角色、过期请求）→ §6 已设计，未落地执行；
   - 实际游戏内验证（需要上机，尚未做）→ §10。

脚本：`build/stage1-audit-20261219/{esp_common.py,dobj_fast.py,index_skyrim.py,tree_dump.py,scan_overrides.py,winner_tree.py,winner_tree_dump.py}`。

## 4. A 路径静态复核（43645 / 37147 / 24602，AE 1.6.1170）

用 `build/g1-audit-20261023/disasm_func.py` 对解包镜像 `SkyrimSE.original.exe.unpacked.exe`（SHA-256 `843823c1…719a2b`）复查：

- **43645**（RVA `0x7c66b0`）签名（由指令推断）：`bool f(TESObjectREFR* source /*rcx*/, int32_t* defaultObjectId /*rdx*/, std::string* out /*r8*/)`。
  - `movsxd rbx, dword ptr [rdx]` 取默认对象编号；`cmp byte ptr [rax+rbp+0xb90], bl` 查 `BGSDefaultObjectManager` 的初始化位（`rbp` = 单例，`objects[]` 在 `+0x20`），再 `mov r9, [rbp+rax*8+0x20]` 取 `objects[id]` 作为 ActionData 的 target/action 对象。
  - 在栈上构造局部 `ActionData`（`call 14993` with rcx=&obj, edx=2（priority）, r8=source, r9=objects[id]；两次 `14970`；`call 69166(rcx=out, rdx=&localString)` 深拷贝事件名），`call 37147(rcx=[global], rdx=&ActionData)`，返回 `al`（bool）。函数体**没有派发调用**（无 58330/58377/38048）。
  - 该函数要求 **有效来源 TESObjectREFR**（第一参数），不能只传两双手的 FormID；且 43645 只接受默认对象编号（int32），默认对象缺失时由下层 37147/24602 回退。
- **37147**（RVA `0x65cd10`）签名：`bool f(rcx=全局上下文（由调用方传入，函数内未再使用）, rdx=TESActionData*)`：
  - `mov rax, [rdx+0x28]`；若该字符串非空（已有 animEventName）直接返回 true（`mov al,1; ret`）；
  - 否则 `mov rcx, [0x20f8980]`（全局单例）+ `call 24602`；返回 null 时 `mov dword ptr [rbx+0x38], -1` 并返回 false。
- **24602**（RVA `0x3b1f80`）签名：`TESIdleForm* f(rcx=全局单例, rdx=TESActionData*)` — 进入后 `test rdx,rdx; je 0x3b20e9`（空动作数据直接返回空）。后续按 `BGSAction.index` 遍历 IDLE 条件树（见 `sites.tsv` 的 24602→24599/24570/24618 行）。
- **对阶段 2 的含义**：43645 的调用上下文（其内部用到的全局 `[0x31877c0]`、`[0x20f8980]`）需要确认线程安全与副作用；它只产出事件名，不派发，但必须传真实来源（且 `ActionData+0x28` 已有 non-empty 时 37147 会**跳过**解析直接成功——即"已有事件名"时返回的并非本次解析结果，这是判读时必须区分的情况）。

## 5. 条件依赖表（阶段 1 要求）

获胜树里出现的全部条件（含野兽/生物分支；玩家分支只用到其中的 101/597/664/675 + 状态类）。引擎读取来源据 [native-action-driver README](../native-action-driver-ae1170/README.md#L55)。所有 CTDA 的 `runOn=0`、`ref=0`（全部对 subject 求值），未见 script 或外部引用条件。

| 条件 FunctionID | 引擎实际读取 | 面板局部上下文能否提供 | 处理 |
| --- | --- | --- | --- |
| 101 `IsWeaponMagicOut`（23 次） | Actor `+0xCC` 武器状态位（21501） | **能**（面板 `observed.drawn` / `projected-drawn` / 期望状态） | 面板用自身状态；世界位与面板可能不同，禁止读取世界值冒充 |
| 597 `GetEquippedItemType`（210 次，p1 0=左 1=右） | AIProcess 当前装备槽（21677→39195/39196→14220）；值 = `WEAPON_TYPE` + 10/11/12..17 | **能**（左右手 FormID → 类型，`src/animation/oar/hooks.cpp:426-455` 已有映射） | 引擎手序 **左 0 / 右 1**，面板数组右 0 / 左 1，必须显式转换；`0` 空手与 `-1` 未知分开，未知不得当空手 |
| 664 `GetReplacedItemType`（102 次，左 0/右 1） | HighProcessData `+0x3F8/+0x3FA` 两个有符号短整数（21678→39520） | **部分**（只有面板已接受的前一状态可当虚拟旧值） | 世界值可能早于上一次菜单变化；`-1` 为未知；面板查询应显式指定旧值来源而非读世界值 |
| 675 `GetGraphVariableInt`（14 次；玩家树用 `bWantMountedWeaponAnims`、`iRightHandType`） | 世界图变量（21745，holder 槽 `0x11`） | **能推导**（非坐骑=0；`iRightHandType` 由右手类型/火把推导） | Dragonborn `MC_ForceSheathe` 仅在 `bWantMountedWeaponAnims==1 && iRightHandType!=0 && (iRightHandType==8 \|\| ==11)` 时命中；暂停时世界值可能是旧状态 |
| 72 `GetIsID`（1 次，p1=7，`PlayerCancelBowAttack`） | 引用/参数 | 需核对 p1=7 指向（当前未定） | 仅 1 个节点；阶段 2 若走该分支需先确认 |
| 185 `IsSwimming`（5） | 角色状态位 | 能（暂停站立待机 = false） | 与真实角色同步时仅作对照 |
| 313 `GetPairedAnimation`（2） | 角色状态位 | 能（false） | 同上 |
| 574 `GetAttackState`（10，值 8/10） | 角色状态位 | 能（待机 = 非攻击） | 同上 |
| 580 `IsBleedingOut`（1） | 角色状态位 | 能（false） | 同上 |
| 672 `IsAttacking`（2） | 角色状态位 | 能（false） | 同上 |
| 706 `HasBoundWeaponEquipped`（12，p1=1） | 绑定武器槽 | **未追踪**（面板无绑定武器状态） | 标未知；不得用常量 0 伪造 |
| 714 `IsBeingRidden`（1） | 马匹状态 | 能（false，非坐骑） | 仅 Horse 分支 |
| 725 `GetKnockStateEnum`（2） | 角色状态位 | 能（0） | 同上 |
| 730 `IsOnFlyingMount`（2） | 角色状态位 | 能（false） | 仅 Dragonborn `MC_ForceSheathe` |

**顺序限制（"先查事件、后传手型"）**：`43625` 先调用 `43645` 解析事件名，**之后**才收集左右手类型传给 `32628`。因此事件解析时条件树里的 597/664/675 仍读真实 Actor（暂停时是世界值），`32628` 收到的手型不能再回灌事件解析。若某分支（如 `DrawMagic` 的 `597!=8 && 597==9`、`ForceEquip` 的大量 597/664 分支）只在给定的手型下命中，那么在实际状态不匹配时"只给意图"的查询会选错分支——这正是阶段 2a/2c 要实测的。只有事件名确定后，`32628` 的资源查询（`32628→32665→32633→32660`）才接收调用方给定的手型。

## 6. 离线负例设计（阶段 1 要求）

八类负例全部在离线替身/受控输入上执行，**不调用玩家 `DrawWeaponMagicHands`、`Process`、`NotifyAnimationGraph`，不替换其管理器，不修改玩家变量**。目标：证明无效目标在调用前被拒绝，借用对象不跨请求/跨帧保存。

| 负例 | 构造（离线） | 期望 |
| --- | --- | --- |
| 手序 | 同一左手盾/右手剑，分别按引擎手序（左 0 右 1）与面板数组（右 0 左 1）喂入条件求值；再交换两值 | 适配层必须显式转换；不转换时分支结果与引擎不一致，测试应能检出 |
| 缺失默认对象 | 默认对象编号未初始化/无 action/`objects[id]` 为空（对应 `43645` 的初始化位检查） | 调用前拒绝，返回 false/空事件，不进入 `37147`/`24602` |
| 旧值为 -1 | `GetReplacedItemType` 旧值设为 -1（未知）与 0（空手） | 分别记录为未知/空手，不把 -1 当 0；依赖 `==-1 \|\| ==0` 的分支按引擎语义（OR）求值 |
| 同名不同项目 | 两个项目含相同事件名（如 `Unequip`/`Magic_Equip`）；`63595` 的 `ProjectDBData+0xc8` 按 id 表解析 | 必须按项目（`graph+0x1f0` 项目名）匹配，不得跨项目取第一个同名项；多候选时标"仅候选" |
| 多候选 | 事件名对应多个 `ClipData`/多个 IDLE 命中（或 `32660` 表内有多个匹配项） | 记录全部候选与截断情况，不静默取第一项；无法判定时返回"仅候选" |
| 序列 | 命中带序列的 IDLE（`24618` 推进序列）或 `32696` 读序列索引 | 序列未明时拒绝该结果；不把序列状态当稳定值 |
| 失效角色 | 传入空/已销毁 `TESObjectREFR`、空 `Source` holder、空动作数据 | 入口处判空拒绝（`24602` 已有 `test rdx,rdx`），不读取来源、不写入、不派发 |
| 过期请求 | 上一请求的结果在角色/图换代或装备变化后才被消费 | 结果带请求代次/快照身份，过期即丢弃；不写回、不派发 |

**已落地（2026-12-19）**：上述八类负例与条件依赖表已实现为引擎无关策略头 `src/animation/native_query_policy.h`、离线测试 `tests/native_query_policy_test.cpp`（10 项用例：手序转换、默认对象门禁、旧值 -1/0 区分、同名不同项目、多候选、序列、失效角色、过期请求、条件表与 OR 组求值、虚拟上下文不填 0）。运行：`build\run_native_query_test.bat` 或 `cl /nologo /std:c++latest /EHsc /W4 /WX /utf-8 /I src tests\native_query_policy_test.cpp` → `native query policy: 10 negative/context cases passed`。未调用任何游戏函数/玩家/管理器；仅为纯函数与数据类型。


## 7. 安全退出与借用对象规则（阶段 1 交付物）

- **查询前**：快照角色/装备/持出状态/图身份；任何一步的返回值校验（空指针、空事件名、返回 false）都直接回退到现有 OAR/私有图路线，不写任何状态。
- **查询中**：不调用 `Actor::DrawWeaponMagicHands`（41235/37279）、`TESActionData::Process`（41557）、`NotifyAnimationGraph`、不替换图管理器、不写玩家变量、不派发世界事件（`43645`/`37147`/`24602` 只解析事件名；`32693/32696→63374→63595→63859→65232→65237` 为图节点遍历/回调，是否产生共享写入与任务提交待 B 字段审计结论）。
- **借用对象**：`ActionData`、`ClipData` 记录、sink/adapter 指针与 `BSScrapArray` 只在单次调用栈内存活；需要跨查询保留的只有拷贝出的值（事件名、类型、有效性位），不保存任何借用指针。
- **释放**：容器由调用方按所有权表释放（`32696` 使用 `r14` sink、`68163` 插入；`63595` 经 `63859` 传 `graph+0xC0` character）；释放线程与锁重入见 §9。

## 8. A 路径资源映射与副作用复核（43625 / 43645 / 32628 / 32665 / 32633 / 32660 / 13106 / 63468）

### 8.1 签名与所有权表（阶段 1 交付物）

| 函数（RVA） | 推断签名 | 所有权 / 线程 | 关键行为 |
| --- | --- | --- | --- |
| `43645` (0x7C66B0) | `bool f(TESObjectREFR* source /*rcx*/, int32_t* dobjId /*rdx*/, BSFixedString* outEvent /*r8*/)` | 无全局所有权；局部 `ActionData`（14993 构造、14990 析构），`outEvent` 由调用方（`69166`/`cec820`）持有 | 查 `BGSDefaultObjectManager` 初始化位 `[+B90]`，`objects[id]` 缺失时 r9=0；构造 ActionData(priority=2, source, obj) 调 `37147`，随后把事件名拷到 `outEvent` 并返回 `al`。**注意：`37147` 返回 false 时仍会执行 `69166(outEvent, &localString)`**（0x7C6794–0x7C679F 无条件顺序），`outEvent` 可能被写入空串/残留，调用方须以返回值判有效。 |
| `37147` (0x65CD10) | `bool f(rcx=global, rdx=TESActionData*)` | 读 `[rdx+0x28]` 已有事件名则直接 true | 否则取 `[0x20F8980]` 调 `24602`；null 时写 `[rbx+0x38]=-1` 返回 false。 |
| `43625` (0x7C5B00) | `bool f(Actor* actor /*rcx*/, void* arg /*rdx*/, int32_t* dobjId /*r8*/, BSResourceList* out /*r9*/)` | 输出 list 由调用方释放（`69164` 逐个 + `cc7060/cc6b10`） | 先 `43645`；然后仅当 `dobjId==0x43`（67 kActionDraw）或 `0x51`（81 kActionForceEquip）时通过 `39195/39196→14220` 取左右手图类型、`FixedStrings` 取字符串、按 16 字节元素 append 两个 ID 记录；最后调 `32628(rcx=[0x3138D58], rdx=project key(43625 rdx), r8=&resolved event BSFixedString, r9=&records, stack=out)`（2026-12-20 复核修正：原表 `rdx=actor, r8=&dobjId` 为误读；`dobjId==0x16E` 时跳过 43645 直接进 32628 空事件路径）。 |
| `32628` (0x53C080) | `bool f(globalTable* a1 /*rcx=[0x3138D58]*/, void* a2, void* a3, void* a4)` | 无全局；输出由调用方 `32660` 写 | `32665(a2, a3, a1+8, a4, …)` 查表；命中后 `32660(result+0x30, out)`；返回是否命中。 |
| `32665` (0x53D570) | `void* f(table* rcx, key* rdx, struct* rbx=r8, a4=r9, …)` | 无；返回借用指针（不复制） | 用 `0xCC8460` 哈希 `[rcx]`，桶掩码 `[rbx+0xC]`、桶数组 `[rbx+0x28]`，链 `[+0x10]` 比较 key；命中 `[entry+8]` 调 `32633`，返回 `base + index*0x88`（元素步长 0x88），未命中返回 null。 |
| `32633` (0x53C320) | `int f(ctx* rcx, key* rdx, uint32 start /*r8d*/, filter* r9)` | 无；返回索引或 -1 | 从 `start` 遍历 `[rcx+0x10]` 条记录（每条 0x88），条件 `[r9+8]>0` 且 `[rsi+0x10]>0`；比较 `[rsi+0x18]` 的 key 表与 `[r13]`，读 `[rsi+0x28]` 数量、`[rbx+8..0xC]` 范围、`[rsi+0x80]` 标志；需解析时调 `0xBB6AA0`（manager hash lookup）。 |
| `32660` (0x53D190) | `bool f(container* rcx, outctx* rdx)` | 输出 vector 由调用方释放（`cc7060/cc6b10`） | 外层 `[rcx+0x10]`、元素 `rcx+0x20`（`[rcx+0x18]<0` 时内联），内层 `[elem+0x10]` 条与数组 `[elem]`；每项读两个 u32（`[rdx+rsi*4]` 与 `[rcx2+r10*4]`），经 `0xD0F380` 构造 **12 字节 BSResource::ID**：`fileID`（u32 @+0）、`"hkx\0"`（u32 @+4）、`dir`（u32 @+8），用 `0xCC6890` 追加；返回 `[rbx+0x10]!=0`。 |
| `13106` (0x193280) | `void f(obj* rcx, void* rdx, result* r8)` | 全局 `0x370B600`（ID→对象查找表，lock 引用）、`0x35F11D0/0x35F11E0`（once guard + allocator）；`[r8+8]` 懒建对象（0x98 字节，`63466` 构造） | 读 `[rcx+0x2C0]`，`0x179710` 查表并取引用；`byte [rbx+0x1A]==0x3E`（ACHR）才继续；调 `43625` 两次，`dobjId` 依次 **0x16E（366=enum kTotal 越界值，非实际默认对象）** 与 **0x43（67 kActionDraw）**；对返回列表每条记录调 `63468(manager=[r8+8], id, r8b=0, r9b=0)`；结束释放列表与 actor 引用。 |
| `63468` (0xBA8C00) | `void f(queueMgr* rcx, BSResource::ID* rdx, bool r8b, bool r9b)` | **写共享状态**：TLS 索引 `[0x35F0878]`、manager 全局 `[0x315C950]`，队列锁在 `manager+0xD0`（`0xBAB670` 获取、`0xBAC320` 提交、state CAS `[req+0xC]`）；成功入队到 `manager+0x1F8`（`0xBABBF0`） | 线程局部覆盖 `gs:[0x58]+idx*8+0x768` 为 `0x3A` 后恢复；跳过全零/无效 ID；经 manager 队列**异步提交 `hkx` BSResource::ID 加载**（当前帧不保证完成）。 |

**A 路径结论**：

1. **事件解析（43645→37147→24602）只写调用方局部对象**（ActionData、EventName 输出）；不写世界，不派发。`43645` 不校验 `source` 是否空（直接把 rcx 传给 14993 构造）；无效/空目标须由调用方在调用前拒绝。`37147` 已有事件名时短路返回 true，所以"返回成功"不等于"本次解析命中"。
2. **`43625` 的 0x16E 调用**：`0x16E=366` 在 CommonLib `DefaultObjectID` 中是 `kTotal`（未初始化/越界常量），`43645` 查 `objects[366]` 会落在对象数组之后；阶段 1 实测中该次调用结果必须记录（预期 `43645` 返回 false，不影响 `0x43` 那次），并在客户端**只按有效的 67/68/81/82 编号调用**，不复制 366。
3. **`32628→32665→32633→32660` 是纯内存查询**（无文件 I/O、无全局副作用）：`32665` 哈希查表、`32633` 遍历条件组、`32660` 只产出 `{fileID,"hkx",dir}` 的 `BSResource::ID` 列表。返回的 `BSResource::ID` 是资源标识（不是项目路径/片段名），要映射到实际项目（OAR/DAR 路径、文件名）仍需另一层（此表内没有字符串路径）。
4. **`63468` 有共享写入**：向全局资源管理器 `[0x315C950]` 的队列提交异步加载请求（`0x30000001→0x40000000` 状态迁移 + 入队），并维护 TLS/锁。**在只读查询阶段（只记录）不得调用 `63468` 或其上层 `13106` 的第二参数路径**，除非明确允许"提交异步加载"的副作用；若进入阶段 3A 资源查询，只能调用到 `32660` 拿到 ID 列表为止，是否加载由执行层决定并在实验记录中标注。
5. **`13106` 的懒建对象与全局表**：依赖 `0x370B600` 查找表与 `0x35F11D0/0x35F11E0` 全局分配器；离线/游戏外构造不可行。其 `byte [rbx+0x1A]==0x3E` 只接受 ACHR（ActorCharacter），非 Actor 直接拒绝——符合"失效角色调用前拒绝"的负例。
6. **`43645` 的初始化位检查**：`cmp byte [rax+rbp+0xB90], bl; je` → `objects[id]=0`，即默认对象未初始化时**不返回 false 而是继续**用 `r9=0`（目标为空）构造 ActionData 并调用 `37147`/`24602`；`24602` 对空 target/action 的处理需在阶段 2 实测确认（很可能返回 null → `37147` false）。因此"缺失默认对象"负例的预期不是"43645 立刻拒绝"，而是"返回 false 且 outEvent 无效/空"。

## 9. B 路径字段/ABI 复核（44448→32693→32696→63374→63595→63859→65232→65237→slot5 63923）

### 9.1 调用链与签名（指令级）

- **`44448` (0x7F9990)** `int f(this)`：读 `[this+0x80]`；为 0 时调 `32693(rcx=[this+8], rdx=this+0x28, r8=this+0x60)`，把 bool 映射为状态 2/1 写回 `[this+0x80]`；返回 `state!=2`。**有缓存副作用**（首次调用写 `[this+0x80]`）。
- **`32693` (0x53FA70)** `bool f(rcx=obj, rdx=outA, r8=sink)`：在栈上建容器（`0xCC67E0` 初始化、`0xCC6860`/`0xCC6890` 容器槽位），经 `[rcx+0x38]` 的虚表 `+0x10` 取对象 `[rbp+0x20]`；把该对象与 `edx=-1`（图下标默认）、`r8=局部容器`、`r9=原 r8` 传给 `32696`；随后对 `[rbp+0x20]` 做 `lock xadd [obj+8]` 引用计数释放（归零调 `[vtable]` 析构）。**无全局 ID 表加载。**
- **`32696` (0x53FD20)** `bool f(rcx=out, edx=graphIndex, r8=request, r9=sink)`：初始化局部容器（`cc67e0`，预留 0x20×0xA 槽）→ `63374(rcx=out, rdx=request, r8d=graphIndex, r9=&local, stack=&local2)`。成功返回后按步长 0x20 遍历结果，对每项：
  - `53FE16: mov rcx, [rip+0x2bf8f33]` → **全局 `0x3138D50`（无空检查）**，调 `0x537D50`（32573，查一个 hash 表；输入 `[rbp-0x39]` 与 `[rbx]`，`537D50` 内部访问 `rcx+0x10`/`+0x30`/`+0x14`/`+0x18`/`+0x38`/`+0x48`）；
  - 读取 `r15b = byte [rbx+8]`（53FE38）、`xmm6 = f32 [rbx]`（53FE3D）、`xmm7 = f32 [rbx-8]`（53FE41）；
  - 通过 `cc6890` 在 sink 的容器（`r14+0x18` 数组、`r14+0x10` 容量、`r14+8` 指针）追加 0x20 步长元素；
  - 写入元素：`+0x00`=rsi、`+0x08`=rdi（两个指针/字符串句柄）、`+0x10`=xmm7(f32)、`+0x14`=xmm6(f32)、**`+0x18` = `mov byte ptr [rax+0x18], r15b`（53FE91，单字节）**。
- **`63374` (0xBA4E30)** `bool f(rcx=manager, edx=graphIndex, r8=?, r9=sink)`：先调 `0x1949B0(rcx=manager+0xA0)`（守卫/锁构造）；`edx<0` 取 `[manager+0xB0]` 默认下标；`index >= [manager+0x50]` 直接 false；图元素 `[manager+0x48]+index*8`；`0xCEC820(sink, graph+0x1F0)` 复制项目名（`graph+0x1F0` = `BShkbAnimationGraph::projectName`）；然后调 `63595(graph, request, sink)`；最后按 `[rsp+0x50]` 引用计数对象做 `0x174F4B8` 比较/`lock cmpxchg`/`lock dec` 守卫释放。**manager+0xA0 守卫需按锁语义调用。**
- **`63595` (0xBB31B0)** `bool f(rcx=graph, rdx=request, r8=sink)`：门 `[graph+0x200]!=0`（`projectDBData`）；取 `[request+0x18]` 项数、`[request+8]` 项数组；每项 `0xCC8460` 哈希后查 `projectDBData+0xC8` 哈希表（掩码 `+0xAC`、哨兵 `+0xB8`），命中取 `[entry+8]` 追加；**只有解析计数 == 请求项数**才调 `63859(rcx=graph+0xC0, rdx=值数组, r8=sink)`；否则返回 false。`[projectDBData+0xC8]` 有 null 检查（安全）。
- **`63859` (0xBC32D0)** `bool f(rcx=character /*graph+0xC0*/, rdx=values, r8=sink)`：门 `[rcx+0x58]!=0`（`character.behaviorGraph`）；在栈上构造 adapter `{vtable=0x1989360, +8=sink, +0x10=values, +0x1C..}` 并调 `65232(ctx, character, adapter)`。**vtable `0x1989360` slot5 = `63923`。**
- **`65232` (0xC28AF0)** `bool f(rcx=ctx, rdx=character, r8=adapter)`：`58315` 建 hkbContext；`rdi=[character+0x58]`；门：`behaviorGraph` 非空且（`byte [behaviorGraph+0x12C]` isActive 或 `byte [adapter+9]` force）；`xmm1=1.0`（force）否则 `0.04`；`eax=[behaviorGraph+0x128]`（int16 numStaticNodes）× rate → pow2 上取整得计数；`0x20243BC` 常数（`0xEFBEADDE/0x41993508`）；`[0x35F11D0]==2` 静态守卫否则 `0xCC4680`；`0xCC3660([0x35F11E0],0)` = `MemoryManager::GetThreadScrapHeap`；`0xCC54D0(heap, count*0x18, 8)` 分配并清零 `[+0x10]`；组装栈参数调 `65237`；`65235` 清理。
- **`65237` (0xC28F30)** 4250 B 递归遍历：`[r9]` vtable slot1 取对象；使用 `behaviorGraph` 虚槽 `+0xA8/+0x20/+0x40/+0x28` 等；**反复通过 TLS 分配器**（`mov ecx,[0x31B14D4]` + `call [0x174F440]`，无空检查）、全局单例 `[0x2019838]` 的 `[rax+0x20]` 虚调用（无 null 检查）、递归调用自身≥12 处、回调 `0x65233/0x65238` 以及大量身份 getter（`0xAC2A20` 等）。**先调 `[r9]+8`（vtable slot1）——若 `r9` 空/未初始化即崩溃。**
- **`63923` (0xBC72E0)** 是 vtable `0x1989360` slot5（由 `63859` 装入）：读 `rcx=[rsp+0xD0]`，门 `word [rcx+8]!=0`、`byte [rdi+0x1C]!=0`；读 `[r9+0x88]+0x10`（若有）加 `xmm2`、`[r9+0x38]&~1` tagged 指针、`byte [r9+0x73]&4`、`f32 [r9+0x64]`、`f32 [rcx]`、`f32 [rcx+4]`；`0xCEC5D0` 建 `BSFixedString`；按 0x20 步长 append 到 sink buffer（`[rdi+8]`：`+8` 数组、`+0x10` 容量、`+0x18` 容器），写入 `+0`（串）、`+8/+0xC/+0x10/+0x14`（f32）、**`+0x18` 单字节 `al`**（`0xBC7412`），返回 true。**`[rdi+8]` 在 `cc6890` 前未判空。**

### 9.2 字段/ABI 结论

| 项 | 结论 |
| --- | --- |
| **`UtilsClipData` +0x18 差异** | `32696` 在 `0x53FE91` 写 **1 字节**（`mov byte ptr [rax+0x18], r15b`），`63923` 在 `0xBC7412` 也写 **1 字节**（`mov [rbx+0x18], al`）；CommonLib `UtilsClipData::currentTime` 把 `+0x18` 声明为 `float`（4 字节，`static_assert sizeof==0x20`）。记录前 0x18 字节（`+0..+0x14`）与 `ClipData` 字段（string@0、float@8/c/10/14）一致，但 `+0x18` 是 **bool/状态位**而非时间；若按 CommonLib 封装读取 `currentTime`，高 3 字节是未写残留 → **禁止按 `UtilsClipData`/`GetClipInfo` 封装调用**，只能记录原始字节与有效性。 |
| **`GetClipInfo` / `GetClipInfoFromEvent` relocation=0** | CommonLib `AnimationSystemUtils.cpp:35-47` 的 `RELOCATION_ID(31942/31940, 0)` 的 AE 值为 0，不是可调用地址；实际实现对应链为 `32693/32696`（本审计），但它们的调用约定/ABI 与 `UtilsClipData` 不一致（见上），**两处都不满足"可直接按封装调用"**。 |
| **字段偏移（`63923`/`32696` 读取的对象）** | adapter：`+0x1C` 字节门；context（`rcx=[rsp+0xD0]`）：`+8` word 门、`+0/+4` 两个 f32；`r9`（上下文对象）：`+0x38` tagged 指针、`+0x73` 标志位、`+0x64` f32、`+0x88`→`+0x10` f32；sink buffer：`+8` 数组、`+0x10` 容量、`+0x18` 容器；元素 0x20 步长：`+0/+8` 句柄、`+0x10/+0x14` f32、`+0x18` 单字节。 |
| **全局/静态依赖（潜在 `relocation=0` 类风险）** | `32696`：`0x3138D50`（无空检查，`537D50` 内部 `rcx+0x10` 解引用）；`65232`：`[0x35F11D0]` once guard、`[0x35F11E0]` allocator、`0x20243BC` 常量；`65237`：`[0x31B14D4]`+`[0x174F440]` TLS 分配器（无空检查）、`[0x2019838]` 静态单例虚调用（无 null 检查）、`0x1776840/0x1768160` 容器 vtable；`63923`：`[rdi+8]` sink buffer 无 null 检查。**这些都是运行时全局/单例**，在游戏内已初始化才可用；离线/停靠环境不可调用。 |
| **线程/重入/分配** | `63374` 用 `manager+0xA0` 守卫（锁/引用计数）；`63468`（A 路径）用 TLS+manager 锁；`65232` 用 `[0x35F11D0]` once + 线程 scrap heap；`65237` 用 TLS 分配器（`[0x31B14D4]`）且为递归。**没有证据表明整条 B 链可从非主线程调用**（`63374` 有锁，但 `65237` 依赖 thread scrap heap/TLS）。应在主线程、图暂停且 `isActive`/`numStaticNodes` 有效时调用。 |
| **共享写入/派发** | `63595→63859→65232→65237` 只读 `graph/projectDBData/character` 并写调用方 sink buffer（`63923` 追加记录）；未见世界事件派发/任务提交/玩家状态写入。`65237` 有回调机制（slot5）与局部临时分配，分配在调用返回前通过 `65235` 清理（`65232` 末尾）。`63374` 的 `manager+0xA0` 守卫对象有 `lock cmpxchg`/`lock dec` 的引用计数操作（属正常锁/引用维护，不是业务状态）。 |
| **无贡献片段风险** | 预测列表只来自当前 `behaviorGraph`（`isActive` 门）与 `numStaticNodes`；候选含"当前活动图节点"或零权重片段——**访问到图节点不能证明其产生最终姿态**（与可行性文档 §B 风险一致）。 |

### 9.3 B 路径结论（阶段 1）

1. **可读但不可按 CommonLib 封装调用**：`GetClipInfo*` 的 AE relocation=0；实际链（`32693/32696`）的 `+0x18` 是单字节而 `UtilsClipData` 是 float。任何客户端代码只能把 0x20 记录当原始字节（`u64@0`、`u64@8`、`f32@0x10`、`f32@0x14`、`u8@0x18` + 3 字节保留）记录并单独校验，**禁止推算时间/速度/权重**。
2. **运行前提**：需要真实 `BSAnimationGraphManager`（或图对象）+ 有效 `character.behaviorGraph`（`[+0x58]`）且 `isActive([+0x12C])` 或 force 位；`projectDBData([graph+0x200])` 非空；`0x3138D50`、`[0x35F11D0/0x35F11E0]`、`[0x31B14D4]`、`[0x2019838]` 全局已初始化。这些在离线/日志回放环境不存在，**阶段 3B 只能在游戏内只读实验**。
3. **安全调用顺序**：`44448` 仅在有缓存状态对象（`[this+0x80]`）时用一次；`32693` 不改全局，但 `32696` 要 sink 容器（`r14+0x18` 等）已构造，`63374`/`63595`/`63859` 均需非空 manager/graph/character 指针；`65237` 会调 `[r9]` vtable slot1、`[0x2019838]+0x20` 虚函数、TLS 分配器，任一为空即崩溃 → 调用前逐项校验，**任何一项缺失即回退，不试探**。
4. **`0x53FE91` 字节写**：确认 `32696` 写 element+0x18 的是单字节 bool（来源 `byte [rbx+8]`），且 upper 3 字节未初始化/残留；`63923` 同样写单字节。**这是当前 B 路径最短的阻断项验证结论**：与 `UtilsClipData` 不兼容。
5. **待做**：在游戏内只记录实验（独立进程、相对 P 仅加 B 查询：`B` 组）前，需要确认 `manager+0xA0` 守卫对象与 `0x3138D50` 全局在目标时机可访问；当前离线阶段无法验证。

## 10. 阶段 1 结论汇总

| 阶段 1 要求 | 状态 | 证据 |
| --- | --- | --- |
| 1. 67/68/81/82 最终覆盖 + 动作索引 + IDLE 树（子项顺序、条件、参数、事件名、插件） | **已完成** | §1–§2、`build/stage1-audit-20261219/winner_idle_trees.json`、`winner_trees.txt` |
| 2. 按镜像/地址库身份复核 A/B 路径（ABI、所有权、锁、重入、副作用） | **已完成（静态）** | §4、§8、§9；`build/stage1-audit-20261219/*.asm`、`disasm/id*.txt` |
| 2a. A 资源标识→项目路径映射 | **部分**：A 产出 `BSResource::ID`（fileID+`hkx`+dir）而非路径；到 OAR/DAR 项目路径的映射未取证（需游戏内或资源管理器） | §8.1 |
| 3. 离线负例八类 | **已落地并通过**：`native_query_policy.h` + `native_query_policy_test.cpp`（10 用例） | §6 |
| 签名/所有权表、条件依赖表、安全退出 | **已交付（文档 + 策略头）** | §5、§7、§8.1、§9.2 |
| 阶段 2 只记录探针（`NativeQueryProbe`，仅调用 43645） | **已上机两轮（2026-12-20）**：源码+离线约束 5 用例；首轮 2a–2d 探针首跑（收鞘 68/67 校准、2a 虚拟上下文、equip 81 在收鞘态 unresolved）；第二轮持出态 + F7 世界时间线（81 命中 `WeapOutRightReplaceForceEquip`、2b 持出/收鞘对照、2c 世界换装、2d 待机查询）。见 onsite README §10/§11 | `src/animation/native_query_probe.cpp/.h`、`tests/native_query_probe_test.cpp`、onsite README §10–§11 |
| 阶段 3A 资源查询探针（`NativeQueryResourceProbe`，43625→32628/32665/32633/32660，只记录） | **第一轮已上机（2026-12-20）**：19 条 `phase=result` 全 `queried=false count=0`、0 条 gate/exception；v240 drawn 修复验证通过（19/19 配对一致）；补采（onsite §14）182 条中 3 条 `queried=true count=1`（dobj=81 `ShdEquip`/`torchEquip`，离线反查 `shd_blockidle.hkx`/`tor_idle.hkx`）、179 条 `queried=false count=0`；**阶段 3A 第二轮探针（诊断 `phase=diag` + 项目记录表 `phase=project-dump` + 合成手型矩阵 `phase=matrix*`，commit `081b583`）已实现并部署（onsite README §15），等待上机** | `src/animation/native_query_probe.cpp`、`tests/native_query_probe_test.cpp`、onsite README §12–§15 |
| 实际游戏内验证（阶段 2–6、W0/W1/W2/P/A/B/N/G） | **未做**（需要上机） | 可行性文档 §5 |

**下一步**：阶段 1 无未完成离线项；阶段 2 探针已上机两轮（onsite README §10–§11），2a/2b/2c/2d 均有样本；v240 已修 `Actor::IsWeaponDrawn()` 基址问题（`4bfa1a4`）；阶段 3A 资源查询探针 `NativeQueryResourceProbe`（43625→32628/32665/32633/32660，只记录）第一轮已上机（onsite README §13）：机制正常、0 gate/异常，但 19/19 `queried=false count=0`，43625 project key 假设未验证成功（需复核 43625 rdx / 32628 key 类型 / 32665 比较逻辑）；补采（onsite §14）3 条 dobj=81 命中（`ShdEquip`/`torchEquip`）但 dobj=67/68 仍全 miss；**第二轮诊断+记录表 dump+合成手型矩阵探针已实现并部署（§15，等待上机）**，离线复核 43625/32628/32665/32633 ABI 与返回路径、BSResource::ID CRC32 规则（两条命中反查为待机 clip）；A 资源 ID 到项目路径映射与 B 只读实验仍需上机。


