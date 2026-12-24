# v241 原生查询 · AE 1.6.1170 WinDbg 非侵入式指令采集归档（2026-12-24/25）

对应代码 `f37fd54`（`fix(native-query): separate panel intent and compare mounted filters (v241)`）。按 [WinDbg 指令采集](../../testing.md#windbg)的步骤，在 AE 1.6.1170 实机上对 8 个原生查询相关函数做 Noninvasive 只读反汇编，共两次采集：run1 仅 8 个主段；run2 补齐 4 个 ext 段和 12 个 callee 段。

**范围与限制**：本归档只保存 WinDbg 反汇编日志原文、条件档 INI 和一份未执行的命令草稿，**不做业务结论**（不判读查询命中、过滤器语义、资源 ID 或运行时分支）。地址仅对下表列出的 EXE 版本与 SHA-256 有效；未归档 EXE、完整进程转储或存档。

## 1. 环境与身份

| 项 | 值 |
| --- | --- |
| 游戏 EXE | `E:\SteamLibrary\steamapps\common\Skyrim Special Edition\SkyrimSE.exe`，37,157,144 B，文件/产品版本 `1.6.1170.0`，SHA-256 `c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9` |
| 模块基址（两次相同） | SkyrimSE ``00007ff6`806b0000``–``00007ff6`83f20000``，ImageSize `0x03870000`，Timestamp `2024-01-16 11:15:33`（`65A5F4D5`） |
| 插件构建 | v241，commit `f37fd54`；构建标识 `CharacterPanel-scenegraph-v239-left-spell-arm-layer-20261219-f37fd547c6-cl94faaed0c6-20261222T142114Z`（与 [v241 归档](../native-query-onsite-v241-20261223/README.md)相同；WinDbg 日志正文本身不记录构建标识） |
| 部署 INI | `CharacterPanel.v241-windbg.ini`，19,676 B / 275 行，sha256 `13a1c38c2b3fb67f5d73fb7ddb88020110ff05c5abc848963c2de6d6886b05fc`；部署位 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\CharacterPanel.ini` 同 sha256（mtime 2026-12-24 23:21:17） |
| WinDbg | `C:\Program Files (x86)\Windows Kits\10\Debuggers\x64\windbg.exe`，版本 `10.0.17763.132`；Noninvasive（`-pv`）附加；只执行 `lmvm SkyrimSE`、`lm m CharacterPanel`、`.echo`、`u` 反汇编与 `.logopen`/`.logclose`；无断点、`g`、单步、内存写入或寄存器修改 |

条件档关键开关（[CharacterPanel.v241-windbg.ini](CharacterPanel.v241-windbg.ini) 实测）：`DetailedAnimationTrace=true`、`PanelClipProjection=true`、`PanelClipProjectionShell=separate`、`PanelClipProjectionModeGate=looping`、`IndependentGraph=off`、`SourceTimeline=off`、`SourcePoseCapture=false`、`SourceTransientWatch=false`、`ClipActivateWatch=false`、`WorldEquipProbe=false`、`NativeQueryProbe=false`、`NativeQueryResourceProbe=false`、`NativeQueryMatrixProbe=false`、`SourceNodeTrace=false`。该档基于 02-panel，只把 WinDbg 采集需要关闭的探针关掉。

**未记录的条件**：MO2 配置名、具体测试存档名、面板开闭/待机/拔刀状态、游戏内时间与加载顺序均未随本次采集记录（WinDbg 日志不含游戏状态行，本次也没有归档 PlayerPanel 运行日志）。仅能确认采集时部署位使用的是上述条件档（探针关闭）。日志文件名中的进程/时间字段为 `.logopen /t` 自动生成；PID 来自采集时的进程核对，不在日志正文中。

## 2. 两次采集记录

| 采集 | 时间（本地） | 游戏 PID | 归档日志 | 大小 / 行数 / sha256 | 执行方式 | 结果与异常 |
| --- | --- | --- | --- | --- | --- | --- |
| run1 | 2026-12-24 23:34:51–23:34:54（mtime 23:34:54.861） | 11432（23:26:41 启动） | [PlayerPanel-AE1170-run1-20261224_23-34-51.log](PlayerPanel-AE1170-run1-20261224_23-34-51.log) | 55,829 B / 906 行 / `b294d662e9e8645eaf041c4af0b2459d1603c2511e1980c3ca2c2c4a06f38472` | 日志首行 `Opened log file`，无 `0:000>` 命令回显；命令块末尾**未含 `qd`** | 8 个主段共 856 条指令，`PP_CAPTURE_END` 在 L905，末行 `Closing open log file`（L906）；windbg 结束后造成 SkyrimSE PID 11432 挂起（Responding=False），随后由用户手动重启 |
| run2 | 2026-12-25 00:29:00.337–00:29:22.879（mtime 00:29:22.879） | 20124（用户重启后） | [PlayerPanel-AE1170-run2-20261225_00-29-00.log](PlayerPanel-AE1170-run2-20261225_00-29-00.log) | 223,209 B / 4,086 行 / `f3f23d4fd74a120be67e43f318fbad455ed645267faf89fe476b9d87688e92c8` | `-cf`/`-c` 批处理未按预期工作，改为 WinDbg UI 命令输入控件逐条执行只读命令（53 条 `0:000>` 回显），末尾 `.logclose` 后在 UI 输入 `qd` | 24 个段共 3,951 条指令（8 主段 856 + 4 ext 段 655 + 12 callee 段 2,440），`PP_CAPTURE_END` 在 L4083/L4084；`qd` 后游戏恢复并保持运行（PID 20124 Responding=True、CPU 正常增长、Suspended 0）；1 处 `???`（L2843，见 §3.5） |

原文件名与归档名对应（内容未改，仅复制）：

- `C:\PPTrace\PlayerPanel-AE1170_1e30_2026-12-24_23-34-51-225.txt` → `PlayerPanel-AE1170-run1-20261224_23-34-51.log`
- `C:\PPTrace\PlayerPanel-AE1170_56b8_2026-12-25_00-29-00-336.txt` → `PlayerPanel-AE1170-run2-20261225_00-29-00.log`

两份原件均为 CRLF、无裸 LF；归档采用 `.log` 扩展名以匹配仓库 `.gitattributes` 的 `docs/diagnostics/**/*.log -text whitespace=cr-at-eol,-blank-at-eof`，保证 Git blob 与原件逐字节一致（`git cat-file blob` 的 sha256 与源一致）。

## 3. 内容清单

### 3.1 8 个主段（两次日志逐行相同）

两次采集的 8 个主段指令文本逐行一致（同一 EXE 镜像与模块基址），合计 856 条指令。双行号列为 `run2` / `run1` 日志中的段标题起始行。

| 段（AE ID / 名称） | 实际打印 RVA 范围 | 指令数 | 末条指令 | 段标题行（run2 / run1） |
| --- | --- | ---: | --- | --- |
| AE 32633 filter | `0x53C320..0x53C524` | 151 | `ret`（`0x53C524`） | L35 / L31 |
| AE 32665 project lookup | `0x53D570..0x53D633` | 56 | `jmp SkyrimSE+0x53d5d8` | L192 / L186 |
| AE 32628 query wrapper | `0x53C080..0x53C0CF` | 22 | `ret`（`0x53C0CF`） | L252 / L244 |
| AE 43625 resource lookup | `0x7C5B00..0x7C5DEF` | 182 | `jmp SkyrimSE+0x7c5b63` | L278 / L268 |
| AE 43645 event resolution | `0x7C66B0..0x7C6825` | 81 | `jmp SkyrimSE+0x7c6707` | L464 / L452 |
| AE 32660 resource IDs | `0x53D190..0x53D33D` | 112 | `ret`（`0x53D33D`） | L549 / L535 |
| AE 13106 resource consumer | `0x193280..0x19345F` | 122 | `ret`（`0x19345F`） | L665 / L649 |
| AE 63468 load queue | `0xBA8C00..0xBA8DC9` | 130 | `ret`（`0xBA8DC9`） | L791 / L773 |

说明：RVA 为 `u` 实际打印的首、末指令起始地址；[testing.md](../../testing.md#windbg) 的命令末地址为目标范围最后字节，`u` 在指令边界停止（例如 32665 的命令末地址为 `0x53D634`，末条 `jmp` 起于 `0x53D633`，共 2 字节）。

### 3.2 4 个 ext 段（仅 run2）

段标题统一为 `ext (doc end +1 .. +0x201)`，即从主段文档末地址 +1 起再反汇编 0x201 字节；开头为 `int3` 对齐填充，随后为相邻代码/数据。合计 655 条指令。

| 段 | 实际打印 RVA 范围 | 指令数 | 末条指令 | 段标题行 |
| --- | --- | ---: | --- | --- |
| AE 32633 ext | `0x53C525..0x53C723` | 163 | `mov edx,dword ptr [rdi+0Ch]` | L925 |
| AE 32665 ext | `0x53D635..0x53D834` | 149 | `lea rdx,[rsp+30h]` | L1092 |
| AE 43625 ext | `0x7C5DF4..0x7C5FF4` | 156 | `mov dword ptr [rax-20h],0` | L1245 |
| AE 43645 ext | `0x7C682A..0x7C6A2A` | 187 | `ret`（`0x7C6A2A`） | L1405 |

### 3.3 12 个 callee 段（仅 run2）

段标题给出 callee 入口 RVA 与来源主段名称；合计 2,440 条指令。每段末尾均取自 `u` 返回的指令行（部分区间跨过 `int3` 填充或相邻函数入口，计数不等于单个函数长度）。

| callee 段（入口 RVA） | 来源（主段） | 实际打印 RVA 范围 | 指令数 | 区间内首条 `ret` |
| --- | --- | --- | ---: | --- |
| `0xCEC9C0` | 32633 filter | `0xCEC9C0..0xCECBBF` | 159 | `0xCEC9D0` |
| `0xBB6AA0` | 32633 filter | `0xBB6AA0..0xBB6C9E` | 197 | `0xBB6B3A` |
| `0xCC8460` | 32665 project lookup | `0xCC8460..0xCC865D` | 168 | `0xCC8525` |
| `0x179710` | 13106 resource consumer | `0x179710..0x179910` | 215 | `0x179819` |
| `0xCC4680` | 13106 resource consumer | `0xCC4680..0xCC4880` | 483 | `0xCC4680`（段首即 `ret`） |
| `0xCC40C0` | 13106 resource consumer | `0xCC40C0..0xCC42C0` | 504 | 无（段首为 `jmp qword ptr [SkyrimSE+0xcc40c6]`） |
| `0xBA8B30` | 13106 resource consumer | `0xBA8B30..0xBA8C00` | 64 | `0xBA8BA7` |
| `0xCC67E0` | 43625 resource lookup | `0xCC67E0..0xCC69DF` | 208 | `0xCC67E9` |
| `0x6D88F0` | 43625 resource lookup | `0x6D88F0..0x6D8900` | 11 | `0x6D88F7` |
| `0x6D8900` | 43625 resource lookup | `0x6D8900..0x6D8A00` | 123 | `0x6D8907` |
| `0x1D1DE0` | 43625 resource lookup | `0x1D1DE0..0x1D1FDC` | 187 | `0x1D1E27` |
| `0x14EF60` | 43625 resource lookup | `0x14EF60..0x14F160` | 121 | `0x14EF9E` |

### 3.4 8 个主段的直接调用目标覆盖情况

8 个主段共出现 43 个不重复的直接 `call SkyrimSE+0x...` 目标：

- 7 个指向另一个主段入口（如 32628 → 32660/32665，32665 → 32633，43625 → 32628/43645，13106 → 43625/63468）；
- 12 个指向 §3.3 的 callee 段入口；
- 2 个落在已捕获的 `0xCC67E0` 区间内（`0xCC6860` 由 43625 调用 1 次；`0xCC6890` 由 43625 调用 2 次、32660 调用 1 次），并非独立段入口，但字节已被该段反汇编覆盖；
- 其余 22 个目标不在任何已捕获的 RVA 区间内（见下表）。

因此 43 个目标中，19 个有对应段入口（7 主段 + 12 callee），2 个字节已覆盖但无独立段，22 个未覆盖。`AE 13106` 的入口 `0x193280` 在已捕获的 24 个段中没有直接 `call` 命中。

| 未捕获目标 RVA | 直接调用点所在主段（次数） |
| --- | --- |
| `0x1EDC70` | 43645（2） |
| `0x1EE240` | 43645（1） |
| `0x1EE360` | 43645（1） |
| `0x3151D0` | 43645（1） |
| `0x65CD10` | 43645（1） |
| `0xBAAA40` | 63468（2） |
| `0xBAB670` | 63468（1） |
| `0xBABBF0` | 63468（1） |
| `0xBABD50` | 63468（1） |
| `0xBAC320` | 63468（1） |
| `0xCC6A80` | 32660（1） |
| `0xCC6B10` | 43625（1）、13106（1） |
| `0xCC7060` | 43625（1）、13106（1） |
| `0xCEC5D0` | 43625（1） |
| `0xCEC680` | 43625（5） |
| `0xCEC740` | 43625（4）、43645（2）、63468（1） |
| `0xCEC820` | 43645（1） |
| `0xD0F380` | 32660（1） |
| `0x153B080` | 43625（1）、43645（1） |
| `0x153B3FC` | 43625（1）、43645（1） |
| `0x153B45C` | 43625（1）、43645（1） |
| `0x1FD6500` | 63468（1） |

以上仅为静态清单归类，不判断各目标函数的作用或运行时会走哪条调用路径。callee 段内部还有大量未再展开的直接调用，未在此统计。

### 3.5 验收项与异常说明

- **模块信息**：两次日志均含 `lmvm SkyrimSE`（路径、版本、ImageSize、Timestamp 与 §1 一致）和 `lm m CharacterPanel`；CharacterPanel 基址 run1 为 `00007ffc`71910000`–`00007ffc`74006000`，run2 为 `00007ffc`73430000`–`00007ffc`75b26000`，均为 `(deferred)`。
- **结束标记**：两份日志均有 `==== PP_CAPTURE_END ====`，末行均为 `Closing open log file <原路径>`（run1 L905/L906；run2 命令回显 L4083、输出 L4084、`.logclose` L4085–L4086）。
- **符号提示**：两次日志在首个 `u` 前都有且仅有两条非致命提示：`*** WARNING: Unable to verify checksum for ...\SkyrimSE.exe`（PE CheckSum 字段为 0）和 `*** ERROR: Module load completed but symbols could not be loaded for ...\SkyrimSE.exe`（未加载符号）；不是读内存失败。
- **读内存检查**：全文无 `Couldn't read`/`read memory` 失败行；run1 无 `???`。run2 仅有 1 处 `???`：L2843 `00007ff6`813740c8 17 ???`，位于 callee `0xCC40C0` 段内。该段起始 `0xCC40C0` 为导入跳转桩 `jmp qword ptr [SkyrimSE+0xcc40c6]`；从 `0xCC40C6` 开始的 8 字节是跳转目标指针（内联数据），`u` 将其中字节按指令解码，`0xCC40C8` 的字节 `0x17` 在 64 位模式下不是合法指令，故显示 `???`——属于反汇编越过跳转桩内联数据边界的解码现象，不是读内存失败。
- **命令回显**：run1 日志无 `0:000>` 提示行（由外部命令块执行）；run2 有 53 条 `0:000>` 提示行（含模块查询、`.echo`、`u`、`.logclose`），与 [testing.md](../../testing.md#windbg) 的操作清单一致。

## 4. 归档文件与原件

| 文件 | 来源 | 大小（B）/ 行数 | mtime（本地） | sha256 |
| --- | --- | --- | --- | --- |
| [PlayerPanel-AE1170-run1-20261224_23-34-51.log](PlayerPanel-AE1170-run1-20261224_23-34-51.log) | `C:\PPTrace\PlayerPanel-AE1170_1e30_2026-12-24_23-34-51-225.txt` | 55,829 / 906 | 2026-12-24 23:34:54.861 | `b294d662e9e8645eaf041c4af0b2459d1603c2511e1980c3ca2c2c4a06f38472` |
| [PlayerPanel-AE1170-run2-20261225_00-29-00.log](PlayerPanel-AE1170-run2-20261225_00-29-00.log) | `C:\PPTrace\PlayerPanel-AE1170_56b8_2026-12-25_00-29-00-336.txt` | 223,209 / 4,086 | 2026-12-25 00:29:22.879 | `f3f23d4fd74a120be67e43f318fbad455ed645267faf89fe476b9d87688e92c8` |
| [PlayerPanel-AE1170-ext-20261225.cmd](PlayerPanel-AE1170-ext-20261225.cmd) | `C:\PPTrace\PlayerPanel-AE1170_ext_20261225.cmd`（**未执行**） | 2,054 / 53 | 2026-12-25 00:13:07.400 | `b6847b76991a5d9271ba5eef6411a976d15fc273977f1dbdd51e834a3ac2d5b9` |
| [CharacterPanel.v241-windbg.ini](CharacterPanel.v241-windbg.ini) | `build/ini-compare/CharacterPanel.v241-windbg.ini`（部署位同 sha256） | 19,676 / 275 | 2026-12-24 23:20:38.602 | `13a1c38c2b3fb67f5d73fb7ddb88020110ff05c5abc848963c2de6d6886b05fc` |
| [.gitattributes](.gitattributes) | 本目录新增的局部属性（仅约束 `*.log` 的空白检查） | 61 / 1 | — | `845b16eea2d86deea1db29a050c8ca59dc588cbc437f456b5c93f0119bc7f825` |

说明：

- 两份 `.log` 与 `.cmd` 的归档副本与源文件逐字节一致（sha256 如上）；`.cmd` 源文件为 LF 换行，`.ini` 源文件为 CRLF（Git `core.autocrlf=true` 下 `.ini` blob 会规范化为 LF，与既有归档 INI 相同；工作树副本 sha256 以本表为准）。
- 本目录 `.gitattributes` 内容为 `*.log -text whitespace=cr-at-eol,-blank-at-eof,-blank-at-eol`：根仓库 `.gitattributes` 已对 `docs/diagnostics/**/*.log` 设 `-text` 保证字节原样，这里额外关闭 `blank-at-eol`，避免 `git diff --check` 将 WinDbg `lm` 输出的行尾空格（如模块列表行）误报为新增空白（这些行是反汇编日志原文的一部分，不能修改）。
- `PlayerPanel-AE1170-ext-20261225.cmd` 是 `C:\PPTrace` 残留的**未执行**脚本：包含 `.logopen /t ...`、`.expr /s masm`、`lmvm SkyrimSE`、`lm m CharacterPanel`、8 个主段、2 个 ext 段（标题与范围与 run2 不同）及 13 个 callee 段命令（其中 `0xCE9C0` 等与 run2 实际 12 段不同），末尾为 `.logclose`、`qd`。经核对，脚本内容均为只读查询/日志命令，无断点、`g`、单步、内存写入或寄存器修改；仅作为过程残留留档，**不是 run2 实际执行的命令文件**。

## 5. 局限与注意

- **地址适用范围**：所有 RVA 只适用于 §1 所列版本 `1.6.1170.0`、SHA-256 `c4342088…33be9` 的 `SkyrimSE.exe`；换 EXE、打补丁或版本更新后地址不可沿用。运行加载基址每次启动可能不同（本次两次恰好同为 `0x7ff6806b0000`），复用时必须按 `模块基址 + RVA` 计算。
- **静态反汇编不等于运行时**：Noninvasive 只读取代码字节；未设断点、未单步、未运行 `g`、未写内存或改寄存器。日志不证明某次换装/面板操作走了哪条分支、调用了哪些函数或返回了什么值；没有采样任何寄存器、栈或对象状态。
- **无业务结论**：本次不包含 PlayerPanel 运行日志、查询结果、资源 ID、截图或动画表现；不能用本归档判定 32633/43625 的过滤器语义、第三参数假设或 3A/3B 结果。相关业务判定仍按 [native-animation-query-feasibility.md](../../native-animation-query-feasibility.md) 与后续 D 组重采流程处理。
- **范围不完整**：只覆盖 8 个主段、4 个 ext 段、12 个 callee 段（共 3,951 条指令）；§3.4 的 22 个主段直接调用目标未落入任何已捕获区间（另 2 个字节已覆盖但无独立段），callee 内部的进一步调用也未展开。`ext`/`callee` 边界按固定字节长度截取，可能包含 `int3` 对齐填充或相邻函数入口（例如 `0xCC4680` 段首为 `ret`，`0x6D88F0` 段末的 `0x6D8900` 是下一段入口），不能把段范围直接当作函数边界。
- **符号与提示**：`SkyrimSE.exe` 无公开符号/PDB，只有 AE ID、RVA 和 `u` 的机器码/助记符；`Unable to verify checksum` 与 `symbols could not be loaded` 提示已在 §3.5 解释，`0xCC40C8` 的 `???` 亦为导入跳转桩内联数据解码，不是采集失败。
- **挂起事故**：run1 因命令块缺少 `qd`，采集结束/WinDbg 退出方式导致 SkyrimSE PID 11432 挂起（Responding=False），用户手动重启；run2 在 UI 中输入 `qd` 后 PID 20124 恢复并保持运行。本归档不声称 run1 挂起对游戏进程状态没有后续影响；未归档任何转储或存档。
- **未记录信息**：MO2 配置名、存档名、面板开闭/待机/拔刀等游戏内状态未记录（见 §1）；INI 副本反映 2026-12-24 23:20–23:21 的部署状态，之后是否变动未跟踪；未归档 EXE、进程转储、截图或存档。
