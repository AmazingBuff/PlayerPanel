# v177：三表对读——装备选择器到底读哪一份（2026-12-05）

**这一步只取证，不改驱动逻辑。** 目的是用一个指针相等判定回答一个此前只能推断的问题：`WeapRightReplace_ForceEquipMSG`（选 `Mac_Equip` 的那只）读的是**私有图**的值数组，还是**引擎源图**的值数组。

## 为什么要问这一句

运行时那份 `weapequip.hkx`（与 `0_Master.hkx` 同批，`sha256` 见 dump 头）静态读出：

```
MSG 'WeapRightReplace_ForceEquipMSG' var[12]=iRightHandType member='selectedGeneratorIndex' n=13
  [ 0] hkbManualSelectorGenerator
  [ 1] 1HM_Equip.hkx
  [ 2] Dag_Equip.hkx
  [ 3] Axe_Equip.hkx
  [ 4] Mac_Equip.hkx        ← 钉锤
  ...
```

世界侧钉锤装备时 `iRightHandType=4`（v169：`OnItemEquipped 0x66BA85` 写入，`RightHandWeaponDrawHandler 0x7B803E` 晚 484 ms 再刷一次），于是索引 4 → `Mac_Equip`。

投影的数值输入和世界一致（v174：`sneak=0 locomotion=0 right-type=4`），但同一次运行的 `SELECTOR WALK` 读到：

```
kind=msg name='WeapRightReplace_ForceEquipMSG' var=12 value=0 count=13 selected=0 picked='H2H_Weap_Equip_MSG'
```

`value=0` 落在索引 0 的内层 H2H 选择器上。这就是 `captured=0` 的直接原因。

v171 用 `copy-state=3`（kShareable）+ `UpdateSync` 的 `cmp byte [rax+42h],2 / jne` 推出"shareable 子图与父图共用同一份值数组"，但这只是**由 cloneState 推断**。v173/v174 的采样点又都撞在子图未激活的时刻（`values=null`），一次也没有真正比较过两个数组。本轮把这件事变成指针相等判定。

## 改了什么

新增 `sample_input_tables(private, source, tag)`（`src/animation/behavior_graph/child_sync_probe.{h,cpp}`）：

- 在私有图的 `activeNodes` 里按 vtable + 名字找到 `WeapEquipBFR`，从 `+0x50` 取子图；
- 分别取**三份** `variableValueSet` 的 word 数组 data 指针（`hkbVariableValueSet + 0x10`，count 在 `+0x18`）；
- 用 `classify_input_table()` 按指针相等分类，**不看 `cloneState`**：

| 分类 | 条件 | 含义 |
| --- | --- | --- |
| `source` | `child == source` | 选择器读引擎图那份 → 投影写私有表等于没写 |
| `private` | `child == private` | 选择器能看见投影的写入 |
| `standalone` | 各自独立 | 两份都不是 → 两条路都要重估 |
| `unknown` | `child == 0` | 子图尚未激活，本次无结论 |

- 同时打印 `child-data-is-source-data`（`child->data` 与 `source->data` 拉指针比较），区分"共用值数组"与"连行为数据都共用"；
- 逐名对读 `iRightHandType` / `iRightHandEquipped` / `IsEquipping` / `currentDefaultState` / `iSyncIdleLocomotion` / `iIsInSneak` 在**三张表**里的索引与值。后两个是 v177 新增：`weapequip` 的 `startStateId` 绑定读它们，只比 `iRightHandType` 会漏掉另两个输入。

采样点（`panel_clip_projection.cpp`）：

```
before-dispatch    write_inputs 之后、dispatch 之前
after-dispatch     dispatch 之后
after-update       ／ 每步 update 之后
drive-done         最后一步
```

四个点都采，是因为子图激活时机不确定——v173/v174 只采了前两个和第一步，正好全部落在未激活窗口里。

`classify_input_table` 放进 `child_sync_probe_policy.h`，由离线测试锁定，日志里的 `child-reads=` 与测试断言共用同一条规则。

## 判读表

看 `INPUT TABLES` 行的 `child-reads=`：

| `child-reads` | 结论 | 下一步 |
| --- | --- | --- |
| `source` | **确认**：投影写私有表、选择器读源表，写入落空 | 走方案一（把输入同时写进共享链 + 写前冲突检测） |
| `private` | 写入本该可见，`value=0` 另有原因（如写入时机早于表建立） | 查 `private-value` 是否真为 4，再看选择器解算时机 |
| `standalone` | 第三条路：子图有自己的数组，与两份 inputs 都无关 | 需重新定位"谁在给子图灌值" |
| `unknown` | 四个采样点都没激活，本次无结论 | 需把采样点前移到 dispatch 内部，或延长驱动步数 |

配合 `INPUT TABLE ... name='iRightHandType' private-value=4 source-value=0 child-value=?` 三值同看：

- `private=4 / source=0 / child=0` + `child-reads=source` → 结论闭环；
- `private=4 / source=4 / child=4` → 写入确实到了共享表，问题在别处；
- `child-value=4` 但选择器仍 `value=0` → 选择器读的不是 worden 数组这个索引，需查 binding 解算。

## 运行条件

安装位已是 v177：DLL `3bb73054…59081f`，PDB 同步。INI 需要：

```ini
[Experiment]
PanelClipProjection=true
SourceChildSyncProbe=true
IndependentGraph=off
DisplayPose=false
```

当前安装档已满足（`CharacterPanel.ini` 第 206 / 75 行）。

采集步骤：

1. 同一测试存档，钉锤 `000139B8` **不在**右手；
2. 开背包 → 开面板 → 装备钉锤；
3. 观察面板预览（预期仍回退，这不影响取证）；
4. 关背包 → 保存 `CharacterPanel.log`。

## 构建与验证

- 新工具链：**CMake 4.3.1（VS 2026 自带）+ Visual Studio 18 2026 生成器**（系统 `cmake 3.31.4` 不认识 VS 2026 生成器；直接用它配置会报 `could not create CMAKE_GENERATOR`）。
- 一个环境坑：新构建目录里 `find_library(detours)` 会按字母序选中 `debug/lib/detours.lib`，Release 链接报 `__imp__CrtDbgReport` 未解析。显式传 `-DDETOURS_LIBRARY=<vcpkg_installed>/x64-windows-static-md/lib/detours.lib` 即可；既有 `build/` 恰好选对，属历史巧合。
- 离线测试 **11 + 8 + 10 + 2** 全过（`child_sync_probe_policy_test` 由 5 例扩到 11 例，新增分类器与 `Mac_Equip` 索引 4 的断言）。脚本 `build/offline-v177/run_tests.bat`。
- 回退：`dist/v177-input-tables-20261205/CharacterPanel-pre-v174.dll`（v174，`82F340D2…`）。

## 边界

- 指针相等只能判定"同一个数组"，不能证明选择器在**哪一帧**读它；若 `child-reads=private` 而 `value` 仍为 0，说明问题在读取时机而非数组归属。
- 采样点是投影自己选的时刻，仍可能全部错过激活窗口；那时结论只能是 `unknown`，不是"路径不通"。
- 本轮不改任何写入行为，源图变量值全程只读。

---

# 附：60079 指令级细读（2026-12-05 补）

核查对象：`build/g1-audit-20261023/SkyrimSE.original.exe.unpacked.exe`，SHA-256 `843823C1…`（与既有审计登记值逐位一致）。基址 `0x140000000`。

## 一、`variableValueSet` 的唯一分配器：58346（`0xAB32B0`）

```
140ab32b6: mov  0x88(%rcx),%rax        ; data
140ab32c0: test %rax,%rax              ; data 为空 → 返回
140ab32c9: cmpl $0x0,0x28(%rax)        ; data->variableCount <= 0 → 返回
140ab32d3: cmpq $0x0,0xd8(%rcx)        ; this->variableValueSet != 0 → 返回
140ab32f5: call *0x8(%rax)             ; 经 hkMemoryRouter 分配
140ab333f: mov  %rax,0xd8(%rbx)        ; <-- 唯一写入点
140ab334f: jmp  0x140ac1dd0            ; 按 data->+0x70 初始化
```

三个前置：`data != null`、`data->variableCount > 0`、`variableValueSet == null`。

全镜像只有**三个**调用点：

| 调用点 | 所在 | 条件 |
| --- | --- | --- |
| `140ab17aa` | `hkbBehaviorGraph::Activate`（58328）短路径 | `data(+0x88) != null` |
| `140bc294b` | `0x140BC2920` get-or-create 助手 | `+0x12C isActive == 0` |
| `140bc29c4` | `0x140BC2970`（三参变体） | `+0x12C isActive == 0` |

`Activate` 在调 60079 **之前**就调了它（`140ab17aa` 早于 `140ab186c` 的 `call 140b0fb70`）。所以凡是走过 `Activate` 的图都有值表。

## 二、`Activate` 的门：`ctx.behavior == 0`

```
140ab178a: cmpq $0x0,0x8(%rdx)         ; context->behavior
140ab1795: jne  0x140ab187a            ; 非空 → 走长路径 0x4F8B
```

短路径（`ctx.behavior == 0`）依次：58346 分配值表 → 分配 `activeNodes(+0x98)` / `+0xA0` / `+0xA8` → **`+0x12C = 1`** → `call 140b0fb70`（60079）→ `ctx.behavior = 0` 收尾。

## 三、60079 对子图的处理：**不是 Activate，是 Deactivate**

60079 主循环（`140b0fdf0..140b0fe8b`）逐条遍历 `activeNodes`（步长 0x90），关键分支：

```
140b0fe0f: cmpb $0x0,0x88(%rbp,%r15,1) ; nodeInfo->unk88
140b0fe18: je   0x140b0fe75            ; 为 0 → 跳过该节点
140b0fe1a: mov  0x60(%rbp,%r15,1),%rax ; nodeInfo->behavior
140b0fe2b: mov  0xb8(%rax),%rax        ; behavior->+0xB8
140b0fe3d: call 0x140ab3fe0            ; 解析 clone/模板
140b0fe4e: call 0x140ac1660            ; 判定
140b0fe5f: call *0x38(%r8)             ; <-- vtable 槽 7 = Deactivate
140b0fe70: call 0x140ac1660            ; 收尾
140b0fe7b: call 0x140ab4200            ; 节点后处理
```

槽 7 是 `Deactivate`（`Activate` 是槽 4）。60079 在遍历里对子图调的是**停用**，不是激活。这与"60079 = 子图激活遍历"的旧命名不符——它实际做的是**活动节点收敛/去激活**。

## 四、`unk88` 是这条链的门

`hkbNodeInfo+0x88` 是 `bool unk88`（`extern/CommonLibSSE/include/RE/H/hkbNodeInfo.h:24`）。60079 只在它非 0 时处理该条目。投影代码里唯一使用它的是 clip 匹配（`panel_clip_projection.cpp:938`），从未主动置位。

## 结论

`variableValueSet` 只由 `Activate`（或 isActive==0 时的 get-or-create）分配。`weapequip` 子图没有值表，说明**它从未走过 `Activate`**——而 60079（Activate 内部唯一会碰到子图的地方）对它调的是 `Deactivate`。

因此 v177 日志里 `child-words=0x0` 的机制是：

1. 私有主图 `Activate` → 主图拿到值表与 `activeNodes`；
2. 60079 遍历活动节点，对 `unk88 != 0` 的子图条目调 **Deactivate**；
3. 子图从未被独立 `Activate`，其 `+0xD8` 保持 null。

**下一轮该验的**：`unk88` 在投影的活动节点里是什么值，以及子图要怎样才能走到 `0x140BC2920`（isActive==0 的 get-or-create）或独立 `Activate`。前者可用现有 `INPUT TABLES` 采样扩一列（读 `nodeInfo+0x88`），零风险。
