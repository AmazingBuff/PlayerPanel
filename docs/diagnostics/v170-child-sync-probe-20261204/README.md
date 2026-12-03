# v170：父图→子图变量同步探针（2026-12-04）

**目的：确认引擎的父图→子图变量同步，是否落在投影那 3 次 update 的窗口内。**

## 为什么需要

前几轮已排除三种解释，剩下一个具体缺口：

| 已排除 | 依据 |
| --- | --- |
| 写入未落地 | `SetGraphVariableInt` 同步直写 `hkbVariableValueSet`（[v169 静态核实](../v169-writer-attribution-20261203/write-path-static.md)） |
| 写到了一个错的图 | 投影写的就是私有图自己的 values 数组（`write_inputs` → `private_words`） |
| 索引指向别的变量 | 私有图与源图共享同一个 `hkbBehaviorGraphData`（装载时 `data.get() == &data` 强制校验） |

**未排除**：`iRightHandType` 在主图是 `var[35]`，在 `weapequip.hkx` 子图是 `var[12]`（两张表，19 vs 389 个变量，全部同名变量的序号都不同）。两个图之间没有任何显式映射——`hkbBehaviorReferenceGenerator` 只有 `behaviorName`，`hkbVariableBindingSet` 只绑节点成员到**本图**索引，`hkbVariableInfo` 只有 6 字节无映射字段。

所以跨图对应只能靠运行时**按名配对**，值靠引擎复制。投影只跑 3 次 update 且 `dispatch` 前零次；世界是持续 60fps。**这个复制的时机从未被观测过。**

## 探针

挂 `hkbBehaviorReferenceGenerator::UpdateSync`（vtable slot 0x19，RVA `0xACCE90`）。

偏移不是猜的——该函数的反汇编里明确加载子图指针：

```
0xacce90  48 89 5C 24 08   mov [rsp+8], rbx
          57               push rdi
          48 83 EC 20      sub rsp, 20h
          48 8B 02         mov rax, [rdx]          ; context
          49 8B D8         mov rbx, r8
          48 8B 78 58      mov rdi, [rax+58h]
          48 8B 41 50      mov rax, [rcx+50h]      ; ★ child = reference->behavior (+0x50)
          80 78 42 02      cmp byte [rax+42h], 2   ; cloneState == kClone
          75 0B            jne ...
          E8 D7 73 FE FF   call ...                ; 转发进子图
```

- 子图偏移 `+0x50`（`Behavior_Reference_Child_Offset`）
- `+0x42` 是 `hkbNode::cloneState`，值为 2 表示 `kClone`

探针对每个同步事件，读子图自己的 `variableValueSet`（`+0x10` data / `+0x18` count），按名查 `iRightHandType`、`iRightHandEquipped`、`IsEquipping`、`currentDefaultState`，输出子图侧索引与值。

输出行：

```
CHILD SYNC tsc=… ref=0x… child=0x… name='iRightHandType' child-index=12 child-value=4
```

## 判读

| 观察 | 含义 |
| --- | --- |
| 拔刀前后出现 `name='iRightHandType' child-value=4` | 同步确实发生，且值到达子图 → 投影缺的是「等待一次同步」 |
| 只出现 `child-value=0` | 同步发生但父图当时还是 0 → 投影的写入顺序有问题 |
| 完全没有 `iRightHandType` 行 | 子图不声明该名字，或该引用类型不走这条同步 |
| `probe=unavailable reason=head-mismatch` | 本地版本与预期不符，需重核 RVA |

## 配置

```ini
[Experiment]
SourceChildSyncProbe=true
SourceVariableWriteProbe=true
SourceNodeTrace=true
SourceTimeline=on
PanelClipProjection=false
```

## 采集

与上一轮相同：背包装钉锤 → 回世界 → F7 → 拔刀 → 收刀 → 存日志。

## 构建

- DLL `7B933384…b713d6`
- 离线 **10+7+3+2+7+8+5**（新增 `child_sync_probe_policy_test` 5 例：子图偏移常量、空指针拒绝、越界计数拒绝、正常可报、索引边界）
- 回退：`dist/v170-child-sync-probe-20261204/CharacterPanel-pre.dll`（v169）
