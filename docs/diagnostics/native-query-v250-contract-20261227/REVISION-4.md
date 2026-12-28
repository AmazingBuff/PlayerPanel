# `C-3B-GENCTX v1` 冻结契约修订记录 · REVISION-4

- **修订编号**：REVISION-4
- **修订日期**：2026-12-28
- **用户批准依据**：用户明确批准 `C-3B-GENCTX v1` REVISION-4，范围包括：为修复世界帧率热点，允许对 WREF 及相关辅助做纯内部、语义等价的性能优化；复用已判 `N0-PASS` 的当前 `run0-n0.*` 作为修订后基线 N0 参照，并允许后续 GENCTX 会话改用新的干净构建；优化构建完成后暂不部署，等待用户明确指示。
- **修订前置基线**：初始冻结 `1720dbbc84828da7d0b30ab8fe30ceda317b0b80` → REVISION-1 `e963b1e41345f474e462c049dcbe2c9e0ebdaf4e` → REVISION-2 `bf062dd7cd0f4beaae027255fe6e14fc3af4854a` → REVISION-3 `3f141869e04dc3beea26b4097f7f468349e6ce3e`；作废 attempt1 归档 `9ffe071774fcc11de1dff6d8ea2908dbf71b5b8a`；REVISION-3 实现提交 `af9ccb871085d41923329023b535f1f4b353f373`（当前 N0 参照构建）。
- **修订范围声明**：**本修订仅授权实现层的语义等价性能优化并登记 N0 复用与暂缓部署决定，不改变任何既有判据、分数标准、样本量规则、失败码语义或退出码映射。** 状态行保持 `> **状态：已冻结（2026-12-27），待实现与上机验证。**` 不改；`audit-notes.md` 与 `REVISION-1.md`/`REVISION-2.md`/`REVISION-3.md` 不改。

## 背景

- 目前世界帧率低的热点位于旧 `WORLD REF PROBE` 路径：每帧逐字符查询可读性触发 `VirtualQuery`，并对 `std::map` 状态做全量深拷贝，开销随 WREF 采样频率叠加到世界帧。
- `N0` 档将 `NativeQueryGenericContextProbe=false`，不运行 v250 新增的动作前快照与通用语境注入路径；因此当前 N0 日志只覆盖 WREF/N0 基线，不能验证新快照路径在优化后的表现。
- 当前第 0 次归档位于 `docs/diagnostics/native-query-v250-20261227/run0-n0.ini`、`run0-n0.log` 与 `run0-n0.verdict.json`/`run0-n0.verdict.txt`，已判 `N0-PASS`（退出码 0，有效 W1 批次 3/3、不同 `main_base` 3/3）。其 build commit 为 `af9ccb871085d41923329023b535f1f4b353f373`，build identity 为 `CharacterPanel-scenegraph-v250-genctx-20261227-af9ccb8710-cl94faaed0c6-20261228T142337Z`。

## 修订条款

### A. 允许 WREF 及相关辅助的语义等价内部性能优化

- 允许对 `src/animation/behavior_graph/world_ref_probe.cpp` 与 `src/animation/behavior_graph/world_ref_probe_policy.h` 做纯内部、语义等价的性能优化；并允许相关辅助 `src/animation/readable_memory.h`、`src/animation/oar/hooks.*`（`hooks.h`/`hooks.cpp`）与 `src/animation/behavior_graph/pre_action_snapshot.cpp` 做等价的内部性能优化。
- 优化不得改变以下不变量：
  - `WORLD REF PROBE` 的所有日志字段、字段顺序与数值完全不变；
  - WREF 预算及 `segment`/`diff`/`idle`/`lived` 语义完全不变；
  - W1 输入完全不变，W1 资格判定与契约既有任何判据均完全不变；
  - INI 中 `NativeQueryWorldRefProbe=true` 要求不变；
  - v250 通用快照的字段、`steady` 判定、读档/新游戏失效行为、收集准入 `10000 ms` 语义（含 `-50 ms` 下界）及其全部日志不变；
  - 不得写死任何武器或动作名称。
- 由此 §2.1 的“不改 `world_ref_probe.cpp`”与 §3 的 `world_ref_probe.cpp`/`world_ref_probe_policy.h` “一行不改”冻结限制撤销；其余所有输出与判据不变量原样保留。

### B. 复用当前 N0-PASS `run0` 与跨会话 build identity

- 用户明确批准直接复用上述当前已判 `N0-PASS` 的第 0 次归档 `run0-n0.*` 作为修订后基线的 N0 参照；不要求为 REVISION-4 在新的 commit 上重跑会话 0。
- 后续 GENCTX 会话可使用新的干净构建（允许与 `run0-n0.*` 的 commit 不同）；每份日志仍必须满足既有身份门：`SCENEGRAPH BUILD` 含 `v250` 且不含 `+dirty`，不要求所有会话使用同一 commit。
- 最终归档 `README.md` 必须逐会话如实披露 build identity，并说明 identity 差异原因（语义等价性能优化、复用 `run0-n0.*` N0 参照等），不得把不同 commit 的构建记成同一 identity。

### C. 优化构建暂不部署

- 用户明确要求：优化实现与构建完成后**暂不部署**，必须等待用户明确指示才可部署。
- 当前安装位 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\` 由 sibling worktree `MT_Idle`（`E:\SkyrimTools\Proj\CharacterPanel-feature-mt-idle-only`）的构建占用；本修订不修改安装位，也不得覆盖该构建。获批部署时仍须遵守既有部署、备份与单实例纪律。

## 未变更声明

除上述 A–C 及 README 对应最小交叉引用外，`C-3B-GENCTX v1` 其余冻结内容全部不变：所有既有判据与分数标准、样本量、失败码集合及永久失败语义、退出码 0/1/2/3/4、REVISION-1 的五次冷启动与会话 4 `A→B→C→HOLD` 四 Block 流程、REVISION-2 的 `[-50, 10000]` 准入与离线 `0..10000` 校验、REVISION-3 的 W1 结构式资格/动态待机排除/结构优先主过渡/负放方向时钟、双手槽位与 `InventoryMenu` 流程均保持不变。本次修订提交只修改契约文档（`README.md` 与 `REVISION-4.md`），不包含源码、脚本、`dist/`、归档或安装位改动，且不 push。
