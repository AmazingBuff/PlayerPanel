# v248 上机归档 · `C-3B-WREF v1` 判定报告（`PASS (C-3B-WREF v1)`）

> **判定结论（按冻结契约 `docs/diagnostics/native-query-v248-contract-20261227/README.md` §6 判据）**：
> **`overall = PASS (C-3B-WREF v1)`** —— L1 全部 PASS、工程性能判据 E-1 PASS、L2 判 `L2-W1-PASS`（回归对照 `L2-REGRESSION-PASS`）。
> 按契约 §6.5 第 3 条原文宣告：**「3B 在私有壳上基于去面板化的动作前图码语境预测 `Unequip`，其原始 `.hkx` 片段与 `playbackSpeed` 方向和非暂停世界主动收鞘 W1 参照一致（探索轮 ≥2 W1 × ≥2 预测样本），且对世界监控字段零污染、模板路径索引墙钟瓶颈消除」**。
> **范围限定（必须随结论一起引用）**：本轮是探索轮（同一次冷启动内 ≥2 个 W1 × ≥2 个预测），只声明「第三人称、站立非潜行、右手单手剑（图码 `1`）持出、左手法术（图码 `9`）」单一动作前起手域的收刀意图；**尚不等于完整 3B 正式签收**（正式签收需后续每声明方向至少 3 次独立冷启动 × 每次 2 次有效重复，以及扩展手型矩阵与 N0/N1 无查询对照）。OAR 替换层 L3 本轮单列报告（实际观测为 `L3-OAR-MATCH`）。

## 1. 证据文件与哈希

本目录文件：

- `CharacterPanel-v248-B-20261227.log`：游戏原始日志逐字节副本（源路径 `C:\Users\AmazingBuff\Documents\My Games\Skyrim Special Edition\SKSE\CharacterPanel.log`），大小 **601,126 B**、共 **2,245 行**，SHA-256 **`7460A88A2E852B4B578BD704A6A05313706E3E312B8892B44BB4041F017301B6`**（复制前后源文件与副本三者 SHA-256 完全一致；复制时 SkyrimSE 已退出，源日志 mtime `2026-12-27 11:36:30` 未再变化）。下文所有 `L<n>` 行号均指该归档副本的 1-based 行号。
- `CharacterPanel.v248-B.ini`：安装位生效 INI 副本（与部署包 `dist/native-query-v248-20261227/CharacterPanel.ini` 一致）。
- `verdict.json` 与 `verdict-output.txt`：判读脚本 `tools/native_query_v248_verdict.py` 的原始输出（传入了部署清单三个 `--expected-*-sha` 硬校验，退出码 0）。

会话与构建身份：

- 游戏会话墙钟：`11:32:14.030` 启动加载 → `11:36:30.624` 最后日志（L2245），`skse64.log` 于 `11:36:34` 关闭且尾部为正常 `sending message type 5 ... dispatched message`（SKSE 正常关停消息），SKSE 目录无 `.crash` 文件。
- 插件身份（L57）：`CharacterPanel-scenegraph-v248-world-ref-20261227-c3eb773526-cl94faaed0c6-20261226T172654Z`（含 `v248`，无 `+dirty`；代码 commit `c3eb77352691c7853033e09b7690d655960acf31`）。
- 安装位 SHA-256（与 `dist/native-query-v248-20261227/MANIFEST.txt` 完全一致）：
  - `CharacterPanel.dll`：`7D2801510B78F67BC2D99266BB6067DE0040874468C485C63FC0E37627F96943`
  - `CharacterPanel.pdb`：`712C5367F5F0E780B89A54E0BAAEB1BADBC960E0A289B7BBFFBE2EC4153576A0`
  - `CharacterPanel.ini`：`EA9CF16EFB839E8E865414848696C759403C0DF2AF4C1FD7A1CCDFB0C01DC4E3`

## 2. 判据逐项核对（冻结契约 §6）

| 判据项 | 结果 | 证据（行号均指归档日志） |
| --- | --- | --- |
| **P-1 身份与配置** | **PASS** | L57 身份含 `v248`、无 `+dirty`；三件套哈希与部署清单一致；实读开关：L11 `IndependentGraph=off`、L15 `SourceTimeline=off`、L18 `NativeQueryProbe=true`、L21 `NativeQueryPredictionGateProbe=true`、L22 `NativeQueryPredictionProbe=true`、L23 `NativeQueryWorldRefProbe=true`、L24 `PanelClipProjection=true`、L25 `PanelClipProjectionShell=separate`、L26 `PanelClipProjectionModeGate=looping`；INI 核对 12 项全过（含 `ClipActivateWatch=false`、`WorldEquipProbe=false`、`DetailedAnimationTrace=true` 位于 `[Diagnostics]`）；全日志无 `ClipActivateWatch`/`WorldEquipProbe` 激活痕迹。 |
| **P-2 协议自洽** | **PASS** | prediction 共 15 行 = `gate` 3 + `scan` 3 + `call` 3 + `snapshot` 3 + `record` 3，`refused` 0、`w0=` 0。3 个请求（request 2、4、6）各自严格 `gate`→`scan`→`call`→唯一 `snapshot`→`min(count=1,16)=1` 条 `record`；3 条 record 的 `base-status` 全为 `unique`。`WORLD REF PROBE` 共 111 行（7 `segment-start`、20 `pre-clip`、31 `clip-enter`、32 `clip-exit`、21 `idle-stable`），7 个 segment（`segment=1..7`）全部以唯一 `segment-start` 开头、`pre-clip` 紧跟段首、`paused=0`、段号单调不减、无因果异常。 |
| **P-3 世界监控零变化** | **PASS** | 3 条预测 `phase=snapshot`（L473、L1104、L1908）全部 `equal=true changed=none`；对应 3 条 `phase=call`（L472、L1103、L1907）全部 `snapshot-equal=true world-snapshot-equal=true source-control-ok=true private-prng-changed=false`；6 条 `phase=source-control when=after-cleanup`（L455、L471、L1086、L1102、L1890、L1906）全部 `outcome=stable`；`circuit-open` 0 次。白名单内字段漂移 `fields-moved='cloneState'` 仅出现在面板投影自身窗口（L456、L1087、L1891，`accepted=true`，与 v246/v247 一致），预测窗口内 0 次。L1「零污染」口径同契约 §2.4（监控字段白名单 + SourceControl，不代表全部模板成员字节未动）。 |
| **P-5 进程安全** | **PASS** | `[E]` 0 行、`exception` 0 行、无 `.crash` 文件；3 次开包全部正常关闭（`Panel menu opening=false`：L791 `11:35:31`、L1572 `11:35:49`、L2227 `11:36:19`），关包后角色正常收刀/持出/待机切换（见 §3 `WORLD REF PROBE` 片段流转），用户正常退出游戏。 |
| **E-1 性能判据** | **PASS** | 3 条 `phase=call` 的 `index-us` 与 `total-shell-us` 全部远低于阈值（见 §4 计时表）：`index-us` = 4,244–6,322 µs（**4.2–6.3 ms**，阈值 `< 1,000,000 µs`），`total-shell-us` = 16,823–344,255 µs（**16.8–344 ms**，阈值 `< 5,000,000 µs`）。 |
| **L2 预测结果** | **`L2-W1-PASS`** | `|S_W1| = 2`（segment 2、3），`|S_PRED| = 2`（request 2、6），参考主片段 `ref_base = animations\1hm_unequip.hkx`、方向 `ref_sign_w = +1`；2 次预测均 `returned=true count=1` 且命中 record `base-status=unique`、规范化 `base` 一致、`weight`（实为 `playbackSpeed`）`0x3f800000 = +1.0` 符号一致、`f1 = +1.0 > 0`。无任何失败信号。回归对照：`WeapEquip` 触发 1 次（request 4，`virtual-context=off`）返回 `DG_1hmEquip` / `Animations\1HM_Equip.hkx`（L1105）→ `L2-REGRESSION-PASS`；`WeapOutLeftReplaceForceEquip` 未触发（允许，不判失败）。 |
| **三方对照（P / W1 / Pred）** | **三者一致** | 两次 `Unequip`：P 投影选片 `node='1HM_Unequip'`、`base='Animations\1HM_Unequip.hkx'`（L417、L1852），W1 世界主过渡段 `base='Animations\1HM_Unequip.hkx'`（L99、L126），3B 预测 `name='1HM_Unequip'`、`base='Animations\1HM_Unequip.hkx'`（L474、L1909）。`P == W1`、`Pred == W1`、`Pred == P` 全部成立。与 v247 相比，v248 去掉了对 P 的输入同源依赖（事件 `query-source=intent-fixed-unequip`、手型取自 `previous_hands` 的图码），有独立 W1 佐证一致性。 |

## 3. 上机实际流程与世界片段还原（`WORLD REF PROBE`）

用户严格按契约 §6.6 执行了两阶段操作：

1. **A 部分：2 次关包主动收鞘（W1）与拔刀**
   - 初始非暂停段 segment 1（L73 起，`11:33:05.506`）：起手 `r-type=1 l-type=9`（右剑+左法术，剑收鞘态 `drawn=0`）。`11:33:24.667`（L84）出现 `1HM_Equip.hkx`（拔刀过渡，持续 2,086 ms 至 L89 退出），进入 `1HM_Idle.hkx` + `MLh_Idle.hkx` + `SCAR_1hmReadyDummy.hkx` 持出待机栈（L86–L92）。
   - **第 1 次 W1 收鞘 → segment 2**（`is-unequipping-rise` 自动切分成功）：
     - L95 `segment-start`（`11:33:43.214`）：段首快照（上升沿前一帧）`r-type=1 l-type=9 r-eq=1 l-eq=9 cds=1 iuneq=0 drawn=1 wstate=3` —— 动作前手型与持出状态被精确保留在变量翻转前一刻。
     - L99 `clip-enter`（`t-ms=0`）：主过渡段 `name='1HM_Unequip'`、`base='Animations\1HM_Unequip.hkx'`、`speed=1.0000`（`cds` 同步从 1→12，`iuneq` 0→1，`wstate` 3→5）。实际 OAR 播放路径 `oar-path` 为 `data\meshes\actors\character\animations\OpenAnimationReplacer\Smooth Moveset - 1hm\1hm Non-Combat Equip Base\1hm_unequip.hkx`（模块 `Smooth Moveset - 1hm`，`binding-index` 9492）。
     - L104 `clip-exit`：`lived-ms=2246`（退出时 `local-time=1.4667`），随后世界过渡进入 `MT_Idle.HKX`（L103，`base='Animations\male\MT_Idle.HKX'`，`r-type` 变为 0、`cds` 回到 0、`drawn=0`）。
     - **W2 目标待机（L105 `idle-stable`）**：稳定后世界激活栈为 `Animations\male\MT_Idle.HKX`（`speed=1.0000`），其 OAR 替换路径为 `...OpenAnimationReplacer\SDB SVFI\SVFI 2 EXT Both Hands Hip\female\mt_idle.hkx`（模块 `Seamless Varied Feminine Idles`），无残留过渡段或冲突的额外左手装备层（`1HM_Idle`/`MLh_Idle`/`SCAR_...` 在收鞘后已退出，故 `idle-stable` 只列出 `MT_Idle.HKX` 一项）。
   - 用户随后在 segment 2 内做了第 2 次拔刀（L106 `11:34:11.371` `1HM_Equip.hkx`），回到持出待机栈（L108–L114）。
   - **第 2 次 W1 收鞘 → segment 3**：
     - L122 `segment-start`（`11:34:36.414`）：`r-type=1 l-type=9 r-eq=1 l-eq=9 cds=1 iuneq=0 drawn=1 wstate=3`，与第 1 次段首完全一致。
     - L126 `clip-enter`：`base='Animations\1HM_Unequip.hkx'`、`speed=1.0000`，`oar-path` 与第 1 次逐字相同；L131 `clip-exit` `lived-ms=2239`；L132 `idle-stable` 同为 `MT_Idle.HKX`。
2. **B 部分：开包卸剑预测与装备对照**
   - `request=1`（`11:35:20` 首次开包，`pending-action=weapon-idle` 非 `Unequip`）与 `request=3`/`5`（待机边界请求）不触发 `Unequip` 预测门控，因此 prediction 只出现 3 组（3 个 `gate/scan/call/snapshot/record` 五连块，共 15 行），符合协议预期。
   - **第 1 次开包卸右手剑（request 2，`Unequip`）**：L416 面板投影 `event=Unequip id=144`、动作前 `right-type=1 left-type=9`；3B 预测走 `query-source=intent-fixed-unequip`、`virtual-context=enabled→on`、消费 `pre-graph-types=(1,9)`、`pre-equip-types=(1,9)`、`pre-hands=(560c2a4c,00043324)`、`hand-source=previous`（L464、L472），正确拿到了图码法术 `9`（不再是 v247 的 597 码 `12`）。
   - 关包后世界因面板编排经历了装备/换手过渡：segment 5（L792，从暂停恢复 `pause-resume`）中 `r-type` 为 0、`r-eq` 从 1 变 0，出现了 `H2H_Equip.hkx`（空手/换手持出，L794/L804）——这正印证了可行性文档 §3B「不得把关包后世界自动发生的换装行为当作 W1 正确预测」的要求，而本契约把它们正确隔离在 `OUT-OF-SCOPE-SEGMENT`（段首 `r-type != 1`），未混入 W1 参照。
   - 用户把剑装回时触发 request 4（`WeapEquip`（2），`11:35:45`）：3B 在非虚拟语境（`virtual-context=off`、`query-source=panel-event`）预测 `DG_1hmEquip`（`base='Animations\1HM_Equip.hkx'`、`base-index=22`，L1105），与同请求 P 投影 `DG_1hmEquip`（L1040）以及世界实际拔刀片段（segment 6 `pre-clip` L1575 与 L1585 退出记录 `base='Animations\1HM_Equip.hkx'`、`lived-ms=3177`）一致。
   - **第 2 次开包卸右手剑（request 6，`Unequip`）**：同样 `virtual-context=on`、`pre-graph-types=(1,9)`、`pre-hands=(560c2a4c,00043324)`（L1899、L1907），返回唯一 `1HM_Unequip`（L1909），与世界两次 W1 收鞘主片段一致。

## 4. 性能计时明细（E-1 与 v247 对比）

| request | 事件 | `virtual-context` | `scan`→`call` 墙钟差 | `load-us` | `activate-us` | `context-us` | `predict-us`（63595） | `index-us` | `total-shell-us` |
| ---: | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 2（L472） | `Unequip` | `on` | `0.376 s`（L464 `11:35:24.530` → L472 `.906`） | 9,611 µs | 106 µs | 327,440 µs | 38 µs | **6,294 µs（6.3 ms）** | **343,547 µs（343.5 ms）** |
| 4（L1103） | `WeapEquip` | `off` | `0.041 s`（L1095 `11:35:45.360` → L1103 `.401`） | 12,342 µs | 125 µs | 0 µs | 17 µs | **4,244 µs（4.2 ms）** | **16,823 µs（16.8 ms）** |
| 6（L1907） | `Unequip` | `on` | `0.376 s`（L1899 `11:36:10.288` → L1907 `.664`） | 11,455 µs | 115 µs | 326,290 µs | 27 µs | **6,322 µs（6.3 ms）** | **344,255 µs（344.3 ms）** |

- v247 的 38–49 s 卡顿已彻底消除（模板路径索引 `index-us` 从 ~40,000,000 µs 降到 **~6,000 µs**，约 **6,500 倍**加速），端到端私有壳窗口墙钟降到 **0.04–0.38 s**。
- 剩余最大开销在虚拟语境准备 `context-us`（约 **326–327 ms**，仅在 `Unequip` 的 `apply_unequip_private_context` 产生，非 Unequip 为 0）；目前占 0.33 s 对诊断测试完全可接受，若未来做实时面板选片需对私有 clone 遍历或 `SyncBindings` 调用次数做优化。`63595` 调用本身 17–38 µs，`private-prng-changed=false`。

## 5. L3 OAR 替换层与 W2 衔接对照（报告项，不影响本轮 L2 判据）

- **L3 OAR 对照 = `L3-OAR-MATCH`（2/2）**：
  - W1 世界 `1HM_Unequip` 实际播放的 OAR 替换文件（L99/L126 `clip-enter` 的 `oar-path`）：
    `data\meshes\actors\character\animations\OpenAnimationReplacer\Smooth Moveset - 1hm\1hm Non-Combat Equip Base\1hm_unequip.hkx`（`oar-mod='Smooth Moveset - 1hm'`，`oar-variant` 为空）。
  - P 投影对同一 `base`（`Animations\1HM_Unequip.hkx`）选出的 OAR 替换路径（`phase=binding-comparison` L506/L1941 的 `bound`，`accepted-index=9492`）与上面 W1 的 `oar-path` **规范化后逐字相等**（脚本判定 `L3-OAR-MATCH`）。
  - 时长也一致：W1 的 `1HM_Unequip` 退出时 `local-time=1.4667`（L104/L131），P 侧 `binding-comparison` 的 `accepted-duration=1.46667`、`native-speed=1.00000`。
  - 注意 W1 `clip-exit` 行打印的 `bound` 字段出现 `...Smooth Moveset - 1hm Shield\1hm Shield Non-combat Equip Base\...` 而 `oar-path` 为 `...Smooth Moveset - 1hm\...`：`bound` 是读 `clip->animationBindingIndex` 在 `characterStringData->animationNames` 表里的槽位字符串（槽位绑定关系变动后该字符串可能滞后），而 `oar-path` 是 OAR 当前替换 API 的实际返回值，故 L3 以 `oar-path` 为准是正确口径（后续产品接入也应以 OAR getter 的 `animationPath` 为最终播放文件依据，不要拿 `animationNames[bindingIndex]` 当替换路径）。
  - 分工结论验证：3B `63595` 预测给出的是原始 `base`（`Animations\1HM_Unequip.hkx`，模板 `base-index=75`）；最终播放文件仍经现有 OAR 替换链解析。本轮 W1 的替换结果与 P 侧一致，支持「3B 选原始过渡片段 + OAR 链负责替换」的分工。
- **W2 衔接对照**：2 次 W1 收鞘后的稳定待机栈均为 `Animations\male\MT_Idle.HKX`（OAR 替换为 SVFI 女性待机），无过渡片段残留、无额外左手 `MLh_Equip` 层冲突。

## 6. 本轮结论边界与建议下一步

本轮达成的已验证边界：
1. **去同源化后的一致性**：`Unequip` 预测不再使用 P 的事件选择或 `override_hands`/`projected_drawn`，改用固定意图 `Unequip` + 动作前 `previous_hands` 的 `GraphHandType` 图码，仍与非暂停世界主动收鞘 W1 的主过渡 `.hkx` 和正放速度方向一致，且与 P 三方一致。
2. **探索轮样本量达标**：同一冷启动内 2 个独立 W1 收鞘 segment（`segment` 2、3）× 2 次开包卸剑预测（request 2、6），全部一致；世界监控字段零污染，无崩溃/异常/熔断。
3. **工程瓶颈清除**：模板路径索引墙钟从数十秒降至 6 ms 量级，多轮冷启动测试在操作上完全可行。

尚未签收、建议下一阶段（如 v249 正式签收契约）覆盖的内容：
1. **正式 3×2 冷启动签收与无查询对照**：按可行性 §3.3 对每个声明支持的方向执行至少 **3 次独立冷启动 × 每次 2 次有效重复**，并增加 **N0（关 `NativeQueryPredictionProbe`）/ N1（开预测）同冻结窗口无查询对照**（§3B 第 197 行原文要求）。
2. **手型与体态矩阵扩展（虚拟语境参数化）**：当前虚拟语境仍写死站立武器就绪域（`currentDefaultState=1`、`iIsInSneak=0` 等），仅验证了右剑(1)+左法术(9)站立非潜行收刀。后续按单变量维度逐步开放：
   - 左手近战小件（图码 `1..4`）：重点检验 `1HM_UnequipMSG` 子项 `1..4` 的 `1HM_Dual_Unequip` 分支是否与 W1 世界一致（`engine-63595-semantics.md` §6 指出 `1..4` 是进入双持收鞘节点名分支的区间，且 `animationName` 同为 `1HM_Unequip.hkx` 但左手音效触发不同——泛化矩阵应同时检查节点名与路径以区分 `1HM_Unequip` 与 `1HM_Dual_Unequip`）；
   - 左手盾（`10`）或空手（`0`）下的收刀；其它右手武器族（匕首/斧/锤/弓/弩，含弩倒放速度符号 `weight`/`playbackSpeed` 负值验证）；
   - 潜行域（`iIsInSneak=1` 及对应 `Default_Behavior` 目标状态）。
3. **性能进一步优化（非阻塞）**：`context-us` 约 326 ms（私有 clone 收集与 SyncBindings）如需实时面板选片可继续做克隆树遍历缓存/缩小 SyncBindings 目标集合，但需另起预注册契约验证不破坏 L1 隔离。
4. **回归对照补全**：正式签收轮顺带把 `WeapOutLeftReplaceForceEquip`（左盾替换拔刀）纳入固定操作清单做完整回归。
