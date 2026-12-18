# CAL2 真值与三进程验收

历史判据摘录，保留原节号。[完整预注册与逐轮记录](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/diagnostics/g5-cal2-20261115/README.md) · [实际裁定](../../independent-behavior-graph.md)

## 三、记录格式与预算（按 CAL v1 §五.7 预先固定）

| 工件 | 格式 | 上限/进程 | 超限 |
| --- | --- | --- | --- |
| 网格变换工件 | 二进制：header（magic/version/identity/计数）+ 121 代 × 99 轨 × 10 × float32 原始位值（数据 479,160 B） | ≤ 8 MiB | 整轮无效，保留已收计数 |
| 身份/计时/对账 | JSON 账本（每代：序数/预定时间/两读 equal/载体 FNV 重验/TSC 区间）+ 日志行 | 三项合计 ≤ 1 MiB | 同上 |
| 文本摘要 | `CONTROL GRID` 行集 | ≤ 200 行 | 同上 |

- 每代 2 读**逐位一致**才计入正常样本（CAL v1 §五.2/§七 N 规则）；不一致 → 该代单列审计，不进 N、不计零差。
- 计时（§五.4）：每次采样记 TSC 于（调用前 / 首次采样返回后 / 次次采样返回后 / 比较完成）四点 → 输入锚点→完成输出、输出→读取区间；TSC 频率/单位与单调基准随进程登记，**不跨运行相减**（§五.3）。
- 分母（§五.5）：99 transform 轨 + 0 float 轨 = 载体 binding 全部应有轨道；`transformTrackToBoneIndices` = 0..98（identity map）随进程登记；无 reference/default-fill 剥除。

## 四、运行协议

1. **实现（v104）**：新键 `[Experiment] ControlSampleGrid=true`（默认 off；off 时输出与 v103 逐字节一致）。预期触点：`control_sample.h/.cpp`（网格模式：每代采样 + 载体重验 + 计时）、`settings.h/.cpp`（键 getter + setting 行）、`independent_graph.cpp`（每代 hook，completed=k 分支）、`control_sample_policy.h`（网格时间表/常量）、`tests/control_sample_policy_test.cpp`（网格用例）。**代码触点、键名、字节布局在本文档批准后另行实现预注册冻结。**
2. **真值网格转储**（本地，先于任何控制输出查看）：HkxTruth 121 时间转储 → SHA-256 登记 → 重叠锚点自检。
3. **部署**：v104 三件套（DLL/PDB/INI）+ Track 2 运行档派生（`IndependentGraph=inject` + `ControlSampleGrid=true`，K5 三键全 off；`EquipmentStateDump` 等既有键照 v96a 基线）。部署备份先行。
4. **3 个独立进程（用户执行游戏会话）**：每进程 = Save116 → panel 窗口一次 → inject 链 equip 120 步（网格采样随代）→ 链照常跑完（unequip 段无控制采样）→ 关窗。三尝试全保留；任一失败按 §六停止，不静默替换第四窗。
5. **离线**：真值对账（解析界逐分量）+ 三进程跨进程差异（同预定时间逐分量差，全样本保留）+ 对账闭合 → 判据裁定（§五）→ 登记。

## 五、判据（预注册，不得事后放宽）

| # | 判据 | 通过条件 | 否则 |
| --- | --- | --- | --- |
| C2-A 资源身份 | `completed=1` 载体唯一且三 FNV/时长/轨道字段与登记逐位一致；每代 `data`/`blockOffsets` FNV 重验相等 | 全过 | 该代 invalid；累计 invalid 代 > 0 → 批次按 §五.1 处置（保留原因），不得静默换窗 |
| C2-B 读取完整性 | 每进程 121 代 × 99 轨 × 10 分量全记录；每代两读逐位一致；全部有限 | 全过 | INVALID |
| C2-C 解析界 | 每分量 \|runtime − truth\| ≤ B2 同款解析界（分量类型表逐字复用：rotation 40-bit 步长 / dynamic 16-bit / static float32 / identity） | 0 violation | INVALID；保留全部原始 bits 离线定位，不得用容差吸收 |
| C2-D 三进程 | 3 个独立进程各自 C2-A..C2-C 通过；跨进程同时间逐分量差全样本登记（**只交付数据，不推导 N**） | 缺一 → NOT_READY，保留已收 | |
| C2-E 运行完整性 | 每进程一次窗口/一次会话、零 `[E]`、无崩溃、DLL/PDB/INI/存档身份匹配、预算未超 | 任一失败 → 该轮 INVALID | |
| C2-F 计时 | 每次采样四点 TSC 齐全、区间分布按进程报告 | 缺失/非单调 → 该代 invalid | |

**裁定语义**：C2-A..F 全过 = **CAL v1 §五.1/§五.2/§五.6/§五.4 对控制 B 的要求闭合**（限定范围：该资源 `female\mt_idle.hkx`、该 121 时间网格、该单层直采路径、`AE-Track2` 档、3 进程）→ **K2-C4 从 bounded READY（1 进程）升为网格 READY（3 进程）**，CAL1 原生校准的控制 B 资格就绪；仍不产生 `tau_p/tau_r/tau_s/epsilon_t`（N/Q 推导与容差属 CAL1 分析，[CAL v1 §七](../../independent-behavior-graph.md#c-g5-cal-v1)），不关闭姿态等价/G5/K5-5 缺项，不做 G5 验收。

## 六、停止规则

任一即停止当前窗口并保留原因与已收计数，不拼接、不续裁、不降级：任何 `[E]`、崩溃、需要写源图或未知 ABI、载体 FNV 失验且无法解释、存档/DLL/INI 身份与登记不符、reset/close/PreLoadGame/NewGame、预算超限。三尝试全保留；失败不得静默替换第四窗；重跑须登记原因与新批次。修订须另立预注册版本；已看数据不回填。

### 9.3 工件字节布局（pack(1)，static_assert 到位）

- **Header（112 B）**：magic 4s `CGRD` | version u16=1 | header_size u16=112 | gen_capacity u16=121 | gen_recorded u16 | track_count u16=99 | reserved u32=0 | identity char[92]（`Plugin_Build_Identity`，NUL 填充）+ pad[2]。
- **Generation record（4,004 B）**：gen_ordinal u16（0=baseline，1..120=网格代 j）| time_bits u32 | completed u16 | two_read_equal u8 | identity_ok u8 | flags u8（bit0=identity_bad、bit1=nonfinite）| pad u8 | `tsc_call_start` u64 | `tsc_after_first` u64 | `tsc_after_second` u64 | `tsc_after_compare` u64 | data 99×40 B（**首读**原始位值，轨主序、每轨 t.xyz/r.xyzw/s.xyz 小端）。
- **总量**：112 + 121 × 4,004 = **484,596 B** ≤ 8 MiB（CAL v1 §五.7）。
- **路径**：`SKSE::log::log_directory()/CharacterPanel-g5cal-grid-<identity>-<UTC>.bin`（K5 路径模式同款）。
- **close 行**：`generations=121 two_read_bad=0 identity_bad=0 nonfinite=0 data_fnv1a64=<全体 data 域 FNV-1a64，序数主序> artifact='...' bytes=484596`；SHA-256 由离线登记，close 行不含。

### 9.4 日志行（~135 行/进程，远低于 200 行摘要预算）

manifest（1，含 `times=121 tracks=99`）+ carrier（1，completed=1，复用 CONTROL B scan 字段）+ 每记录 1 行 `CONTROL GRID ... phase=gen ordinal={} completed={} time_bits={:08X} two_read_equal={} identity_ok={} tsc_first={} tsc_second={} tsc_compare={}`（121+1 baseline 行 = 122）+ close（1）+ 抑制声明（0 或 1）。**原始位值只入工件，不进日志**。

### 9.5 离线测试（`control_sample_policy_test` 追加用例，引擎无关）

G1 网格表：121 项、严格递增、`[0]==0x00000000`、`[1]==0x3C888889`（**与 9 时间表 1/60 逐位相同** = 跨表锚点）、`[60]==0x3F800000`（=1，9 时间表第三点）、`[120]==0x40000000`（=2.0）；G2 预算算术：`112 + 121×4,004 == 484,596 ≤ 8 MiB`；G3 序数映射：baseline+j0 ↔ completed=1、j=k−1 ↔ completed=k、末代 j=120 ↔ t=2.0；G4 off 路径常量：网格常量不影响既有 9 时间常量（两表并存断言）。

### 9.6 真值工具附加输出（本地 gitignored；解码逻辑零改动）

`build/hkx-audit/HkxTruth` 追加 **`BOUNDS` 节**（加性输出，`GetValue`/时间映射补丁逐字不动）：逐轨逐分量输出子轨类型（`STATIC`/`DYNAMIC`/`IDENTITY`）+ 量化位宽（pos/scale 8/16-bit、rotation 位宽）+ **逐块 `TrackBBOX` min/max 原始 bits**（`TrackBBOX` 为块级 authored 元数据，由当时的本地解码器读取）。真值 TRACK 行与 `BITS_FNV1A64` 格式不变。网格真值文件 = `docs/diagnostics/g5-cal2-20261115/mt_idle_female_truth_grid121.txt`（121 × 99 行 TRACK + BITS_FNV1A64 + BOUNDS 节）。

### 9.7 解析界规则（C2-C 的裁定来源，预先固定）

逐分量界（B2 公式逐字复用，分母按 BOUNDS 节实际量化）：rotation（本资源全部 40-bit）= `3.45436e-4`（B2 登记值逐字复用，资源 FNV 未变故量化不变）；dynamic 8/16-bit = `max(divisor·(max−min), 32·eps·(|min|+|max|))`，divisor = `2/255` 或 `2/65535`，(min,max) 取**全体块的保守并集**（块 0 覆盖全部网格时间 t≤2.0，并集仅为保守）；static = `32·eps·|value|`（逐块值取并集最大）；identity = `32·eps`。裁定工具 = `tools/cal2_adjudicate.py`（纯 stdlib，读 CGRD 工件 + 网格真值 + BOUNDS 节 → C2-B/C2-C 逐分量裁定 + 三进程跨进程差 + 对账；SHA-256 随使用登记）。网格时间 {0, 1/60, 1} 与 9 时间真值重叠三点的位值一致性 = 转储自检（§2.4）。

<a id="cal2-run3-final"></a>

### 11.4 run 3 与三进程正式裁定（C2-D PASS）

| 项 | 读数 |
| --- | --- |
| 工件 | [CharacterPanel-g5cal-grid-…-20261115T133459Z.bin](../CharacterPanel-g5cal-grid-CharacterPanel-scenegraph-v104-g5cal2-grid-d61a6e19b9-cl94faaed0c6-20261115T073547Z-20261115T133459Z.bin)，484,596 B，SHA-256 `60B373DB93BA05C7528768A2F31C298085B6153C30CD86B6197BD85B36BF9008` |
| 日志 | [CharacterPanel-g5cal2-run3-20261115-2135.log](../CharacterPanel-g5cal2-run3-20261115-2135.log)，198,367 B，SHA-256 `90675EE7189C7705D96869AE0BAF04D85D2DE5DCBB56C987567198B47FF8ED04` |
| C2-A / B | PASS：一次 manifest/carrier/close；121/121 代；`two_read_equal` 坏代 0；`identity_ok` 坏代 0；`nonfinite=0`；equip 120 + unequip 129 |
| C2-C | PASS：119,790 分量全部有界；49,391 个非零差；**0 violation**；最大比值 **0.125** |
| C2-F | PASS：121 代四点 TSC 齐全且单调；首读 median 35,260、max 60,544 cycles（不与 run 1/2 相减） |
| C2-E | PASS（唯一 `[E]` = §十二 豁免行；其余 0） |
| **三进程跨进程** | **run1-run2、run1-run3、run2-run3 三对均 119,790/119,790 逐位相同；nonzero=0；max_abs=0；max_ulp=0**（全样本差见工件；只交付数据，不推导 N/Q） |
| **C2-D** | **PASS（3/3）** |
| **总体** | **VERDICT READY** → **K2-C4 由 bounded READY 升为 grid READY**；CAL1 控制 B 资格就绪 |

进程独立性：run 1/2/3 主线程分别为 `43528`/`13016`/`3656`，工件 UTC 戳 `125913Z`/`132909Z`/`133459Z`，各自一份 `SCENEGRAPH BUILD` 与一次窗口；不是同一日志的追加段。

三进程正式裁定工件：[cal2-adjudication.json](batch-3of3-adjudication/cal2-adjudication.json)（201,980 B，SHA-256 `B670782A38D975303AFE4F8B3A166DEC7D510E55B9851C7008B6EB33FDBC54A7`）、[cal2-adjudication-summary.txt](batch-3of3-adjudication/cal2-adjudication-summary.txt)（2,747 B，SHA-256 `ED4A68D51D812B29CF88268AF4A24BB5A3BF527253B0B67614E33C61A77E191F`）与 [cal2-cross-process-diff.bin](batch-3of3-adjudication/cal2-cross-process-diff.bin)（2,874,992 B，SHA-256 `8019FBF65F96DBCC5C63515FA58F3A9D36E648A1772B58C24A749FD174DEDB45`）；命令含 `--track2-oar-exemption`。

<a id="cal2-c2e-oar-addendum"></a>
## 十二、C2-E OAR `[E]` 精确豁免修订（2026-11-15，用户批准）

**修订范围**：仅针对 `AE-Track2` 档、SKSE 装载期、任何 `CONTROL GRID` 采集之前的唯一精确行：

```text
[E] failed to get plugin info for OpenAnimationReplacer
```

其伴生 `[I] OAR hooks unavailable: Open Animation Replacer is not loaded` 仍保留。**其余任何 `[E]`（含运行期）仍按 §五/§六 停止，不豁免。**

**依据**：§2.2 已把本协议环境固定为 `AE-Track2`（OAR 关闭）；[Track 2 §十二](../g5-track2-20261114/README.md) 已对同一精确行登记豁免并说明理由（否则该环境的任何会话都无法满足零 `[E]`）。本修订只把同一环境级豁免写入 CAL2；**不改变 C2-A/B/C/D/F、不改解析界、不改任何数值判据**。

**执行**：只有显式传入 `tools/cal2_adjudicate.py --track2-oar-exemption` 才启用；默认仍严格零 `[E]`。裁定输出必须记录 `oar=1 exempt_oar=1 exemption=True`，并在 run 记录中引用本节。

**时点与适用**：本修订在 run 1 采集之后、正式批次裁定之前登记；run 1 是修订前采集，现按本节显式计入并披露（用户 2026-11-15 批准）。若要求零歧义，可把 run 1 仅作冒烟、修订后重跑 3 进程；当前选择是计入 run 1。

**run 1 正式读数（经本节）**：C2-A/B/C/F PASS；C2-E PASS（唯一 `[E]` = 上述豁免行）。run 2/3 随后完成（§11.3/§11.4）：均 C2-A/B/C/E/F PASS，三进程两两 119,790/119,790 逐位相同；**最终 C2-D PASS，K2-C4 升 grid READY**。本修订不产生 `tau_*`；CAL1-B 后续产生姿态 `tau_p/tau_r/tau_s`（限定范围）。本修订不改变任何数值判据。

<a id="cal2-bounds-fix"></a>
## 十三、BOUNDS 混合轨修复与裁定重发（2026-11-15）

**发现**：CAL1-B 首次运行时 Q 出现 `Q_p=4.14e16`、`Q_s=2.94e16`。追踪到本地 HkxTruth 的 `DumpBounds`：同一轨只要有一个分量是 dynamic，解压器就构造 `SplineDynamicTrackVector`，但 static 分量仍存在 `tracks[c][0]`；原实现按 mask 把该对象强转成 `SplineStaticTrack` 并读 `item[c]`，读到了向量/指针内部值。TRACK 行不受影响，受影响的是 BOUNDS 的 static 分量。

**修复（仅本地 gitignored 工具）**：`DumpBounds` 改用 `IsStatic()` 判定对象类型；混合轨的 static 分量读 `SplineDynamicTrackVector::tracks[c][0]`，全静态轨才读 `SplineStaticTrack::item[c]`；`IsStatic()` 改为 const。解码/时间映射未改，插件/产品代码未改。

**重转与核对**：121×99 TRACK、TIME、`BITS_FNV1A64 BE67D994E6042E31` 与旧真值逐行相同（仅 `DATA_DUMP`/`CONTROL_POINTS` 路径行和 BOUNDS 变化）；BOUNDS 594 行重发，static 值回到 authored 量级。真值文件 SHA-256 由 `5e20fcaa…b4e3` 变为 **`de26eceb5679e655adefe4790a216f219e8f64f7e405492ba1b8a69484edc387`**；旧值保留为历史。

**C2 重裁**：用修复后的真值重跑三进程 C2-A..F——C2-C 仍 **0 violation**、最大比值 **0.125**；C2-D **PASS**；跨进程差二进制不变（只依赖 CGRD）。三进程 JSON/summary 已重发并更新 SHA-256（§11.4）。

**CAL1-B 影响**：Q 方法不变，但首次 CAL1-B 输出（巨大 Q）无效，未登记、未作为 tau；已用修复后的真值和重发的 C2 JSON 重跑，姿态 `tau_p/tau_r/tau_s` 已产生（限定范围；见 [CAL1-B §十一](../g5-cal1b-20261115/README.md#cal1b-results)），`epsilon_t` 仍未产生。本修复是输入缺陷修正，不放宽任何判据。
