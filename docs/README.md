# PlayerPanel 文档

每项功能在同一篇里维护现行规则、测试证据和未决问题。复测后直接更新对应小节，写明构建、场景、请求号和原始证据位置。跨功能的测试顺序和崩溃隔离统一放在[上机测试](testing.md)。

<a id="results"></a>

## 按问题查阅

| 要查什么 | 当前结论与入口 |
| --- | --- |
| 实际支持哪些功能 | [产品需求](player-panel-prd.md)区分当前单角色预览与后续交易、多角色等需求 |
| 如何编译、定位故障 | [构建与维护](build.md)含依赖、离线测试、日志字段和代码入口 |
| 人物、装备模型或透明效果异常 | [场景副本与渲染](scene-graph.md)说明捕获、挂点、合成和停放成本。地点相关亮度仍待查 |
| 装卸顺序、弩反放、火把和法杖 | [面板动画](animation.md)按装备组合给出判据。[v237](animation.md#retained-left) 的 12 次右手卸装交接正确，盾剑选片和火把姿势仍有差异 |
| 替换包或历史挂点不符 | [OAR 与 IED](oar-hooks.md)区分条件拒绝、历史读取和最终绑定 |
| 起手重复、相位或关包残留 | [DAC](dac.md)记录标记、作用域、恢复与待机实测 |
| 私有图能做到什么 | [独立行为图](independent-behavior-graph.md)汇总构造、站立投影、G1–G6 和并行验证。严格逐轨精度失败，限已登记例外验收 |
| 能否交给引擎选动作 | [原生查询可行性](native-animation-query-feasibility.md)含引擎调用链、分段编排与阶段判据。两条替代路线均待验证 |
| 下一轮怎么测 | [v238 五组检查](testing.md#v238)已有离线结果，最新游戏证据仍是 v237。[关包崩溃](testing.md#probe-isolation)先排查新增探针 |

## 日志判读

[逐份索引](log-index.tsv)保留 188 份日志的判据、读数、原路径和 Git 对象。L001–L188 是索引编号，证据列的 L 加数字是文件内行号。计数覆盖整份文件并标首个命中行，单条摘要取对应事件末次记录。同轮插件日志与崩溃报告只算一次事故。29 份日志各有一次 OAR 信息读取失败，校准时允许停用 OAR 的例外只适用于对应批次。

判定须写明版本、操作、预期、实际与分母。没有错误行、请求被接受、最后回到待机都不足以证明过渡正确。目测、静态分析、离线回放和游戏实测分开，缺原件或采样窗口错位时保留待证。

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
