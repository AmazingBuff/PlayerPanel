# v245 B 档 scan-only 诊断上机归档（2026-12-26）

## 结论

**协议判定：PASS（scan-only 安全诊断）；科学问题判定：v244 的 512 局部截断已定位并消除，但目标事件仍未命中已扫描的 `randomTransitionEventID`。**

- 本版固定 `scan-only=true`，日志中 5 条 gate-ok 全部只产生 `gate → scan → refused` 三行，0 条 `phase=call` / `phase=snapshot` / `phase=record` / `prediction-called=true`。
- 两次 `ShdEquip` / event-id 21（request 2、request 8）以及 event-id 416、144、2 的扫描结果完全一致：`template-truncated=false`、`template-truncation-total=0`、`active-event-matches=0`、`template-event-matches=0`、`template-event-ids=[91,398,402]`。
- v244 的 `template-truncated=true` 已查明是 512 的局部容器上限：本轮 `template-array-max` 中 `state=975`、`manual=14`、`blender=8`，最大 `state=975` 已超过旧的 512，但未超过新的 32,768；同时 `BSCyclicBlendTransitionGenerator` 的 39 个稳定 `+0x50` 边全部纳入闭包，使 `template-other` 从 328 降到 289（直方图只剩其余 4 类）。
- 重要限制：同次日志的 `PANEL CLIP PROJECTION phase=authored-walk` 报告 `nodes=35447 widest-children=2878 widest-node='1HM_AttackBehavior'`，而本扫描只访问 19,823 个节点、最大 `state` 只有 975。因此 **`template-truncated=false` 只表示“在本扫描器认识的边与闭包内没有触发局部失败/上限”，不代表覆盖了整个行为图**。为什么 authored-walk 能看到 `1HM_AttackBehavior` 的 2,878 个子项、而本扫描最大 `state` 只有 975，仍需单独审计（见后续跟进）。
- 本轮按契约只跑 B 档（用户在一次会话内覆盖了全部 5 种事件类型，未单独跑 A 档；因编译期 `scan-only` 已保证不调用 32696，A 档对本诊断不是必要条件）。

## 身份与输入

- 构建身份（日志第 56 行）：`CharacterPanel-scenegraph-v245-scan-only-20261226-322117ec19-cl94faaed0c6-20261226T090237Z runtime=1-6-1170-0`，HEAD `322117ec19a02d9a10856f7cdb082c7e033588f1`，无 `+dirty`。
- 安装位 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\`：
  - `CharacterPanel.dll`：2,494,976 B，SHA-256 `0400714F68217F7B42AF1BC0486FCB77D108B98320AECE6280275B72443386D2`
  - `CharacterPanel.pdb`：40,120,320 B，SHA-256 `67B490936BE1B825EA7A170F3E410B0864CE426A23FD0D2224861BB2570580D1`
  - `CharacterPanel.ini`：19,978 B，SHA-256 `E0AD9529994E61ECEDFD1FD91804748F83DA64DF787C540255A1D62BBC0FA802`（与 v243-B/v244-B 档一致）
- 日志实读开关（第 18、21、22 行）：`NativeQueryProbe=true`、`NativeQueryPredictionGateProbe=true`、`NativeQueryPredictionProbe=true`；`DetailedAnimationTrace=true`。
- 归档文件：
  - `CharacterPanel-v245-B-20261226.log`：8,282 行，2,623,332 B，SHA-256 `411B99607DE41CCF2E42F2B6B8E5D6AE696F02BDD03B6DC0946D808DB732D0F8`（会话 `21:42:32.017`–`21:45:13.094`）
  - `CharacterPanel.v245-B.ini`：与安装位 INI 逐字节一致

## 预测探针记录

日志共 15 行 `ANIMATION NATIVE PREDICTION`：5 条 `gate`、5 条 `scan`、5 条 `refused`。

| request | event / panel-event | event-id | gate 行 | scan 行 | refused 行 / reason | active-machines / active-event-matches | template-event-matches | template-truncated / total |
| ---: | --- | ---: | ---: | ---: | --- | --- | ---: | --- |
| 2 | `ShdEquip` / `WeapOutLeftReplaceForceEquip` | 21 | 405 | 406 | 407 `scan-only` | 15 / 0 | 0 | false / 0 |
| 4 | `WeapOutLeftReplaceForceEquip`（同名） | 416 | 1975 | 1976 | 1977 `scan-only` | 12 / 0 | 0 | false / 0 |
| 8 | `ShdEquip` / `WeapOutLeftReplaceForceEquip` | 21 | 4123 | 4124 | 4125 `scan-only` | 15 / 0 | 0 | false / 0 |
| 9 | `Unequip` / `Unequip` | 144 | 5402 | 5403 | 5404 `scan-only` | 15 / 0 | 0 | false / 0 |
| 10 | `WeapEquip` / `WeapEquip` | 2 | 6824 | 6825 | 6826 `scan-only` | 15 / 0 | 0 | false / 0 |

5 条 `phase=scan` 共有字段完全一致：

```text
scan-only=true
active-event-matches=0
template-graphs=23
template-visited=19823
template-edges=22006
template-state-machines=1258
template-event-matches=0
template-first-match=0x0
template-truncated=false
template-other=289
template-other-vtables=[0x...f310:3,0x...3278:226,0x...37c8:59,0x...3d68:1]
template-other-vtables-truncated=false
template-event-ids=[91,398,402]
template-event-ids-truncated=false
scan-us=3017..3640
template-truncation-total=0
template-truncation-counts=none
template-first-truncation-reason=none
template-array-max=[state:975@.../...,manual:14@.../...,blender:8@.../...]
template-bscyclic=39
template-bscyclic-stable-edges=39
template-bscyclic-cloned=0/0
template-bscyclic-effect=0/0
admission-blockers=none
```

（`0x7ff779d...` 等绝对 vtable 地址随本轮模块基址变化，低 5 位 RVA 与 v244 识别出的 4 类剩余 opaque 一致：PoseMatching=3、SynchronizedClip=226、BoneSwitch=59、OffsetAnimation=1；CyclicBlend 的 39 个已不再落入 opaque。）

## 契约判据核对

- **身份与配置**：通过（构建身份无 `+dirty`、HEAD/哈希一致、INI 为 B 档且开关实读正确）。
- **scan-only 与零调用**：通过（0 call / 0 snapshot / 0 record / 0 `prediction-called=true`）。
- **字段自洽**：通过（5 条 scan 均为 `total=0`、`counts=none`、`truncated=false`、`blockers=none`、`admission-blockers` 与 `refused reason=scan-only` 一致；opaque 直方图和 `3+226+59+1=289` 一致）。
- **性能**：`scan-us` 为 3,017–3,640 µs（约 3.0–3.6 ms/次），在可观测范围内。
- **安全**：`[E]` 0、exception 0；`[W]` 15 条均为会话早期 DAC/工作室灯光相关日志，与探针无关；用户正常完成开包/关包流程（request 10 于 21:45:13 正常 reset）。

## 后续问题

1. v244 截断根因已由数据证实为局部 `states` 上限 512（实际最大 975）；`BSCyclic` 的 39 条边也已纳入，但它们没有引入新的 `randomTransitionEventID`。
2. 闭包内 1,258 个状态机的 `randomTransitionEventID` 只有 `{91, 398, 402}`，与传入事件 ID（21/416/144/2）完全不同。这说明“按 `randomTransitionEventID == 请求 event-id` 预判 PRNG 写入”的规则本身可能不成立，或者 PRNG 写入分支比较的不是这个字段/这个 ID 命名空间；同时 authored-walk（35,447 节点、`1HM_AttackBehavior` 2,878 子项）与本模板闭包（19,823 节点、最大 state 975）的差异尚未解释。

## 2026-12-26 后续离线审计补充（解释上述两个后续问题）

本轮结束后对照脱壳镜像 `build/g1-audit-20261023/SkyrimSE.original.exe.unpacked.exe` 的反汇编与 `Pandora_Output` HKX 离线解析，两个问题均已定位，且推翻了 v243 静态 admission 的两个前提假设：

1. **19,823 vs 35,447 的覆盖差来自未遍历状态机的 transition 子生成器。** 引擎 `hkbStateMachine::GetChildren`（`0xAD86D0`，非 active-only 即 `edx&1==0`）返回三段内容：
   - 每个状态的 `generator`：`states[i]`（`+0x90`/`+0x98`）→ `StateInfo+0x58`（v245 已覆盖，最大 975）；
   - 每个状态的 transition 数组：`StateInfo+0x50`（`TransitionInfoArray*`）→ data `+0x10`、count `+0x18`，元素步长 `0x48`、generator 在 `+0x20`（`0xAD881B–0xAD88AF`）；
   - 通配转移数组：`machine+0xA0`（`wildcardTransitions`）→ 同一 `TransitionInfoArray` 布局（`0xAD88D9–0xAD8957`）。
   因此 `'1HM_AttackBehavior'` 的 `2,878 = states（≤975）+ 1,903 个 transition 子节点`。v245 只走了第 1 段，所以 `template-truncated=false` 仅代表“已认识的边内未触发异常/上限”，不代表闭包完整。另外 4 类未展开 opaque 中，`BSBoneSwitchGenerator`（59 个）含 `+0x50` 子节点和 `+0x58/+0x60` 数组、`hkbPoseMatchingGenerator`（3 个）与 blender 共用 `GetChildren`（`+0x60/+0x68` → `child+0x30`），也存在子树。

2. **PRNG 分支比较的是图内局部事件 ID，不是外部 `event-id=21`。**
   - 调用链：`32696 (0x53FD20) → 63374 (0xBA4E30) → 63595 (0xBB31B0)`（用 `projectDBData+0xC8` 把字符串映射为外部 ID，如 `ShdEquip=21`）`→ 63859 (0xBC32D0) → 65232 (0xC28AF0) → 65237 (0xC28F30) → adapter 槽 6 = 0xBC7080 → 0xBC8260`。
   - 在 `0xBC8260` 中：`r9d`（外部事件 ID，来自 `0xBC7080` 的 `bc7151: mov r9d,[rcx+rax*4]`，即 `adapter->ids[index]`）存入 `edi`；随后 `bc8366–bc8390` 读取 **`hctx->behavior`（`[r14+8]`）的 `eventIDMap`（`+0xB8`，`hkbSymbolIdMap`）**，以 `key = 外部ID + 1` 调 `0xA8C590`（开放寻址哈希查找，返回映射值或 `-1`），把转换后的局部 ID 放进 `edi` 传给 `0xADB6C0` 的 `r8d`。
   - `0xADB6C0` 在 `adb735: cmp r13d,[r14+0x70]` 用这个**局部 ID** 比对 `randomTransitionEventID`；相等且候选非空时经 `adb8a7 call 0xADECA0` 推进 `character->behaviorGraph`（`0xBC8260` 传入的 `rdx = [[hctx]+0x58]`，即 `hkbCharacter+0x58`）`+0x78` 的 PRNG（与 v243 观察到的主图 `changed=prng` 一致）。
   - HKX 离线核实：`91/398/402` 是 `MT_Behavior.hkx` 自身的局部事件索引（`ChairNextClip` / `00ResetClip` / `00TransClip`），不是外部 ID。因此用外部 ID `21` 去比局部 ID 必然全 0 匹配，**即使扫描完全遍历也挡不住 `randomTransitionEventID` 分支**。
   - 更关键的是：`0xBC7080` 在递归子图时（`bc7232`）会**临时替换 `hctx->behavior`** 为子图指针。因此某个状态机实际用哪张图的 `eventIDMap`，取决于运行期遍历上下文，静态按图归属做预扫描无法可靠复现。

3. **存在第二条与事件 ID 无关的 PRNG 写入路径。** `0xADECA0` 全 EXE 仅两个直接调用点：除 `0xADB8A7` 外，还有 `0xADE960`（`hkbStateMachine` 起始状态选择）内的 `0xADEA7B`。当 `startStateMode`（`+0x86`）`== 2 (kRandom)` 时，`0xADE960` 从 `StateInfo+0x70` 标记为候选的状态中用 `0xADECA0` 抽随机状态，**与传入事件 ID 无关**。在 `65237` 的深层子递归中，`meta.word[8]` 会被置为非零值（`0xC2948B–98` 写 `+3`），使 `0xC293C6` / `0xC29FD0→0xC2A04A` 等 `0xADE960` 调用点可达。HKX 离线确认图中存在大量 `startStateMode=2` 但 `randomTransitionEventID=-1` 的状态机。

4. **推论**：在真实世界图上调用 32696 并要求 R-4（PRNG 零变化）时，静态 admission 在机制上无法给出安全保证——不仅要处理动态 `hctx->behavior` 的局部 ID 映射、事件无关的 `kRandom` 起始状态选择，还有未审计的条件对象虚调用 `[vtable+0x18]`（`0xADB320`/`0xADAFC0`）与 `isActive==0` fallback（`0xAC1660→0xAC1770`）。而且 PRNG 推进本身是预测器做随机分支/起始状态选择的内在组成部分。**3B 的可行方向因此从“拦截一切 PRNG 写入的世界图调用”转向“在项目已有的隔离私有 `hkbCharacter` / `hkbBehaviorGraph` 壳上调用预测入口”**：让预测在私有图上正常消耗自己的 PRNG，世界图保持零变化。
