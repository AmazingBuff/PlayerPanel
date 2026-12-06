# v176：世界侧装备变量离线分类（2026-12-05）

**问题（v175 遗留的下一步）：把世界侧 8 个变化变量按 `hkbVariableInfo::role.flags & FLAG_OUTPUT` 分成输入型/输出型，决定投影该写哪几个。**

**结论：这条判据在本机行为文件上不成立。** `0_Master.hkx` 全部 389 个变量的 `role.flags` 都是 `FLAG_NONE`（`role` 全是 `ROLE_DEFAULT`），`weapequip.hkx`（19）、`1HM_Behavior.hkx`（151）同样全 0。用 `FLAG_OUTPUT` 分不出任何东西。真正的方向判据只能是**绑定方向**（`memberPath` 属于图内写还是图内读）。

## 方法与工件身份

新增只读工具 `build/hkx-audit/VarRoleClassify`（HKX2E 反序列化，不写输入）：

```
VarRoleClassify <in.hkx> [<name> ...]
```

输出三样：每个变量的 `role/role.flags`、全文件 flag/role/type 直方图、以及每个目标变量在整张图里的绑定 `memberPath` + 归属节点。

输入文件是运行时实际加载的那份：

```
E:\SkyrimAE\mods\Pandora_Output\meshes\actors\character\Behaviors\0_Master.hkx
sha256=466cf1169ee0a0afad01532d3f1b9a1b1d410dc8dcc3ad3045bb1aae65775e61 size=12951504
```

与 `build/hkx-audit/0_master_v3.txt` 头部记录的 sha256 逐字节相同，所以本文结论与既有 dump 同源。

`type` 直方图（`bool 100 / int8 1 / int32 64 / real 220 / vector4 3 / quaternion 1`）证明 `variableInfos` 被正确解析——`flags` 全 0 是文件里的真实数据，不是解析失败。

## 结果

```
FLAG-HISTOGRAM: 0x0000 (FLAG_NONE) => 389
ROLE-HISTOGRAM: ROLE_DEFAULT => 389
```

8 个目标变量全部 `flags=0x0000`：

| 变量 | idx | role.flags | 绑定（memberPath） | 归属节点 | 方向 |
| --- | --- | --- | --- | --- | --- |
| `iRightHandType` | 35 | `FLAG_NONE` | `selectedGeneratorIndex` ×5, `startStateId` ×6 | 多个 MSG / SM | **读**（输入） |
| `IsAttackReady` | 38 | `FLAG_NONE` | **无任何绑定** | — | 未绑定 |
| `bVoiceReady` | 70 | `FLAG_NONE` | `bIsActive0` ×1 | `BSIsActiveModifier` | 读 |
| `IsEquipping` | 110 | `FLAG_NONE` | `enable` ×1, `isActive` ×1 | EDM / SM | 读 |
| `currentDefaultState` | 113 | `FLAG_NONE` | `currentStateId` ×1, `selectedGeneratorIndex` ×1 | SM / MSG | 读 |
| `bAttached` | 126 | `FLAG_NONE` | **无任何绑定** | — | 未绑定（图内 EXPRESSION 写） |
| `iRightHandEquipped` | 179 | `FLAG_NONE` | `selectedGeneratorIndex` ×6 | 6 个 MSG | 读 |
| `bIsInMT` | 200 | `FLAG_NONE` | `isActive` ×1 | SM | 读 |

> 归属节点的**节点名**（HKX2E `hkbNode.name`）与 v3 dump 打印的**路径**不是同一套标识：工具读出的 `weaponDrawEDM` / `MT_LeftHandOverride` 这类名字在 `0_master_v3.txt` 里 grep 不到，因为 dump 用的是 `root/.../Weap_Equip_State` 形式的路径。两者指向同一批对象，核对时应按 memberPath + 变量索引对照，不要按名字对照。

关键旁证：`bAttached` 在主图里唯一被**写**的地方是 `hkbEvaluateExpressionModifier`（`Weap_Equip_State`/`Weap_Unequip_State` 的 `EXPRESSION [bAttached = 0]`、`Magic_Equip_State`/`Magic_Unequip_State` 的 `[bAttached = 1]`），属于图内写。

## 这条结论改写了什么

- **v175 的「按 `FLAG_OUTPUT` 分类」不可执行**：文件里没有任何变量带这个标志，分类器只能全判输入型，等于不分类。
- **v175 里「`bIsInMT` 是输出型、写它无效」的说法需要换依据**：`bIsInMT` 的绑定是 `isActive`，它是**状态机自己的激活态**，图每帧会按 `MT_Behavior_State` 的实际激活状态回填。外部写 0 被覆盖，原因不是 `FLAG_OUTPUT`，而是「绑定源在图内」。`currentDefaultState` 同理：唯一 `currentStateId` 绑定落在 `BHR_DragonRider`（骑龙机），主图那份值由图运行回填。
- **`IsAttackReady`、`bAttached` 在主图没有任何绑定**：它们不是被某个节点绑出去的量，只能由图内 `hkbEvaluateExpressionModifier` 或引擎写入。这解释了为什么投影写它们（如果写）不会有持久效果——没有读取方。

## 可用的分类判据（替代方案）

在本机 HKX 上唯一有判别力的信息是**绑定方向**：

| memberPath 类别 | 图内语义 | 外部可写？ |
| --- | --- | --- |
| `isActive` / `currentStateId` | 状态机输出真实状态 | 否（图每帧回填） |
| `enable`（EDM） | 读变量驱动修饰器开关 | 是 |
| `selectedGeneratorIndex` / `startStateId` | 读变量选生成器/起始态 | 是 |
| 无绑定 + 有 `EXPRESSION [... = x]` | 图内表达式写 | 否（图内写） |
| 无绑定 + 无 EXPRESSION | 纯引擎外部量 | 是（唯一真正的输入） |

按此重排 8 个变量：

- **纯外部输入（引擎写、图读，投影可写）**：`iRightHandType`、`iRightHandEquipped`、`bVoiceReady`、`IsEquipping`、`iLeftHandType` 一类。
- **图内输出（写了会被覆盖）**：`bIsInMT`、`currentDefaultState`。
- **无读取方**：`IsAttackReady`、`bAttached`（后者图内自写）。

## 本轮附带修正的一条结构判据

查绑定归属时顺带把「谁能进入 `Weap_Equip_State`」重算了一遍（按每条 `TRANS` 前最近的 `STATE` 行定宿主，避免沿用过期的 `SM` 路径）。`Default_State`（9 states）下 `toState=10` 且 `fromNested=0 toNested=0` 的转移只有四条：

| 行 | 宿主 state | 事件 | 条件 |
| --- | --- | --- | --- |
| `9234` | `Weap_Readied_State` | `WeapEquip`(2) | `EXPR[IsNPC == 0]` |
| `8946` | `Weap_Unequip_State` | `WeapEquip`(2) | `null` |
| `8836` | `MT_Behavior_State` | `WeapEquip`(2) | `null` |
| `8855` | `MT_Behavior_State/MT_Torch_State` | `ShdEquip`(21) | `null` |

后两条的 "state 10" 是**各自内层机**的 id 10（`MT_Behavior_State` 的 state 10 = `MT_Shield_State`），不是外层 `Weap_Equip_State`。据此：`WeapEquip` 只有从 `Weap_Readied_State`（且 `IsNPC==0`）或 `Weap_Unequip_State` 出发才能推进到 `Weap_Equip_State`。

这条与 v174 的观测吻合：投影的 `active` 走 `97→111→97`，`currentDefaultState` 恒 0——内层确实转移了，外层没动。v174 日志已有 `IsNPC=0 IsPlayer=1` 行，所以 `IsNPC` 不是阻塞点。

**起始态的静态解释**：`Default_State` 这条 9-state 机的 `startStateId=0`，而 id 0 就是 `MT_Behavior_State`。投影每次新建私有图都从这条默认入口起步，正好停在「`WeapEquip` 只会向内层转移」的那个子态上。世界侧不是这样：玩家常态在 `Weap_Readied_State`（id 1，持械待发）或空手的 `MT_Behavior_State`，由引擎按当前装备维护。

**因此下一轮最该核对的不是变量值，而是外层当前子态**：在投影 `dispatch` 前定位 `Default_State` 这个 `hkbStateMachine` 对象，读其 `+0x80`（`currentStateID`，v149/v151 已在运行时确认这个字段语义；`+0x102` 是带脏位的 state 索引），同时在世界侧同一时刻读一次。若投影停在 0（`MT_Behavior_State`）而世界在 1（`Weap_Readied_State`），则「补输入变量」这个方向应当让位于「先把外层子态摆到 `Weap_Readied_State`」。

## 复现

```bash
cd build/hkx-audit/VarRoleClassify
dotnet build -c Release
./bin/Release/net10.0/VarRoleClassify.exe \
  "/e/SkyrimAE/mods/Pandora_Output/meshes/actors/character/Behaviors/0_Master.hkx" \
  IsEquipping currentDefaultState bIsInMT iRightHandEquipped bAttached IsAttackReady bVoiceReady iRightHandType
```

## 边界

- `role.flags` 只覆盖 `variableInfos`；`characterPropertyInfos` 与子图各自的值表未在此统计（`weapequip`/`1HM_Behavior` 已单独跑过，同样全 0）。
- 绑定枚举走 HKX2E 的公开 members（字段 + 属性），对 `hkbVariableBindingSet` 递归展开；若某节点持有绑定集但未被主图可达路径覆盖，可能漏计。`IsAttackReady`/`bAttached` 的「无绑定」按此口径成立。
- 本文不判断投影应该改成什么驱动方式，只回答「按 `FLAG_OUTPUT` 分类」这一步的可行性。
