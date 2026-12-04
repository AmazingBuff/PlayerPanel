# v169 静态核实：变量写入是同步直写（2026-12-03）

**结论**。`AE32886` 遍历图管理器中的图，按名写入变量。实际指令 `0xBB683D` 同步写入 `hkbVariableValueSet` 的 int32 数组，该调用不会推进图更新。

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
  E8 B3 8F 66 00    call 0xBB6790
  尾部 [0x54D830..] 仅做变量索引还原与析构，无图更新调用

0xBB6790（每图写入）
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

投影通过 `write_inputs` 直接写入自己的根图变量数组。原生绑定以当前子图的 `variableIDMap` 和角色根图的映射解析索引，例如 `weapequip.hkx` 的局部 `var[12]` 对应根图中的 `iRightHandType`（该轮索引 `35`）。要观察赋值传到哪一层，应读取 `Weap_Equip_MSG+0x58` 和实际枚举子节点使用的 `+0x59`。 [根图绑定反汇编](../panel-equip-projection-20261204/README.md#native)

## 证据来源

- 解包镜像 `build/g1-audit-20261023/SkyrimSE.original.exe.unpacked.exe`（SHA-256 `843823C1…`，与 G1 审计同一份）。
- 各地址均为 RVA，基址由运行时 `0x7ff6b001b7b0 - 0x54B7B0 = 0x7ff6afad0000` 反推核对。
