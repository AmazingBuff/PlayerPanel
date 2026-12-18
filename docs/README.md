# PlayerPanel 文档

**最新游戏证据来自 v237，v238 已通过本地回放，待上机。** 先按 [v238 五组检查](diagnostics/v238-unequip-staff-torch/README.md)记录 IED 启动状态与实际读取、盾剑和钉锤卸装、法杖配火把。遇到崩溃先保存原日志与配置，并按[隔离步骤](diagnostics/world-staff-crossbow-20261213/README.md#probe-isolation)处理。

| 目的 | 查阅 |
| --- | --- |
| 查看结论和限制 | [测试总览](diagnostics/README.md) · [逐份日志读数](diagnostics/log-index.tsv) · [独立行为图 G1–G6](independent-behavior-graph.md) |
| 明确产品行为 | [需求](player-panel-prd.md) · [面板动作编排与分阶段验收](native-animation-query-feasibility.md) |
| 编译及排查 | [构建](build.md) · [代码入口](code-maintenance.md) · [场景副本](scene-graph.md) |
| 检查动作与效果 | [动画](animation.md) · [OAR 与 IED](oar-hooks.md) · [DAC](dac.md) · [世界侧取证](world-equip-behavior.md) |
| 调查可复用入口 | [原生驱动层](diagnostics/native-action-driver-ae1170/README.md) · [104 个证据点](diagnostics/native-action-driver-ae1170/sites.tsv) · [静态审计](behavior-graph-construction-audit.md) |
| 还原旧资料 | [历史结论与恢复](history.md) · [本轮归并清单](archive.tsv) · [更早来源](history-sources.md) |

## 复核所需的原件

- [校准 A](diagnostics/g5-calibration-a-20261111/README.md)、[B](diagnostics/g5-cal-control-b-20261114/README.md) 和 [CAL2](diagnostics/g5-cal2-20261115/README.md) 记录采集与真值。冻结文件按原始字节保存，内文状态以采集当日为准。
- [K1](diagnostics/g5-k1-census-20261114/README.md)、[K5/K6](diagnostics/g5-k6-plan-20261114/README.md) 和 [Track 2](diagnostics/g5-track2-20261114/README.md) 界定资源资格。[配对](diagnostics/g5-gate4-20261115/README.md)、[时钟](diagnostics/g5-g4-clock-20261116/README.md)、[时间界](diagnostics/g5-time-20261115/README.md) 与[表示界](diagnostics/g5-cal1b-20261115/README.md)供离线工具回查。
- [父链布局](diagnostics/g5-transition-probe-v5-20261119/hkx/stateinfo_layout_audit.md)、[片段时钟](diagnostics/g5-clip-clock-20261120/README.md)、[待机肩链](diagnostics/g5-idle-chain-probe-20261121/README.md)、[精度范围](diagnostics/g5-eq-contract-20261121/README.md)、[复验协议](diagnostics/g5-verify-protocol-20261121/README.md)和[例外裁定](diagnostics/g5-tol-contract-20261122/README.md)说明为何机械失败与有限验收可以同时成立。
- [起手重复](diagnostics/idle-loop-contract-20261123/README.md)和[左手事件](diagnostics/left-hand-projection-20261211/README.md)保留关键对照。旧清单属于对应版本，不能直接复用其中的通过结论。
