# CAL1-B 表示界与姿态容差

历史判据摘录，保留原节号。[完整预注册与逐轮记录](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/diagnostics/g5-cal1b-20261115/README.md) · [实际裁定](../../independent-behavior-graph.md)

## 三、测量定义（固定，来自 CAL v1 §六）

对每个进程 `r`、时间 `k=0..120`、轨 `t=0..98`：

| 量 | 定义 | 备注 |
| --- | --- | --- |
| 位置 `E_p` | `sqrt(dx²+dy²+dz²)`，double 累加 | parent-local，原生存储单位；不剥离 extracted motion |
| 旋转 `E_r` | 两四元数先归一化；`c=clamp(abs(dot(q_a,q_b)),0,1)`；`E_r=1-c` | `q/-q` 等价；诊断角 `theta=2*acos(c)` |
| 缩放 `E_s` | `max(|sx_a-sx_b|,|sy_a-sy_b|,|sz_a-sz_b|)` | 原生 XYZ 全保留 |

无效值规则：非有限、零范数四元数、缺轨/缺分量不是“大误差”；出现即 INVALID，停止校准，不用容差吸收。

## 四、Q：解析表示/解析界

Q 从 121 网格真值的 BOUNDS 节与 CAL2 §9.7 的 B2 公式逐字推导，**不使用观测最大差**。

### 4.1 逐分量界

对每轨 `t`：

| 分量 | 界 `q` |
| --- | --- |
| position x/y/z | dynamic 16-bit：`max(2*(max-min)/65535, 32*eps*(|min|+|max|))`；dynamic 8-bit：`max(2*(max-min)/255, 32*eps*(|min|+|max|))`；static：`32*eps*|value|`；identity：`32*eps` |
| rotation（4 分量） | 本资源全部 40-bit：固定 `3.45436e-4`（B2 登记值；资源 FNV 未变） |
| scale x/y/z | 同 position 的 dynamic/static/identity 规则 |

`eps=2^-24`；dynamic `(min,max)` 取全体块的保守并集（CAL2 §9.7）。

### 4.2 合成为 CAL 度量

对每轨 `t`：

| 量 | 合成界 | 推导 |
| --- | --- | --- |
| `Q_p(t)` | `sqrt(q_tx²+q_ty²+q_tz²)` | 三角不等式；double |
| `Q_s(t)` | `max(q_sx,q_sy,q_sz)` | max-abs 度量 |
| `Q_theta(t)` | `2*asin(min(1, q_rot + 32*eps))` | 四分量的逐分量界 → 单位四元数角差上界；`32*eps` 是 float32 归一化/点积舍入的保守余量 |
| `Q_r(t)` | `1-cos(Q_theta(t)/2)` | CAL v1 的旋转度量；报告同时保留 `Q_theta` |

全局值：`Q_p=max_t Q_p(t)`、`Q_s=max_t Q_s(t)`、`Q_theta=max_t Q_theta(t)`、`Q_r=1-cos(Q_theta/2)`；逐轨值全部保留，不用全局值替代逐轨报告。

**不把 C2-C 的观测最大比值当作 Q**；它只是输入可行性的旁证，Q 必须由上述解析式独立复算。

## 五、N：跨进程重复性

对每个进程对 `(a,b)`（1-2、1-3、2-3）、每个时间/轨：

| 量 | 定义 |
| --- | --- |
| `N_p(a,b,k,t)` | 两个进程在同一 `k,t` 的 `E_p` |
| `N_r(a,b,k,t)` | 同一 `k,t` 的 `E_r`（附 `theta`） |
| `N_theta(a,b,k,t)` | 同一 `k,t` 的归一化四元数诊断角 `theta=2*acos(c)` |
| `N_s(a,b,k,t)` | 同一 `k,t` 的 `E_s` |

全局值：`N_p=max N_p(a,b,k,t)`、`N_r=max N_r(a,b,k,t)`、`N_theta=max N_theta(a,b,k,t)`、`N_s=max N_s(a,b,k,t)`。

- **不删除任何进程对、时间、轨或离群值**；全部逐样本由三份 CGRD 原始工件保留并可复算，CAL1-B 的 JSON/CSV 只保存逐轨/逐对聚合与计数，不重复展开全部样本。
- 同一进程内两次读取必须逐位一致（C2-B 已由 CAL2 裁定）；本协议不再重新裁定 C2，只消费其 READY 工件。
- 不同进程的 TSC 数值**不相减**；N 只比较同一预定时间/轨的变换位值。
- 若某分量非有限或缺失 → INVALID，不把该样本排除后继续。

## 六、tau 推导与舍入

预注册公式：

```text
tau_p = round_up_6sig(Q_p + N_p)
tau_s = round_up_6sig(Q_s + N_s)
tau_theta = min(pi, Q_theta + N_theta)
tau_r = round_up_6sig(1 - cos(tau_theta / 2))
```

- `round_up_6sig(x)`：正值保留 6 位十进制有效数字，在最后保留位**向上**舍入；0 保持 0。用 `decimal.Decimal` + `ROUND_CEILING` 实现，同时保留未舍入 double。
- 旋转先在角度空间合成，再换回 `1-cos`；不直接把 `Q_r+N_r` 相加。
- 逐轨 `tau_p(t)/tau_s(t)/tau_r(t)` 与全局 `tau_p/tau_r/tau_s` 都报告；判定使用全局值，逐轨分布用于适用范围说明。
- **本协议不产生 `epsilon_t`**；时间槽位保持 `NOT_PRODUCED`，不得用 TSC 区间或采样次数替代。

## 七、判据（预注册，不得事后放宽）

| # | 判据 | 通过条件 | 否则 |
| --- | --- | --- | --- |
| C1B-A 输入身份 | 3 个 CGRD/日志/真值/裁定 JSON 的 SHA-256 与登记逐位一致；C2-A..F = READY；121×99×10 完整 | 全部满足 | INVALID，停止 |
| C1B-B Q 复算 | BOUNDS 解析、逐分量界、度量合成与本文 §四逐项一致；合成公式有独立离线测试 | 全部满足 | INVALID |
| C1B-C N 完整 | 3 个进程对 × 121 × 99 × 3 主度量（p/r/s；`theta` 为 r 的诊断）全部有限；无删除/截断/缺样本；全部样本可从三份 CGRD 原始工件复算，聚合输出保留逐轨/逐对计数 | 全部满足 | INVALID |
| C1B-D tau 合成 | 6 位有效数字向上舍入；旋转角空间合成；未舍入值保留；逐轨与全局值一致 | 全部满足 | INVALID |
| C1B-E 可复现 | 相同输入重复运行，JSON/CSV/summary 逐字节一致；输出不含墙钟时间或随机量 | 全部满足 | INVALID |
| C1B-F 范围纪律 | 所有输出标记 `CAL1-B/control-B-single-layer`；无 `epsilon_t`、K5-5、G5 或姿态等价字段/裁定 | 全部满足 | INVALID |

**裁定语义**：C1B-A..F 全过 → `CALIBRATED_BOUNDED`（仅控制 B 单层姿态）；可把 `tau_p/tau_r/tau_s` 填入门 4 的姿态槽位（限定范围），`epsilon_t` 仍为 `NOT_PRODUCED`。否则 `INVALID`/`NOT_READY`，不产生数值。

<a id="cal1b-results"></a>

## 十一、正式运行与裁定（2026-11-15）

**裁定：`CALIBRATED_BOUNDED`。范围严格限定于控制 B 单层姿态；`epsilon_t`、K5-5、K2-C1 完整清单与 G5 等价裁定均不在本结果内。**

### 11.1 输入

- 真值：`mt_idle_female_truth_grid121.txt`，SHA-256 `de26eceb5679e655adefe4790a216f219e8f64f7e405492ba1b8a69484edc387`（BOUNDS 混合轨修复后的重发值；见 [CAL2 §十三](../g5-cal2-20261115/README.md#cal2-bounds-fix)）。
- C2 三进程裁定：`cal2-adjudication.json`，SHA-256 `b670782a38d975303afe4f8b3a166dec7d510e55b9851c7008b6eb33fdbc54a7`；`C2-D PASS`。
- 三个 CGRD / 日志与 [CAL2 §11.4](../g5-cal2-20261115/README.md#cal2-run3-final) 登记逐位一致。

**初次运行注记**：BOUNDS 混合轨修复前的一次试跑得到 `Q_p=4.14e16`/`Q_s=2.94e16`，按停止规则作废，未登记为结果；本节的 Q/N/tau 全部来自修复后的真值与重发的 C2 工件（[CAL2 §十三](../g5-cal2-20261115/README.md#cal2-bounds-fix)）。

### 11.2 判据与实现

C1B-A..F 全部 **PASS**；工具、测试及输出哈希已登记；相同输入重复运行的 JSON/CSV/summary 逐字节一致。

### 11.3 Q/N/tau 结果

| 量 | Q | N | tau 未舍入 | tau 6 位向上舍入 |
| --- | --- | --- | --- | --- |
| 位置 | `4.765916457818655e-4` | `0` | `4.765916457818655e-4` | **`0.000476592`** |
| 旋转 | `Q_theta=6.946867112343167e-4`；`Q_r=6.0323702699705e-8` | `N_theta=5.960464477539063e-8`；`N_r=4.440892098500626e-16` | `tau_theta=6.947463158790921e-4`；`tau_r=6.033405486327581e-8` | **`6.03341E-8`**（tau_r） |
| 缩放 | `3.862634230245021e-6` | `0` | `3.862634230245021e-6` | **`0.00000386264`** |

逐轨范围（99 轨）：`tau_p` `3.30363e-6..4.76592e-4`、`tau_r` `6.03238E-8..6.03341E-8`、`tau_s` `1.90735e-6..3.86264e-6`。完整逐轨值见 CSV。

**N 的说明**：三进程的原始变换位值逐位相同（`N_p=N_s=0`）；旋转度量的 `N_r/N_theta` 是归一化/点积的浮点残差（非跨运行姿态差），本协议按定义保守保留，不删除、不归零。

### 11.4 输出工件

| 工件 | 字节 | SHA-256 |
| --- | ---: | --- |
| [cal1b-calibration.json](calibration/cal1b-calibration.json) | 71,222 | `8B2077BF63AB68A856148FEF1F0B9CE9F3936334125BF0BAADE91C0B8C740865` |
| [cal1b-tracks.csv](calibration/cal1b-tracks.csv) | 19,379 | `2FD89B571E7A1A1CA1CECC4AE406DE3FE9F42CA65A82829C030FBC42166915AC` |
| [cal1b-summary.txt](calibration/cal1b-summary.txt) | 1,682 | `4DBD0CC89ECF924573CD60BCFAF9CE7D8505F96D319FABA57F9D390E40C443ED` |

### 11.5 使用边界

- 可把 `tau_p/tau_r/tau_s` 填入门 4 的**姿态槽位**，但必须标记 `CAL1-B/control-B-single-layer` 与上述范围；控制 B 只覆盖 99 个 transform 轨，门 4 的 116 轨分母中其余 17 个 item/wing/Belly 轨没有本控制，不能把这组 tau 无条件套到 116/116。覆盖与时间审计见 [CAL1-C](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/diagnostics/g5-cal1c-coverage-timing-20261115/README.md)。
- `epsilon_t` 仍为 `NOT_PRODUCED`；门 4 时间槽位、K5-5、K2-C1 完整清单与完整门 4 冻结均未完成。
- 本文的数值是测量容差，不是姿态等价结论；不得外推到其他资源、层/混合或其他运行。
