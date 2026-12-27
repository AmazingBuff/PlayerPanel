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
| 能否交给引擎选动作 | [3A](native-animation-query-feasibility.md#resource)仅提供资源候选。**3B 在声明方向 `DIR-UNEQUIP-M2` 上的过渡选片能力已完成正式签收**：v249（[C-3B-SIGNOFF v1](diagnostics/native-query-v249-contract-20261227/README.md)，代码 `7a3942a`）4 次独立冷启动（1 次 N0 无查询对照 + 3 次 SIGNOFF）实测 **`PASS (DIR-UNEQUIP-M2, C-3B-SIGNOFF v1)`**（[v249 归档](diagnostics/native-query-v249-20261227/README.md)）——N0 档（关预测）全程 0 prediction 调用、3 段主动收鞘 W1 全为 `animations\1hm_unequip.hkx` 正放；3 次 SIGNOFF 冷启动共 7 个声明窗口（有效窗口 2/2/3）各跑满 3 个独立私有壳 trial（共 21 次 63595 预测），每次三 trial 结果完全一致（`TRIAL-IDENTICAL`）：在去面板输入（固定意图 `Unequip`、动作前 `previous_hands` 的 `GraphHandType` 图码 `(1,9)`、`hand-source=previous`）且真实右手已卸空（`source-hands=(00000000,...)`）时，均返回原始模板 `Animations\1HM_Unequip.hkx`（`base-index=75`、`unique`）正放 `playbackSpeed=+1.0`，与非暂停关包主动收鞘 W1 一致。L1 全过：33/33 `snapshot` `equal=true changed=none` 且新增 `oar-active-paths-equal=true active-node-ids-equal=true`，44/44 `after-cleanup` 全 `stable`，0 `refused` / 0 熔断 / 0 `[E]`。`predict-us` 25–36 µs、`index-us` 5.7–6.4 ms、单 trial `total-shell-us` 约 0.35–0.37 s。此前探索轮 v248 亦 PASS（[v248 归档](diagnostics/native-query-v248-20261227/README.md)）。**严格边界**：仅签收「站立非潜行右单手剑(1)+左法术(9)收刀过渡的 3B 方向级选片」，**不宣称 M2 整段无私有图替代、不宣称全范围 3B 替代私有图、未做 3B 侧 OAR 条件求值（`evaluate_condition`）**；手型/潜行泛化（2a–2d）、阶段 4 播放交接与阶段 5/6 移除复测仍待后续契约 |
| 下一轮怎么测 | v249 声明方向正式签收已收官（**`PASS (DIR-UNEQUIP-M2, C-3B-SIGNOFF v1)`**）。当前安装位为 v249 DLL/PDB + SIGNOFF 实验档 INI（`NativeQueryPredictionProbe=true`、`NativeQueryPredictionTrials=3`；日常游玩建议把 `NativeQueryPredictionProbe` 改为 `false` 或用 `dist/native-query-v249-20261227/switch-ini.ps1 -Mode n0` 关掉预测，或回退到 `dist/deploy-backup-20261227-v248-v249pre/` 的 v248）。下一步按优先级另起独立预注册契约：① **v250 手型/体态泛化矩阵（2a 等）**——虚拟语境参数化后每次只动一个维度并采对应 W1：左手近战小件（图码 `1..4`，核对 `1HM_Dual_Unequip` 分支的节点名与路径）、左手盾(`10`)/空手(`0`)、其它右手单手武器族与弓/弩（核对弩倒放 `playbackSpeed` 负号），最后潜行域（`iIsInSneak=1`）；② **3B 侧 OAR 替换对照**——在证明不改变体历史前提下检验 3B 选中原始 `base` 对应的 OAR 替换路径是否等于 W1 `oar-path`，或正式固化「3B 选 `base` + OAR 链解析替换」分工；③ **阶段 4/5 执行层验收**——若要把 3B 用于实时面板选片，先解决 0.35 s/次的私有壳 `context-us` 开销（若改用复用常驻壳须重新验证零污染/零漂移），并验证过渡片段实际播放、模型交接（≤50 ms）与取消/回退（详见 [feasibility](native-animation-query-feasibility.md)） |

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
