# v242 WinDbg 九段判读（AE 1.6.1170，2026-12-26）

对应代码：`E:\SkyrimTools\Proj\CharacterPanel`，commit `412ef99e0bebb6d35a9a7b03d1dd1e706496ebbc`（v242）。
判读对象：[PlayerPanel-3B-AE1170-20261226.log](PlayerPanel-3B-AE1170-20261226.log)（1,838 行、114,591 B、SHA-256 `a3b6f1003892383ebef86e3fe735d43a3fb4f40834481da2cbee7b1a23550d80`）；全文 `L<n>` 指该日志行号。
配套：[README.md](README.md)（原始采集与 A/B 归档）；离线 callee 工作副本 `build/v242-callee-audit/callee_audit.md`（未入库）。

本文是阶段 3B 调用前审计：只做**静态判读**与离线反汇编交叉核对，不证明实际调用、运行时分支或返回值。

## 1. 身份与适用

| 项 | 值 |
| --- | --- |
| 游戏 EXE | `SkyrimSE.exe` 1.6.1170.0，SHA-256 `c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9` |
| 适用性 | 所有 RVA 仅对该版本与该 SHA-256 有效；换 EXE、补丁或加载顺序后不可沿用 |
| 采集 | WinDbg Noninvasive（`-pv`），只读 `u`/`.echo`；日志止于 `.logclose`（L1837–1838），**无 `qd` 回显**，`qd` 后恢复见操作记录（[README](README.md) §5） |
| 静态对照镜像 | `build/g1-audit-20261023/SkyrimSE.original.exe.unpacked.exe`（SHA-256 `843823C115DBC56B5E9740350DB49170CC4EEA013A79513B7FD066DEEC719A2B`） |
| 运行时状态 | `SrtCrashFix_AE` 生效，`0xC28B99` 被改写（§2.1） |

## 2. 完整性

| 段（AE ID / 名称） | `.echo` 标题 L | `u` 命令 L | RVA 范围 | 指令数 | 末条 |
| --- | --- | --- | --- | ---: | --- |
| 44448 caller | L34–35 | L36 | `0x7F9990..0x7F99CC` | 19 | `ret`（L58） |
| 32693 request | L59–60 | L61 | `0x53FA70..0x53FBD9` | 102 | `ret`（L164） |
| 32696 conversion | L165–166 | L167 | `0x53FD20..0x53FF1B` | 140 | `ret`（L308） |
| 63374 manager | L309–310 | L311 | `0xBA4E30..0xBA4F11` | 64 | `ret`（L376） |
| 63595 project event | L377–378 | L379 | `0xBB31B0..0xBB3361` | 116 | `ret`（L496） |
| 63859 adapter | L497–498 | L499 | `0xBC32D0..0xBC3333` | 24 | `ret`（L524） |
| 65232 traversal setup | L525–526 | L527 | `0xC28AF0..0xC28CAA` | 123 | `jmp 0xC28B75`（L651；共同收尾 `ret` 在 L570） |
| 65237 traversal | L652–653 | L654 | `0xC28F30..0xC29FC9` | 1,097 | `ret`（L1752） |
| 63923 collector | L1753–1754 | L1755 | `0xBC72E0..0xBC7449` | 78 | `ret`（L1834） |
| **合计** | | | | **1,763** | |

- 9 段 `u` 范围均覆盖完整 `.pdata` 函数体（逐段与函数边界核对）；8 段末条为 `ret`，65232 末条为回到共同收尾的 `jmp`。
- 无 `???`、无读内存失败；仅 L37–38 两条非致命提示（无法校验 checksum、未加载符号）。
- `PP_CAPTURE_END`：L1835（命令回显）/ L1836（输出）；`.logclose` L1837–1838。
- 日志内**没有 `qd` 回显**；`qd` 后游戏恢复属操作记录，不在日志内。

### 2.1 运行时字节 ≠ 静态镜像（唯一一处）

把 1,763 条指令的机器码逐条与静态镜像同 RVA 字节对比：**1,757 条一致，6 字节不同**，全部在 `0xC28B99..0xC28B9F`（L574–579）。

| | 字节 | 指令 |
| --- | --- | --- |
| 静态镜像 | `0F BF 87 28 01 00 00` | `movsx eax, word ptr [rdi+0x128]`（`hkbBehaviorGraph::numStaticNodes`，`extern/CommonLibSSE/include/RE/H/hkbBehaviorGraph.h:77`） |
| 运行时（L574–579） | `33 C0 90 90 90 90 90` | `xor eax,eax` + 5×`nop` |

- 来源：**`SrtCrashFix_AE`**（`E:\SkyrimAE\mods\SrtCrashFix_AE\SKSE\Plugins\SrtCrashFix64.dll`，“Animation Limit Crash Fix”；`AE-Track2` 中 `+SrtCrashFix_AE` 已启用）。其 `meta.ini` 写明把 numStaticNodes 的寄存器值恒置 0。**不是 CharacterPanel 写入。**
- 后果：65232 的初始容量（`graph+0x128` × 速率后取 2 的幂）恒为 0 → L613–637 的 `0xCC54D0` 分配与清零被跳过；散列表在 65237 内按需经 `0xC28CB0 → 0xC2A280` 扩容。按静态镜像推出的“非零初始容量”对本机无效。

## 3. 调用链与签名

```text
44448(this)
 └ 32693(rcx=[this+8], rdx=this+0x28, r8=this+0x60)
     └ 32696(manager, activeGraphIndex=-1, request, outSink)
         ├ 63374(manager, request, activeGraphIndex, &projectName, rawSink)
         │   └ 63595(graph, request, rawSink)
         │       └ 63859(character=graph+0xC0, &eventIds, rawSink)
         │           └ 65232(&ctx, character, &adapter)
         │               └ 65237(state, ctx, adapter, graph, meta, scratchMap)
         │                   ├ 11 个类型描述 getter 分发 + 12 处自递归
         │                   └ adapter 槽 6 / 槽 5=63923 → 追加 0x20 记录到 rawSink
         └ 逐条 0x537D50(全局 0x3138D50, projectName, record, out) → 追加到 outSink
```

| 函数（AE / RVA） | 推断签名（MS x64） | 证据与要点（L） |
| --- | --- | --- |
| 44448 `0x7F9990` | `bool f(rcx=this)` | 读 `[this+0x80]` 缓存（L42）；为 0 时调 `32693(rcx=[this+8], rdx=this+0x28, r8=this+0x60)`（L46–49），结果映射 1(true)/2(false) 写回 `[this+0x80]`（L50–53）；返回 `state != 2`（L54–55）。**写 `[this+0x80]`。** |
| 32693 `0x53FA70` | `bool f(rcx=holder, rdx=eventName, r8=outSink)` | 栈上 request（`0xCC67E0/6860/6890`，L79–108）；`lea rcx,[rdi+0x38]; mov rax,[rcx]; call [rax+0x10]`（槽 2）→ `[rbp+0x20]`=manager（L113–116）；`32696(rcx=manager, edx=-1, r8=&request, r9=outSink)`（L117–124）；`lock xadd [rcx+8]` 释放 manager（L127–134）；清理本地容器（L136–153）。 |
| 32696 `0x53FD20` | `bool f(rcx=manager, edx=activeGraphIdx, r8=request, r9=outSink)` | 参数 L183–186；本地 raw sink 初始化/预留 10×0x20（L188–203）；调 63374（L205–212）；逐条转换追加到 outSink（L215–273）；清理（L274–293）。 |
| 63374 `0xBA4E30` | `bool f(rcx=manager, rdx=request, r8d=graphIdx, r9=&projectName, [rsp+20h]=outSink)` | 见 §3.1、§4。 |
| 63595 `0xBB31B0` | `bool f(rcx=graph, rdx=request, r8=outSink)` | 见 §5。 |
| 63859 `0xBC32D0` | `bool f(rcx=character(graph+0xC0), rdx=&eventIds, r8=outSink)` | 门 `[rcx+0x58]!=0`（L504–505）；adapter/ctx 栈上构造（L506–514）；`65232(&ctx, character, &adapter)`（L515–518）。 |
| 65232 `0xC28AF0` | `bool f(rcx=&ctx, rdx=character, r8=&adapter)` | 见 §6。 |
| 65237 `0xC28F30` | `bool f(rcx=state, rdx=ctx, r8=adapter, r9=graph, [rsp+20h]=meta, [rsp+28h]=scratchMap)` | L679–696 取参（`r13=[rbp+70h]=meta`，`[rbp+78h]=scratchMap`）；见 §7。 |
| 63923 `0xBC72E0` | adapter 槽 5：`bool f(rcx=adapter, rdx=ctx, r8=?, r9=node, xmm2=float, [rsp+20h]=meta)` | L780–786 调用点；见 §8。 |

- 布局旁证：63374 的参数与 `BSAnimationGraphManager::QueryAnimations(const BSScrapArray<BSFixedString>& a_events, std::int32_t a_activeGraphIndex, BSFixedString& a_projectName, BSScrapArray<ClipData>& a_clips)` 形状一致（`extern/CommonLibSSE/include/RE/B/BSAnimationGraphManager.h:120-125`，该封装的 AE relocation 为 0，不能直接用）；`graphs` 为 `+0x40` 的 `BSTSmallArray`（`:137`）；`RUNTIME_DATA.updateLock` 对 ≥1.6.629 位于 `+0xA0`（`:110,:118`），`activeGraph` 位于 `+0xB0`（`:110-113`）。63923 写出的 0x20 记录字段布局与 `BSAnimationGraphManager::ClipData`（`:89-100`：clipName@0、4×f32@8..0x14、bool@0x18）一致。仅作布局旁证，不把 63374 当作可调用封装。

### 3.1 历史冲突裁定：32696→63374 的 rdx / r8d

- 32696 调用点（L205–212）：`lea r9,[rbp-39h]`（第 4 参，项目名 out）；`mov r8d,ebx`（**第 3 参** = 32696 的 `edx`，`mov ebx,edx` L185）；`mov rdx,rsi`（**第 2 参** = 32696 的 `r8`，`mov rsi,r8` L184）；`mov rcx,rdi`；`call 0xBA4E30`。
- 63374 入口（L320–323）：`mov r14,r9; mov esi,r8d; mov rbp,rdx; mov rbx,rcx`。L328–333：`test esi,esi; jns` → 否则 `mov esi,[rbx+0xB0]`（默认/活跃下标）；`cmp esi,[rbx+0x50]; jae` → 越界 false。L349 `mov rdx,rbp` 把第 2 参原样传给 63595 的 rdx。
- **结论：`rdx = request`（事件名请求指针），`r8d = 图下标`（负值 → `manager+0xB0`）。** `docs/diagnostics/native-query-stage1-20261219/README.md:199-204` 中 32696 行（`edx=graphIndex`、`r8=request`）正确；**63374 行“`edx=graphIndex, r8=?`”错误，作废。** 32693 固定向 32696 传 `edx=-1`（L117 `mov ebx,0FFFFFFFFh`，L123 `mov edx,ebx`）。

## 4. 63374：manager、锁、项目名

- manager 布局：`+0x40` 为内联数组判定（`cmp dword [rbx+0x40],0; jl` 走内联，否则 `mov rdx,[rdi]`，L334–338）；`+0x48` 图指针数组；`+0x50` 数量（上界 L332–333）；`+0xA0` 锁（L324–326）；`+0xB0` 活跃下标（L330）。与 `BSAnimationGraphManager` 的 `graphs @0x40`、`updateLock @0xA0`、`activeGraph @0xB0` 一致（`BSAnimationGraphManager.h:107-118,137`）。
- 下标与图：L328–341 `idx = esi<0 ? [manager+0xB0] : esi`；`idx >= [manager+0x50]` → false；`entry = graphs.data[idx]`；`graph = *entry`。
- 锁：L324–326 `lea rdx,[rcx+0xA0]; lea rcx,[rsp+50h]; call 0x1949B0`；L353–368 释放（`GetCurrentThreadId` IAT `0x174F4B8`，`lock cmpxchg`/`lock dec`）。离线 0x1949B0：可重入自旋锁（`+0` 属主线程 ID、`+4` 计数；同线程 `lock inc`；否则 `lock cmpxchg` 自旋，10000 次后 `Sleep(1)`，IAT `0x174F4C0`）。即 `manager+0xA0` = `BSAnimationGraphManager` 的 `runtime.updateLock`；**锁在 63374 返回前已释放**，不跨调用保持。
- 项目名：L342–344 `add rdx,1F0h; mov rcx,r14; call 0xCEC820` → 把 `graph+0x1F0` 的项目名（引用计数串）赋给 `r9` 的 out 槽（离线：增/减字符串引用计数，不改图）。
- 返回：L348–351 `call 0xBB31B0` → `movzx edi,al`（L352）→ L369 返回；越界/无图直接 false。

## 5. 63595：事件名 → 事件 ID

- 门：`[graph+0x200] == 0` → false（L397–398）；`ebx = [request+0x18]` 为名字数（L399）；request 的 `+8` 为数据指针（L425）、`+0x18` 为计数，由 32693 用 `0xCC67E0/6860/6890` 构造（L79–108）。
- 逐名（L425–464）：`0xCC8460` 哈希（L430）→ `pd = [graph+0x200]`（L427）→ `table = [pd+0xC8]`（L431，空则跳过）→ `mask = [pd+0xAC]-1`（L434）→ 24 B 桶 `table + (hash & mask)*24`（L438–439）→ `[bucket+0x10]==0` 跳过（L440–441）→ 链首 `[bucket]` 比较名字、链尾 `[pd+0xB8]`（L442–448）→ 命中取 `eventID = dword [entry+8]`（L449）→ `0xCC6890` 追加到本地 uint 数组（L453–464）。
- 汇总：`cmp eax,[rbp-0x10]; jne → false`（L471–472）：**未全数映射即 false**；全映射才调 `63859(rcx=graph+0xC0, rdx=&ids, r8=sink)` 并以其 `al` 为返回（L473–477）。局部容器清理 L478–485。
- 结论：返回 true = 名字全部映射成功 **且** 下游遍历返回 true；`projectDBData` 空、表空、未命中均安全返回 false，不写图。

## 6. 63859 → 65232

- 63859：门 `[rcx+0x58]==0` → false（L504–505）。ctx 在 `r11-0x40`：`ctx+0 = 0.0f`（L513）；`ctx+4..+0x0B = 01 01 01 00 00 00 00 00`（L514 `mov qword [r11-3Ch],010101h`）→ **ctx+4/5/6=1，ctx+7..+0xB=0（关键 ctx+9=0、ctx+0x0B=0）**；`ctx+0x28=0`、`ctx+0x2C=0`（L510–511）。adapter：vtable `0x1989360`（L507–508，`VTABLE_BShkbUtils__ProspectiveEventClipAddingFunctor`），`+8=sink`（L506，r8），`+0x10=ids`（L509，rdx）。调 `65232(rcx=&ctx, rdx=character, r8=&adapter)`（L515–518）。
- 65232：
  - L545 `0xAB0A60` 构造本地 hkbContext；L546 `rdi = [character+0x58]`（behaviorGraph）；L547 `flag = byte[ctx+9] = 0`。
  - 门：`rdi==0` → false（L556–557）；`byte [rdi+0x12C]`（isActive）==0 且 flag==0 → false（L558–562）。
  - 速率：`flag!=0` 用 1.0f（`0x1ad2870`），否则 0.04f（`0x1993280`）（L548、L571–573）。
  - 容量：静态 L574–601 为 `movsx eax,word[rdi+0x128]` → ×速率 → 取 2 的幂 → `[rsp+4C/50/54]`；**运行时该句被 SrtCrashFix_AE 改为 `xor eax,eax`（§2.1）→ 容量恒 0** → L613–637 的 `0xCC54D0`（`cap×24` 字节）与清零循环被跳过，`[rsp+68h]` 桶指针为 0（在 65237 内按需经 `0xC28CB0 → 0xC2A280` 扩容）。
  - L602–608 `[rsp+58h]=0x20243bc`（分配器描述）；`[0x35F11D0]==2` 否则 `0xCC4680`（once 守卫）；L609–612 `0xCC3660([0x35F11E0],0)` = `MemoryManager::GetThreadScrapHeap` → `[rsp+60h]`。
  - meta 位于 `[rsp+30h]`（第 5 参）：`+0/+4 = 1.0f`（L549–550）、`+8 word = (ctx+9 != 0) = 0`（L547–554）、`+0xA word = 0`（L555）。
  - L638–646 调 `65237(rcx=&[rsp+0x80], rdx=ctx, r8=adapter, r9=graph, [rsp+20h]=&[rsp+30h], [rsp+28h]=&[rsp+40h])`；`al` → `bl`（L647）；L648–649 `0xC28E90`（65235）清理散列表；L650 返回 `bl`。

## 7. 65237：类型分发、递归与写点

- 参数：`rbx=graph(r9)`、`r12=adapter(r8)`、`r14=ctx(rdx)`、`rsi=state(rcx)`；`r13=[rbp+70h]=meta`（L696）、`[rbp+78h]=scratchMap`（L691）。
- 入口：L679–682 对 graph 调虚表槽 1（`call [rax+8]`）取类型描述（存 `[rsp+48h]`）；L683–685 `[rsp+30h]=1,[31]=0,[32]=0`；L691–711 用 `0xCC8460(graph)` 查 scratchMap（`+0x28` 桶、`+0xC` 容量、`+0x18` 链尾）；未命中 → L755–761 `0xC28CB0` 插入（含 `0xC2A280` 扩容）→ 回到 0xC290D9 继续。
- **graph 虚表只用到 4 个槽**（离线对照 vtable `0x1941450`）：槽 1 `0xAB1770→jmp 0xAC2A20`（静态类型描述，L681）；槽 8 `0xAB7D70`（`mov eax,2`，L732/L1150/L1275/L1501）；槽 9 `0xAB20C0`（读 graph，写调用方本地 out 数组 `r8`，L1188/L1312/L1426/L1543）；槽 21 `0xAB7DB0`（`mov al,1`，L720/L1261）。**写槽（槽 4 初始化写 `graph+0x98/+0xA0/+0xA8`、`+0x12C=1`；槽 6 等）未调用。**
- 类型分发：L766 起把 `[rsp+48h]` 与 11 个“返回静态类型描述地址”的 getter（`lea rax,[rip+..]; ret`）比较：`0xAC2A20`(L766)、`0xAC3400`(L775)、`0xB93300`(L789)、`0xAC3290`(L802)、`0xAC5750`(L884)、`0xB93330`(L890)、`0xAC54E0`(L914)、`0xB93210`(L1075)、`0xAC3690`(L1135/L1400)、`0xAC3560`(L1140)、`0xAC3620`(L1383)，各入不同分支。
- 递归：`call 0xC28F30` 共 12 处：L870、L1015、L1068、L1091、L1122、L1206、L1329、L1396、L1443、L1565、L1634、L1683。单出口：汇到 L1737（`movzx eax,dil`）→ L1752 `ret`。
- adapter（r12）虚调用：槽 1 `[+0x8]` L1409；槽 2 `[+0x10]` L900；槽 3 `[+0x18]` L799；槽 4 `[+0x20]` L728、L1269；槽 5 `[+0x28]`=63923 L786、L909；槽 6 `[+0x30]` L942（§7.2）。离线 vtable `0x1989360`：槽 1–4、9 为 `mov al,1; ret` 桩；槽 5=63923；槽 6=63922。
- 其他 callee：`0xAB3FE0`（模板→clone 映射，纯读）、`0xADA660`（stateId→generator 查表，纯读）、`0xABCEB0`（标量缓动，纯计算）、`0xB09320`（权重/时间取值，纯读）、`0xA88DD0/0xA89060`（TLS scratch 分配/释放）、`0xA89320/0xA893B0`（hkArray 扩容）、`0xCC8460`（哈希，纯读）、`0xCC67E0/6860/6890/7060/6B10`（本地容器）、`0xC28CB0/0xC2A280`（scratch 表插入/扩容）；逐项见 `build/v242-callee-audit/callee_audit.md` §2。

### 7.1 写点结论（63859 路径，修正后）

- `[node+0x9C]=1`（递归节点字段，非顶层 `hkbBehaviorGraph`）：在读取 `+0x60` 子数组、`+0x68` 数量、`+0x5A` flags 的递归节点分支里（`rbx` 为当前节点），仅 `ctx+0x0B != 0` 才执行（L880–882 `cmp byte [r14+0Bh],0; je ...; mov byte [rbx+9Ch],1`）。本路径 ctx+0x0B=0（§6）→ **不触发**。
- `0xADE960`（写 `stateMachine+0xFC=-1`）：受 L945–951 门（`cmp word [r13+8],0; je skip; cmp byte [r14+9],0; jne skip`）→ 本路径 meta+8=0（= ctx+9!=0 = 0）→ **不调用**。
- `0xAC1660` / `0xAE8510`（`0xAE8510` 写 `[node+0x80]` 数组）：受 L805–814 同一门（`cmp word [r13+8],0; je; cmp byte [r14+9],0; jne`）→ **不调用**。
- 其余写点：本地栈与 `[rsi+8]`（state 字段保存/恢复，L773、L988、L1029、L1736）、scratch 表插入/扩容、TLS 分配器簿记（`TlsGetValue([0x31B14D4])`，L741、L1159、L1225、L1284、L1347、L1461、L1511、L1702 等，写 `[rax+0x18]` 等）、adapter 回调写调用方 sink —— 均非 graph/世界状态。
- 注：第一轮“`0xADE960`/`0xAE8510` 本路径会写”的说法已作废，以 `callee_audit.md` §11.1 为准。

### 7.2 深层（adapter 槽 6 → 63922 → 0xBC8260 → 0xADB6C0）

- 65237 状态机分支 L912–951：ctx+5=1 → L935–942 调 adapter 槽 6（63922 `0xBC7080`），再经 `0xBC8260` → `0xADB6C0`（`callee_audit.md` §11.2）。
- 这些函数的写落在本地/输出容器、TLS scratch、本地 hctx/adapter/meta 字段；**未从 node/graph 基址写入**。
- **唯一 graph 内写**：`0xADECA0` 更新 `graph->pseudoRandomGenerator`（`graph+0x78` 所指对象 `+4` 的 LCG：`eax = eax*0x19660d + 0x3c6ef35f`），仅当 `eventID == [stateMachine+0x70]`（`randomTransitionEventID`，`extern/CommonLibSSE/include/RE/H/hkbStateMachine.h:101`）才走该分支；常规事件（B 组为 144/2/21）预计走 `0xADB320` 分支，不经此处 —— **需 HKX/运行时确认**（`callee_audit.md` §11.4）。
- 未决：条件对象 `[transition+0x28]` 的 `[vtable+0x18]` 虚调用（`0xADAFC0/0xADB320`）；`0xBC8260` 在 `node+0x88==0`（`hkbStateMachine::isActive`，`hkbStateMachine.h:110`）时的 fallback（`0xAC1660 → 0xAC1770 → [rax+0x18] / 0xA89450`）。静态未定论。

## 8. 63923 与 32696 的转换

- 63923 = adapter 虚表槽 5（`0x1989360+0x28`），65237 在 L780–786 调：`rcx=r12`（adapter）、`rdx=rsi`（state）、`r8`=r12 的 vtable 指针、`r9=rbx`（node）、`xmm2`=`r14[0]`（ctx+0）、`[rsp+20h]=r13`（meta）。
- 门：`rcx=[rsp+0xD0]`（第 5 参）`word [rcx+8]==0` → false；`byte [rdi+0x1C]==0` → false（L1766–1771）。
- 取值：`[r9+0x88]+0x10`（若有）`+ xmm2`（L1773–1777）、`[r9+0x38]&~1`、`[r9+0x73]&4`、`[r9+0x64]`、`[rcx]`/`[rcx+4]`（L1778–1791）→ `0xCEC5D0(&local, tagged)` 建局部串（L1786）。
- 写记录：`rbx = [rdi+8]` = **32696 栈上的 raw sink**（`adapter+8 ← 63859 r8 ← 63595 r8 ← 63374 第 5 参 ← 32696 [rbp-9]`，L1792）；`0xCC6890(sink+0x18, 0x20)` 取槽（L1796–1800）；`entry = [sink+8] + idx*0x20`（L1804–1807）；`0xCEC680(entry, &local)`（L1810）；写 `+8/+0xC/+0x10/+0x14` 四个 f32 与 **`+0x18` 单字节**（L1811–1820）；析构局部后返回 1（L1821–1823）。
- 32696 的 raw sink：L188–203 初始化（`0xCC67E0` 于 `[rbp+0xF]`、`0xCC6860` 预留 0xA×0x20，`[rbp+7]` 计数初值 0）；L207–212 作为 63374 的第 5 参传入。
- 转换（L215–273）：`count=[rbp+0xF]`、`data=[rbp-1]`；每条 0x20 记录：`0x537D50(rcx=[0x3138D50], rdx=&[rbp-39h]（63374 的项目名）, r8=record, r9=&[rbp-29h])`（L236–237）；命中则向 outSink 追加（`0xCC6890`，L250–256），写 `out[0]=[rbp-29h]`、`out[8]=[rbp-21h]`、`out[0x10]=f32(record+8)`、`out[0x14]=f32(record+0x10)`、**`out[0x18]=u8(record+0x18)`**（L261–268；`mov byte [rax+0x18]` 在 L268），并置 `r15b=1`（L269）。
- 释放：32696 L274–293 逐条 `0xCEC740`、`0xCC7060`、`0xCC6B10`；32693 L127–134 对 manager `lock xadd [obj+8]`（归零调 `[vtable]` 析构），L136–153 清理自身容器。
- **+0x18 只写 1 字节**（32696 L268 `mov byte ptr [rax+0x18], r15b`；63923 L1820 `mov byte [rbx+0x18], al`）。32696 输出记录 = `[0]/[8]` 两指针 + `+0x10/+0x14` f32 + `+0x18` 单字节，与 `UtilsClipData` 的 `+0x18` float 不符 → **禁止按 CommonLib `UtilsClipData`/`GetClipInfo` 封装读取**。

## 9. 未闭合与未知

- 32693 的 holder（`[arg1+0x38]`）虚表槽 2 目标地址未定位（holder 虚表在运行期对象上）；其返回值才是 manager。
- 44448 的 `this` 所有者未知：静态镜像无对 `0x7F9990` 的直接 `E8/E9` 调用或指针（离线）；且会写 `[this+0x80]` 缓存 → **不能作为只读调用**。
- 深层未决：条件对象 `[vtable+0x18]` 的目标；`0xBC8260` 的 `node+0x88==0` fallback；`randomTransitionEventID` 在目标图上是否等于 144/2/21。
- `qd` 后恢复不在日志内（操作记录）；静态反汇编不证明运行时分支/返回值。
- 本九段与 A/B 结果不构成 3B 预测通过；`mapped=true` 只说明事件映射成功。

## 10. 对 v243 的含义

- 若只调 `32696`：必须在游戏主线程（TLS scrap heap、`[0x31B14D4]`/`[0x2019838]` 无 null 检查）；`runtime.updateLock` 由 63374 自取（可重入，返回前释放），同线程已持锁只会重入计数；日志/离线环境不可调用。
- 调用前必须自校验 v242 门控（等价 `reason=ok` 的 source-current → manager → index → same-graph → third-person → active → project → event-resolved → event-id）与无判空前置（`manager`、graphs 元素、`graph+0x200`、`[0x3138D50]`、TLS）。
- 调用前后对 `stateMachine+0x70`（randomTransitionEventID）、`stateMachine+0x88`（isActive）与 `graph+0x78` 的 PRNG 状态（`+4`）做快照比对，确认 §7.2 的 PRNG 分支与 isActive fallback 是否触发；`ctx+9`/`ctx+0x0B` 为 0 的路径结论依赖 63859 原样构造 ctx（不要自造 ctx）。
- **不得调 44448、32693**：44448 写缓存且所有者未知；32693 需要 `[arg1+0x38]` holder 对象（槽 2 目标未定位），当前没有可合法传入的 holder。
