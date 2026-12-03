# v169 静态核实：变量写入是同步直写（2026-12-03）

**结论：`SetGraphVariableInt`（`AE32886`）同步直写 `hkbVariableValueSet` 的 int32 数组，无队列、无延迟、无脏标记，且不推进图。因此「写入未落地」不是投影写 4 失败的原因。**

## 完整调用链

```
AE32886 (0x54B7B0)  IAnimationGraphManagerHolder::SetGraphVariableInt
  44 89 44 24 18    mov  [rsp+18h], r8d      ; 值入栈
  48 83 EC 28       sub  rsp, 28h
  4C 8D 44 24 40    lea  r8, [rsp+40h]       ; r8 = 值的地址（按指针传）
  E8 5D 1F 00 00    call 0x54D720            ; → AE32932
  48 83 C4 28       add  rsp, 28h
  C3                ret                       ; 之后无任何处理

AE32932 (0x54D720)
  遍历图管理器持有的图（[rbx+0x50] 计数，[rbx+0x48] 数组），每图一次：
  E8 B3 8F 66 00    call 0xBB678E
  尾部 [0x54D830..] 仅做变量索引还原与析构，无图更新调用

0xBB678E（每图写入）
  48 63 41 08       movsxd rax, [rcx+8]      ; rax = 变量索引
  85 C0             test eax, eax
  3B 47 18          cmp  eax, [rdi+18h]      ; 越界检查（count 在 +0x18）
  48 8B 47 10       mov  rax, [rdi+10h]      ; rax = values 数据指针（+0x10）
  89 2C 88          mov  [rax+rcx*4], ebp    ; ★ 直接写 int32
```

`[rdi+0x10]` 与 `[rdi+0x18]` 分别是 `hkbVariableValueSet` 的 data 指针与 count，和探针 `source_timeline.cpp` 里的 `kWordDataOffset = 0x10` / `kWordCountOffset = 0x18` 完全一致。

## 三个附带结论

1. **同步**。`mov [rax+rcx*4], ebp` 是普通内存写，其后没有任何排队/标记逻辑。函数返回时值已经在内存里。
2. **不推进图**。`AE32932` 的尾部只有计数还原与析构，不调用任何 update/activate。写变量不会触发图重新求值。
3. **作用于管理器持有的全部图**。写入遍历 `[rbx+0x48]` 数组覆盖的每一个图，不是单一目标图。

## 对投影的诊断意义

此前假设「v161 写 `iRightHandType=4` 不捕获，是因为写入未在变量槽落地」——**该假设被证伪**。

剩余两种解释，都有静态线索支持：

### A. 写到了错误的图

`AE32932` 只遍历**图管理器持有的图**。投影走的是隔离图路线（`63555` 建私有壳 + `63585` 装载），这个私有图是否登记在同一个 `IAnimationGraphManagerHolder` 的数组里，**尚未确认**。若不登记，写入落不到它上面。

### B. 选择器读的是子图自己的变量表

静态 dump 显示同一个名字在不同图里有不同索引：

| 图 | 绑定 | 索引 |
| --- | --- | --- |
| `0_Master.hkb` `root/Root/mg` | `selectedGeneratorIndex ← iRightHandType` | `var[35]` |
| `weapequip.hkb` `WeapRightReplace_ForceEquipState` | `selectedGeneratorIndex ← iRightHandType` | `var[12]` |

如果主图与子图各有独立变量表，只写主图那份不会让子图的选择器看到新值。

## 下一步的判别方法

在投影里读取私有图的 `variableValueSet`，写入前后各取样一次，直接观察：

- 写入后**私有图**的槽位值变了 → 走 B：子图变量表未同步
- 写入后私有图槽位**没变** → 走 A：私有图不在写入遍历范围

这是一个只读、离线的判定，不需要新增探针——现有 `SourceControl` 快照已经会读变量字，只要把范围扩到私有图即可。

## 证据来源

- 解包镜像 `build/g1-audit-20261023/SkyrimSE.original.exe.unpacked.exe`（SHA-256 `843823C1…`，与 G1 审计同一份）。
- 各地址均为 RVA，基址由运行时 `0x7ff6b001b7b0 - 0x54B7B0 = 0x7ff6afad0000` 反推核对。
