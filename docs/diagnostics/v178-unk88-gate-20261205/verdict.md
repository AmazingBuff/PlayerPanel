# v178 判读：`unk88=1`，但条目没有独立克隆（2026-12-05）

**结论：`weapequip` 那条活动节点条目 `unk88=1`（60079 会处理它），但 `node-clone` 与 `node-template` 是同一个指针、`clone-state=0`（kDefault）。子图拿不到可运行实例，值表自然不存在。**

## 证据

日志 [CharacterPanel-v178-unk88.log](CharacterPanel-v178-unk88.log)（SHA-256 `87b9e26c…7101bb`，213,037 B）。DLL `946b79a8…9ceff79c`。

唯一一条读到条目的采样：

```
[16:39:41.271] INPUT TABLES tag=after-dispatch ref-index=7 unk88=1
              node-template=0x1cd34579d30
              node-clone=0x1cd34579d30
              behavior=0x1cd732152c0
              clone-state=0
[16:39:41.271] CHILD SYNC ref=0x1cd34579d30 child=0x1cd35282070 copy-state=0 skipped=not-a-clone
```

四个采样点里只有 `after-dispatch` 读到条目（`active=111`），其余三点（`before-dispatch` / `after-update` ×2 / `drive-done`，`active=97`）都是 `ref-index=-1`。所以这个条目只在 dispatch 把它拉进活动集的那一瞬间存在。

## 三个读数的含义

### 1. `unk88=1` —— 60079 会处理它

按 v178 的静态依据，`unk88 != 0` 让条目走到 `140b0fe5f: call *0x38(%r8)`（槽 7，`Deactivate`）。所以"被跳过"这个分支排除了。

也就是说：**每次 Update 的 60079 都会把这条条目送进停用路径。** 这解释了为什么它在 `after-update` 就已经从活动集消失（`active 111 → 97`）。

### 2. `node-clone == node-template` —— 没有独立实例

这是根因所在。`hkbNodeInfo` 的两个字段指向同一地址 `0x1cd34579d30`，说明私有图**没有为这条 BFR 做克隆**，直接引用了共享 authored 模板。

`private_active_nodes()`（`panel_clip_projection.cpp:614-628`）的检查是：

```cpp
if (!item.nodeClone || !item.nodeTemplate || !item.behavior) return false;
if (shared_wrapper(*item.nodeClone)) continue;          // BFR 在此被放行
if (window.authored.contains(item.nodeClone) || ...) return false;
```

`shared_wrapper()` **只用于跳过这条"是否指向源图克隆"的检查**，本身不做克隆也不阻止克隆（`shared_wrapper` 在 `:322` 只有三个 vtable 比较；另有一处用于绑定同步跳过 `:355`）。所以它是"放行"而不是"致因"——克隆没发生是上游的事。

因此本轮只能确认：**这条 BFR 在私有图里没有克隆**，且现有校验不会因此报错。

### 3. `clone-state=0` —— 与 `UpdateSync` 的判定闭合

`hkbNode::CloneState` 是 `{kDefault=0, kTemplate=1, kClone=2, kShareable=3}`。`UpdateSync` 的实现是 `cmp byte [rax+42h], 2 / jne skip`，只对 `kClone` 转发。`0` 走 `jne` 跳过。

60079 的节点后处理 `0xAB4200` 也有同型判定：

```
140ab4261: movzbl 0x42(%rdx),%eax    ; cloneState
140ab4265: sub    $0x2,%al
140ab4267: cmp    $0x1,%al           ; 是否在 {2,3}
140ab4269: ja     0x140ab4273        ; 不在 → 跳过释放
140ab426e: call   0x140a883a0        ; 在 → Release
```

`0` 不在 {2,3}，所以连释放都不做——它被当作共享数据对待。

## 修正

| 之前的说法 | 现在的事实 |
| --- | --- |
| v177：子图可能"被跳过"或"被停用" | `unk88=1` → **被停用**，不是被跳过 |
| v177：`variableValueSet` 从未分配，因为没走 Activate | 更准确：**没有独立节点实例**，所以既没有值表、也不参与 `UpdateSync` |
| 方案一（写共享源表） | 仍然无效：源图 `iRightHandType` 本来就是 4 |

## 根因链（完整）

```
私有图装载：rootGenerator 与源图同址（装载校验强制 shared-authored-root=true）
  → WeapEquipBFR 条目 nodeClone = nodeTemplate（未克隆，clone-state=0）
  → UpdateSync 的 cmp [child+0x42],2 跳过（不复制变量）
  → 60079 里 unk88=1，条目走进槽 7 Deactivate
  → 该条目被移出活动集（active 111→97）
  → 子图始终没有 variableValueSet
  → WeapRightReplace_ForceEquipMSG 读到自己表里的 0
  → 选索引 0 = H2H 分支，不是 Mac_Equip
```

## 下一步

问题现在收敛到一处：**为什么这条 BFR 没有被克隆成 `kClone`。**

可查方向（按可行性排序）：

1. **克隆由谁执行。** `nodeCloneToTemplateMap` / `nodeTemplateToCloneMap` 是私有图自己的两张表（装载校验要求与源图不同址），但 BFR 条目没进克隆流程。查 `Guarded_Clones` 的 12 个入口是否覆盖 BFR 的 clone 槽（`Clone_Slot` 来自 vtable）——若 BFR 的 vtable 槽不在那 12 条里，它就永远不会被克隆。
2. **`Activate` 的 60079 是否本该克隆。** 60079 里对条目的处理是槽 7（`Deactivate`），而克隆动作另在 `0x140AB3FE0`（`cmpb $0x2,0x42(%rdx)` 后走 `nodeTemplateToCloneMap` 查询）。若那个查询对 BFR 返回空，就只能退回模板本身——这正是 `cmove %rbx,%rax`（`:140ab4006`）那条回退路径。
3. **是否必须克隆。** 另一条路是接受"BFR 共享模板"，改为不依赖它的值表——但那等于放弃图内选名，回到 v138–v150 的静态查表路线。

我倾向先查第 1 项：把私有图里所有 `activeNodes` 条目的 `nodeClone == nodeTemplate` 情况统计一遍（读 `behavior` 名即可），确认这是 equip 特有还是全局现象。纯只读，且能一次定方向。

## 边界

- 条目只在 `after-dispatch` 那一刻存在于活动集，其余三点读不到；所以 `unk88` 只观测到一个时刻，不能断言它全程为 1。
- `unk88` 的语义仍未定（CommonLib 记为 `unk88`）。本文只使用"60079 用它分流"这个指令级事实。
- `node-clone == node-template` 是本次运行的读数，未与其它 BFR（`MT_BehaviorBFR` 等）对照；若其它 BFR 也如此，说明这是全局设计而非 equip 特有。
