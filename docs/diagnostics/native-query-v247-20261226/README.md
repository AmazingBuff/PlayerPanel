# v247 B 档独立私有壳预测（虚拟前置语境）上机归档（2026-12-27 00:17–00:27）

## 结论

- **L1（安全、协议与世界图零污染层）：PASS。** 7 次独立私有壳预测调用全部进入并返回（0 `refused`），`phase=snapshot` 7/7 为 `equal=true changed=none`（`call` 行 `snapshot-equal=true world-snapshot-equal=true source-control-ok=true`），私有壳析构完成后的 `phase=source-control when=after-cleanup` 14/14 为 `outcome=stable`；进程内熔断 `circuit-open` 0 次，`w0=` 0 条，`[E]` 0、exception 0，无崩溃文件，用户多次正常开包/关包、世界动作完整交接。
- **L2（预测有效性层）：目标全部达成，无回归。**
  - **`Unequip`：3/3 `L2-TARGET-CONSISTENT`。** request 2、5、14 均为 `virtual-context=on`、`returned=true count=1`，返回 `name='1HM_Unequip'`、`base='Animations\1HM_Unequip.hkx'`、`base-index=75`、`base-status=unique`，节点名与规范化 `.hkx` 原始路径**同时**与同请求面板私有图投影（`node='1HM_Unequip'`、`base='Animations\1HM_Unequip.hkx'`）完全一致。v246 中 `Unequip` 在源图 S0 下 `count=0` 的问题已被虚拟前置语境完整消除。
  - **回归对照：触发 4/4，全部 `L2-REGRESSION-PASS`。** `WeapOutLeftReplaceForceEquip`（request 7、10，`virtual-context=off`）均返回 `Shd_Equip_1HMOut`（`base='Animations\Shd_Equip_1HMOut.hkx'`，`base-index=1401`）；`WeapEquip`（request 3、12，`virtual-context=off`）均返回 `DG_1hmEquip`（`base='Animations\1HM_Equip.hkx'`，`base-index=22`），与 v246 及同请求面板投影完全一致。
  - **`.hkx` 原始路径映射全部准确（7/7 `base-status=unique`）。** 预测返回的模板 `animationBindingIndex` 与同请求投影 `binding-comparison` 的 `base-index` 7/7 相等（75/22/1401），证明从源共享模板树读取 `animationName`（`+0x48`）与 `animationBindingIndex`（`+0x70`）不受 OAR 运行时改绑污染。
- **里程碑判定（按契约 §6.2 原文口径）**：本轮满足“L1 PASS 且 `Unequip` 达到 `L2-TARGET-CONSISTENT`”，正式达成——
  > **3B 在私有壳 + 虚拟前置语境下，对装备与收刀两类意图均能给出与面板私有图投影一致的片段预测，且对世界图零污染（L2 里程碑达成）**。
- **范围限定**：按契约 §6.2 末句，**完整 3B 签收尚未完成**。本轮对照基准是“同请求面板私有图投影（P）”，尚未做独立的 W1（世界单动作过渡参照）/ W2（世界目标待机参照）采集协议矩阵，也未把 OAR 替换后实际播放绑定与预测结果放在同一预注册判据下验收。

## 身份与输入

- 预注册契约：`docs/diagnostics/native-query-v247-contract-20261226/README.md`（冻结提交 `32b1777`，契约编号 `C-3B-PRIV-CTX v1`）；代码提交 `09c017f`，文档提交 `8ef84eb`。
- 构建身份（日志第 56 行）：`CharacterPanel-scenegraph-v247-priv-ctx-20261226-8ef84ebc2a-cl94faaed0c6-20261226T161035Z runtime=1-6-1170-0 backend=scene-graph animation=isolated-OAR-query`，含 `v247`、无 `+dirty`，运行时 `1-6-1170-0`。
- 安装位 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\`（测试后与归档复制时核对一致）：
  - `CharacterPanel.dll`：2,557,440 B，SHA-256 `A5E6CF020F3FC5DC1227CA9B66746DE7CD35EF48FCCDEF14389FEA6F339B0A55`
  - `CharacterPanel.pdb`：40,931,328 B，SHA-256 `B1AE83B5E4CD9A8A347AC04F98F10889437F836BB695A3BC3970A5D63045FBF7`
  - `CharacterPanel.ini`：19,978 B，SHA-256 `E0AD9529994E61ECEDFD1FD91804748F83DA64DF787C540255A1D62BBC0FA802`（B 档）
- 日志实读配置（第 6–56 行）：
  - `DetailedAnimationTrace=true`（第 9 行）、`IndependentGraph=off`（第 11 行）、`NativeQueryProbe=true`（第 18 行）、`NativeQueryPredictionGateProbe=true`（第 21 行）、`NativeQueryPredictionProbe=true`（第 22 行）、`PanelClipProjection=true`（第 23 行）、`PanelClipProjectionShell=separate`（第 24 行）、`PanelClipProjectionModeGate=looping`（第 25 行）。
  - 与契约 §6 B 档要求及安装位 INI 一致。
- 归档文件：
  - `CharacterPanel-v247-B-20261226.log`：10,099 行，3,091,685 B，SHA-256 `CE35197F89A7635841F3E9D3BBB7961E64670A25B23ED68E8A9695844C7B3B16`（会话日志时间 `00:17:59.444`–`00:27:12.584`，游戏于 00:27 左右正常退出，分析时 SkyrimSE 已不在运行；源日志与归档副本 SHA-256 逐字节相同）。
  - `CharacterPanel.v247-B.ini`：与安装位 INI 逐字节一致（19,978 B）。

## 预测探针记录

共 **35** 行 `ANIMATION NATIVE PREDICTION`：**7 `gate` + 7 `scan` + 7 `call` + 7 `snapshot` + 7 `record`**；`refused=0`、`circuit-open=0`、`w0=` 0 条。

| request | 开包窗口（opening=true→false 行号） | event（event-id） | `virtual-context`（scan→call） | gate / scan / call / snapshot / record 行号 | returned / count | snapshot-equal / world / source-control | `private-prng-changed` | elapsed-us | 预测 `record`（`name` / `base` / `base-index` / `base-status`） | 同请求投影 `node` / `base`（行号） | L2 判定 |
| ---: | --- | --- | --- | --- | --- | --- | --- | ---: | --- | --- | --- |
| 2 | rev 1（L95→L1277） | `Unequip`（144） | `enabled` → `on` | 402 / 403 / 411 / 412 / 413 | true / 1 | true / true / true | false | 34 | `1HM_Unequip` / `Animations\1HM_Unequip.hkx` / 75 / `unique` | `1HM_Unequip` / `Animations\1HM_Unequip.hkx`（L356、L357、L396） | `L2-TARGET-CONSISTENT` |
| 3 | 同上开包内 | `WeapEquip`（2） | `off` → `off` | 798 / 799 / 807 / 808 / 809 | true / 1 | true / true / true | false | 17 | `DG_1hmEquip` / `Animations\1HM_Equip.hkx` / 22 / `unique` | `DG_1hmEquip` / `Animations\1HM_Equip.hkx`（L745、L746、L792） | `L2-REGRESSION-PASS` |
| 5 | rev 3（L1280→L1914） | `Unequip`（144） | `enabled` → `on` | 1586 / 1587 / 1595 / 1596 / 1597 | true / 1 | true / true / true | false | 32 | `1HM_Unequip` / `Animations\1HM_Unequip.hkx` / 75 / `unique` | `1HM_Unequip` / `Animations\1HM_Unequip.hkx`（L1540、L1541、L1580） | `L2-TARGET-CONSISTENT` |
| 7 | rev 5（L1917→L3588） | `WeapOutLeftReplaceForceEquip`（416） | `off` → `off` | 2234 / 2235 / 2243 / 2244 / 2245 | true / 1 | true / true / true | false | 12 | `Shd_Equip_1HMOut` / `Animations\Shd_Equip_1HMOut.hkx` / 1401 / `unique` | `Shd_Equip_1HMOut` / `Animations\Shd_Equip_1HMOut.hkx`（汇总 L2228） | `L2-REGRESSION-PASS` |
| 10 | rev 7（L3591→L5725） | `WeapOutLeftReplaceForceEquip`（416） | `off` → `off` | 4407 / 4408 / 4416 / 4417 / 4418 | true / 1 | true / true / true | false | 13 | `Shd_Equip_1HMOut` / `Animations\Shd_Equip_1HMOut.hkx` / 1401 / `unique` | `Shd_Equip_1HMOut` / `Animations\Shd_Equip_1HMOut.hkx`（汇总 L4401） | `L2-REGRESSION-PASS` |
| 12 | rev 9（L5728→L7853） | `WeapEquip`（2） | `off` → `off` | 6389 / 6390 / 6398 / 6399 / 6400 | true / 1 | true / true / true | false | 16 | `DG_1hmEquip` / `Animations\1HM_Equip.hkx` / 22 / `unique` | `DG_1hmEquip` / `Animations\1HM_Equip.hkx`（汇总 L6383） | `L2-REGRESSION-PASS` |
| 14 | rev 11（L7856→L10098） | `Unequip`（144） | `enabled` → `on` | 8517 / 8518 / 8526 / 8527 / 8528 | true / 1 | true / true / true | false | 26 | `1HM_Unequip` / `Animations\1HM_Unequip.hkx` / 75 / `unique` | `1HM_Unequip` / `Animations\1HM_Unequip.hkx`（L8471、L8472、L8511） | `L2-TARGET-CONSISTENT` |

## 判据逐项核对（契约 §6.1 / §6.2）

| 判据 | 结果 | 计数与行号证据 |
| --- | --- | --- |
| **P-1 身份与配置** | **PASS** | L56 `SCENEGRAPH BUILD CharacterPanel-scenegraph-v247-priv-ctx-20261226-8ef84ebc2a-cl94faaed0c6-20261226T161035Z`，含 `v247`、无 `+dirty`；安装位 DLL/PDB/INI 与构建产物 SHA-256 一致；L9/11/18/21–25 实读开关全部符合 B 档 |
| **P-2 协议自洽** | **PASS** | 35 行预测日志恰好 7 组 `(gate, scan, call, snapshot, record×1)`，每个请求严格按序各一条、`count=1` 对应 1 条 `record`，无 `refused` 与 `call` 混出，每个 `call` 恰配 1 条 `snapshot` 与 `min(count,16)=1` 条 `record`；`w0=` 0 条 |
| **P-3 世界图零变化** | **PASS** | 7 条 `phase=snapshot`（L412、L808、L1596、L2244、L4417、L6399、L8527）全部 `equal=true changed=none`；对应 7 条 `phase=call` 全部 `snapshot-equal=true world-snapshot-equal=true source-control-ok=true`；全日志 14 条 `phase=source-control when=after-cleanup`（L394、L410、L791、L806、L1578、L1594、L2226、L2242、L4399、L4415、L6381、L6397、L8509、L8525，含 7 次面板投影窗口与 7 次预测窗口）全部 `outcome=stable`；`circuit-open` 字符串在全日志 10,099 行中出现 0 次 |
| **P-5 进程安全** | **PASS** | `[E]` 0 行、`exception` 0 行、`crash` 0 行；SKSE 目录无新生成 `.crash` 文件；6 次开包全部正常关闭（L1277、L1914、L3588、L5725、L7853、L10098 `Panel menu opening=false`）；每次关包全部正常关闭并释放面板生命周期（紧随其后的 `Panel menu opening=false` 与 `ANIMATION ... lifetime reset` 分别见 L1277/L1278、L1914/L1915、L3588/L3589、L5725/L5726、L7853/L7854、L10098/L10099，用户全程无异常退出并持续操作至主动结束游戏）；注意此前在此引用的 L432/L444/L694、L8557/L9482 `ANIMATION DECISION` 行均属于面板显示链路的 `accepted-handover` 内部交接（见「复核更正与已知局限」第 1 条），不作为关包后玩家世界图播放的证据 |
| **L1 总判定** | **PASS** | P-1、P-2、P-3、P-5 全过，无 `equal=false`、无 `circuit-open` |
| **`Unequip` L2** | **`L2-TARGET-CONSISTENT`（3/3）** | request 2/5/14 均 `virtual-context=on`、`returned=true count=1`，`name='1HM_Unequip'` 与投影节点名相等，且 `base-status=unique` 时规范化 `base`（`animations\1hm_unequip.hkx`）与投影 `base` 规范化后相等 |
| **回归对照 L2** | **`L2-REGRESSION-PASS`** | `WeapOutLeftReplaceForceEquip`（request 7/10，`virtual-context=off`）→ `Shd_Equip_1HMOut`；`WeapEquip`（request 3/12，`virtual-context=off`）→ `DG_1hmEquip`，全部与 v246 基线一致 |

## 观察到的边界现象与补充分析（非失败项）

1. **`activeNodes` 源侧 `cloneState` 位翻转 `accepted=true`（6 次，发生在面板投影自身窗口内，非预测窗口）**：
   - L395、L1579、L2227、L4400、L6382、L8510 出现 `PANEL CLIP PROJECTION ... phase=source-control fields-moved='cloneState' accepted=true`。
   - 这些行均发生在每次请求**面板投影自身**的投影驱动窗口收尾（例如 request 2 的 L341 `when=before` → L391 `sm-summary` → L395 `fields-moved` → L394/L410 之前，预测窗口是 L404 `when=before` → L410 `after-cleanup outcome=stable`），与 v246 归档日志 L399 等处的既有现象完全相同（`SourceControl` 白名单允许的 `cloneState` 位翻转并自动恢复）。
   - 预测探针自身的 7 个窗口（`when=before` → `when=after-cleanup`）全部 `outcome=stable`、无任何 `fields-moved`，且 `phase=snapshot` 全部 `equal=true changed=none`。
2. **`scan` 与 `call` 之间的墙钟间隔约 49 秒（非预测耗时，也非卡死）**：
   - 例如 request 2 `scan` 在 00:19:51.410（L403），`call` 在 00:20:41.016（L411）。中间日志显示私有壳加载后执行 `phase=authored-walk outcome=complete nodes=35447`（L406，00:19:51.422）后，到 `shell-destroy`（L407，00:20:40.983）之间墙钟推进了约 49.5 秒（前 3 次预测 49.56/49.55/49.94 s，后 4 次 37.52–38.03 s），随后正常 `cleanup`（L408）、`SourceControl stable`（L410）并完成 `call`。
   - 这 49 秒发生在**游戏处于暂停（`GameIsPaused()`）且隔离的黑盒私有壳准备阶段**，期间 `after-cleanup` 源图快照与 `before` 完全相等（`word-hash`、`active-identities`、`queue-header-21`、7 项 `field-hash` 全部一致），且 `63595` 预测本身的 `elapsed-us` 仅为 **12–34 µs**，`private-prng-changed=false`（私有壳 PRNG 甚至也未消耗）。
   - **耗时根因已定位（代码 + 对照证据）**：瓶颈不在私有壳激活（`activate`）也不在 `63595` 本身，而在 v247 新增的所有请求都会执行的 `index_template_clip_paths`（`src/animation/behavior_graph/panel_clip_projection.cpp:1514-1632`，在 `predict_on_private_shell` 第 2992 行、`scratch.reset()` 之前调用）——`WeapEquip`（request 3/12）与 `WeapOutLeftReplaceForceEquip`（request 7/10）走的是 `use_virtual_context == false`（完全不执行虚拟语境写入与 SyncBindings），同样卡了 37.5–49.5 s；而它遍历全量共享模板树（含链接子图，最多 262,144 节点 / 524,288 边）时，每次经 `read_at_offset`（1232 行）读 4–8 字节字段都会调 `readable_private_bytes`（1200–1214 行）里的 `VirtualQuery` 系统调用且无 region 缓存（单节点摊 10–25 次 VQ，累计数百万次系统调用）。对照面板投影完整 `load_project` + `preflight_authored`（35,447 节点）+ `activate` + `DispatchEvent` + 3 步 `Update` 全程仅 6–17 ms（如 L345 `19:51:51.345` → L392/L394 `19:51:51.351`），可证私有壳装载与激活本身在毫秒级。
- 工程提示：用单次 `predict_on_private_shell` 作用域内的已提交内存 region 缓存（或映射一次建好后跨请求缓存纯字符串值）消除重复 `VirtualQuery`，即可把该索引耗时从 38–49 s 压到毫秒级（本契约只考核安全与 L2 一致性，未设私有壳构建总耗时判据，故不影响本轮 PASS 结论）。
3. **OAR 替换层对照（契约外附加观察，非本轮预注册判据）**：
   - 本轮 7/7 请求中，同请求 `phase=binding-comparison` 的 `base='Animations\...'` 与 `base-index`（75/22/1401）和预测 `record` 的 `base`/`base-index` **全部一致**，`base-match=equal`（指投影 `base` 与投影 OAR `selected.base_name` 匹配）。
   - 而 OAR 实际替换索引 `accepted-index`（L445 `9516`、L839 `8916`、L6428 `8920`、L2261 `12862`）与预测给出的原始模板 `base-index`（75/22/1401）**不同**：预测映射的是共享模板里的**原始 `.hkx` 路径与原始绑定下标**，并不直接给出 OAR 改绑后的最终播放文件（`bound='data\meshes\...\OpenAnimationReplacer\...'`）。
   - 对全部 7 个请求对照同请求 `binding-comparison` 的 `accepted-index`/`bound` 与紧随其后的 `ANIMATION DECISION decision=accepted-handover` 的 `accepted-index`/`accepted-path`：**7/7 完全相等**（request 2：9516；request 3：8916；request 5：9516；request 7：12862；request 10：12862；request 12：8920；request 14：9516）。但经复核（见下节「复核更正与已知局限」第 1 点），`accepted-handover` 是**面板内部显示交接**而非非暂停世界图播放，因此该相等只能证明「3B 原始片段、面板投影 OAR 选中结果与面板内部交接三者自洽」，**不能**用来证明世界实际播放与面板 OAR 替换一致。

## 下一步建议（完整 3B 签收方向）

依据契约 §6.2 末句与 `docs/native-animation-query-feasibility.md` 阶段 3B 总要求（W1/W2/P 三方对照），建议下一轮（v248，先写预注册契约）聚焦：

1. **W1 世界单动作参照采集**：在自然未暂停流程中，对明确的“动作前姿态（手型 + 持出阶段）→ 触发同一外部事件（如收剑 `Unequip`、拔剑 `WeapEquip`）”记录世界图在动作开始前（S0 真实世界态）实际进入的原始 `.hkx` / 绑定 index（或 OAR 替换后路径）作为独立 W1 参照，而不是只用面板投影 P 作基准。
2. **OAR 替换后播放目标对照**：在预注册判据中明确区分两层目标——(a) 原始片段层（`name` + 模板 `animationName`/`base-index`），(b) OAR 替换后的实际播放文件层。若产品目标是直接预测“世界将要播放的 `.hkx`”，需评估是在私有预测侧加 OAR 替换查询，还是明确“预测只负责原始片段、OAR 解析走既有投影/OAR 链路”的分工并写入契约。
3. **虚拟语境泛化矩阵与域扩展**：本轮冻结范围只覆盖了站立域的 `Unequip`（固定写 `currentDefaultState=1`、站立体位 `iIsInSneak=0` 等）与既有 S0 即可命中的 `WeapEquip`/`WeapOutLeftReplaceForceEquip`。若要支撑 M1–M3 及完整 3B 签收，需要把虚拟前置语境参数化（动作前手型 FormID、潜行/移动体态、`currentDefaultState` 来源域码、是否左手双持等），并按预注册矩阵验证装备↔装备替换、魔法手、双持、潜行等场景与 W1/W2 的一致性。
4. **私有壳路径索引性能修复（工程化前提，根因已定位）**：37.5–49.5 s 墙钟已定位在 `index_template_clip_paths` 内逐字段重复调用 `VirtualQuery`（见上文观察点 2），下一轮直接在只读索引上加单次调用作用域的 region 缓存并打印各阶段计时，验证单次预测端到端回到毫秒/百毫秒级，为后续“3B 真正替代或辅助面板投影”提供性能数据。
5. **模板 `.hkx` 索引覆盖面（本轮反汇编复核补充，不影响 v247 判据）**：本轮 `index_template_clip_paths` 对 `hkbStateMachine` 只展开 `states[i]+0x58`（各状态主 generator），未展开 transition 附属节点。经 REA 载入脱壳镜像并对 `0xAD86D0`（`hkbStateMachine::GetChildren`）做 objdump 反汇编核实（VA `0x140AD87B5`–`0x140AD8957`）：该引擎接口确实还会枚举 `StateInfo+0x50`（`transitions` 容器指针：`+0x10` 条目 data、`+0x18` count，条目步长 `0x48`）以及 `wildcardTransitions`（`SM+0xA0`）中 `entry + 0x20` 处的非空子节点指针（每个条目还含 `+0x00` 等字段，63595 本体遍历的是匹配 transition 的 `toState` generator，而 `GetChildren` 用于全树克隆/结构遍历）。若下一轮扩展虚拟语境后出现某些预测 `name` 落在 SM transition 子图或 `wildcardTransitions` 子图内导致 `base-status=unresolved`，可在只读索引中按 `GetChildren` 已核实的布局补入 `StateInfo+0x50` 与 `SM+0xA0` 的 `entry+0x20` 展开边（前提仍是对遍历到的节点做精确 `vtable == VTABLE_hkbClipGenerator[0]` 判定、只读 `VirtualQuery` 检查与有界上限控制）。

## 复核更正与已知局限

本节记录收官后交叉复核发现的两处表述/输入码表偏差。**它们不影响本轮已判定的 L1 PASS 与 L2（3B 预测与面板私有图投影 P 一致）结论**——L1 由预测前后源图快照 `equal=true changed=none` 与 `SourceControl` `outcome=stable` 直接支撑，L2 由预测 `record` 与同请求面板投影的节点名、`base`、`base-index` 直接对比支撑；它们限定的是「这些结果能外推到哪一层世界语义」。

1. **`accepted-handover` 不是非暂停玩家世界图的播放（更正偏差 1）**：
   - **代码证据**：`src/animation/controller.cpp:460-468` `trace_decision` 打印的 `graph=` 字段是 `state.root`（显示根 `RE::NiAVObject*`），不是世界行为图；`retarget()`（`controller.cpp:1305-1309`）把 `state.root` 设为传入的显示根。日志中玩家源世界图（`PANEL CLIP PROJECTION ... graph=` / `source-graph=`）为 `0x1fd74321900`（如 L341、L346），而 L444 `accepted-handover` 打印的 `graph=0x202aa423d00` 是开包时旧显示根、L605 `old-graph=0x202aa423d00 new-graph=0x202aa264880` 与 L610 `graph retarget=0x202aa264880` 随后把它切到摄影棚克隆根 `0x202aa264880`（L477 `SCOPY CLONE-RETURN ... copy=0x202aa264880`）。
   - **时间线证据**：request 2 预测 `snapshot` 在 L412 `00:20:41.016`，`accepted-handover` 在 L444 `00:20:41.030`（间隔 14 ms，游戏仍处开包暂停与面板显示编排中），后续 `SCOPY` 克隆回绑（L477/L605）与 `retarget`（L610）在 `00:20:41.989–42.001`，面板 `reason=boundary` 待机交接（如 L694 `00:20:42.577`）也都在 `Panel menu opening=false`（L1277 `00:21:42.898`）之前发生；request 14 的 L8557（`00:26:50.835`）与 L9482（`00:26:52.370`）同样早于关包 L10098（`00:27:12.572`）。
   - **更正结论**：7/7 相等只说明面板投影 OAR 选中结果与紧随其后的面板内部交接（`accepted-handover`，作用于面板显示图 `state.root`）一致；该事件发生在开包暂停与面板显示编排期间，**不能作为非暂停世界图真实播放（W1）的参照**。当前日志尚未采集非暂停世界图 W1 播放证据，这正是 v248 要补的核心缺口。
2. **私有图变量误用 597 条件码而非 `GraphHandType` 图码（更正偏差 2）**：
   - **码表差异**：图变量码 `GraphHandType`（`src/animation/behavior_graph/panel_clip_projection_policy.h:20-36`，注释明确 “not TESObjectWEAP or OAR condition values”）为 `0` 空、`1..8` 剑/匕首/斧/锤/大剑/双手斧/弓/法杖、`9` 法术（统一码）、`10` 盾、`11` 火把、`12` 弩；而 `hand_type` 内部调用的 `equipped_type`（`src/animation/native_query_probe.cpp:558-588`）是 597/664 引擎条件码：`0` 空、`1..9` `WEAPON_TYPE`、`10` 盾、`11` 火把、`12..16` 按魔法学派编码（变化 12、幻术 13、毁灭 14、召唤 15、恢复 16）、`17` 卷轴。
   - **本轮日志与代码事实**：request 2 源图真实变量是 `iRightHandType=1 iLeftHandType=9 iLeftHandEquipped=9`（L348）；`phase=virtual-context`（L400）打印的 `virtual-hands=(560c2a4c,00043324)` 是**动作前 FormID 对**（右手剑 FormID `0x560c2a4c`、左手法术 FormID `0x00043324`），同行已明确标出 `virtual-597-left=12 graph-left=9`（左法术 597 码为 `12`、图码为 `9`）。而 `native_query_probe.cpp:2055-2056` 把 `hand_type(segment.hands[0/1])`（597 码）直接作为 `virtual_pre_left_type` 传给 `predict_on_private_shell` → `apply_unequip_private_context`（`panel_clip_projection.cpp:1402-1405`），使私有壳实际写入 `iLeftHandType=12`、`iLeftHandEquipped=12`，而非图码 `9`。
   - **契约两处数值笔误加注**（冻结契约正文不改，仅在此说明）：契约 §3.1 括号中写 `virtual-hands=(560c2a4c,00000000)`、预期 `iLeftHandType=0`（左手空），对应的是另一姿态（左手无装备）的示例数值；本轮实际操作姿态是「右手剑 + 左手变化系法术」，故真实 `virtual-hands` 为 `(560c2a4c,00043324)`，对应图码应为 `iRightHandType=1`、`iLeftHandType=9`（源图实测 `graph-left=9`）。
   - **对本轮结论的影响边界**：本轮 `Unequip` 走向 `1HM_Unequip` 的分支主要取决于 `iRightHandType=1` 与 `Default_Behavior` 私有状态 `Weap_Readied_Lean_Blend`，对左手 `iLeftHandType` 取图码 `9` 还是 597 码 `12` 不敏感，因此节点名、原始 `base` 与 `base-index=75` 3/3 命中投影 P 的 L2 判定依然有效。但这**不意味着左手法术语境已按图码精确建模**：v248 泛化到其它分支/法术/手型前，必须把图变量写入改为 `GraphHandType` 码表映射并补离线映射单测。
