# v171 判读：`UpdateSync` 被调用，但 shareable 子图直接共享值（2026-12-04）

**结论：`WeapEquipBFR → WeapEquip.hkb` 这条链确实经过 `UpdateSync`，且发生在 `Mac_Equip` 激活前 20 ms。但 `copy-state=3`（`kShareable`）让它跳过复制——shareable 子图与父图共用同一份值数组，「父图→子图复制滞后」的假设彻底不成立。**

## 证据

日志 [CharacterPanel-v171-shareable.log](CharacterPanel-v171-shareable.log)（SHA-256 `2619dfdf…e5d1a2`，212,310 B）。

```
[00:20:34.700] CHILD SYNC ref=0x25f347b9d30 child=0x25f354c2070 copy-state=3 skipped=not-a-clone
[00:20:34.700] CHILD SYNC ref=0x25f45323260 child=0x25f4508a160 copy-state=3 skipped=not-a-clone
[00:20:34.720] IsEquipping 0→1, currentDefaultState 0→10
[00:20:34.720] node-delta added=15 (Mac_Equip / Weap_Equip_MSG / WeapEquipRoot …)
```

指针对上，来自同一份 delta：

```
node-delta … clone=0x25f347b9d30 clone-id=14169 … name='WeapEquipBFR'   copy=3
node-delta … clone=0x25f354c2070 clone-id=28056 … name='WeapEquip.hkb'  copy=3
```

`ref` 是 BFR 节点，`child` 是它引用的行为图——正是探针读的那两个字段。

全 7 条输出无一例外 `copy-state=3`。

## 机制

`UpdateSync`（`0xACCE90`）的实现：

```asm
48 8b 41 50      mov  rax, [rcx+50h]     ; child
80 78 42 02      cmp  byte [rax+42h], 2  ; kClone?
75 0b            jne  +0x0B              ; → 跳过复制
```

`kShareable(3)` 走 `jne`，不复制。这不是遗漏，而是设计：shareable 子图**与父图指向同一个值数组**，本来就没有需要同步的东西。

这正面解释了世界侧为什么一次写入全局立即可见。

## 对投影的含义（重要修正）

投影强制私有化：

```cpp
graph->nodeTemplateToCloneMap  != source_graph->nodeTemplateToCloneMap &&
graph->nodeCloneToTemplateMap  != source_graph->nodeCloneToTemplateMap
```

而世界侧的 `WeapEquipBFR`/`WeapEquip.hkb` 是 `copy=3` 的**源工程模板对象**，其 `variableValueSet` 就是源图那一份。

**由此推出的关键差异**：

| | 主图 `iRightHandType` 写入位置 | `weapequip` 读到的值 |
| --- | --- | --- |
| 世界 | 源图 values 数组 | 同一份（shareable）→ 立即可见 |
| 投影 | **私有图** values 数组 | 若 BFR 仍指源模板 → **读源图那份，看不到投影的写入** |

即：投影把输入写进了一个**共享链之外**的数组。

这与 `write_inputs` 的代码一致：

```cpp
window.private_words[input.index].i = input.value;   // private_words = 私有图的数组
```

## 待验证的下一步

只需读一次数据即可确认：投影在 `dispatch` 前，比较

- 私有图 `variableValueSet` 的 `var[35]`
- `WeapEquipBFR` 的 `child`（即 `weapequip.hkb` 图实例）的 `variableValueSet` 的 `var[12]`

若两者是不同数组且子图那份为 0，则机制确认，修法方向随之明确（让输入写进子图实际读的那份，或在私有化时一并私有化 BFR 引用的子图）。

v170 探针已经能读到 `child` 指针与它的 `variableValueSet`——只需把采样点从「`UpdateSync` 触发时」改成「投影 `dispatch` 前后各一次」。

## 构建

- v171 DLL `2364D66D…bab323`
- 离线 10+7+3+2+7+8+5
- 回退：`dist/v171-child-sync-copy-state-20261204/`
