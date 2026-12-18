# K5 记录与 K6 资格 · v103

历史判据摘录，保留原节号。[完整预注册与逐轮记录](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/diagnostics/g5-k6-plan-20261114/README.md) · [实际裁定](../../independent-behavior-graph.md)

## 三、K5 仪器范围

### 3.1 候选侧（inject 模式，冻结场景 = Save116 + 1H + Candlelight 收鞘 + v96a 链）

| 观测 | 内容 | 复用/新增 |
| --- | --- | --- |
| 逐代完整姿态 | 每个 Generate 返回的 `e_post_sample` 全 116 轨 3+4+3 分量快照，无稀疏、无隐式 cap；每代下一次更新前两读，逐位一致才计入（v98/v99b 既证语义：两读等值标志 + 单 pose 存储） | 复用 v98 记录格式骨架（§四）；v98 已是逐代全量（249 条），K5 扩展的是对账、断言与层审计，不是采样密度 |
| 逐代 clip/贡献身份 | 每条记录的活动 clip 集合（`clip_count∈{1..4}` 已证）逐 clip 附 `data FNV`/binding-index/map-FNV/stable-id | 新增列（v98 仅计数量），格式版本号变更 |
| 层/权重/混合审计 | 4 个审计点（post-activate、equip 中部、equip settle、unequip complete）：全活动 generator 节点枚举（复用 census 512 上限 walk）× clip-ref 槽位清单**交叉对账**；可观测字段逐项记（节点类/激活序/clip 槽位/map-FNV/blendHint）；逐骨/通道权重与 blend/mask/additive 语义若无已审计布局 → **登记显式缺项清单**，不猜偏移。门 1 规则保留：active 但零权重不算有效贡献；不要求每层独占骨 | **新增**（现无任何层/权重仪器；v24 槽位清单是唯一前身，cap 3→8） |
| 寿命/generation | generation 计数逐代连续登记；clip 激活/失活窗口；generation 失效→取消语义（本场景若不触发，登记"未触发"，不记"通过"） | 新增对账；K3 的 seq 单调性保留 |
| 资源断言（Track 1） | 每相位边界活动 clip `data FNV` ∈ 登记集合（v101 候选集 ∪ v101b 源集 ∪ v96a/v102 源栈并集，按相位分列） | 新增断言，基于 K1-C1/K1-C4 登记 |

### 3.2 源侧（自然游玩，v99b 基础）

| 观测 | 内容 | 复用/新增 |
| --- | --- | --- |
| 逐 apply 完整姿态 | 等价完成边界上每次 apply 的全 116 轨快照（v99b 记录 5,268 B） | 复用 |
| 逐条 clip 身份 | 每条记录的活动 clip `data FNV`/时长/binding | 新增列（v99b 无逐条 clip 身份），格式版本号变更 |
| 寿命窗口 | clip 激活/失活边界的 FNV 变化登记（源侧 OAR 自切资源的可见形态） | 新增 |
| 漂移断言 | 逐条 FNV ∈ 源侧登记集合；出集 → drift 行，受影响的后续记账（不进姿态样本——Track 1 本无姿态配对，drift 行是 Track 2 配对资格的排除依据） | 新增 |

### 3.3 对账账本（两侧共用）

按 CAL v1 §五.6：每轮输出对账账本，键 = 快照/骨/分量/clip/贡献实例，列 = expected/visited/recorded/missing/dropped/truncated；工件 SHA-256；全部上限与丢失可见；非有限值、重复/缺失主键、无效映射单列，不进任何误差分布，不计为成功或零误差。

## 四、记录格式与预算（按 CAL v1 §五.7 预先固定）

| 工件 | 格式 | 上限/进程 | 超限 |
| --- | --- | ---: | --- |
| 候选姿态工件 | 新格式 v1：v98 布局 + 逐代逐 clip 身份列；header 版本号变更，字节布局在实现预注册冻结 | 预期 1 基线 + 120 equip + 129 unequip ≈ 250 条 × 5,280 B ≈ **1.26 MiB** ≤ 8 MiB | 整轮无效，保留已收计数，不截断续裁 |
| 源姿态工件 | 新格式 v1：v99b 布局 + 逐条 clip 身份列；同上冻结 | **cap 1,400 条 ≈ 7.0 MiB** ≤ 8 MiB；cap 在 unequip 完成前耗尽 → 该轮 INVALID（v101a 判例） | 同上 |
| 对账账本 | JSON，键/列固定 | ≤0.4 MiB | 同上 |
| 层/权重审计工件 | 文本行 `K5 LAYER`，字段顺序实现预注册列全 | 预期 4 点 × ~122 节点 ≈ 490 行，cap 1,024 行 ≤0.5 MiB | 同上 |
| 身份/时间清单 | 现有运行清单模式（DLL/PDB/INI/存档/manifest 哈希） | ≤0.1 MiB；三项合计 ≤ **1 MiB**（CAL v1 身份/时间/对账桶） | 同上 |
| 文本摘要 | `K5 SUMMARY` 行 | ≤200 行 | 同上 |

- 双读规则：每代两读**逐位一致**才计入；不一致先判撕裂/生命周期问题，该代单列并审计，不进正常分布（CAL v1 §七 N 规则）；未解释撕裂 → INVALID。
- 精度：沿用 `pose_capture_policy.h` 六位小数 track 文本与 raw-bits 保留规则；表示界 Q 的适用前提（两侧均六位最近舍入）由实现预注册复证。
- 新 INI 键（名称实现预注册冻结）：`K5FullSample` / `K5LayerAudit` / `K5Reconciliation` 三开关，默认 off；off 时全部输出与 v102 逐字节一致。
- 格式/预算变更只允许发生在任何采集之前；采集后变更 → 新批次另登记（CAL v1 §五.7）。

## 六、K5 运行协议与预注册判据（实现评审后冻结执行细节）

**运行协议（草案）**：两侧各一次窗口、一次会话：

1. 候选侧：v102 式部署（v96a 基线 INI + K5 三键），Save116 加载 → inject → prime（同帧 5 写 + `WeapEquip`）→ equip 120 步 → settle 87/101 → `Unequip` id=144 → unequip 129 步（completed=129 链为既证协议）→ 关窗。
2. 源侧：v101b 式自然游玩（F7 20 s 窗口：装备→稳定→卸下→稳定），记录 cap 1,400。
3. 运行后离线：对账账本生成 + 资源断言核对 + 层审计交叉对账 → 逐判据裁定。

| # | 判据 | 通过条件 | 否则 |
| --- | --- | --- | --- |
| K5-1 完整采样 | expected==visited==recorded；missing=0、dropped=0、truncated=0；全部上限可见且除声明 cap 外无隐式上限 | 该轮 INVALID |
| K5-2 双读一致 | 全部逐代 `two_read_equal=1` | 未解释撕裂 → 该轮 INVALID |
| K5-3 分母完整 | 每条记录 116/116 轨（已登记 skeleton）；reference/default-fill 轨保留；重名以骨架/索引/父路径消歧 | INVALID |
| K5-4 对账闭合 | 账本计数与工件字节数/哈希互洽；全部工件 SHA-256 登记 | INVALID |
| K5-5 层/混合资格 | 审计点活动节点枚举与 clip-ref 清单交叉对账 missing=0；可观测字段逐项登记；不可观测字段列**显式缺项清单**（门 1 未闭合子项如实列明） | 缺项清单之外再发现未声明不可观测 → INVALID |
| K5-6 寿命/generation | generation 逐代连续；clip 激活/失活窗口完整；失效/取消未触发则登记"未触发" | 未声明的失效/取消 → INVALID |
| K5-7 资源断言 | 全部活动 clip `data FNV` ∈ 登记集合；出集 → drift 行 + C 规则记账排除 | 未声明的出集 FNV → INVALID |
| K5-8 运行完整 | 零 `[E]`、无崩溃、DLL/PDB/INI/存档身份匹配、预算未超 | 任一不满足 → 该轮 INVALID |

**裁定语义**：K5-1…K5-8 全过 → **K6 关闭**（K5 仪器资格成立，限定 Track 1 场景）；仍不产生 `tau_*`、不关闭姿态等价/G5、不等于 CAL2 READY。K5-5 的缺项清单决定门 1"层/权重/混合"子项是闭合还是带缺项转 Track 2/CAL2——两种结局都如实登记，不写成已闭合。

## 十、实现预注册（2026-11-14，评审通过后冻结；实现前零采集）

本节冻结实现细节：代码触点、键名、字节布局、行格式与预算精确值。所有变更先于任何采集；采集开始后本节不改（变更 → 新批次）。

### 10.1 新增 INI 键（`[Experiment]`，全部默认 off；off 时输出与 v102 逐字节一致）

| 键 | 类型 | 语义 |
| --- | --- | --- |
| `K5FullSample` | bool | 快照写入器切换为 **K5 格式 v1**（magic `CPK5`）。与 `ObservationSnapshot` 共享全部触发点/两读规则/轨道提取；同 on 时 K3 写入器被抑制并输出 `K5 MODE k3-suppressed` 声明行。候选侧逐代 `e_post_sample`、源侧逐 apply（`SamplingLiveness=on` 且 `record_k3s_return` 命中 pinned 时） |
| `K5LayerAudit` | bool | 候选侧 4 个审计点（§10.4）输出 `K5 LAYER`（逐节点）+ `K5 AUDIT`（摘要）行 |
| `K5Reconciliation` | bool | 进程内对账计数器；窗口/实验关闭时输出 `K5 RECON` 行 + JSON 账本工件（≤0.4 MiB）。`K5FullSample` on 时自动生效（写入器 close 行即含对账）；此键独立用于源侧 F7 窗口 |

### 10.2 代码触点（7 处，不触碰产品路径）

| # | 文件 | 改动 |
| --- | --- | --- |
| 1 | [settings.h](../../../src/animation/settings.h) / [settings.cpp](../../../src/animation/settings.cpp) | 3 键 getter + 3 条 `EXPERIMENT setting` 日志行（模式与 EquipmentStateDump 完全一致） |
| 2 | `k5_snapshot_policy.h`（**新文件**，src/animation/behavior_graph/） | K5ClipRecord/K5Header/K5 record 布局 + `K5SnapshotWriter`/`K5SourceWriter` + 身份缓存 + 对账账本结构 |
| 3 | [independent_graph.cpp](../../../src/animation/behavior_graph/independent_graph.cpp) | `record_k3_snapshot` 分支（K5 on → K5 writer，同一两读/轨道提取）；审计点 ×4；关闭行 `K5 SNAPSHOT close` + `K5 RECON` |
| 4 | [probe_liveness.cpp](../../../src/animation/behavior_graph/probe_liveness.cpp) | `record_k3s_return` 分支（K5 on → K5 source record，in-detour 身份缓存）；drain/close 行 `K5 SOURCE close` |
| 5 | [control_sample.h](https://github.com/AmazingBuff/PlayerPanel/blob/b4c8c39b0ebffe2bfdd9e8f04721b14b636ed34b/src/animation/behavior_graph/control_sample.h) / .cpp | **零改动**（复用 `read_animation_resource_identity`；不新增字段不改签名） |
| 6 | [config/CharacterPanel.ini](../../../config/CharacterPanel.ini) | 3 键默认 off + 注释（风格同 EquipmentStateDump 条目） |
| 7 | 文档（实现提交内） | 本节已在文档冻结，无需另改 |

### 10.3 字节布局（pack(1)，全部 static_assert 到位）

**K5ClipRecord = 124 B**（K3ClipRecord 76 B + 身份列）：

```
node_ptr u64 | binding_ptr u64 | binding_index u32 | local_time_bits u32
mode u8 | pad[3] | name[64] | duration_bits u32
data_fnv u64 | blockoff_fnv u64 | map_fnv u64 | map_count u32
```

进程内 stable-id 三组件（node/binding 指针 + binding-index）入记录，离线可重组；`data_fnv` 是 K1-C4 的资源身份；`duration_bits` 是缓存校验字段。

**候选记录 K5Record = 5,664 B** = meta 32（segment/completed/commanded/track_count/two_read_equal/clip_count/elapsed_raw，同 K3 meta）+ 8×124 clips + 116×40 tracks。`K5Header` 布局同 `K3Header`（116 B，magic=CPK5，version=1，track_capacity=116），**record_capacity = 384**。

**源记录 K5SourceRecord = 5,652 B** = meta 20（tsc/seq/track_count/clip_count/path/two_read_equal/flags/pad，同 K3S meta）+ 8×124 clips + 116×40 tracks。`K5SourceHeader` 同 `K3SourceHeader`（124 B，record_size 字段），record_capacity = **1,400**。

**预算精确值（修正 K6 计划 §四 的近似）**：候选 cap 384×5,664 = 2,174,976 B ≈ **2.07 MiB**（预期 250 条 ≈ 1.35 MiB）；源 cap 1,400×5,652 = 7,912,800 B ≈ **7.55 MiB**（计划稿按 5,268 B 估 ≈7.0，精确布局后 7.55，仍在 8 MiB 内——cap 条数不变）。flag 位沿用 `K3S_Flag_Clip_Overflow=1<<0`、`K3S_Flag_No_Pose=1<<1`，新增 `K5_Flag_Identity_Failed=1<<2`（binding/动画不可读，FNV 列=0）。

### 10.4 身份缓存与审计点

**身份缓存**（`k5_snapshot_policy.h` 内，两实例互不共享）：固定 64 项 ring，键 = binding 指针；未命中 → 调 `read_animation_resource_identity` 填入；命中时校验 `duration_bits/data_bytes/map_count` 三字段，不等则重算（覆盖同址 ABA 的常见形态；逐 apply 重哈希不可负担）。distinct bindings > 64 只降性能不错记（逐出后重 sight 重算）。源侧实例在 detour 内使用（`read_animation_resource_identity` 无分配、全部 deref 有 `readable()` 守卫，逐字段核对后可 detour 调用）；候选侧实例在 drive 线程。

**审计点（候选侧 4 处，`K5LayerAudit` on 时）**：

| # | phase | 位置 |
| --- | --- | --- |
| 1 | post-activate | census `post-activate` 同点（independent_graph.cpp ~L1575） |
| 2 | equip-mid | equip 段 `observation.completed()==60`（checkpoint 值） |
| 3 | equip-settle | settle 达成后、`Unequip` 派发前 |
| 4 | unequip-complete | unequip 段 outcome 转 completed 的同一 post-sample |

每点：activeNodes 全走（cap 512，census 风格）逐节点一行；vtable 精确匹配分类：`clip`（VTABLE_hkbClipGenerator）/`state-machine`/`manual-selector`/`modifier-gen`/`pose-match`/`behavior-graph`/`generator-unclassified`（精确 VTABLE_hkbGenerator）/`node-other`（VTABLE_hkbNode）/`unknown`（记 vtable 地址）。clip 节点行附 §10.3 全部身份列。**`hkbBlendingBehavior` 无 CommonLibSSE 布局与 VTABLE 常量 → 只能落 `unknown`，逐骨/通道权重与 blend/mask/additive 语义登记为显式缺项清单（K5-5 的预期缺项，实现不猜偏移）**。摘要行 `K5 AUDIT … walked=… clips=… cross-clips=… missing=… unclassified=… overflow=…`；cross-clips = `collect_active_clips()`（cap 256）同点读数，missing = 审计 walk 中 256-cap 看不到的 clip 数。

### 10.5 K5-7 资源断言的执行者修订

运行时**只记 drift 事实，不做集合裁定**：记录与审计行携带全部 `data FNV`，对账计数器只统计 `identity-failed`（读不出身份）。"`data FNV` ∈ 登记集合"的比对与 drift→INVALID 判定在**离线**执行：`tools/k5_reconcile.py`（实现提交内入仓，版本+SHA-256 随运行记录登记）内置 v101 候选 7 FNV / v101b 源 8 FNV 登记表（按相位分列）+ 已声明源侧栈名集 {MT_Idle, 1HM_Equip, MLh_Idle, 1HM_Idle, 1HM_Unequip, SCAR_1hmReadyDummy}；候选侧出集 → INVALID，源侧出集但 clip 名 ∈ 已声明栈 → 登记为声明缺口（K1-C1 已登记"源侧栈随世界状态变化"），出集且名不在栈名集 → INVALID。修订理由：源侧 Smooth 栈（v96a 时点）的逐 clip FNV 未在 census 登记，运行时内嵌不完整集合会把已声明现象误判为未声明漂移；裁定放离线符合"代码不携带裁定"纪律。**判据文本 K5-7 不变，只明确执行者。**

### 10.6 对账账本

`K5 RECON side=… expected=… visited=… recorded=… missing=… dropped=… truncated=… two-read-bad=… clip-overflow=… identity-failed=… drift=… invalidations=… reasons='…'`；JSON 工件 = 同字段 + 逐 invalidation 原因计数 + cap 表 + 工件 SHA-256，≤0.4 MiB。`reasons` 来自 `observation.invalidate` 调用点的既有 reason 字符串（不改写）。

### 10.7 判据与不变量

- 判据仍为 K5-1…K5-8（§六），本节不改任何通过条件。
- **off 路径字节不变断言**：三键全 off 时，本次改动产生的全部输出行不存在；既有输出（含 `K3 SNAPSHOT`、`K1 CENSUS`、`ANIMATION WORLD`、`INDEPENDENT GRAPH` 各行）逐字节与 v102 同键位行为一致。构建后以 v96a 基线 INI（全 off）+ K5 三键 on 各起一次短窗验证（不采正式数据）。
- K3/K5 互斥：`K5FullSample` on 且 `ObservationSnapshot` on → K3 抑制行；只 K3 on → 行为与 v98 完全一致（K3 代码路径零改动）。

## 十三、K6 关闭裁定

**K5-1…K5-8 两侧全部 PASS → K6 关闭（限定范围）**：

1. **K5 仪器资格成立**：完整计数/层/权重（可观测面）/混合/寿命对账在候选与源两侧各一次会话取得零丢失、零截断、零未声明漂移的完整证据；写骨分母 116/116、双读逐位一致全部成立。
2. **K6 关闭即 CAL v1 §三 K1–K6 全部有证据**：K1-C1/C2/C3/C4 登记（C4 NOT MATCHED）、K2-C1/C2/C3/C4 登记/READY、K3 两侧、K4 本会话边界 + 本轮 b3/b4 复现、K5 收官、K6 本文档。**CAL1 资格门形式上齐备，但 K2-C4 控制 B 仍为 bounded READY（1 个合格进程，3 进程要求归 CAL2）、K1-C4 NOT MATCHED 与 K5-5 缺项清单是姿态对照/校准的实质限制**——姿态等价与门 3 原生校准仍不可启动，下一步按 §二两轨制推进：**Track 2 预注册（关闭 OAR 替换的对照批次，待用户批准 MO2 档）** 与 **CAL2 协议预注册**。
3. **带缺项转移清单**：① 逐骨/通道权重与 blend/mask/additive 语义（`hkbBlendingBehavior` 等无 CommonLibSSE 布局，K5-5 缺项清单）→ Track 2/CAL2 的门 1 未闭合子项；② 源侧 MT_Idle 资源两新 FNV（`08E65508…`/`C95CED03…`）已并入声明清单，Track 2 的资源断言集合须包含或关闭该栈；③ 控制 B 三进程缺口 → CAL2。
4. **不产生** `tau_p/tau_r/tau_s/epsilon_t`；**不关闭** 姿态等价、G5、G6；装载 teardown NO-GO 不变。
