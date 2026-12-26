# 引擎 `63595`（Prospective Event Clips 预测遍历）语义定稿（v247 补充审计）

> 本文补充 v247 上机（`C-3B-PRIV-CTX v1`）之后，对 AE 1.6.1170 解包镜像的 `REL::ID(63595)` 调用链做的指令级语义定稿。
> 目的：纠正此前多轮审计在 `.pdata` 函数边界、`playbackSpeed`/`weight` 字段名、内层状态机穿透方式、selector 越界处理上的误读，给 v248 预注册契约（`C-3B-WREF v1`）提供可核对的依据。
> 所有 RVA 均相对 ImageBase `0x140000000`（`VA = RVA + 0x140000000`）。反汇编脚本输出的地址列为 RVA。

## 0. 逆向工具链与 REA 使用记录

- **目标镜像**：`build/g1-audit-20261023/SkyrimSE.original.exe.unpacked.exe`，大小 `36,950,016` B，SHA-256 `843823c115dbc56b5e9740350db49170cc4eea013a79513b7fd066deec719a2b`（解包后 AE 1.6.1170 镜像；未解包的 `SkyrimSE.original.exe` 不可混用）。
- **REA（`rea-agents` 7.2.0）实际使用**：
  - `open_binary`：成功绑定上述解包镜像（PE32+ / x86_64，会话保持打开）。
  - `mcp__rea__inspect_pe_unwind_ranges`：正常可用，权威解析 `.pdata`（RVA `0x35f2000`、大小 `1,440,960` B，完整 `120,080` 条：`92,099` 条 primary、`27,981` 条 chained，0 条 issue）。该工具直接纠正了此前的多处跨函数拼接误读。
  - 本机 REA 的反汇编/伪代码函数接口（`analyze_function`、`read_function_instructions`、`procedure_assembly`、`xrefs` 等）依赖 Ghidra / IDA / Hopper / Kuna / rizin provider。实测 `binary_session` 显示：Ghidra `not_configured`、IDA `not_configured`、Hopper 与 Kuna `unsupported_host`（Windows），本机无 rizin。Ghidra 要求 JDK 25+ 与 Ghidra ≥12.2（本机仅有 `C:\Program Files\Java\jdk-18.0.2.1`），未擅自安装任何外部引擎。
  - REA `inspect_with_objdump` 可用（后端 `C:\env\mingw64\bin\objdump.EXE`），但其 `disassemble` 仅支持按符号或从头线性输出，不支持 `--start-address/--stop-address`，不适合切取大 RVA 中段。
  - **精确指令解码补充**：在 REA `.pdata` 边界约束下，用已安装的 Capstone 5.0.7 配合仓库 `build/g1-audit-20261023/disasm_func.py`（`bytes_at(rva,size)` 与 `id2rva`/`names` 符号注释）及 `llvm-objdump --start-address/--stop-address` 做精确指令解码，并用 `pefile` 交叉核对每个函数的 `.pdata` `RUNTIME_FUNCTION` 边界（含 chained unwind 片段）。

### 0.1 `.pdata` 边界核验纠正的关键函数范围

| RVA 区间 | ID / 角色 | 边界说明（纠正前误读） |
|---|---|---|
| `0xBB31B0..0xBB3362` | `63595` | 完整函数（0x1B2 字节） |
| `0xBC32D0..0xBC3334` | `63859` | 完整包装函数，构造 functor/参数后调 `65232` |
| `0xC28AF0..0xC28CAB` | `65232` | 完整包装函数，构造 `hkbContext` 与 `meta`，调 `65237` |
| `0xC28F30..0xC29FCA` | `65237` | 递归遍历主体（0x109A 字节） |
| `0xBC7080..0xBC72D2` | functor vtable slot 6 | 状态机 transition 遍历入口 |
| `0xBC72E0..0xBC744A` | functor vtable slot 5（`+0x28`） | 输出记录回调（把命中 clip 追加进输出数组） |
| `0xBC8260..0xBC8685` | ID `63945` | 状态机候选 transition 收集包装 |
| `0xADB6C0..0xADC326` | ID `59381` | 当前状态/通配 transition 收集与优先级合并（0xC66 字节） |
| `0xADB320..0xADB37D` + 延续段 `0xADB37D..0xADB6AD` | `0xADB320` 函数体 | `0xADB37D` 指令为 `mov qword ptr [rsp+0x38], rbp`（保存寄存器，属同函数无独立 unwind 的延续段），**不是函数边界**！此前从 `0xADB380` 起始线性解码导致首条错位成 `and al, 0x38`，把循环内栈参偏移读错 |
| `0xAC1660..0xAC16C5` + 延续段 `0xAC16C5..0xAC1728` | ID `58522` `SyncBindings` | `0xAC16C5` 保存 `rbx` 后循环同步 `variableBindings`（条目步长 `0x28`），至 `0xAC1727 ret` 结束 |
| `0xADE960..0xADEC91` | ID `59405` | 由 5 个 `.pdata` 片段组成：`0xADE960..0xADE97D`、`0xADE97D..0xADE9EC`、`0xADE9EC..0xADEAC2`、`0xADEAC2..0xADEB5A`、`0xADEB5A..0xADEC91`。它是**状态机起始状态解析器** |

---

## 1. 入口与事件名解析（`63595`：`0xBB31B0..0xBB3362`）

函数签名（与项目 `panel_clip_projection.cpp` 的 `PredictOnGraph` 一致）：

```cpp
bool predict(RE::BShkbAnimationGraph* graph,             // rcx -> r15
             RE::BSScrapArray<RE::BSFixedString>* names, // rdx -> r14
             RE::BSScrapArray<ClipRecord>* out);         // r8  -> r13
```

- 前置条件：`graph->projectDBData`（`graph + 0x200`）非空（`0xBB31E3 cmp qword ptr [rcx+0x200], 0`），否则返回 `false`（`r12b = 0`）。
- 事件名→eventId 映射（`0xBB3244..0xBB3302`）：
  - 对每个输入 `BSFixedString`（字符串指针取 `& ~1` 后哈希），在 `projectDBData` 的哈希表中查找：`0xBB327B mov rdx, qword ptr [rbx+0xC8]`（表数据指针；掩码在 `[rbx+0xAC]`、空哨兵在 `[rbx+0xB8]`。注：`CommonLibSSE` 的 `ProjectDBData` 头中字段注释标在 `+0x70/+0xA0/+0xD0`，而 63595 哈希查找指令读的是 `+0xC8`/`+0xAC`/`+0xB8`——以指令偏移为准）。查找使用 `(key >> 4) * 0x9e3779b1` 桶散列加线性开放寻址（`0xBB3287..0xBB32B9`）。命中则从 `[slot+8]` 取出 `int32` 事件 id 追加进局部 `int32` 数组。
  - **仅当解析出的 id 数量严格等于输入事件名数量**（`0xBB3309 cmp eax, dword ptr [rbp-0x10]; jne 0xBB3325` 跳过调用并返回 `false`）才继续。未映射的事件名导致 63595 直接拒绝（返回 `false`）。
- 调用 `63859`（`0xBB330E..0xBB331C`）：
  - `lea rcx, [r15+0xC0]` → `rcx = &graph->characterInstance`（`hkbCharacter*`）；
  - `rdx` = 局部解析出的 `int32` eventId 数组容器地址；
  - `r8` = 原始第 3 参 `out`（`r13`）。
  - 返回值取 `63859` 的 `al`（`0xBB3321 movzx r12d, al`）。

---

## 2. functor/adapter、`hkbContext` 与参数传递链（`63859` → `65232` → `65237` → slot 6）

### 2.1 `63859`（`0xBC32D0..0xBC3334`）

设入口 `r11 = rsp`（`sub rsp, 0x68` 之前）：

- 检查 `[rcx+0x58] != 0`（`hkbCharacter::behaviorGraph` 非空，见 `hkbCharacter.h` `behaviorGraph` 偏移 `+0x58`）。
- 构造 **functor 对象 `F` 位于 `r11-0x30`**（32 字节）：
  - `F+0x00` = vtable RVA `0x1989360`（由 `.rdata` 指针表实读）：
    - slot 0 (`+0x00`)：`0xBC7650`（析构/删除器）；
    - slot 1..4 (`+0x08/+0x10/+0x18/+0x20`)：`0xC28AE0` / `0xC28AD0` / `0xC28AC0` / `0xC28AB0`，函数体均为 `mov al, 1; ret` 空桩；
    - **slot 5 (`+0x28`)：`0xBC72E0`（输出记录回调）**；
    - **slot 6 (`+0x30`)：`0xBC7080`（状态机 transition 遍历）**。
  - `F+0x08` = `out`（输出数组包装指针，`0xBC32E6 mov [r11-0x28], r8`；记录回调 `0xBC72E0` 中 `0xBC738D mov rbx, [rdi+8]` 读到的也是这个 `out` 输出对象）。
  - `F+0x10` = `eventIds` 数组容器指针（`0xBC32F5 mov [r11-0x20], rdx`）。
  - `F+0x18`（`dword`）= `0`（当前消费的 eventId 下标 `currentIdx`）。
  - `F+0x1C`（`byte`）= `0`（已命中 transition 标志）。
- 调用 `65232`（`0xBC3322`）：`rcx = r11-0x40`（`[r11-0x40]` 处的上下文/配置块），`rdx` = 原 `rcx` = `&graph->characterInstance`（`hkbCharacter*`，`0xBC331B mov rdx, rcx`），`r8` = `&F`（`r11-0x30`）；`63859` 在 `r11-0x3C` 写入常量 `0x10101`（`0xBC330F`）与 `r11-0x40` 区域的若干 `1`/`0` 字节，共同构成 `65237` 分派时读取 `[r14+4..0xB]` 的标志块（其中 `byte[+9] = 0`、`byte[+4] = 1`、`byte[+5] = 1`、`byte[+6] = 1`）。

### 2.2 `65232`（`0xC28AF0..0xC28CAB`）构造 `hkbContext` 与 `meta`

- `0xC28B11..0xC28B14` 保存参数：`rsi = rcx`（配置块指针），`rbx = rdx`（`hkbCharacter*`），`rbp = r8`（`functor F`）。
- `0xC28B25..0xC28B29` 调 ID `58315`（`0xAB0A60`）在 `rsp+0x80` 构造 **`RE::hkbContext`**（`ctx`）：`ctx` 对应传入的私有壳 `character`，`ctx+0x08 = behavior` 对应 `character->behaviorGraph`（`[rbx+0x58]`）。**`hkbContext` 布局：`+0x00` `character`、`+0x08` `behavior`、`+0x18` `eventQueue`。** 由于传入的是私有壳 `characterInstance`，后续 `condition->IsTrue` 与 `SyncBindings` 读取的都是**私有壳 `behaviorGraph->variableValueSet` words**。
- `meta`（位于 `rsp+0x30`，作为第 5 栈参传给 `65237`）初值：
  - `meta+0`（float）：`1.0f`（`0xC28B3E`）→ 对应输出记录 `+0x0C`（日志 `f1=`）。
  - `meta+4`（float）：`1.0f`（`0xC28B46`）→ 对应输出记录 `+0x10`（日志 `f2=`）。
  - `meta+8`（uint16）：`0`（`0xC28B5A`），已穿过 transition 计数/深度标记。
  - `meta+0xA`（uint16）：`0`（`0xC28B5B`），源 stateID 提示。
- 预算保护（`0xC28B61..0xC28BD3`）：读取 `character->behaviorGraph->numStaticNodes`（`rdi = [rbx+0x58]`），按 `0.04f`（`ctx+9 != 0` 时 `1.0f`）缩放并换算为 2 的幂预算写入 `[rsp+0x4C]`。
- `0xC28C6C..0xC28C91` 调用 `65237`：
  - `rcx` = `lea [rsp+0x80]`（`hkbContext*`）；
  - `rdx` = `rsi`（配置块指针）；
  - `r8` = `rbp`（functor `F`）；
  - `r9` = `rdi`（顶层 `hkbGenerator*`）；
  - 栈参 `[rsp+0x20]` = `&meta`（`rsp+0x30`），`[rsp+0x28]` = `&遍历集合状态`（`rsp+0x40`）。

### 2.3 `65237` 调用 functor slot 6 的参数（闭环确认）

`65237` prologue（`0xC28F6F..0xC28F78`）：

- `rbx = r9`（当前 `hkbGenerator*` 节点，类型为 SM 时即 `hkbStateMachine*`）；
- `r12 = r8`（functor `F`）；
- `r14 = rdx`（配置块指针，分派时读 `[r14+4..0xB]` 标志字节）；
- `rsi = rcx`（**`hkbContext*`**）；
- `r13` = `meta*`（第 5 栈参，经 `[rbp+0x70]` 读取）。

在 `hkbStateMachine` 分支 `0xC2939A..0xC293A6` 调用 slot 6（`call qword ptr [rax+0x30]`，即 `0xBC7080`）：

- `rcx = r12`（functor `F`）、`rdx = rsi`（**`hkbContext*`**）、`r8 = rbx`（SM 节点）、`r9 = r13`（`meta*`），栈参 `[rsp+0x20]` = `&局部候选队列`（`rbp-0x60`）。
- `0xBC7080` 保存参数：`r14 = rcx`（functor `F`）、`r15 = rdx`（`hkbContext*`）、`rbx = r8`（SM）、`rsi = r9`（`meta*`）。
- `0xBC7080` 调 `0xBC8260`（`0xBC7155..0xBC715B`）：`rcx = r15`（**`hkbContext*`**）、`rdx = rbx`（SM）、`r8d = stateHint`、`r9d = eventId`、`[rsp+0x20]` = 候选输出列表。
- 故 `0xBC8260` 内：`r14 = rcx`（**`hkbContext*`**）、`rbx = rdx`（SM）、`esi = r8d`（`stateHint`）、`edi = r9d`（`eventId`）。
- 验证 `0xBC8366`：`mov rax, [r14+8]` = `ctx->behavior`（`hkbBehaviorGraph*`），`mov rcx, [rax+0xB8]` = `behaviorGraph->eventIDMap`（`hkbBehaviorGraph.h` 中 `eventIDMap` 偏移恰为 `0xB8`）。
- 同理 `0xBC832A` 的 `SyncBindings` 调用：`rcx = rbx`（SM）、`rdx = r14`（`hkbContext*`）、`r8b = 0`。

---

## 3. 输出记录（0x20 字节）真实字段语义与标签勘误

记录回调 `0xBC72E0`（functor slot 5，`+0x28`）反汇编铁证：

- **写入门控**（`0xBC7315` 与 `0xBC7320`）：
  - `cmp word ptr [rcx+8], 0; je 0xBC7423` → `word [meta+8]` 必须为**非 0**；
  - `cmp byte ptr [rdi+0x1C], 0; je 0xBC7423` → `functor->byte[+0x1C]`（已命中 transition 标志）必须为 **1**。
  - **含义**：只有当遍历已经穿过至少一条状态机 transition（事件推进到了新状态）时，经过的 `hkbClipGenerator` 才会被记录。起点 S0 的当前待机片段不会被写入——这在引擎结构上支撑了可行性文档 §3B 的「预测与当前待机可区分」（最终仍需 W1/W2 实测印证）。
- **字段写入顺序**（`0xBC732A..0xBC7412`）：

| 字节偏移 | 引擎来源（指令） | 含义 | 项目代码字段名（`panel_clip_projection.cpp:1185`） | 日志字段名 |
|---|---|---|---|---|
| `+0x00` (8B) | `BSFixedString(clip->name)`（`0xBC7345` 读 `[r9+0x38]` `& ~1`，`0xBC736A` 调 `69161` 构造） | **片段节点名**（如 `1HM_Unequip`；注意不是 `.hkx` 路径，`DG_1hmEquip` 节点名对应 `1HM_Equip.hkx`） | `name` | `name` |
| `+0x08` (float) | `0xBC735F movss xmm6, [r9+0x64]` → `0xBC736F movss [rsp+0x40], xmm6` | **`clip->playbackSpeed`（`+0x64`）= 播放速度！正放为 `+1.0`，倒放为负值** | `weight`（历史误命名） | `weight`（**必须按 `playbackSpeed` 解读！**） |
| `+0x0C` (float) | `0xBC735B movss xmm7, [rcx]`（`rcx = meta`）→ `0xBC7375` | `meta+0` 路径主权重（初值 `1.0f`；Blender 分支乘子权重） | `f1` | `f1` |
| `+0x10` (float) | `0xBC7355 movss xmm8, [rcx+4]`（`meta+4`）→ `0xBC737B` | `meta+4` 次级权重（初值 `1.0f`；`0xBC7080` 命中 transition 时 `0xBC7168` 写 `1.0f`，部分分支清零，实测 `1HM_Unequip` 为 `0.0`、`DG_1hmEquip` 为 `1.0`） | `f2` | `f2` |
| `+0x14` (float) | `0xBC732E..0xBC7340`：`rax=[r9+0x88]`（`clip->animationControl`），非空取 `[rax+0x10]`（`hkaAnimationControl::localTime`）加 `xmm2` 偏移 | **预测播放的起始 localTime 偏移**（当前 `animationControl->localTime + 偏移`，63595 默认 `xmm2` 为 `0`）。**不是片段时长**！ | `time_offset` | `f3` |
| `+0x18` (uint8) | `0xBC734D test byte ptr [r9+0x73], 4; seta bl`（`clip->flags` 在 `+0x73`） | `bool((clip->flags & 0x04) != 0)` | `flag` | `b0` |

- **兼容性约定**：为不破坏既有离线解析脚本，v248 保持 `weight/f1/f2/f3/b0` 日志字段名不变，但**所有方向判据必须使用 `weight`（即 `playbackSpeed`）的符号**（`>0` 正放、`<0` 倒放、不得为 0），**严禁把 `f3` 当时长、把 `weight` 当权重**。

---

## 4. 状态机 transition 遍历链：`0xBC7080` → `0xBC8260` → `0xADB6C0` → `0xADB320` 函数体

### 4.1 `0xBC7080`（slot 6，`0xBC7080..0xBC72D2`）

- 入口前置（`0xBC70BD..0xBC70D3`）：若 `byte [functor+0x1C] != 0` 或 `dword [functor+0x18] (currentIdx) >= [eventIds+0x18] (count)`，直接返回 `false`（`dil = 0`）。
- 源 stateID 提示 `r8d`（`0xBC7128..0xBC7136`）：`word [meta+8] == 0` 时 `r8d = -1`；否则 `r8d = (uint16)word [meta+0xA]`。
- 本次请求的 eventId（`0xBC713C..0xBC7151`）：`r9d = dword [ [functor+0x10] + 4*currentIdx ]`。
- 调 `0xBC8260`（`0xBC715B`）：若返回 `al == 0` 跳 `0xBC728C` 清理并返回 `false`。
- 若返回 `al != 0`（候选非空）：
  - `0xBC7168 mov dword ptr [rsi+4], 0x3f800000`：置 `meta+4 = 1.0f`（记录 `f2` 来源之一）；
  - `inc dword ptr [functor+0x18]`（`0xBC716F`）：`currentIdx` 前进 1；
  - 遍历候选条目（每条目 `24` 字节）：
    - **当 `currentIdx == eventIds.count`**（事件全部消耗）：置 `byte [functor+0x1C] = 1`（`0xBC719D`）；对候选取目标状态 index（`0xADA660`）并读 `sm->states[idx]->generator`（`StateInfo+0x58`），非空则调 `0xBC5530`（ID `63877`）把 `(sm, generator, priority=0)` 加入候选队列（`0xBC71E6`），置 `dil = 1`。
    - **当 `currentIdx != eventIds.count`**（还有后续事件）：拷贝局部 `meta` 并更新源状态提示，对每个候选目标 generator 递归调 `call qword ptr [vtable+0x30]`（`0xBC7256`）继续推进。
  - 结束时恢复 `currentIdx`，返回 `dil`。

### 4.2 `0xBC8260`（ID `63945`，`0xBC8260..0xBC8685`）

- 若 `esi`（`stateHint`）`< 0`（`0xBC8314`）：
  - 若 `byte [sm+0x88]`（`isActive`）为 `0`：先调 `SyncBindings(sm, ctx, false)`（`0xAC1660`，`0xBC832A`）；
  - 若 `dword [sm+0xB8]`（`activeTransitions` count）`> 0`：取最后一项的 toStateId（`[ [sm+0xB0] + count*40 - 8 ]`，`0xBC833A..0xBC8345`）；
  - 否则取 `sm->currentStateID`（`mov esi, [rbx+0x80]`，`0xBC834B`）。
  - 用 `0xADA660` 校验该 stateID 存在（不存在则返回 `false`）。
- **源状态取的是 `currentStateID`（或 `activeTransitions` 最后一项）**——这解释了为什么 v247 必须手动改写私有 `Default_Behavior` 的 `currentStateID`（`+0x80`）为武器就绪态：仅写 `startStateID` 或私有变量 words 不会移动 `Default_Behavior` 的出发状态。
- `eventIDMap` 映射（`0xBC8366..0xBC8390`）：若 `eventIDMap`（`ctx->behavior + 0xB8`）非空且 `eventId >= 0`，以 `eventId + 1` 为键、默认值 `r8 = -1` 调 `0xA8C590` 哈希查找，结果覆盖 `edi`（映射 miss 时 `edi = -1`）。
- 调 `0xADB6C0`（`0xBC83B8..0xBC83C4`）：`rcx = sm`、`rdx = r13`（`behaviorGraph`）、`r8d = edi`（映射后 eventId）、`r9d = esi`（源 stateID），栈参 `arg5 = 0`（`[rsp+0x20]`）、`arg6 = 0`（`[rsp+0x28]`）、`arg7 = 1`（`[rsp+0x30]`）、`arg8 = r15`（`[rsp+0x38]`）、`arg9 = r14`（`[rsp+0x40]`，`hkbContext*`）、`arg10 = &列表`（`[rsp+0x48]`）。

### 4.3 `0xADB6C0`（ID `59381`）与 `0xADB320` 函数体（含延续段 `0xADB37D..0xADB6AD`）

- `0xADB6C0` 入口帧布局：`push` 6 个寄存器（`0x30` 字节）后 `lea rbp, [rsp-7]`，`rbp = entry_rsp - 0x3F`（`entry_rsp` 以 `ret` 地址处为基准）。故 `[rbp+0x5F]` = `arg5`、`[rbp+0x67]` = `arg6`、`[rbp+0x6F]` = `arg7`。
- 分支选择（`0xADB72B..0xADB739`）：若映射后 eventId `r13d == -1` 或 `r13d != sm->randomTransitionEventID`（`[sm+0x70]`）→ 跳 `0xADBA28` 标准收集；仅当 `r13d` 恰等于非 `-1` 的 `randomTransitionEventID` 时走 `0xADB73F` 随机 transition 收集。
- 标准收集 `0xADBA28`：先经 `0xADA660` 把源 stateID 转为 `stateIndex`；连调两次 `0xADB320`：
  - 第一趟（`0xADBA7D`）：`r8w = stateIndex`（遍历 `states[stateIndex]->transitions`），`r9d = 映射后 eventId`，`arg5` 透传、`arg6 = 0`（`dil`）、`arg7 = 1`（`sil`）、`arg8` 槽位（`[rsp+0x38]`）`= 0`。
  - 第二趟（`0xADBAC6`）：`r8w = -1`（遍历 `sm+0xA0` `wildcardTransitions`），`r9d = 映射后 eventId`，`[rsp+0x38]` 槽位 `= 1`。
- `0xADB320` 栈槽精确换算（`push rsi/r12/r13` 3×8 + `sub rsp, 0x40`，`rsp_final = rsp_entry - 0x58`；首条 `mov [rsp_entry+0x20], r9d` 保存寄存器 `r9d`）：
  - `[rsp+0x78]`（`rsp_entry+0x20`）= 入口 `r9d` = **映射后 eventId**；
  - `[rsp+0x80]`（`rsp_entry+0x28`）= 调用方 `arg5`（本路径为 `0`）；
  - `[rsp+0x88]`（`rsp_entry+0x30`）= 调用方 `arg6`（本路径 `0`）；
  - `[rsp+0x90]`（`rsp_entry+0x38`）= 调用方 `arg7`（本路径 `1`）。
- `0xADB320` 对 `TransitionInfo` 容器（data 指针 `[容器+0x10]`、count `[容器+0x18]`、步长 `0x48` 字节）逐条过滤：
  - 当 `arg7 == 0` 时才在 `0xADB3F2` 检查 `[entry+0x34]`；本路径 `arg7 = 1` 跳过此步（`0xADB3E8 jne`）；
  - 目标状态 `enable`（`[StateInfo+0x70]`）必须为 `1`（`0xADB402..0xADB41F`）；
  - flags 检查（`0xADB45A..0xADB46E`）：`flags`（`[entry+0x42]`）含 `0x20` 位直接剔除；含 `0x01` 位需满足外层标记；
  - **事件 ID 过滤**（`0xADB474..0xADB4B8`）：`arg6`（`[rsp+0x88]`）为 `0` → 进入事件比较 → `dword [entry+0x30]`（`transition.eventId`）等于传入映射后 eventId 放行；不相等仅特定 `randomTransition`/`flags & 0x40` 分支例外，其余剔除；
  - **条件表达式检查**（`0xADB4E5..0xADB508`）：`condition`（`[entry+0x28]`）非空且 `!(flags & 0x100)` 时 `call [cond_vtable+0x18]`（`IsTrue(hkbContext*)`），返回 `false` 则剔除。`hkbContext` 指向私有壳，因此条件读取的是**私有壳 `variableValueSet` words**。
- `0xADB6C0` 对两趟结果合并（`0xADBBA3..0xADC28E`）：依据 `flags & 0x02`（ignore-from）与 `+0x40` 优先级比较择优（非简单全并集）；第一趟优先、空时取第二趟有效项（`0xADBE67..0xADC296`）。最终候选列表为空时 `0xBC8260` 返回 `false`。

---

## 5. `65237` 分派、映射与「内层状态机兜底穿透」

### 5.1 模板→私有克隆映射 `0xAB3FE0`（ID `58359`）

反汇编 `0xAB3FE0..0xAB4019`：

- 若 `byte [node+0x42] == 2`（`CloneState::kClone`）→ 直接返回 `node`；
- 否则查 `nodeTemplateToCloneMap`（`[rcx+0xE0]`，哈希查找 `0xA8C590`）：查到非空返回 clone；**查不到（含未克隆的目标子树节点）则 `cmove rax, rbx` 返回原节点（共享模板节点）本身**。

### 5.2 取内嵌主/选中子生成器辅助 `0xC29FD0`（ID `65238`）与 `0xADE960`（ID `59405`）

`0xC29FD0(rcx = ctx, rdx = node, r8 = classTypeId, r9b = ctx->byte[+9])`（63595 路径 `ctx->byte[+9] = 0`，故参数内 `r14b = 0`）：

- **`hkbManualSelectorGenerator`（`0xAC3560` 类，`0xC2A070..0xC2A0AD`）**：
  - `r14b == 0` → 先调 `SyncBindings(false)`（`0xAC1660`，`0xC2A088`）；
  - 读 **`selectedGeneratorIndex`：`movsx ecx, byte ptr [rbx+0x58]`（`int8` 有符号字节，偏移 `+0x58`）**；
  - 子项总数 `count = dword [rbx+0x50]`，子指针数组 `generators` 在 `[rbx+0x48]`；
  - **夹取 `idx` 到 `[0, count-1]`**（`selected > count-1` 时取 `count-1`，再 `cmovs` 把负值钳为 `0`）；
  - 返回 `generators[idx]`（`qword [ [rbx+0x48] + 8*idx ]`）。
- **`hkbStateMachine`（`0xAC54E0` 类，`0xC2A027..0xC2A06B`）**：
  - `r14b == 0` → 先调 `SyncBindings(false)`（`0xC2A03F`）；
  - 调 `0xADE960(sm, ctx)` 解析起始/绑定状态 ID（见下），经 `0xADA660` 转 `states` 下标，返回 `states[idx]->generator`（`StateInfo+0x58`）。
- **其它包装类**：`0xAC2A20`（`hkbModifierGenerator` 等）返回 `+0x50` child 并对该 child 调 `SyncBindings(false)`（`0xC2A0D2`）；`0xAC3620`/`0xB93270`/`0xB932A0`/`0xB932D0` 类返回 `+0x50` child；子项数恰为 1 的复合节点通过 `GetChildren` 取首个子项。

**`0xADE960` 起始状态解析器（`0xADE960..0xADEC91`）——不读 `currentStateID (+0x80)`**：

- 若 `nextStartStateIndexOverride`（`sm+0xFC`）`>= 0`：取其 `states[idx]` 的 `stateID`（`+0x68`），并将 `sm+0xFC` 写回 `-1`（消费该 override 字段）；
- 若 `startStateMode`（`sm+0x86`）为 `kChooser`（3）：调 `startStateChooser`（`sm+0x60`）虚函数求值（失败回退 `startStateID`）；
- 若 `startStateMode` 为 `kRandom`（2）：收集 `enable != 0` 的状态并经 `0xADECA0` **随机抽取**（会消耗 PRNG！）；
- 若 `startStateMode` 为 `kSync`（1）且 `syncVariableIndex`（`sm+0x7C`）不为 `-1`：从 `behaviorGraph->variableValueSet`（`graph+0xD8`）的 words（`+0x10`）读取该变量下标的 `dword` 值作为 `stateID`（`0xADEAE7..0xADEB2B`）；
- 默认（`kDefault` 0）取 **`sm->startStateID`（`+0x68`）**（`0xADEB40`）；
- 返回前校验 `stateID` 存在且目标 `StateInfo->enable != 0`，否则记录告警并回退到第一个 `enable != 0` 状态（`0xADEB43..0xADEC79`）。

### 5.3 `65237` 主分派与 SM 兜底穿透（`0xC28F30..0xC29FCA`）

- **Blender（`0xAC3290` 类，`0xC2916E..0xC292B0`）**：当 `word [meta+8] != 0` 且 `ctx->byte[+9] == 0` 时，先对 Blender 调 `SyncBindings(false)` 与 `0xAE8510`，按 `children`（`+0x60`）算子项权重（`0xB09320`），跳过权重 `<= 0`（且 `flags & 8 == 0`）的子项，乘入局部 `meta` 权重后递归 `65237`。
- **`hkbStateMachine`（`0xC29323..0xC295B3`）**：
  - 调 slot 6（`0xBC7080`）枚举 transition（`0xC293A6`）。
  - **命中（`al != 0`）**：遍历产出的 transition 候选目标 generator 递归 `65237`（`0xC29430..0xC2950F`），随后 `0xC29520 mov byte ptr [rsp+0x30], 0` → `0xC29547` 发现标志为 0 → **直接跳 `0xC29F97` 返回，不再展开当前状态子树**。
  - **未命中（`al == 0`）**：跳 `0xC29527`，**`byte [rsp+0x30]` 保持初值 `1`**（`0xC28F8C` 初始化）→ `0xC29547` 不跳转 → 进入**当前状态子树兜底遍历**：
    - `word [meta+8] != 0`（已穿过 transition）时：走 `0xC29557`，调 `0xC29FD0` 取内嵌子 generator（先 `SyncBindings(false)`，再按 `0xADE960` 的 `startStateID` / `syncVariable` 状态取 `StateInfo+0x58`）并递归 `65237`（`0xC29599`）；
    - `word [meta+8] == 0`（尚未穿过 transition）时：走 `0xC29BED` 分支按 `GetNumChildren`（`[vtable+0x40]`）展开子生成器列表并逐个递归。
- **结论**：`63595` 穿过状态机不需要 `DispatchEvent` 或 `Update`——**有匹配 transition 就只走 transition 目标；没有匹配 transition 就回退到该 SM 变量驱动的起始状态（`SyncBindings(false)` 后的 `startStateID` / `syncVariable`）子树继续向下找**。这也完整解释了 v247 的两个设计为何缺一不可：
  - 对顶层 `Default_Behavior` 手动改 `currentStateID` 为 `Weap_Readied_Lean_Blend` 的 stateID：让 `0xBC8260` 的 `1 --144--> 12` transition 能命中（`0xBC8260` 源状态读 `currentStateID`）；
  - 写私有 `iLeftHandType` 等变量 words：让后续内层 SM 在 `0xC29FD0` 的 `SyncBindings(false)` 中更新 `startStateID`（及 selector 的 `selectedGeneratorIndex`），并由 `IsTrue` 条件读取私有 words 筛选 transition。

---

## 6. Selector 选择与 `1HM_Unequip` 的实证对照（含 v247 图码偏差真相）

### 6.1 `1HM_UnequipMSG` 子项布局（`build/v247_0master_dump.txt:8998-9021`）

- 绑定：`selectedGeneratorIndex <- var[60] = iLeftHandType`（`GraphHandType` 图码：empty=0, sword=1, dagger=2, axe=3, mace=4, greatsword=5, two_hand_axe=6, bow=7, staff=8, magic=9, shield=10, torch=11, crossbow=12）；模板默认 `selected = 0`，子项数 `n = 12`：
  - 子项 `0`：`name='1HM_Unequip'`，`animationName = Animations\1HM_Unequip.hkx`；
  - 子项 `1..4`：`name='1HM_Dual_Unequip'`，`animationName` **也是 `Animations\1HM_Unequip.hkx`**（但带左手收刀音效触发器 `1107(SoundPlay.WPNLeftHandSheathe)`）；
  - 子项 `5..11`：全部为 `name='1HM_Unequip'`，`animationName = Animations\1HM_Unequip.hkx`（同一 clip 模板对象被多个索引共享）。
- 同理 `Dag_UnequipMSG`（`var[60] = iLeftHandType`）子项 `0` 与 `5..11` 是 `Dag_Unequip`、`1..4` 是 `Dag_Dual_Unequip`；`Axe_UnequipMSG` 同构。

### 6.2 对 v247 结果的真实解释（纠正此前「未同步读默认 0」的猜测）

- 由于 `0xC29FD0` 对映射后的 MSG **先调 `SyncBindings(false)` 再读 `selectedGeneratorIndex`**，且未克隆模板节点也会被 `SyncBindings` 直接写入成员：
  - **v247 把 597 码 `12` 写入私有 `iLeftHandType`**：若遍历到达 `1HM_UnequipMSG`，引擎把私有 word `12` 同步进 `selectedGeneratorIndex`，随后被夹取到 `min(12, count-1=11) = 11` → 选中子项 `11`（`name='1HM_Unequip'`）——v247 命中**不是「未同步读到默认 0」**，而是**「12 被夹到子项 11，子项 11 恰好也是 `1HM_Unequip`」**（即使个别不经 `0xC29FD0` 的路径保留了模板默认 `selected=0`，子项 `0` 也恰好是 `1HM_Unequip`——两条路径都汇聚到 `1HM_Unequip`）。
  - **v248 修正为正确图码 `9`（法术 `e_magic`）**：`9` 在 `[0,11]` 内 → 选中子项 `9`，同样 `name='1HM_Unequip'`、`base='Animations\1HM_Unequip.hkx'`。修正图码在机制上是严格必要的（不依赖夹取侥幸）。
  - **真正的 selector 分叉风险在 `1..4`**：只有 `iLeftHandType` 落在 `1..4`（左手 `dagger`/`axe`/`mace` 等近战小件图码）时，`1HM_UnequipMSG` 才会选中子项 `1..4` 的 `1HM_Dual_Unequip` 节点（`animationName` 同为 `1HM_Unequip.hkx`，但节点名与左手收鞘音效触发不同）。因此跨「预测 ↔ 世界」比对时主键用规范化原始 `.hkx` 路径 `base`（`animationName`），同时并列报告 `name` 差异以提示子分支不同。

---

## 7. `SyncBindings` 副作用与 L1「世界图零污染」的精确口径（诚实边界声明）

- **引擎自身的模板成员写入**：由于 `0xAB3FE0` 对未克隆节点返回共享模板节点本身，而 `0xC29FD0` 对 MSG/SM、以及 `0xBC8260`（当 `isActive == 0` 时）和 Blender 分支会调用 `SyncBindings(false)`，**`63595` 在引擎内部会把私有 `variableValueSet` 的值通过 `SyncBindings` 写入被访问到的共享模板节点的绑定成员**（如模板 MSG 的 `selectedGeneratorIndex`、模板 SM 的 `startStateID`）。此外 `0xADE960` 在 `nextStartStateIndexOverride (+0xFC) >= 0` 时会把它清零，`SyncBindings` 会把 `behavior->updateActiveNodes (+0x12E)` 置 `1`。这些是**引擎 63595 固有行为**，不是插件直接写模板内存；当世界后续正常激活这些子树时，引擎激活流程会按当前世界变量再次执行 `SyncBindings` 覆盖这些成员。
- **L1 监控白名单的覆盖范围**：v246/v247/v248 的 `phase=snapshot`（`capture_prediction_call_state`）与 `SourceControl` 监控的是既定字段集合（如 `cloneState`、指定状态机状态与图变量、PRNG 等；v247 日志亦出现 `fields-moved='cloneState' accepted=true` 说明按字段清单比对），**未把全部模板 MSG 的 `selectedGeneratorIndex` 或全部模板 SM 的 `startStateID` 纳入逐字段快照比对**。
  - 因此各契约中 L1「世界图零变化」的**严格含义**是：「`phase=snapshot` 既有监控字段 `equal=true changed=none` + 预测窗口 `after-cleanup outcome=stable` + 无 `circuit-open` + 无崩溃/卡死且关包后世界动作正常」，**不应表述为「已证明全部共享模板节点所有成员字节绝对未变」**。
  - v248 为控制风险**不改动既有快照捕获白名单**，仅在本节如实披露该边界，供后续产品化接入时评估更彻底的模板隔离方案。

---

## 8. 落地规则速查（供 v248 实现与离线判据引用）

- **事件名输入**：`63595` 按事件名字符串在 `projectDBData` 查 eventId，未映射即拒绝。探针侧 `query_event_id` 沿用项目 `lookup_map_slot(&db->unkA0, first_qword(&name))`（`native_query_probe.cpp:1894` 现用口径）查询用于门控与预测壳定位。
- **主比较键用原始 `base`（`animationName`）**：跨世界比 clip 时规范化完整路径（小写、`/`→`\`）；`name` 仅作辅助诊断（区分 `1HM_Unequip` 与 `1HM_Dual_Unequip` 子分支）。
- **方向/速度判据用日志 `weight=`（实为 `playbackSpeed`）符号**（与 W1 世界 `speed` 符号比对），权重参考 `f1`（`meta+0`），**`f3` 不是时长**。
- **图变量必须写 `GraphHandType` 图码**（`0..12`，法术 `9`、盾 `10`、火把 `11`、弩 `12`），严禁写 `equipped_type`/`hand_type` 的 597 码（`12..17`）；`int8` 读取 + `[0,count-1]` 夹取会掩盖部分非法值。
- **泛化内层 SM 时关注 `startStateMode` 与 `syncVariableIndex`**：若目标分支所在内层 SM 是 `kRandom` 模式，预测可能消耗私有 PRNG 并产生随机分支，`private-prng-changed` 与多次冷启动重复是必需约束。
