# 门 4 配对、误差与冻结

历史判据摘录，保留原节号。[完整预注册与逐轮记录](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/diagnostics/g5-gate4-20261115/README.md) · [实际裁定](../../independent-behavior-graph.md)

## 三、配对设计（核心）

### 3.1 设计决策：相位括号配对，不做同刻逐代配对

[K3 收官](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/independent-behavior-graph.md#g5-cal-k3-closure)已证：`IndependentGraph=inject` 模式下候选驱动期间源图暂停（`source-drift=none`、源姿态前后全等），**不存在同一时刻的源 generation 可供配对**；若做同刻逐代配对须另立"源图并发运行 + 候选驱动/回放"的实验设计契约。

| 备选 | 裁定 | 理由 |
| --- | --- | --- |
| 同刻逐代配对（并发源运行） | **未选，维持另立契约状态** | 需要新 hook/仪器与新的生命周期审计；与"每进程一张保留候选"边界的关系未审；现有仪器不支持 |
| **相位括号配对（本协议）** | **选定** | 配对所需元数据（逐 clip `data FNV`/stable-id/**local_time_bits**/激活窗口）两侧已在 K5 工件落盘（[K6 §10.3](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/diagnostics/g5-k6-plan-20261114/README.md#L165)）；零新代码；规则可完全离线复核 |
| 墙钟/TSC 对齐 | **禁止**（继承 [E3 v2 P5](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/independent-behavior-graph.md#c-g5-e3-v2) 原义） | `tsc`/`elapsed_raw` 只作运行内排序，跨运行不可比 |

配对语义（预先声明）：**配对单位 = "同一已配对动画资源（`data FNV` 两侧相等）在两侧的同一播放相位（clip `localTime`）上各自的完成边界输出"**。与游戏时刻无关；两侧行使同一冻结链、同一受控初态（[K2-C1/C2 登记](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/diagnostics/g5-k2c1c2-20261114/README.md)），相位对应即本设计下可得的输入/时间元数据对应。每对的时间偏移 `Δt_clock` 逐对记账，其姿态误差归因不由本协议消化（§五槽位）。

### 3.2 配对资格（记录级）

逐记录（两侧同规则）：

1. 记录所携**全部可读** `(裸名族, data FNV)` ∈ 该次运行重导出的 PAIRED 族账本；任一可读身份出集 → 该记录按 K5-7 现行规则处置（候选出集 = INVALID；源出集且裸名 ∈ 已声明栈名集 = 声明缺口登记），不由配对规则吸收。
2. 记录含任一 **IDUN 目击**（`K5_Flag_Identity_Failed`，FNV 列 = 0）→ **整条排除出配对**，单独记账（继承 [Track 2 §17/§19](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/diagnostics/g5-track2-20261114/README.md#L301) 的 C 规则）。
3. 记录 `two_read_equal != 1` 或 `track_count != 116` → 不进配对（该轮已在 K5-2/K5-3 判 INVALID，此处冗余守卫）。

### 3.3 钟族选择（记录级，两侧同一优先级表）

每条合格记录按以下优先级取**配对钟**（取首个活动族）：

| 优先级 | 钟族 | 覆盖的相位语义 |
| ---: | --- | --- |
| 1 | `1HM_Equip` | 装备过渡（含与 idle 栈的重叠混合带） |
| 2 | `1HM_Unequip` | 卸下过渡 |
| 3 | `1HM_Idle` | 纯 idle 段（首选钟） |
| 4 | `MT_Idle` | idle 回退 |
| 5 | `MLh_Idle` | idle 回退 |
| 6 | `SCAR_1hmReadyDummy` | idle 末位回退（dummy localTime 语义在 dry-run 中核实，见 §八） |
| — | 全部缺失 | 记账 `no-clock`，不配对 |

设计依据：过渡相位由过渡 clip 的 `localTime` 直接对齐（两侧同一资源、同一 clip-start 语义）；纯 idle 段没有共同相位锚，用 idle 族 `localTime`（同一资源的播放相位）对齐——游戏时刻无关，[K3 收官](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/independent-behavior-graph.md#g5-cal-k3-closure)的"无同刻源 generation"不构成障碍。

### 3.4 域内配对（nearest-clock）

- **配对域** = 同侧同钟族的合格记录集合；候选侧域与源侧域一一对应（按钟族）。
- **实例窗**：同侧同名族多实例按 stable-id（node/binding 指针 + binding-index，同侧内可比；指针跨进程不可比，只做同侧分窗）分窗；窗内按记录序数（候选 `completed`、源 `seq`）排序；`local_time_bits` 出现非增点 = 循环回绕边界，切环后环内钟值单调。
- **括号规则**：候选记录钟值 `x` 在同域源钟序列中取 `|c − x|` 最小者配对；平手（等距）取源 `seq` 较早者。**最近钟值是预先声明的元数据规则，与 pose 误差无关**（对齐 [G5 v2 §三](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/independent-behavior-graph.md#g5-draft)"配对只按预先声明、独立于 pose 误差的规则进行"）。
- **方向**：候选 → 源单向（候选是被测对象，每条候选合格记录恰得一个源伙伴）；源记录可承载多个候选伙伴。
- 逐对输出：钟族、`x`、`c_k`、`Δt_clock = |x − c_k|`、双侧活动族集合差（多/少族逐对登记，作为被测差异保留，**不因此排除配对**——候选缺层/多层是应检出的差异，不是删帧理由，[G5 v2 §三](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/independent-behavior-graph.md#g5-draft)）。

### 3.5 边界与记账（全部预先固定）

| 类别 | 处置 |
| --- | --- |
| `no-clock`（全部钟族缺失） | 记账，不配对 |
| `no-partner`（同域源钟序列为空） | 记账 `missing`，**不取邻域、不用最近邻跨域补**、不用另一轮替代（[E3 v2 §三](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/independent-behavior-graph.md#c-g5-e3-v2) 原义） |
| `edge-pair`（`x` 越过全部源钟，取最近端点） | 配对成立 + 逐对 flag 记账 |
| `wrap`（回绕切环） | 环结构逐域登记（环数、每环记录数） |
| `IDUN` | 整条排除（§3.2），记账 |
| 声明缺口（源侧裸名 ∈ 已声明栈名集） | 按 K5-7 现行规则登记；若该记录其余资格完好则仍可配对，缺口事实随对保留 |
| 对账恒等式 | `合格记录 = paired + no-clock + no-partner + IDUN-excluded + 出集处置`，逐侧逐域成立；任何未归属记录 = 账本不完整 |

### 3.6 语义声明与禁止项

1. **`localTime` 是比较语义，不是墙钟对齐**：钟值取自同一已配对资源（`data FNV` 相等）的记录字段，属"输入/时间元数据规则"（[G5 v2 §三](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/independent-behavior-graph.md#g5-draft)）；跨运行 `tsc`/`elapsed_raw` 对齐仍禁止（[E3 v2 P5](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/independent-behavior-graph.md#c-g5-e3-v2) 原义不变）。
2. **`Δt_clock` 不被消化为姿态噪声**：候选侧 dt 网格（1/60 固定驱动）与源侧自然帧率不同，`Δt_clock` 的分布如实报告；其对姿态误差的归因/传播规则是 §五 的 PENDING-CAL 槽位，本协议不得以任何固定偏移或上限吸收它（对齐 [CAL v1 §七](../../independent-behavior-graph.md#c-g5-cal-v1)"时间不自动变成姿态噪声"）。
3. **混合带语义**：过渡钟族记录（E1/U1）天然含 idle 栈重叠；纯 idle 记录可能一侧为纯 clip、另一侧带混合——族集合差逐对登记，差异归被测差异。
4. **禁止**：按 pose 误差挑邻帧/换伙伴；事后收缩钟族或域；删帧/换资源/偏移时间；把配对失败记为零误差。

## 四、比较度量与统计（引用，不重定义）

| 项 | 定义 | 来源 |
| --- | --- | --- |
| 位置 `E_p` | 相同骨父级 parent-local 三分量欧氏距离，double 累加；root 原始轨道与 extracted motion 贡献不剥离 | [CAL v1 §六](../../independent-behavior-graph.md#c-g5-cal-v1) |
| 旋转 `E_r` | 归一化后 `1 − |dot(q_a,q_b)|`（clamp 只处理舍入）；诊断角 `theta = 2·acos(c)` | 同上 |
| 缩放 `E_s` | 原生 XYZ 三分量最大绝对差 | 同上 |
| 时间 `E_t` | `Δt_clock` 分布按域/子段报告（单位秒，钟值 = clip localTime） | 本协议 §3.4（归因规则待 CAL） |
| 统计 | 按 域/骨/通道 分组；count/min/median/P95/P99/max；升序 nearest-rank；全样本保留、不删离群、不取最好一轮 | [CAL v1 §七](../../independent-behavior-graph.md#c-g5-cal-v1) |
| 表示界 Q / 重复性界 N | 由 CAL 控制产出推导；本协议不自行估界 | 同上 |
| 无效值 | 非有限值/零范数单列归属（候选缺陷与采集无效分开），不进误差分布、不计零误差 | [CAL v1 §六](../../independent-behavior-graph.md#c-g5-cal-v1) |

**分母**：每对 116/116 轨（[K5-3 已证](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/diagnostics/g5-k6-plan-20261114/README.md#L93) skeleton 分母）；reference/default-fill 轨保留；候选缺骨/通道不缩分母（[G5 v2 §三](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/independent-behavior-graph.md#g5-draft)）。逐对逐骨明细全量保留（§十一预算）。

## 九、判据（预注册，不得事后放宽）

正式数据上的裁定在门 4 完整冻结后执行；G4P-1..6、8、9 可在每轮资格核验时先判，G4P-7 与最终姿态裁定须 `tau_*`/`epsilon_t` 填充后判。

| # | 判据 | 通过条件 | 否则 |
| --- | --- | --- | --- |
| G4P-1 运行资格 | 两侧各自 K5-1..8 PASS（Track 2 集合）；配对资格账本重导出（六族 PAIRED、IDUN/声明缺口记账） | 全过 | 该轮 INVALID |
| G4P-2 账本闭合 | §3.5 对账恒等式逐侧逐域成立；未归属记录 = 0 | 全过 | 账本不完整，停 |
| G4P-3 括号覆盖 | 每条候选合格记录恰得一伙伴（含 edge-pair flag）；`no-partner` = 0 或逐条解释登记 | 全过 | 停 |
| G4P-4 配对确定性 | 同一输入工件重复执行两次，manifest 逐位一致（规则纯函数性） | 一致 | 工具缺陷，停 |
| G4P-5 元数据有效 | 全部钟值有限、实例窗/环结构无歧义、声明缺口处置符合 K5-7 现行规则 | 全过 | 停 |
| G4P-6 记账完整 | IDUN/no-clock/edge-pair/wrap/族集合差全部入账；dry-run 锚点与正式运行重导出账本一致（计数规则相同） | 全过 | 停 |
| G4P-7 时间与姿态裁定 | 逐对 P99（99 轨）`E_p/E_r/E_s` 按冻结容差判；A17 单列描述、不判；时钟轴按冻结判据；`Δt_clock` 按冻结规则 | 全部槽位已填充且判据通过 | 槽位未填充 = 不得裁；判负 = 被测差异如实报告 |
| G4P-8 无效值守卫 | 非有限值/零范数单列归属；候选缺陷与采集无效分开，均不进误差分布、不计零误差 | 全过 | 停 |
| G4P-9 工件完整 | manifest/明细/摘要可读、SHA-256 匹配、预算未超、工具版本登记 | 全过 | 整轮证据不足 |

**裁定语义**：G4P 全过 = 本协议下的**配对/比较证据成立（限定 Track 2 环境、本协议钟族/括号规则范围）**；仍须与层/权重/混合轴（§六）及 [G5 v2 §六](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/independent-behavior-graph.md#g5-draft)全量条件合并才能形成 G5 级裁定；任何单轴结果不升格为 G5 通过。

## 十、停止规则

任一即停止并保留原因与已收计数，不拼接窗口、不续裁、不降级成"部分通过"：任何 `[E]`、崩溃、需要写源图或未知 ABI；存档/模组/DLL/INI 身份与登记不符；reset/close/PreLoadGame/NewGame、来源或 generation 替换；K5-1..8 任一失败；G4P-2/3/4/5/8/9 任一失败；dry-run 暴露未预先登记的规则歧义。修订须另立预注册版本（本协议升版）；已看数据（含 dry-run 元数据）不按新规则回填。

## 十四、实现预注册（2026-11-15，批准后冻结；实现前零采集）

本节冻结离线工具 `tools/gate4_pair.py` 及其测试的实现范围。所有变更先于任何采集；采集开始后本节不改（变更 → 本协议升版）。**纯 stdlib、零第三方依赖、零网络、只读输入工件。**

### 14.1 CLI（冻结）

```
python -I tools/gate4_pair.py --candidate <cpk5.bin> --source <cpk5s.bin> --out-dir <dir>
        [--candidate-json <ledger.json>] [--source-json <ledger.json>] [--tolerances <json>]
```

- **默认 = metadata-only（dry-run 语义）**：track 区域字节不进入任何数据结构；manifest 写 `pose_decoded=false`；不产误差明细。
- **`--tolerances` 是 pose 解码的唯一开关**：JSON = `{"tau_p":>0, "tau_r":>0, "tau_s":>0, "epsilon_t":>0, "dt_exclude":bool}`（全有限）。提供时解码 pose 并计算 `E_p/E_r/E_s` 与超容差机械计数；`dt_exclude=true` 时 `dt_clock > epsilon_t` 的对排除出误差分布并记账（§五槽位结构）。**本会话不执行该模式**；仅 `--self-test`（见 14.5）用合成 fixture 覆盖其算术。工具不输出 G5 级裁定语——只产出机械计数与分布，裁定语由运行记录按 G4P-7 引用工具输出书写。
- `--candidate-json`/`--source-json`（可选）：断言 bin `record_count` == JSON 账本 `recorded` 计数，不一致 → 错误退出（G4P-9 交叉核对）。
- 退出码：0 = 成功；2 = 数据判 INVALID（K5-7 出集等）；3 = 解析/守卫失败。

### 14.2 解析（冻结；与 [k5_reconcile.py](../../../tools/k5_reconcile.py) 已验证布局逐字一致）

| 项 | 布局 |
| --- | --- |
| 候选 header | `<4sHHIII>` magic/version/header_size/record_capacity/track_capacity/record_count；identity 文本 @20..header_size |
| 候选记录 5,664 B | meta `<IIIIIIQ>`（segment/completed/commanded/track_count/two_read_equal/clip_count/elapsed_raw，32 B）+ 8×K5_CLIP + 116×40 track |
| 源 header | `<4sHHIIIIII>`；record_size 字段须 == 解析记录尺寸 |
| 源记录 5,652 B | meta `<QIHHBBBB>`（tsc/seq/track_count/clip_count/path/two_read_equal/flags/pad，20 B）+ 8×K5_CLIP + 116×40 track |
| K5_CLIP 124 B | `<QQII4s64sIQQQI>` node/binding/binding_index/**local_time_bits**/mode+pad/name[64]/duration_bits/**data_fnv**/blockoff_fnv/map_fnv/map_count |
| 名字归一化 | `bare_clip_name`（剥路径/扩展名、小写折叠）与 k5_reconcile 逐字一致——比较侧归一化，资源身份仍是 data FNV |

解析守卫（任一失败 → 退出码 3）：magic == `CPK5`；文件尺寸 == header_size + count×record_size（源侧另验 record_size 字段）；每记录 `track_count == 116` 且 `two_read_equal == 1`；钟值 float32 解码非有限 → 退出码 3（G4P-5 守卫）。

### 14.3 资格重导出（冻结）

- Track 2 六族断言集合逐字复制 [k5_reconcile.py `TRACK2_REGISTERED`](../../../tools/k5_reconcile.py)（引用其登记来源 §十五/§十六）；Track 2 模式无声明缺口桶（与 `--track2` 语义一致）。
- 记录级：任一 clip `data_fnv == 0` → 该记录 **IDUN 排除**（§3.2）；可读 `(bare_name, data_fnv)` ∉ 集合 → **候选侧或源侧均判 INVALID**（退出码 2，summary 登记 K5-7 FAIL 行；不产生配对输出）。

### 14.4 配对实现（冻结 = §3.3/§3.4/§3.5）

1. 钟族优先级：`1hm_equip > 1hm_unequip > 1hm_idle > mt_idle > mlh_idle > scar_1hmreadydummy`；记录活动族（可读身份）中按序取首个 ∈ 表者；无 → `no-clock`。
2. 实例窗：域内（同钟族）按侧内序（候选 = 文件记录索引；源 = seq，文件序即 seq 序）分组——相邻目击**文件相邻**（索引差 == 1，即中间无本族缺席记录）且 stable-id（node, binding, binding_index）相同 → 同窗；否则分窗。窗内 `local_time_bits` 出现下降 → wrap 切环（环内钟值单调不减）。
3. nearest-clock：候选钟值 `x` 对域内**全部**源记录钟值（跨窗/跨环）取 `|c−x|` 最小；等距平手取 `seq` 较早；最近者为其端点且 `x` 在源钟序列 `[min,max]` 之外 → `edge-pair` flag（配对仍成立）。域无源记录 → 该候选记录 `no-partner`（逐条记账，不跨域补）。
4. 逐对输出：`domain/cand{record,segment,completed}/src{seq}/clock_x/clock_c/dt_clock/cand_families/src_families/family_set_diff{cand_only,src_only}/flags`。
5. 对账恒等式（逐侧逐域）：`合格记录 = paired + idun_excluded + no_clock + no_partner + edge_pairs(重叠类)`；侧级恒等式 `total = eligible + idun_excluded`，`eligible = paired + no_clock + no_partner`。

### 14.5 输出 schema 与测试清单（冻结）

- **manifest JSON**：`schema/protocol/pose_decoded/inputs{path,bytes,sha256,records,identity}/clock_priority/domains{family: {candidate_records, source_records, pairs, edge_pairs, no_partner, wrap_cycles{cand,src}}}/ledger{side: total/eligible/paired/idun_excluded/no_clock/no_partner/out_of_set}/pairs[]`。domains 按优先级序、pairs 按候选记录索引序、固定键序写出；≤ 1 MiB（超限 → 退出码 3，不截断）。
- **summary 文本** ≤200 行：`G4P SUMMARY` 行集（侧级/域级对账、锚点核对、IDUN 落点、wrap 统计、K5-7 结论）。
- **正式模式 detail**（仅 `--tolerances` 时）：逐对 16 B 头（pair_index u32 / cand_record u32 / src_seq u32 / reserved u32）+ 116×4×f32（E_p、E_r、theta、E_s）= 1,872 B/对；pose track 分量序 T(3)Q(4)S(3) float32 LE；`E_p` double 累加欧氏、`E_r = 1−|dot|`（归一化 + clamp）+ `theta = 2·acos(c)`、`E_s` 三分量 max-abs；非有限/零范数 → 单列 invalid 计数，不进分布。
- **测试 `tools/gate4_pair_test.py`**（纯 stdlib、`python -I` 可跑、显式 sys.path 引导，期望值全部解析计算、不调用被测函数生成答案）：T1 `E_p` 已知值 (0,3,4)→5；T2 `E_r` q/−q 等价→0、60° 轴转→1−cos30°；T3 `E_s` 单 Z 差 0.125→0.125；T4 同记录双族取高优先钟；T5 nearest 等距平手取 seq 早；T6 越界 edge-pair flag；T7 wrap 切环；T8 IDUN 排除 + 恒等式闭合；T9 域空 no-partner；T10 合成 CPK5/CPK5S 解析往返；T11 两次运行 manifest 字节一致；T12 无 `--tolerances` 拒绝 pose 解码（`pose_decoded=false` 且无 detail）。

### 14.6 实施顺序

§十四（本节）先于代码提交冻结 → 实现 + T1–T12 全过 → Track 2 Run 1/2 工件 dry-run（§十五登记，含工具 SHA-256）。**零游戏代码、零构建、零上机贯穿本节。**

## 十九、门 4 完整冻结记录（2026-11-16）

本协议按 §五条件 1–4 与 §六“显式带缺项冻结”完成：

- 条件 1：姿态/时间/覆盖/时钟轴槽位全部填充，参数 [tolerances.json](../g5-gate4-freeze-20261116/tolerances.json)（SHA-256 `B810698E…710EE`）。
- 条件 2：CAL v1 §九 [联合验收](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/diagnostics/g5-cal-joint-acceptance-20261116/README.md) 以 `CALIBRATED (limited: control-B P99 pose + time + clock axes)` 通过。
- 条件 3：G4P-1..6、8、9 结构判据在 metadata dry-run 通过；coverage dry-run 两次逐字节一致（`69EC8AA7…C0E0A` / `CDF6F7A2…A8C13`）。
- 条件 4：K5-5、K2-C1、A17 显式缺项冻结，G5 阻塞如实登记。

**门 5 采集已授权（P99 姿态/时间/时钟轴 + A17 描述性账本），但本记录不表示门 5 已运行；G5 未通过，G6 后置。** 详见 [冻结记录](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/diagnostics/g5-gate4-freeze-20261116/README.md)。
