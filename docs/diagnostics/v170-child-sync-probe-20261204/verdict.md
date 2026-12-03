# v170 判读：探针零输出，根因是 shareable 子图不走同步（2026-12-04）

**结论：`hkbBehaviorReferenceGenerator::UpdateSync` 只对 `cloneState == kClone(2)` 的子图转发变量。`WeapEquipBFR` 与 `WeapEquip.hkb` 都是 `copy=3`（`kShareable`），因此从不经过这条路径——它们直接共享值数组，无需复制。探针一个事件都没等到。**

## 现场

- 日志 [CharacterPanel-v170-zero.log](CharacterPanel-v170-zero.log)（SHA-256 `1ad3e2ed…fbd529`，240,227 B）。
- 探针装上：`CHILD SYNC probe=installed address=0x7ff6b059ce90 child-offset=0x50 watched=4`。
- `grep -c "CHILD SYNC tsc"` = **0**。
- 同轮装备确实发生：`00:14:49.794` `currentDefaultState 0→10`，同 tsc 新增 15 节点含 `Mac_Equip`。

## 根因

`UpdateSync`（RVA `0xACCE90`）的完整实现：

```asm
00acce90  48 89 5c 24 08   mov [rsp+8], rbx
00acce94  57               push rdi
00acce95  48 83 ec 20      sub rsp, 20h
00acce99  48 8b 02         mov rax, [rdx]          ; context
00acce9c  49 8b d8         mov rbx, r8             ; arg
00acce9f  48 8b 78 58      mov rdi, [rax+58h]
00accea3  48 8b 41 50      mov rax, [rcx+50h]      ; child = reference->behavior
00accea7  80 78 42 02      cmp byte [rax+42h], 2   ; cloneState == kClone?
00acceab  75 0b            jne  +0x0B              ; ★ 不是克隆，整段跳过
00accead  48 8b d0         mov rdx, rax
00acceb0  48 8b cf         mov rcx, rdi
00acceb3  e8 d7 73 fe ff   call ...
```

`jne +0x0B` 直接跳到 `0xacceb8` 之后，绕过转发。

本轮装备时新增节点的 copy 值：

```
copy=3  WeapEquip.hkb
copy=3  WeapEquipBFR
copy=1  Mac_Equip / Weap_Equip_MSG / WeapEquipRoot …
copy=2  DefaultBlendResetTransition
```

**两个决定性的 BFR 节点都是 `copy=3`（kShareable）。**

枚举语义（`hkbNode::CloneState`）：

| 值 | 名称 | 含义 |
| --- | --- | --- |
| 1 | `kTemplate` | 模板本身 |
| 2 | `kClone` | 独立克隆，需要同步 |
| 3 | `kShareable` | 可共享，值数组直接共用 |

shareable 子图不需要复制——它和父图指向同一份值。这就是为什么世界侧写一次就对所有共享图可见。

## 这是一个重要发现

此前假设「父图→子图有复制延迟」**对这条路径不成立**：`WeapEquip` 子图是 shareable，本来就没有延迟。

那么投影 `captured=0` 的原因需要重新框定。投影强制私有化：

```cpp
graph->nodeTemplateToCloneMap != source_graph->nodeTemplateToCloneMap &&
graph->nodeCloneToTemplateMap != source_graph->nodeCloneToTemplateMap
```

私有图**不是** shareable——它有自己的值数组。而 `weapequip` 子图在**世界侧**是 shareable（跟源图共值），在**投影的私有图里**却是 `copy=3` 但指向私有 map。

关键差异可能是：投影的私有图里，`WeapEquipBFR` 虽然是 `copy=3`，但它引用的 `weapequip` 行为图实例来自源工程，其值数组与私有图的主图**不再是同一份**。

## 下一步

v171 已加诊断：对 child 为 null 与 `copy-state != clone` 两种情形各输出一次（固定容量去重，钩子内不分配）。上机后可以直接看到：

- 若出现 `copy-state=3 skipped=not-a-clone` → 确认 shareable 路径，需转向查 shareable 子图与私有图的值数组是否同源
- 若仍是零输出 → 说明这个函数在本场景完全不被调用，需要换挂载点

## 构建

- v170 DLL `7B933384…b713d6`（零输出）
- v171 DLL `2364D66D…bab323`（加 copy-state 诊断，已部署）
- 离线 **10+7+3+2+7+8+5**
- 回退：`dist/v171-child-sync-copy-state-20261204/CharacterPanel-pre.dll` … （v169 / v170）
