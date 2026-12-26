# v244 B 档 3B 扩大扫描实测（2026-12-26）

**结论：INCONCLUSIVE（扫描截断，未定位、未复现）。** 本轮只有 B 档、两个 gate-ok 请求；两次扫描都在调用前判定 `template-truncated=true`，由 `template-scan-truncated` 拒绝，没有调用 32696。截断原因未写入日志，本归档不据此判定 3B 可行、不可行或 `randomTransitionEventID` 是否命中。**不是完整 A/B 矩阵，也不是 3B 验证结果。**

## 运行身份、安装与输入

| 项 | 值 |
| --- | --- |
| 构建身份 | `CharacterPanel-scenegraph-v244-wide-scan-20261226-fc105b839c-cl94faaed0c6-20261226T080556Z runtime=1-6-1170-0`（日志 L56；构建 revision `fc105b839c`，含 v244 代码提交 `23c3230`，无 `+dirty`） |
| 游戏 EXE | `E:\SteamLibrary\steamapps\common\Skyrim Special Edition\SkyrimSE.exe`，1.6.1170.0，37,157,144 B，SHA-256 `C434208894F07F604B852F29B8EDC3A58C4DE63DE783373733E72B2B73F33BE9` |
| 安装 DLL | `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\CharacterPanel.dll`，2,493,440 B，SHA-256 `D37FA406AF6D485F7F392BC80542C8271BD9378A1F0E25C5A6EF06DBBAA37913`（与 `build/Release/CharacterPanel.dll` 一致） |
| 安装 PDB | `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\CharacterPanel.pdb`，40,071,168 B，SHA-256 `D6907CBCCFF291D1A27F0EB7045F8D0E1DF50834E1675C4F9CB9FDD0382447FB`（与 `build/Release/CharacterPanel.pdb` 一致） |
| 实读 INI | [CharacterPanel.v244-B.ini](CharacterPanel.v244-B.ini)，19,978 B，SHA-256 `E0AD9529994E61ECEDFD1FD91804748F83DA64DF787C540255A1D62BBC0FA802`（与 v243-B INI 同哈希） |
| 原始日志 | `C:\Users\AmazingBuff\Documents\My Games\Skyrim Special Edition\SKSE\CharacterPanel.log` |
| 归档日志 | [CharacterPanel-v244-B-20261226.log](CharacterPanel-v244-B-20261226.log)，1,056,302 B / 3,371 行，SHA-256 `4BF4E49A6E7DD625BA73BC574D8A25C80D087A083193CD073A93BD2BDFB47909`；复制前后哈希一致，原样保留 |

配置：v243-B / v242-B 同源 B 档，仅 `NativeQueryPredictionProbe=true`。启动日志实读（L9、L18-22）：`DetailedAnimationTrace=true`、`NativeQueryProbe=true`、`NativeQueryResourceProbe=false`、`NativeQueryMatrixProbe=false`、`NativeQueryPredictionGateProbe=true`、`NativeQueryPredictionProbe=true`；`IndependentGraph=off`、`SourceTimeline=off`。日志时间 16:12:24.836–16:16:03.080；`[E]` 0、exception 0、`[W]` 15。

## 请求与扫描记录

日志共 2 条 `phase=gate`（均 `reason=ok`）、2 条 `phase=scan`、2 条 `phase=refused`；`phase=call`、`phase=snapshot`、`phase=record` 均为 0。

| request | gate 关键字段 | scan 关键字段 | disposition |
| --- | --- | --- | --- |
| 2 | `event='ShdEquip' panel-event='WeapOutLeftReplaceForceEquip' event-id=21`；`active-index=0 graphs=2 project='DefaultFemale' lookup=ok partial=false reason=ok`；`current-bindings=[12207]` | `active-machines=15 active-event-matches=0`；`template-graphs=23 template-visited=16506 template-edges=18623 template-state-machines=1258 template-event-matches=0 template-first-match=0x0`；`template-truncated=true`；`template-other=328`；`template-other-vtables-truncated=false`；`template-event-ids=[91,398,402]`；`template-event-ids-truncated=false scan-us=4122` | `phase=refused reason=template-scan-truncated prediction-called=false`（L405-407） |
| 4 | `event='WeapOutLeftReplaceForceEquip' panel-event='WeapOutLeftReplaceForceEquip' event-id=416`；`active-index=0 graphs=2 project='DefaultFemale' lookup=ok partial=false reason=ok`；`current-bindings=[9002,9042,15080]` | `active-machines=12 active-event-matches=0`；`template-graphs=23 template-visited=16506 template-edges=18623 template-state-machines=1258 template-event-matches=0 template-first-match=0x0`；`template-truncated=true`；`template-other=328`；`template-other-vtables-truncated=false`；`template-event-ids=[91,398,402]`；`template-event-ids-truncated=false scan-us=3740` | `phase=refused reason=template-scan-truncated prediction-called=false`（L2100-2102） |

两次扫描的未知 vtable 直方图相同：`template-other-vtables=[0x7ff662f7f310:3,0x7ff662fa3278:226,0x7ff662fa37c8:59,0x7ff662fa39c8:39,0x7ff662fa3d68:1]`。`template-event-matches=0` 和 `template-event-ids=[91,398,402]` 是在 `template-truncated=true` 下取得的，不能解释为 event-id 21/416 在完整模板树中不存在。

## 判据 R-1..R-6（当前可核范围）

| 项 | 当前结果 |
| --- | --- |
| R-1 身份/配置 | PASS（本次运行）：构建身份、引擎、DLL/PDB/INI/日志哈希与实读开关相符；未见 `+dirty` |
| R-2 门控一致 | PASS（仅这两个请求）：2 条 gate `reason=ok` 各对应 1 条 `phase=scan` 和 1 条 `phase=refused`；无 gate 失败样本，无 A 档 |
| R-3 扫描与调用/记录 | PASS（仅门控一致性）：scan 字段齐全且两次截断都未调用；call/snapshot/record 均 0。扫描截断使“是否命中”无法判定 |
| R-4 快照 | N/A：没有实际调用，无 `phase=call`/`phase=snapshot` 可判 |
| R-5 安全 | PASS（仅日志可见范围）：`[E]` 0、exception 0、无崩溃/挂起或调用后快照异常记录；本轮无 32696 调用。世界可见动作未形成独立日志证据 |
| R-6 归档 | PASS：日志原样复制、INI、README 与 v243 同格式 `.gitattributes` 同目录保存并记录哈希 |

## 判读与限制

- v244 的 admission 在两次请求都因 `template-truncated=true` 返回 `template-scan-truncated`；按要求不调用 32696。因此本轮**未定位** event-id 21 对应的状态机，也**未复现** v243-B 的 PRNG 变化。
- 截断的具体触发项（是哪一项上限、子容器或不可读路径）没有单独的日志字段；本归档只登记 `template-truncated=true` 及扫描计数，不把 `template-other` 或未知 vtable 直方图当作根因结论。
- 本轮只有 `NativeQueryPredictionProbe=true` 的 B 档片段，缺 A 档对照和完整操作矩阵；不得把 0 call 或 0 `[E]` 写成 3B PASS/FAIL，也不得据此回答“3B 是否永远不可行”。
- 下一步应先定位 `template-truncated` 的具体触发路径并修订契约/实现；根因明确前不扩大操作矩阵，不改写总体验收结论。

## v245 跟进

v244-B 的历史结果不变：**INCONCLUSIVE（扫描截断，未定位、未复现）**。后续固定 scan-only 诊断契约见 [v245（C-3B-SCAN-DIAG v1）](../native-query-v245-contract-20261226/README.md)；其代码已实现、尚未上机，不改变本归档判据。

