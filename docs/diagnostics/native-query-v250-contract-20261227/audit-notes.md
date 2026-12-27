# v250 通用动作前语境（`C-3B-GENCTX v1`）离线审计与反汇编依据

> 性质：本轮（用户确认「非硬编码独立动作编排系统」方向后）的**纯只读离线审计记录**，支撑同目录 `README.md` 契约草案。
> 纪律：本轮未修改任何运行时代码、未改安装目录与 INI、未上机采集；所有反汇编核对均针对解包镜像 `build/g1-audit-20261023/SkyrimSE.original.exe.unpacked.exe`（AE 1.6.1170，SHA-256 `843823c1…`），静态图结构引用 `build/v247_0master_dump.txt`（`0_Master.hkx` dump）与真实归档日志（v249 `docs/diagnostics/native-query-v249-20261227/`）。

## 1. 为什么 v249 的实现仍是「特化原型」，不能直接外推为独立动作编排器

`src/animation/behavior_graph/panel_clip_projection.cpp`（v249 代码基线 `7a3942a`）中的 `apply_unequip_private_context` 包含四类硬编码：

| 硬编码类别 | v249 实际写法 | 为什么对非硬编码编排系统不够 |
| --- | --- | --- |
| 变量名与值规则 | 写死 `iRightHandType`、`iLeftHandType`、`iRightHandEquipped`、`iLeftHandEquipped`、`currentDefaultState=1`；可选清 0 `iIsInSneak`（`Input_Names[Sneak]` 真实字符串为 `iIsInSneak`）、`iSyncIdleLocomotion`、`bIsInMT`，以及 `i1stPerson`（回退 `IsFirstPerson`） | 换法杖/魔法域、换拔刀（`WeapEquip`）时按名字逐个补变量永远追不完状态域 |
| SM 状态名与定位 | 找名字恰好为 `"Default_Behavior"` 的唯一 SM；要求它子树里同时存在 `"Weap_Readied_Lean_Blend"`、`"Weap_UnequipModifierGenerator"`、`"MT_LeftHandOverride"` 三个名字；把 `currentStateID` 写死为该 `Weap_Readied_Lean_Blend` 的 `stateID`（即 `1`） | 对站立持武器收刀（`1 -> 12`）特化；真实世界纯法术/法杖等域下 `Default_Behavior` 的 `currentStateID` 可能是 `0` 或 `2`（法术收鞘出口在状态 `2` 的 `144 -> 13`），写死状态 `1` 无法表达 |
| 触发事件分支 | `predict_on_private_shell` 里 `use_virtual_context = (event_name == "Unequip" && event_id >= 0)`；探针 `Unequip` 写死 `query-source=intent-fixed-unequip`，其它走 `panel-event`（来自 `proposal->projection.event`） | 非 `Unequip` 事件没有动作前语境；`panel-event` 又与面板私有图选片 P 同源，不能作为独立 3B 编排输入 |
| 动作前输入来源 | `context.previous_hands` = 面板 `state.observed.hands`（上一次面板观察到的装备，`controller.cpp:1004-1006`） | 开包 `close_session()` 清空 `has_observation`；同一开包内第 2 次连续换装时 `previous_hands` 是「上次面板观察值」而非非暂停稳态快照 |

## 2. 关键机制与反汇编证据（为什么「A 动作前标量 words + B 激活 SM `currentStateID` 回放」是非硬编码正解）

### 2.1 引擎 63595 到底读什么（`engine-63595-semantics.md` 定稿 + 本轮 Capstone 复核）

1. **SM 枚举入口 `0xBC8260`（由 functor slot 6 `0xBC7080` 调用，来源 `65237`）**：
   - 当 `stateHint < 0` 时：`if (byte [sm+0x88] == 0 /* isActive==0 */) { call 0xAC1660 (SyncBindings, r8b=0) }`（`0xBC8318..0xBC832A`）；随后 **`dword [sm+0xB8]`（`activeTransitions` count）> 0** 则取最后一项 `toStateId`（`[ [sm+0xB0] + count*40 - 8 ]`），否则取 **`dword [sm+0x80]`（`currentStateID`）**（`0xBC832F..0xBC834B`）。
   - **本轮复核确认**：`0xBC832A` 调完 `SyncBindings` 之后**没有任何 `isActive==0` 就返回 false 的分支**（`0xBC832F` 直接进入 `activeTransitions` 判断并继续枚举 `0xADB6C0`）！因此即使内层子 SM 在私有壳里未激活（`isActive==0`），只要它通过父链被递归到且事件匹配，63595 照样枚举它的 transition。
   - 事件匹配：`eventIDMap` 映射外部 ID → 局部 ID（`0xBC8366..0xBC8390`），调 `0xADB6C0` → 两趟 `0xADB320`（当前 stateIndex 的 transitions + `wildcardTransitions` `sm+0xA0`），检查 `enable`、`flags`、`eventId`、`condition->IsTrue(hkbContext*)`（**读取的是私有壳 `variableValueSet` words**）。
2. **穿过 transition 后的内层穿透（`65237` + `0xC29FD0`）**：
   - 穿过 transition 后若候选目标子树内没有后续事件 transition，走 `0xC29FD0` 取内嵌子节点继续递归：
     * `hkbManualSelectorGenerator`（MSG）：先 `SyncBindings(false)`（`0xC2A088`），再读 **`selectedGeneratorIndex`（`byte ptr [rbx+0x58]`）** 并夹取到 `[0, count-1]`；
     * `hkbStateMachine`：先 `SyncBindings(false)`（`0xC2A03F`），再调 **`0xADE960`（起始状态解析器）**：它**不读 `currentStateID`**，而是按 `nextStartStateIndexOverride`（`+0xFC`）/ `startStateMode`（`+0x86`）分派——`kSync(1)` 读 `words[sm->syncVariableIndex(+0x7C)]`、`kRandom(2)` 抽随机（消耗私有 PRNG）、默认 `kDefault(0)` 读 **`startStateID`（`+0x68`）**。
   - **为什么私有 `startStateID` 会自动变成正确手型的子状态**：`SyncBindings` 按 `hkbVariableBindingSet` 条目把变量 words 同步到成员字段。模板 dump 统计：`startStateId` 绑定大量由 `iRightHandType`（var 35）、`iLeftHandType`（var 60）、`iIsInSneak`（var 112）、`i1stPerson`、`iDynamicGripMode` 等驱动；`iRightHandType` 还绑 5 处 MSG `selectedGeneratorIndex`，`iLeftHandType` 绑 15 处 MSG `selectedGeneratorIndex`。这些变量**全部在世界图 `variable_words` 里**，全量标量拷贝一次全部就位，根本不需要 FormID→`GraphHandType` 分类器。
3. **`SyncBindings` 字段写入与 `memberOffset` 的 1-based 细节（本轮关键新证据）**：
   - `hkbVariableBindingSet.h`：`Binding` 大小 `0x28`，字段 `memberOffset` 在 `+0x10`（int32），`arrayElementOffset` 在 `+0x14`，`variableIndex` 在 `+0x1C`，`bitIndex` 在 `+0x20`，`bindingMode` 在 `+0x21`（`kGet=0` 变量→节点，`kSet=1` 节点→变量），`memberType` 在 `+0x22`；`variableBindingSet->bindings` 在 `+0x10`（`hkArray`）。
   - 反汇编铁证（`0xAE5080` 与 `0xB04D50`）：
     * `0xAE526A: cmp dword ptr [rdx + 0x10], 0` —— **`memberOffset` 必须 `> 0` 才参与同步**；
     * `0xB04D50`：`mov eax, dword ptr [rcx + 0x10]; dec eax; movsxd r8, eax; add r8, rdx` —— **`memberOffset` 存的是「字段真实偏移 + 1」（1-based）**（另有 `0xAE5803: sub ecx, edi; inc ecx; mov [rbx+0x10], ecx` 在绑定构建期同样 `+1` 佐证）；
     * 因此判断某 SM 的 `currentStateID`（真实偏移 `0x80`）是否被变量绑定驱动，必须检查 `variableBindingSet->bindings` 中是否存在 `bindingMode == kGet(0) && memberOffset == (offsetof(RE::hkbStateMachine, currentStateID) + 1)`（即 `0x81`）的条目。`startStateId` 对应 `0x69`。
   - 静态 dump 全项目 `member=currentStateId` 绑定的唯一 SM 节点共 **6 个**：顶层 `root`（`var[39]=i1HMState`）、`.../Magic_Behavior_State/b`（`MRhLeftHandOverride`，`var[118]=iEquippedItemState`）、`.../DragonRider_State/mg`（`var[113]=currentDefaultState`）、两个 MagicCast 子节点（`testInt`）与 `Block_Standing_State` 子节点（`iBlockState`）。
   - **处理规则（无冲突）**：凡是存在上述 `0x81`（1-based）`kGet` 绑定的 SM，它的 `+0x80` 会被 `SyncBindings` 写入，**我们跳过手动回放**（计 `ctx-sm-cs-bound`），让步骤 B 的 `SyncBindings` 用动作前 words 驱动它；而 `Default_Behavior` 不在 `member=currentStateId` 绑定之列（它的 `syncVariableIndex=113` 只是字段值，`startStateMode` 未把 `currentStateID` 推离静态默认 0，280 条 `setup-ready` 日志 100% 为 `state=0 start=0`），所以回放源 `Default_Behavior` 的 `currentStateID` 不会被后续 `SyncBindings` 冲掉。

### 2.2 私有壳激活期行为与真实世界稳态数值（日志铁证）

1. **激活后 `Default_Behavior` 恒在 `currentStateID=0`**：全仓 71 份日志共 **280 条** `phase=sm tag=setup-ready` 100% 为 `state=0 state-index=0 entered=1 start=0 previous=0 sync-index=113 sync-word=0 active=1 states=9`。状态 `0`（`MT_Behavior_State`）自带 `eventId=2(WeapEquip) -> 10` 与 `eventId=208(Magic_Equip) -> 11`，**没有 `144(Unequip)` 出口**——完美解释为什么非特化的 `WeapEquip` 保持状态 0 就能预测出 `DG_1hmEquip`，而 `Unequip` 必须让 `Default_Behavior` 处于状态 `1`（`144 -> 12`）或状态 `2`（`144 -> 13`）。
2. **世界图 `variable_words` 在动作前 vs 开包卸剑后**：`currentDefaultState` 在 `WORLD REF PROBE` 的 `cds` 列实测：右单手剑 + 左法术稳态 `cds=1`、收鞘过渡 `cds=12`、结束待机 `cds=0`、拔刀 `cds=10`；Source Timeline（`CharacterPanel-M2-2a-round2-run-20261220.log`）独立证实动作前稳态 `IsEquipping`/`IsUnequipping`/`bEquipUnequip` 均为 `0`（收刀事件触发后才变 1）。而开包后卸下右手剑时，即使 `GameIsPaused()==true`，引擎 `37373` 也已把世界图 `iRightHandType` 从 `1` 改成 `0`（`run1.log` L493：`675=[...,iRightHandType=0,iLeftHandType=9]`）。所以**必须在开包前的非暂停帧滚动缓存并在暂停沿封存**，不能请求触发时现读。
3. **私有壳激活期的 `window.inputs` 覆写**：`update_active_nodes_thunk`（`:713-743`）在激活（58453）期间每次 `update_active_nodes` 都调 `write_inputs(*window)` 覆盖 `window.inputs` 那 10 个槽到私有 `private_words`（且 `predict_on_private_shell` 默认把 `iIsInSneak`/`iSyncIdleLocomotion` 清 0）。通用模式必须让 `write_inputs` 同步写入动作前快照标量 words，保证激活期间私有 words 不被旧输入覆写。

### 2.3 快照与缓存安全性（源码事实）

- `SceneGraph::update`（`scene_graph.cpp:235-271`）经 `CharacterManager::update`（`renderer.cpp:72` 每渲染帧按帧号去重一次）驱动；关包非暂停时走 `update_monitor` 的 `if (!paused) observe_source(source)` 后 `if (!open) return`，不执行 `poll()`；`poll()` 本身只操作摄影棚克隆根，不写世界图。
- `nodeTemplate` 跨源/私配对：私有壳强制同一 `projectData`、`data`、`rootGenerator`（`panel_clip_projection.cpp:2988-2991`），模板对象在进程内地址共享。跨链接子图 `nodeInfo.behavior` 在源/私之间指针不同，故**配对键只用 `nodeTemplate` 指针**，在私有 `activeNodes` 内按 `nodeTemplate` 分组并要求唯一匹配。源世界 `activeNodes` 中 SM 数量实测仅约 12 个（v249 `active-machines=12`），遍历开销微秒级。
- 锁纪律：`updateLock` 只在拷贝快照数据时短持，**先释放 `updateLock` 再获取缓存 `std::mutex`**；缓存失效绑定 `actor FormID` + 源 `graph`/`behavior` 指针 + `rootNode` + 时钟年龄 `<= 1500 ms`（不能用 `source_generation`，它只在图指针换代时变化）。

## 3. 全量 words 拷贝的工程细节（已核实头文件）

- `hkbVariableValue` 是 `union { bool b; int32_t i; float f; }`（`sizeof == 4`），位于 `variableValueSet + 0x10` 的 `hkArray`。
- `variableValueSet` 的 `m_wordVariableValues` 对**非单字类型**（`VARIABLE_TYPE_POINTER` 及 VECTOR 等 `type >= 5`）该槽里存的是指向其它数组的**索引**！因此全量拷贝**只能写 `variableInfos[i].m_type` 在 `[0, 4]`（BOOL、INT8、INT16、INT32、REAL）范围内的槽位**，`type==BOOL` 归一化为 `0/1`，其余原样按 32 位写，`type>=5` 跳过并保留私有壳自身索引词。

## 4. 尚未离线闭环、已转化为首轮日志自检字段的 3 个问题

1. 源世界在开包前非暂停稳态帧各活动 SM 的真实 `currentStateID`（历史日志采了未打印；首轮 `GENERIC CONTEXT APPLY phase=sm-map` 与快照缓存日志直接闭环打印）。
2. 源激活 SM 模板在私有壳激活后 `activeNodes` 里的 `nodeTemplate` 匹配率（首轮打印 `matched/unmatched` 逐项列表；未匹配不盲目写，预测不匹配则按 `PRED-W1` 判 FAIL，绝不掩盖）。
3. `infer_intent_dobj`（按快照手型 FormID 与当前真实手型 FormID 增减推导 dobj 67/68）经引擎 `resolve_event`（43645）解析出的事件名与对应关系（首轮同时打印 `dobj`、`query-event` 与 `panel-event` 对照字段供审计）。

## 5. 草案审阅提示（定稿冻结前由主代理做的纯文字消歧）

- 契约正文中对「同一 `cache-epoch` 只产生一个调用窗口」「`WB_k` 批次切分与归属」「`seg_key` 与 `holdout` 判定的精确数学表达」已尽量写成无歧义规则；在你批准冻结前，主代理会按你的意见一次性把这些条款文字收敛定稿，冻结后正文不再改动。
