# v178：`unk88` 门取证（2026-12-05）

**目的：判定 `weapequip` 子图在 60079 的遍历里是被「跳过」还是被「主动停用」。**

v177 已把 `child-words=0x0` 的机制收敛到 60079，并在指令级读出它按 `hkbNodeInfo+0x88`（`unk88`）分流。本轮只加一列只读采样，把那个标志打出来。

## 静态依据

`build/g1-audit-20261023/SkyrimSE.original.exe.unpacked.exe`，SHA-256 `843823C1…`（与既有审计登记值逐位一致），基址 `0x140000000`。

60079（`0xB0FB70`）主循环，步长 0x90：

```asm
140b0fdf0: mov   0x0(%rsi),%rbp            ; nodeInfo 基址
140b0fdfd: mov   0x50(%rbp,%r15,1),%r12    ; nodeTemplate
140b0fe0f: cmpb  $0x0,0x88(%rbp,%r15,1)    ; unk88
140b0fe18: je    0x140b0fe75               ; 为 0 → 跳过该条目
140b0fe3d: call  0x140ab3fe0               ; 解析 clone/模板
140b0fe5f: call  *0x38(%r8)                ; 槽 7 = Deactivate
```

槽 7 是 `Deactivate`（`Activate` 在槽 4）。所以 `unk88 != 0` 会把条目送进**停用**路径，不是激活。

配套事实：`variableValueSet(+0xD8)` 的唯一分配器是 58346（`0xAB32B0`），全镜像三个调用点之一在 `Activate` 短路径（`0x140ab17aa`），早于 `call 140b0fb70`（`0x140ab186c`）。另外两个在 `0x140BC2920` / `0x140BC2970`，前置均为 `+0x12C isActive == 0`。

## 本轮改动

`sample_input_tables()` 新增一行（`src/animation/behavior_graph/child_sync_probe.cpp`）：

```
INPUT TABLES tag=<tag> ref-index=<i> unk88=<0|1> node-template=<p> node-clone=<p> behavior=<p> clone-state=<n>
```

`find_weap_equip_reference` 拆出 `find_weap_equip_reference_index`，返回 `activeNodes` 下标，以便读同一插槽的 `unk88`。无条目时打印 `ref-index=-1 unk88=?`。

判据固化在 `child_sync_probe_policy.h`：

```cpp
enum class ChildActivationVerdict { kSkipped, kDeactivated, kUnknown };
classify_child_entry(present, unk88)   // 0→kSkipped, 非0→kDeactivated, 缺条目→kUnknown
Node_Info_Unk88_Offset = 0x88, Node_Info_Stride = 0x90
```

## 判读

| `unk88` | 判定 | 含义 / 下一步 |
| --- | --- | --- |
| `0` | `kSkipped` | 60079 整个跳过该条目 → 子图从未进入任何激活/停用路径。修法方向：让该条目满足 60079 的处理条件，或另找给子图分配值表的入口（`0x140BC2920`，需 `isActive==0`）。 |
| `1` | `kDeactivated` | 条目进入槽 7 停用路径 → 子图曾被激活过又被收回。修法方向：阻止这次停用（查 60079 为何选中它），或在停用后再走一次 `Activate`。 |
| `ref-index=-1` | `kUnknown` | 采样时刻 BFR 不在活动集 → 采样点仍偏，需要前移到 dispatch 内部。 |

配合 v177 的同一条 `INPUT TABLES` 行看 `child-words=`：若 `unk88=1` 且 `child-words` 在某个采样点非 0 过，说明值表曾存在后被释放（对应 `Deactivate` 里 `variableMode==0` 释放 `+0xD8` 的分支）。

## 离线验证

`build/offline-v177/run_tests.bat`：**15 + 8 + 10 + 2** 全过。`child_sync_probe_policy_test` 由 11 例扩到 15 例，新增 `unk88` 三种判定与两个偏移断言。

## 产物与运行条件

- DLL `946b79a8…9ceff79c`，已部署到 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\`。
- 回退：`dist/v178-unk88-gate-20261205/CharacterPanel-pre-v177.dll`（v177，`3bb73054…`）。
- INI 不变，沿用 v177 运行档（`PanelClipProjection=true`、`SourceChildSyncProbe=true`）。

采集步骤同 v177：钉锤不在右手 → 开背包 → 开面板 → 装备钉锤 → 关背包 → 保存 `CharacterPanel.log`。判读只需 `INPUT TABLES ... ref-index=` 那几行。

## 边界

- 只读：不写图、不写变量、不改驱动时序。
- `unk88` 是 `hkbNodeInfo` 里的未命名布尔（CommonLib 记为 `unk88`），本轮只观测，不赋语义。60079 用它分流是**指令级事实**；它代表什么游戏概念仍未定。
- 采样只在投影自己的时刻发生。若四个时刻都读不到条目，结论是 `kUnknown`，不能反推为"子图被跳过"。
