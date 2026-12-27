# PlayerPanel 文档

每项功能在同一篇里维护现行规则、测试证据和未决问题。复测后直接更新对应小节，写明构建、场景、请求号和原始证据位置。跨功能的测试顺序和崩溃隔离统一放在[上机测试](testing.md)。

<a id="results"></a>

## 按问题查阅

| 要查什么 | 当前结论与入口 |
| --- | --- |
| 实际支持哪些功能 | [产品需求](player-panel-prd.md)区分当前单角色预览与后续交易、多角色等需求 |
| 如何编译、定位故障 | [构建与维护](build.md)含依赖、离线测试、日志字段和代码入口 |
| 人物、装备模型或透明效果异常 | [场景副本与渲染](scene-graph.md)说明捕获、挂点、合成和停放成本。地点相关亮度仍待查 |
| 装卸顺序、弩反放、火把和法杖 | [面板动画](animation.md)按装备组合给出判据。[v237](animation.md#retained-left) 的 12 次右手卸装交接正确；[v238](testing.md#v238) 已上机（盾+剑 Smooth 替换、法杖+火把 TOR_Idle 层通过）；[v239](diagnostics/v239-left-spell-arm-layer/README.md) 补左手法术/卷轴 `MLh_Idle` 左臂层，实机反馈仍待处理 |
| 替换包或历史挂点不符 | [OAR 与 IED](oar-hooks.md)区分条件拒绝、历史读取和最终绑定 |
| 起手重复、相位或关包残留 | [DAC](dac.md)记录标记、作用域、恢复与待机实测 |
| 私有图能做到什么 | [独立行为图](independent-behavior-graph.md)汇总构造、站立投影、G1–G6 和并行验证。严格逐轨精度失败，限已登记例外验收 |
| 能否交给引擎选动作 | [3A](native-animation-query-feasibility.md#resource)仅提供资源候选。当前保留私有图投影；**3B 在独立私有壳上的 `Unequip` 预测已与去同源化的独立非暂停世界参照 W1 对齐（探索轮 PASS）**：v248（[C-3B-WREF v1](diagnostics/native-query-v248-contract-20261227/README.md)，代码 `c3eb773`）实测 **`PASS (C-3B-WREF v1)`**——L1 全过（3/3 预测 `snapshot` 全 `equal=true changed=none`、`SourceControl` 全 `stable`、0 熔断、`[E]` 0）、E-1 性能达标（`index_template_clip_paths` 经作用域内 region 缓存后 `index-us` 由 38–49 s 降至 **4.2–6.3 ms**，单次预测总耗时 0.017–0.344 s）；去面板化输入（固定意图 `Unequip` + 动作前 `previous_hands` 的 `GraphHandType` 图码 `(1,9)`）下，2 次关包主动收鞘 W1 与 2 次开包卸剑预测均选出 `Animations\1HM_Unequip.hkx`（正放 `playbackSpeed=+1.0`）并与面板投影 P 三方一致；OAR 层报告项 2/2 `L3-OAR-MATCH`（支持「3B 选原始 `base` + OAR 链解析替换文件」分工）；`WeapEquip` 回归通过（[v248 归档](diagnostics/native-query-v248-20261227/README.md)）。此前 v247 已达成与 P 一致的 L2 里程碑（[v247 归档](diagnostics/native-query-v247-20261226/README.md)）。真实世界图直调不可行，私有壳路线可行。**完整 3B 正式签收尚未达成**：仍需正式 **3 次独立冷启动 × 2 次有效重复** + **N0/N1 无查询对照**、手型/潜行泛化矩阵及 3B 侧 OAR 替换求值验证 |
| 下一轮怎么测 | v248 探索轮已收官（**`PASS (C-3B-WREF v1)`**），当前安装位保留已验证的 v248 DLL/PDB + INI（`7D280151…` / `EA9CF16E…`）。下一步起草 **v249 正式签收预注册契约**：① 每个声明方向按可行性 §3.3 做 **3 次独立冷启动 × 2 次有效重复**，并加入 **N0（关 `NativeQueryPredictionProbe`）/ N1（开预测）同窗口对照**；② 虚拟语境参数化后按单维矩阵逐步扩展（优先左手近战小件图码 `1..4` 检验 `1HM_Dual_Unequip` 分支，再左手盾/空手、其它右手武器族含弩倒放 `playbackSpeed` 负号，最后潜行域），并同时校验节点名与 `.hkx` 路径；③ 设计受控只读的 3B 预测侧 OAR 替换求值对照（验证动作前语境下替换路径与 W1 一致且不改变体历史）；④ 固定加入左盾替换拔刀补全 `WeapOutLeftReplaceForceEquip` 回归对照（详见 [feasibility 当前下一步](native-animation-query-feasibility.md) 与 [v248 归档下一步](diagnostics/native-query-v248-20261227/README.md#6-本轮结论边界与建议下一步)） |

## 日志判读

[逐份索引](log-index.tsv)保留 188 份日志的判据、读数、原路径和 Git 对象。L001–L188 是索引编号，证据列的 L 加数字是文件内行号。计数覆盖整份文件并标首个命中行，单条摘要取对应事件末次记录。同轮插件日志与崩溃报告只算一次事故。29 份日志各有一次 OAR 信息读取失败，校准时允许停用 OAR 的例外只适用于对应批次。

判定须写明版本、操作、预期、实际与分母。没有错误行、请求被接受、最后回到待机都不足以证明过渡正确。目测、静态分析、离线回放和游戏实测分开，缺原件或采样窗口错位时保留待证。

## 原生查询与 v239 本地记录

以下本地新增证据未纳入 4bddf1d 的 188 份索引，保留在当前工作树：

- [阶段 1 离线审计（默认对象 67/68/81/82 · IDLE 获胜树 · A/B 路径 · 条件依赖 · 离线负例）](diagnostics/native-query-stage1-20261219/README.md)　实际加载顺序下的 226 条获胜 IDLE（5 个插件覆盖）；A 路径事件解析签名/所有权与资源 ID 列表；B 路径 `UtilsClipData+0x18` 为单字节非 float（`0x53FE91`/`0xBC7412`）且 `GetClipInfo` AE relocation=0；八类离线负例已落地为 `src/animation/native_query_policy.h` + `tests/native_query_policy_test.cpp`（10 用例通过）。静态审计，未上机。
- [上机采集清单（阶段 0 参照 + 阶段 2 指定上下文）](diagnostics/native-query-stage1-20261219/ONSITE-capture-list.md)　M2（W0/W1/W2/P）、M3 弩对照的采集步骤与字段；阶段 2 的 2a–2d 虚拟上下文实验表与判据；每组归档/回传要求。
- [M2/M3 上机运行记录（2026-12-19，v239）](diagnostics/native-query-onsite-20261219/README.md)　面板侧 M2（剑+左法术→空→剑→空）与 M3（空手→弩→空手）已采：M2 两次卸剑均为 `1HM_Unequip`→`MLh_Idle`、无左手法术 Equip；M3 弩卸装 `speed=-1`/`reversed=true`、挂点 `WEAPON→WeaponBow→WEAPON`；0 条 `[E]`。**世界侧 W0/W1/W2 未采**（`SourceTimeline=off`）；§7 阶段 2 只记录探针（`NativeQueryProbe`，仅调用 43645）已上机两轮（§10/§11），阶段 3A 资源查询探针（`NativeQueryResourceProbe`，43625）第一轮已采集（§13）：19 条 `phase=result` 全 `queried=false count=0`，0 条 gate/exception，v240 drawn 修复已验证；补采（§14，2026-12-20 18:11–18:23，70 请求、2 次 F7 世界窗口）：182 条 `phase=result` 中 3 条 `queried=true count=1`（dobj=81 `ShdEquip`/`torchEquip`），179 条仍 `queried=false count=0`（dobj=67/68 全未命中）；`101-weapon-state=5` 首次出现 12 条，drawn 三源 0 不一致，v239 左臂层 18 composed+2 layer-refresh 无异常。**阶段 3A 第二轮探针（诊断+dump+合成手型矩阵，commit `081b583`，DLL `16a155b2…` / INI `8855b3ed…`）已上机（§16，2026-12-21 22:10–22:18，67,447 行，sha256 `7369f5a8…`）**：150 条 `phase=result` 中 148 条 `queried=false`、2 条 `queried=true count=1`（`ShdEquip`，`shd_blockidle.hkx`）；`phase=diag` 150/150 `map-hit=true records=362 slot-found=true`，仅 2 条 `record-hit=true`；`phase=project-dump` 仅首 10 条（`truncated=true`）且均含第三参数 `iWantMountedWeaponAnims:0..0`；`phase=matrix*` 3 组合 507 次调用 0 命中（当时判断指向 32633 参数 filter 未包含 `iWantMountedWeaponAnims`，现仅为待验证假设）；未进入 3B（§16.6）。
- [v238 卸装查询与法杖持火把复测运行日志](diagnostics/v238-unequip-staff-torch/CharacterPanel-v238-run-20261219-1253.log)　已上机（2026-12-19 12:42–12:53，请求 1–96，0 条 `[E]`）：IED 历史挂点 available、盾+剑卸装 Smooth 替换通过、法杖+火把 TOR_Idle 左臂层生效；发现右手法杖+左手法术缺 `MLh_Idle` 左臂层（v239 修复，见上）。
- [v239 左手法术左臂层](diagnostics/v239-left-spell-arm-layer/README.md)　左手法术/卷轴对右手单手武器、法杖、法术待机合成 `MLh_Idle` 左臂层（`panel_left_arm_bases`），火把层与过渡行为不变。离线测试通过；2026-12-19 已上机但用户反馈仍有多处问题，暂缓处理。
- [v241 原生查询分组复测归档（2026-12-23）](diagnostics/native-query-onsite-v241-20261223/README.md)　A/B/C/D 四组按 [v241 复测](testing.md#v241)上机；**仅 C 组日志原件留存**（3,767,353 B / 12,852 行 / sha256 `d3c5d895…`，`request=1..21`，`phase=result` 8/8 `queried=false count=0`，`project-dump` `partial=1 truncated=true`）。C 组 `project-record` 362 条中仅 row=0 `truncated=true`，表中 `Unequip` 0 次。A/B/D 日志已被后续启动覆盖，仅保留当时的完整性检查记录与 INI 档；四组 INI 已归档，A/B/D 用于业务判定须重采；D 组可按 C 组 INI 仅开启矩阵复测。
- [v241 WinDbg 非侵入式指令采集归档（2026-12-24/25）](diagnostics/native-query-windbg-20261225/README.md)　AE 1.6.1170（EXE sha256 `c4342088…`）、v241 `f37fd54`、WinDbg 条件档 `13a1c38c…`；Noninvasive `-pv` 只读反汇编，无断点/单步/写内存。两份日志：run1 8 个主段 856 条（缺 `qd` 致 PID 11432 挂起，用户重启）；run2 主段 856 + 4 ext 655 + 12 callee 2,440 共 3,951 条（`qd` 后 PID 20124 恢复），含 `???` 1 处（`0xCC40C8` 为导入跳转桩内联数据解码）；22 个主段直接调用目标未落入任何已捕获区间（另 2 个已覆盖无独立段）。**不做业务结论**，地址仅适用该 EXE 版本/SHA-256。
- [v245 B 档 scan-only 诊断归档（2026-12-26）](diagnostics/native-query-v245-20261226/README.md)　5 条 gate-ok 全部 scan-only 拒绝、0 调用、零截断；确认 v244 的 512 局部上限（实际最大 state=975）；离线审计查明 randomTransitionEventID 比较的是经当前图 eventIDMap 映射后的局部事件 ID，且存在与事件无关的 startStateMode=kRandom PRNG 写入路径。结论：放弃在世界图上做静态零 PRNG admission，转向独立私有壳预测。
- [v242 3B 门控上机与 WinDbg 九段归档（2026-12-26）](diagnostics/native-query-v242-20261226/README.md)　AE 1.6.1170、v242 `412ef99`（构建标识沿用旧标签 `v239`，revision `412ef99e0b`）。A 组 `NativeQueryPredictionGateProbe=false`：`ANIMATION NATIVE PREDICTION` 0 行；B 组 `=true`：9 条全 `phase=gate prediction-called=false reason=ok lookup=ok partial=false active-index=0 graphs=2 project='DefaultFemale'`（Unequip=144 ×4、WeapEquip=2 ×4、ShdEquip=21 ×1），与 9 条 `default-object` 逐条配对，`[E]` 0、exception 0。**门控路径成立，但不等于 3B 通过**（无预测调用）。同轮 WinDbg 九段 1,763 条（[判读](diagnostics/native-query-v242-20261226/windbg-nine-segment-audit.md)）：32696→63374 为 `rdx=request`/`r8d=图下标`，63374 取 `manager+0xA0` 自旋锁后释放；65237 递归节点分支的 `[node+0x9C]=1` 受 `ctx+0x0B` 门控（本路径 0），`0xADE960`/`0xAE8510` 受 `meta+8` 门控不触发，深层唯一 graph 内写为 `randomTransitionEventID` 分支的 PRNG；运行时 `0xC28B99` 容量计算被改零来自 `SrtCrashFix_AE`。B 组收尾窗口短（末条 prediction 后约 0.44 s 关包）。
- [v243 预注册（C-3B-PRED v1，3B 预测调用探针，2026-12-26）](diagnostics/native-query-v243-contract-20261226/README.md)　2026-12-26 评审通过并实现（`23e640f`）：gate 通过 + 状态机/PRNG 扫描 + 绑定基线完整才调用 32696 一次，记录原始 0x20 字节记录（≤16 条/调用）；构建 `CharacterPanel-scenegraph-v243-prediction-call-20261226-23e640f1e1-cl94faaed0c6-20261226T065250Z`（DLL `E3C3FF8D…`、PDB `78F56BD9…`，无 `+dirty`）；离线 `native_query_probe_test` 14/14。**B 组上机（2026-12-26）FAIL（R-4）**：13 次调用中 request 9（event-id 21 `ShdEquip`）`snapshot-equal=false changed=prng`；已回退 v242。
- [v243 B 组上机归档（2026-12-26）](diagnostics/native-query-v243-20261226/README.md)　日志 15,549 行 / `2A39FB54…`；13 条 gate→13 条 call（0 refused）；12 条 `returned=false count=0 snapshot-equal=true`；request 9 `returned=true count=2` 且 `changed=prng`（R-4 FAIL）；`[E]` 0、exception 0；已按停止规则回退 v242。
- [v244 B 档扩大扫描实测（2026-12-26）](diagnostics/native-query-v244-20261226/README.md)　仅 B 档、两个 gate-ok（`ShdEquip` event-id 21、`WeapOutLeftReplaceForceEquip` event-id 416）；两次均 `template-truncated=true` 并被 `template-scan-truncated` 拒绝，0 call/snapshot/record，`[E]` 0、exception 0。结论 **INCONCLUSIVE（扫描截断，未定位、未复现）**；截断原因未记录，不是完整 A/B，也不是 3B 结果。
- [v245 扩扫安全诊断契约（C-3B-SCAN-DIAG v1，2026-12-26）](diagnostics/native-query-v245-contract-20261226/README.md)　代码已实现，离线单测 constraint 16 / policy 10；固定 `scan-only=true`，容器上限 512→32,768，BSCyclic 精确分类，新增固定原因码截断计数、首个详情、array-max、BSCyclic 计数与 `admission-blockers`；**尚未上机，只做诊断，不验证 32696 安全或 3B 通过**。
- [v242 D 组资源矩阵复测（2026-12-26）](diagnostics/native-query-dgroup-20261226/README.md)　v242 DLL + v241-C 档仅 `NativeQueryMatrixProbe=true`：4 张完整 13×13 网格（各 pairs=169、tested=338），`hits-two→hits-three`：WeapEquip 0→49、WeapOutLeftReplaceForceEquip 0→44、ShdEquip 169→169、Unequip 0→0；`[E]` 0、exception 0。与离线回放 49/44/0 一致（第三参数 `iWantMountedWeaponAnims=0`）。

<a id="archive"></a>

## 恢复原始证据

从仓库根目录按索引的“位置”和“原路径”取单份日志，或把整理前的文档和配套工具解压到独立目录。需要本地 Git 历史包含对应提交。目标目录已存在时改用空目录。

```powershell
git show 4bddf1d:docs/diagnostics/v237-retained-left-unequip/CharacterPanel-v237-run-20261218-0015.log
New-Item -ItemType Directory -Force -Path build | Out-Null
git archive --format=zip --output=build/docs-4bddf1d.zip 4bddf1d docs tools
Expand-Archive -LiteralPath build/docs-4bddf1d.zip -DestinationPath build/docs-4bddf1d
```

- [4bddf1d 原目录](https://github.com/AmazingBuff/PlayerPanel/tree/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs)包含本轮合并前的 237 个文件。源代码注释及校准工具中的旧 `docs/diagnostics/` 协议路径按这个提交查阅。需要重算时使用解压目录中的同版工具与输入，见[复验命令](independent-behavior-graph.md#replay)。
- [13f5832 完整目录](https://github.com/AmazingBuff/PlayerPanel/tree/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs)包含上一轮移出的 306 个文件。按[归并清单](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/archive.tsv)回查原路径与对象。工作树 SHA-256 包括当时换行，Git 对象可能已规范化。
- 更早的实验见[历史来源](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/history-sources.md)和[恢复表](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/history.md)。只有旧报告的实验不补算样本。原始交互清单、配置校验值和测试包身份见[旧测试包目录](https://github.com/AmazingBuff/PlayerPanel/tree/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/diagnostics/game-tests-20261214)。
