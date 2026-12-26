# v242 原生查询 · A/B 两组实机日志与 WinDbg 指令采集归档（2026-12-26）

对应代码：`E:\SkyrimTools\Proj\CharacterPanel`，commit `412ef99e0bebb6d35a9a7b03d1dd1e706496ebbc`（v242）。本目录归档 2026-12-26 的 v242 A/B 两组实机测试日志、A 组同轮 WinDbg 只读反汇编日志及三份条件档 INI，供 A/B 对照与静态核对使用。

**范围与限制**：归档文件均为原始文件逐字节复制（日志在 `.gitattributes` 下保持原始 CRLF）；本归档只保存观察记录，不做业务结论，不改动仓库已跟踪文件，不包含 EXE、进程转储、存档或录像。A/B 及 WinDbg 三份条件档 INI 均在归档范围内。

## 1. 环境与身份

| 项 | 值 |
| --- | --- |
| 游戏 EXE | `E:\SteamLibrary\steamapps\common\Skyrim Special Edition\SkyrimSE.exe`，37,157,144 B，文件/产品版本 `1.6.1170.0`，SHA-256 `c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9` |
| 插件代码 | v242，commit `412ef99e0bebb6d35a9a7b03d1dd1e706496ebbc` |
| 部署 DLL | `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\CharacterPanel.dll`，2,461,696 B，SHA-256 `b195c4493ee565d25af41bcddb0ac0f79d8a44c4ead424e7745ee1b2b2cda795` |
| 部署 PDB | `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\CharacterPanel.pdb`，39,620,608 B，SHA-256 `72bff0deb9c2d4468bce0cfafc97c2b501d56193f89c7c70a2ac7ba0e89dbb7c` |
| 构建标识 | `CharacterPanel-scenegraph-v239-left-spell-arm-layer-20261219-412ef99e0b-cl94faaed0c6-20261226T032703Z`（沿用缓存的旧 `v239` 标签名，revision 字段为 v242 的 `412ef99e0b`） |
| WinDbg | `C:\Program Files (x86)\Windows Kits\10\Debuggers\x64\windbg.exe`，版本 `10.0.17763.132` |

## 2. 文件清单

| 归档文件 | 来源 | 字节数 | 行数 | SHA-256 |
| --- | --- | ---: | ---: | --- |
| [CharacterPanel-v242-A-20261226.log](CharacterPanel-v242-A-20261226.log) | `C:\Users\AmazingBuff\Documents\My Games\Skyrim Special Edition\SKSE\CharacterPanel.log` | 4,596,509 | 14,877 | `29d3e918061ddc745904675fc3c3be51169ee5c029eb83fb0c62a45ee2efaa19` |
| [CharacterPanel-v242-B-20261226.log](CharacterPanel-v242-B-20261226.log) | `C:\Users\AmazingBuff\Documents\My Games\Skyrim Special Edition\SKSE\CharacterPanel.log` | 3,179,784 | 10,330 | `fc09b50571ab10aedc4108a70f26f1a3973ca24ed2afe805d8c20dae054e1e97` |
| [PlayerPanel-3B-AE1170-20261226.log](PlayerPanel-3B-AE1170-20261226.log) | `C:\PPTrace\PlayerPanel-3B-AE1170_3f28_2026-12-26_12-34-11-758.txt` | 114,591 | 1,838 | `a3b6f1003892383ebef86e3fe735d43a3fb4f40834481da2cbee7b1a23550d80` |
| [CharacterPanel.v242-A.ini](CharacterPanel.v242-A.ini) | `build\ini-compare\CharacterPanel.v242-A.ini` | 19,731 | 276 | `cc78742727e73e8637ec552cdc63ec50c6da5bbe1f34a20408cfe498820c9f49` |
| [CharacterPanel.v242-B.ini](CharacterPanel.v242-B.ini) | `build\ini-compare\CharacterPanel.v242-B.ini` | 19,730 | 276 | `9bbb5016ed71ed376f93688dbef3c5ac388adf93cee86f845a1f803b1d710751` |
| [CharacterPanel.v242-windbg.ini](CharacterPanel.v242-windbg.ini) | `build\ini-compare\CharacterPanel.v242-windbg.ini` | 19,776 | 278 | `e0a7db313109f46810bd15280a14dbf2f722a29b86bda8279efff98b1ede95f7` |
| [`.gitattributes`](.gitattributes) | 新建，与 [native-query-windbg-20261225](../native-query-windbg-20261225/.gitattributes) 一致：`*.log -text whitespace=cr-at-eol,-blank-at-eof,-blank-at-eol` | 61 | 1 | `845b16eea2d86deea1db29a050c8ca59dc588cbc437f456b5c93f0119bc7f825` |

三份日志原件均为 CRLF；归档文件名统一为 `.log` 并配合 `.gitattributes`，保证 Git blob 与原件逐字节一致。复制后已逐文件核对 SHA-256 与来源一致；B 组日志与 B 档 INI 另经 `cmp` 确认逐字节一致。

**仓库状态说明**：本归档目录整体未提交（`git status --short` 仅显示 `?? docs/diagnostics/native-query-v242-20261226/`），未改动任何已跟踪文件。另，仓库 `.gitignore` 的 `!docs/diagnostics/*.log` 只豁免 `docs/diagnostics/` 一级目录，本目录下的三份 `.log`（A 日志、B 日志、PlayerPanel 日志）仍被 `*.log` 忽略；本次未执行 git add，日后纳入版本控制时需对日志使用 `git add -f`。

## 3. A 组采集摘要

来源为 [CharacterPanel-v242-A-20261226.log](CharacterPanel-v242-A-20261226.log) 与前次检查记录：

- **会话与时段**：游戏 PID 14996；日志覆盖 `12:48:49.701–12:54:14.752`（A 组测试时间 `12:48:49–12:54:14`）。
- **A 档关键开关**（[CharacterPanel.v242-A.ini](CharacterPanel.v242-A.ini)）：`DetailedAnimationTrace=true`、`NativeQueryProbe=true`、`NativeQueryResourceProbe=false`、`NativeQueryMatrixProbe=false`、`NativeQueryPredictionGateProbe=false`、`SourceTimeline=off`、`IndependentGraph=off`、`WorldEquipProbe=false`、`ClipActivateWatch=false`。
- **请求与面板**：`request=1` 至 `request=22` 连续出现；面板开合共 14 次（`Panel menu opening=true/false` 各 7 次，revision 1–14）。
- **原生查询日志**：`ANIMATION NATIVE QUERY` 共 76 行，其中 `intent` 36、`condition-sources` 13、`virtual-context` 13、`default-object` 13、`result` 1。
- **预测日志**：`ANIMATION NATIVE PREDICTION` 0 行。
- **异常与警告**：`[E]` 0 行、`exception` 0 处、无崩溃；`[W]` 18 行（含 req4 `outcome=unresolved event-out-discarded=true`、req13 盾 `16236d56` 的 `SCOPY HELD ... missing=mapped-equipped-root` 等）。

**已知注意点**（均属数据观察，不是采集丢失）：

- req4 的 `WeapOutLeftReplaceForceEquip` 在 `default-object` 段 `resolved=false`（`event=''`）。
- 动作分散在多次开合中；盾阶段在最后一次关包后没有世界动作记录。
- req13/16/21 的 `default-object` 事件为 `ShdEquip`，与 `panel-event='WeapOutLeftReplaceForceEquip'` 不同，`comparison=mismatch` 属 panel-event 与默认对象事件名差异。

## 4. B 组采集摘要

来源为 [CharacterPanel-v242-B-20261226.log](CharacterPanel-v242-B-20261226.log)、[CharacterPanel.v242-B.ini](CharacterPanel.v242-B.ini) 与本轮核对记录：

- **会话与时段**：日志覆盖 `13:24:52.801–13:28:52.801`（B 组测试时间 `13:24:52–13:28:52`）；单次启动（仅 1 次 `CharacterPanel loaded`）。构建标识为 `CharacterPanel-scenegraph-v239-left-spell-arm-layer-20261219-412ef99e0b-cl94faaed0c6-20261226T032703Z`，含 v242 revision `412ef99e0b`（沿用缓存的旧 `v239` 标签）。
- **B 档关键开关**（[CharacterPanel.v242-B.ini](CharacterPanel.v242-B.ini)）：与 A 档逐行 diff 仅 `NativeQueryPredictionGateProbe` 一行不同（`false` → `true`），其余同 A：`DetailedAnimationTrace=true`、`NativeQueryProbe=true`、`NativeQueryResourceProbe=false`、`NativeQueryMatrixProbe=false`、`SourceTimeline=off`、`IndependentGraph=off`、`WorldEquipProbe=false`、`ClipActivateWatch=false`。日志启动段打印的开关（`WorldEquipProbe`/`ClipActivateWatch` 未打印）与 INI 一致。
- **请求与面板**：原生查询 `request=1` 至 `request=15` 连续（无缺号）；面板开合共 6 次（`Panel menu opening=true/false` 各 6 次，revision 1–12）。
- **原生查询日志**：`ANIMATION NATIVE QUERY` 共 49 行，其中 `intent` 22、`condition-sources` 9、`virtual-context` 9、`default-object` 9、`result` 0。
- **预测门控日志**：`ANIMATION NATIVE PREDICTION` 共 9 行，全部满足 `phase=gate`、`prediction-called=false`、`reason=ok`、`lookup=ok`、`mapped=true`、`partial=false`、`active-index=0`、`graphs=2`、`project='DefaultFemale'`。`event-id` 分布为 `Unequip=144`（4 次，req 3/5/11/13）、`WeapEquip=2`（4 次，req 4/7/12/15）、`ShdEquip=21`（1 次，req 9），无 `event-id=0`。
- **配对与跳过**：9 条 `default-object` 与 9 条 `prediction` 按 `(actor, request, source-generation)` 严格一一配对（9/9，req 3/4/5/7/9/11/12/13/15，均为 actor `00000014`、source-generation `1`）。待机请求 1/2/6/8/10/14 仅产生 `phase=intent`（`action=weapon-idle`）查询，未进入 `condition-sources`/`virtual-context`/`default-object` 或预测门控，按预期跳过。
- **异常与警告**：`[E]` 0 行、`exception`/崩溃 0 处；`[W]` 共 16 行（Studio lights 2、DAC 13、SCOPY PARK 1），无预测相关告警。

**B 组注意点与局限**（均为数据观察；核心 9 条门控记录完整可用，以下为可选补测项）：

- **收尾窗口较短**：request 15 动作后未再出现待机 `intent` 查询；13:28:52.355 生成最后一条 prediction 后约 0.44 s 即关包（`Panel menu opening=false revision=12`，13:28:52.790），13:28:52.801 日志结束（`ANIMATION ... request=15 lifetime reset`），缺少待机稳定/关包阶段的世界动作证据。
- **末步 `drawn=true`**：request 14–15 源侧处于 `drawn=true`（活动图含 `1HM_Idle.hkx`、`H2H_Idle.hkx`、`SCAR_1hmReadyDummy.hkx`；request 14 待机 `intent` 基为 `Animations\1hm_idle.hkx`）。request 15 的 `current-bindings=[23,681,15075]`，其余 8 条 prediction 均为 `[12220]`；A 组末步（req22）为 `drawn=false`，两组末步状态不同。
- **请求序列差异**：B 组 15 步序列比 A 组 22 步少了左替换准备步（A 组 req4 `WeapOutLeftReplaceForceEquip` 的 `default-object` `resolved=false`、`outcome=unresolved`）和盾卸装清理步；B 组 9 条 `default-object` 均 `resolved=true`。
- **左替换 `mismatch`**：request 9 的 `default-object` 为 `event='ShdEquip'`、`comparison=mismatch`（`panel-event='WeapOutLeftReplaceForceEquip'`），同请求 prediction 仍 `reason=ok`、`lookup=ok`、`event-id=21`；该 panel-event 与默认对象事件名差异与 A 组 req13/16/21 同型。
- **仅覆盖门控路径**：9 条 prediction 全部 `phase=gate`、`prediction-called=false`，只证明门控查询成功，不证明实际预测调用或预测结果。

## 5. WinDbg 采集摘要

- **调用方式**：`windbg -pv -pn SkyrimSE.exe`，Noninvasive（非侵入式）附加；采集时间 `12:34:11–12:34:28`（文件 mtime `12:34:27.924`），目标为 PID 14996 的 SkyrimSE.exe。
- **九段指令数**（共 1,763 条）：

| 段（AE ID / 名称） | 指令数 |
| --- | ---: |
| AE 44448 caller | 19 |
| AE 32693 request | 102 |
| AE 32696 conversion | 140 |
| AE 63374 manager | 64 |
| AE 63595 project event | 116 |
| AE 63859 adapter | 24 |
| AE 65232 traversal setup | 123 |
| AE 65237 traversal | 1,097 |
| AE 63923 collector | 78 |
| **合计** | **1,763** |

- **完整性**：日志中无 `???`，无读内存失败；存在 `PP_CAPTURE_END` 标记（L1836，L1835 为命令回显）；`qd` 后游戏恢复并 `Responding=True`。
- **构建标识**：日志中 `lm m CharacterPanel` 为 `(deferred)`，日志正文不含 CharacterPanel 构建标识；沿用部署 DLL 的 SHA-256 与 v242 交叉核对（见 §1）。

## 6. 局限

- 静态反汇编不等于运行时分支或调用证据，地址仅对上述 EXE 版本与 SHA-256 有效。
- A 组只证明 `NativeQueryPredictionGateProbe=false` 时没有预测日志，不代表预测逻辑通过。
- B 组只覆盖 `NativeQueryPredictionGateProbe=true` 的门控路径（9 条 prediction 均 `phase=gate`、`prediction-called=false`），不代表实际预测调用或预测结果；request 15 收尾窗口较短，缺少待机稳定/关包阶段的世界动作证据。
- 未归档 EXE、进程转储、存档或录像；除本归档目录外未改动仓库其他文档，未执行 git add/commit/push。

**判读**　九段反汇编的判读与业务结论见 [windbg-nine-segment-audit.md](windbg-nine-segment-audit.md)；本文只保留原始观察记录（§5 中 `0xC28B99` 补丁“来源未知”以该文为准：SrtCrashFix_AE）。
