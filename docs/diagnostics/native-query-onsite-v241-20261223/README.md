# v241 原生查询分组复测上机采集归档（2026-12-23）

对应代码 `f37fd54`（`fix(native-query): separate panel intent and compare mounted filters (v241)`）。本轮按 [v241 分组复测](../../testing.md#v241) 的 A/B/C/D 四组分别上机。

**范围与限制**：四组中**只有 C 组日志原件留存**（[CharacterPanel-M2-3a-v241-C-resource-run-20261223.log](CharacterPanel-M2-3a-v241-C-resource-run-20261223.log)）。A、B、D 三组日志已被后续启动覆盖，磁盘上无留存副本，本目录只保留它们当时的完整性检查记录和对应 INI 档，**不记录、也不推断其业务结果**；A/B/D 要用于业务判定必须重采。四组 INI 均已归档；归档文件均为原样复制，未修改源文件。

## 1. 组别配置与采集状态

三键为 `NativeQueryProbe` / `NativeQueryResourceProbe` / `NativeQueryMatrixProbe`。

| 组 | 三键 | INI 档 | 日志原件 | 采集状态 / 完整性检查概要 |
| --- | --- | --- | --- | --- |
| A 基线 | false / false / false | [CharacterPanel.v241-A.ini](CharacterPanel.v241-A.ini) | **无（已覆盖）** | 5,759,340 B / 19,435 行 / sha256 `49f43771…c84cdfc` / 2026-12-23 00:25 / 单次启动 00:19:48 / `request=0..30` / `NativeQuery=0`、`NativeResource=0`、`[E]=0`、`[W]=16` |
| B 意图 | true / false / false | [CharacterPanel.v241-B.ini](CharacterPanel.v241-B.ini) | **无（已覆盖）** | 4,845,222 B / 15,878 行 / sha256 `d4e194e2…ca0040c` / 2026-12-23 00:35 / 单次启动 00:30:14 / `request=0..25` / `NativeQuery=84`、`intent=42`（全部 `skipped=no-transition`）、`NativeResource=0`、`[E]=0`、`[W]=17` |
| C 资源 | true / true / false | [CharacterPanel.v241-C.ini](CharacterPanel.v241-C.ini) | **有（本归档主件）** | 3,767,353 B / 12,852 行 / sha256 `d3c5d895…f37de` / mtime 2026-12-23 00:46:57 / 单次启动 00:44:23 / `request=1..21` / 详见 §3–§4 |
| D 矩阵 | true / true / true | [CharacterPanel.v241-D.ini](CharacterPanel.v241-D.ini) | **无（已覆盖）** | 8,717,214 B / 29,540 行 / sha256 `59d6cc51…a3bf4e19` / 2026-12-22 23:59 / 单次启动 23:52:46 / `request=1..44` / `NativeQuery=118`、`intent=56`、`NativeResource=914`、`result=22`、`diag=23`、`project-record=362`、`project-dump=1`、`segment-filter=69`、`matrix-summary=4`、`virtual-context=20`、`matrix skipped=0`、`outcome=exception=0`、`[E]=0`、`[W]=18` |

说明：

- A/B/D 行是**日志被覆盖前完成的完整性检查记录**（文件大小、行数、sha256、启动时间、请求号范围、开关计数），不是业务分析结论。
- 四组 INI 的三键与表格一致；A/B/C 档其余开关相同（`DetailedAnimationTrace=true`、`PanelClipProjection=true`、`IndependentGraph=off`、`WorldEquipProbe=false`、`SourceTimeline=off`、`SourceTransientWatch=false`、`SourcePoseCapture=false`），D 档另带 `SourceTimeline=on`、`SourceTimelineGraph=DefaultFemale`、`SourcePoseCapture=true`、`SourceTransientWatch=true`、`SourceNodeTrace=true`（其余与 C 档一致，`WorldEquipProbe=false`）。
- 归档 INI 来源：A = `dist/deploy-backup-v241-a/CharacterPanel.v241-A.ini`，B = `dist/deploy-backup-v241-b/CharacterPanel.ini`，C = `build/ini-compare/CharacterPanel.v241-C.ini`（与部署位 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\CharacterPanel.ini` 同一 sha256），D = `dist/deploy-backup-v241-d/CharacterPanel.ini`。

## 2. 采集构建与部署状态（C 组运行时）

- 构建标识（日志 L54）：`CharacterPanel-scenegraph-v239-left-spell-arm-layer-20261219-f37fd547c6-cl94faaed0c6-20261222T142114Z`，`runtime=1-6-1170-0`。
- 部署 DLL sha256 `bd5ad02f7fade431cbd82e021b6e4f4a19129077077323f218f4ae616fa9331c`（2,455,552 B）；PDB sha256 `cc9a4b5422d6151ba4aa937371d979b68f72078e565e393f6c5fc44bf001e0b2`（39,563,264 B）；部署 INI sha256 `6695f79a385c651f8cc8f4048e7b345105a08d2ecf192e3b8edb7176ae2c4b40`（与 v241-C 档一致）。
- 启动开关（L9–L23、L48）：`DetailedAnimationTrace=true`、`PanelClipProjection=true`、`PanelClipProjectionShell=separate`、`PanelClipProjectionModeGate=looping`、`IndependentGraph=off`、`NativeQueryProbe=true`、`NativeQueryResourceProbe=true`、`NativeQueryMatrixProbe=false`、`WorldEquipProbe=false`（`WORLD EQUIP probe=off`）、`SourceTimeline=off transient=false node-trace=false graph='' pose-capture=false`、`SourceTransientWatch=false`、`SourcePoseCapture=false`。

## 3. C 组日志详情

- 文件：[CharacterPanel-M2-3a-v241-C-resource-run-20261223.log](CharacterPanel-M2-3a-v241-C-resource-run-20261223.log)，3,767,353 B，12,852 行，mtime 2026-12-23 00:46:57，sha256 `d3c5d895d4a3bcdef12e034dafd41b1a96aca82ac9ddb9b83d98fd02feaf37de`。
- 来源：`C:\Users\AmazingBuff\Documents\My Games\Skyrim Special Edition\SKSE\CharacterPanel.log`（原样复制）。
- 单次启动：加载行 00:44:23.635（`CharacterPanel loaded`，L2）；设置行 00:45:18.769；首个请求 00:46:06.190（`request=1 reason='panel-open'`）；首条 `ANIMATION` 行 00:46:06.190；共 8 次面板开/关（revision 1–16）；末尾行 00:46:57.469（L12852）`ANIMATION actor=00000014 request=21 lifetime reset`。日志无 save / exit / unload / shutdown 行。
- 请求号范围 `request=1..21`（共 21 个请求；`request=0` 仅出现在 `accepted-request=0` / `subject-request=0` 等字段值中，不是独立请求）。

### 3.1 事件计数（全文）

| 记录族 | 数量 | 细分 |
| --- | --- | --- |
| `ANIMATION NATIVE QUERY` | 50 | `phase=intent` 26（全部 `skipped=no-transition`）、`phase=condition-sources` 8、`phase=virtual-context` 8、`phase=default-object` 8 |
| `ANIMATION NATIVE RESOURCE` | 379 | `phase=result` 8、`phase=diag` 8、`phase=project-record` 362、`phase=project-dump` 1 |
| `segment-filter` | 0 | — |
| `matrix-summary` | 0 | — |
| `matrix skipped` | 0 | `NativeQueryMatrixProbe=false`，无矩阵输出 |
| `outcome=exception` | 0 | — |
| `[E]` | 0 | — |
| `[W]` | 16 | Studio lights 2 条；DAC native rule/spell 13 条（FootRight、HitFrame、MCO_WinOpen、Reverse_On、SBF_BlockStart、SBF_NormalAttackStop、SBF_PowerAttackStop 各 1，Exhaustion State 4，Exhaustion State Dispell 1，Exhaustion State Check 1）；SCOPY PARK 1 条 |

### 3.2 `phase=project-dump`（L763）

```
[00:46:08.783] [ 672 ] [I] ANIMATION NATIVE RESOURCE actor=00000014 request=2 phase=project-dump project='DefaultFemale' records=362 dumped=362 partial=1 truncated=true reason=partial-row
```

`phase=project-record` 362 行（row=0..361）：361 行 `truncated=false`，仅 row=0 `truncated=true`（`names=1 events=[?] params=0 ranges=[] flag80=4`，无有效事件名）；`partial=1 truncated=true` 与 row=0 对应。表格覆盖完整性因此不能视为通过。

### 3.3 `phase=result`（8 条，全部 `queried=false`、`count=0`、`ids=[]`）

| 请求 | 行号 | 事件 | dobj | queried | count |
| --- | --- | --- | --- | --- | --- |
| 2 | L399 | `Unequip` | 68 | false | 0 |
| 3 | L1105 | `WeapEquip` | 67 | false | 0 |
| 5 | L1781 | `Unequip` | 68 | false | 0 |
| 7 | L2354 | `WeapOutLeftReplaceForceEquip` | 81 | false | 0 |
| 9 | L4169 | `WeapEquip` | 67 | false | 0 |
| 10 | L5631 | `Unequip` | 68 | false | 0 |
| 11 | L7027 | `WeapEquip` | 67 | false | 0 |
| 13 | L8621 | `Unequip` | 68 | false | 0 |

`queried=true` 条目 0 条；无任何返回资源 ID。

### 3.4 `phase=diag`（8 条）

全部 `filter=empty`、`event-source=both`、`project='DefaultFemale'`、`map-hit=true`、`records=362`、`record-ptr=0x0`、`record-hit=false`、`slot-found=true`、`reason=ok`（dobj 分布：67/68/81，与 8 条 `phase=result` 对应）。

## 4. 归档文件清单

| 文件 | 大小（B） | mtime | sha256 |
| --- | ---: | --- | --- |
| [CharacterPanel-M2-3a-v241-C-resource-run-20261223.log](CharacterPanel-M2-3a-v241-C-resource-run-20261223.log) | 3,767,353 | 2026-12-23 00:46:57 | `d3c5d895d4a3bcdef12e034dafd41b1a96aca82ac9ddb9b83d98fd02feaf37de` |
| [CharacterPanel.v241-A.ini](CharacterPanel.v241-A.ini) | 19,502 | 2026-12-23 00:17:00 | `8177a5ba5e00cf7c7aee86dd4c455a3deb9de2911753c333f22799c3fe237b1e` |
| [CharacterPanel.v241-B.ini](CharacterPanel.v241-B.ini) | 19,529 | 2026-12-23 00:29:18 | `264d067788ecfd2771a7d1b214c146a74a0087816a70d2a99628d0dd5b259cfe` |
| [CharacterPanel.v241-C.ini](CharacterPanel.v241-C.ini) | 19,535 | 2026-12-23 00:40:54 | `6695f79a385c651f8cc8f4048e7b345105a08d2ecf192e3b8edb7176ae2c4b40` |
| [CharacterPanel.v241-D.ini](CharacterPanel.v241-D.ini) | 20,705 | 2026-12-22 22:41:25 | `25a50b24d058c442df93e8d60be1417b07714530a979b3077d02597bbad3ac16` |

## 5. 结论与下一步

- 档案事实：C 组已单次采集（2026-12-23 00:44:23–00:46:57，`request=1..21`），`phase=result` 8 条全部 `queried=false count=0`，`phase=project-dump` 标记 `partial=1 truncated=true reason=partial-row`；A/B/D 三组日志原件已被覆盖，只有完整性检查记录与 INI 档。
- 数据局限：A/B/D 日志缺失；C 组项目表 dump 因 row=0 空事件名被标为 partial/truncated；本轮不产生业务判定（无资源命中，也不能据此断言表内事件覆盖）。
- 下一步：按 [v241 分组复测](../../testing.md#v241) 重采 A/B/C/D（至少 A/B/D；若需业务判定，C 也需重采，并确认 `partial=0`、`truncated=false`、行号连续）。每组切换配置前先备份当天日志与 INI，避免被下一次启动覆盖后再汇总。
