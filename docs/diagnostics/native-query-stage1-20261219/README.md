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
5. **未做/待做**（阶段 1 余项）：
   - A 路径 43645/37147/24602 的签名、所有权与调用上下文复核（静态反汇编，`build/g1-audit-20261023/disasm_func.py` + `sites.tsv` 的 RVA）；
   - B 路径 32693/32696 字段/ABI 与 `GetClipInfo` relocation=0 的前置阻断；
   - 离线负例（手序、缺失默认对象、旧值 -1、同名不同项目、多候选、序列、失效角色、过期请求）；
   - 实际游戏内验证（需要上机，尚未做）。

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

