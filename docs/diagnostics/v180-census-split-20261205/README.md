# v180：克隆计数拆成 template / clone 两侧（2026-12-05）

**目的：修正 v179 的测量口径。v179 只读 `nodeTemplate->cloneState`，而实际运行的是 `nodeClone`。两者混在一起无法区分"从未克隆"与"克隆了但模板字节没更新"。**

## 为什么要拆

v179 的探针读的是：

```cpp
int const state = static_cast<int>(entry.nodeTemplate->cloneState.get());
```

而引擎的判定链是「读 `nodeTemplate` 的字节决定要不要克隆」，活动集里真正跑的是 `nodeClone`。所以：

- 若 `nodeClone != nodeTemplate` 但 `nodeTemplate->cloneState` 仍是 1/0，v179 会把"已克隆"误报成"未克隆"；
- 反之亦然。

## 静态补充：克隆槽不是一律共享

`Guarded_Clones` 里的普通节点克隆槽（`0xAEBAB0`，`0xAF02D0` 同构）：

```asm
140aebab0: cmpq $0x0,0x10(%rcx)   ; hkbBindable::variableBindingSet
140aebabe: jne  0x140aebad2        ; 非空 → 真克隆
140aebac0: movb $0x3,0x42(%rcx)    ; 空   → 标 kShareable，返回自己
140aebae3: mov  $0x60,%edi         ; 分配 sizeof(0x60)
140aebaf1: call *0x8(%rax)
```

而三个"共享包装器"的槽是无条件短桩（`0xAB2160` / `0xACCE30` / `0xAEAF10`），三者逐字节同构：

```asm
140ab2169: movb $0x3,0x42(%rcx)    ; 直接标 kShareable
140ab216d: call 0x140a882e0        ; 引用计数
140ab2172: mov  %rbx,%rax          ; 返回自己
```

所以引擎的规则是三类，不是两类：

| 节点 | 克隆槽 | 结果 |
| --- | --- | --- |
| 有绑定（`+0x10 != 0`） | 分配 + 拷贝 | `kClone(2)` |
| 无绑定 | `movb $3` | `kShareable(3)` |
| 包装器（graph / BFR / pose） | 无条件 `movb $3` | `kShareable(3)`，无分配路径 |

已固化进 `child_sync_probe_policy.h`：

```cpp
enum class CloneRule { kClones, kShares, kWrapper };
clone_rule_for(has_bindings, wrapper_slot)
```

## 本轮改动

`CloneGateCensus` 拆成两侧计数：

```
CLONE GATE tag=<tag> graph=<source|private> active=<n>
           distinct-clone=<n> shared-instance=<n> clone-null=<n>
           tmpl[default= template= clone= shareable=]
           inst[default= template= clone= shareable=]
```

- `distinct-clone`：`nodeClone != nodeTemplate`（真的有独立对象）
- `shared-instance`：两者同址
- `tmpl[...]`：`nodeTemplate->cloneState` 分布
- `inst[...]`：仅对 `distinct-clone` 条目统计 `nodeClone->cloneState`

外加逐类明细（按节点名前缀分组，上限 40 类）：

```
CLONE GATE tag=<tag> kind='<prefix>' distinct=<n> shared=<n>
```

`kind` 取节点名第一个空格前的前缀（如 `hkbStateMachine`、`WeapEquipBFR`），用于看"哪类节点被克隆了"。

## 判读

| 读数 | 结论 |
| --- | --- |
| `distinct-clone` 占多数 | 树**在克隆**；v179 的 `template` 读数只是口径错误，问题局部（BFR 类容器在包装器分支） |
| `shared-instance` 占多数 | 树**没有克隆**，需要重建独立树 |
| `kind='...'` 行显示某些类全 shared、另一些全 distinct | 直接看出哪类是引擎有意不克隆的 |

`clone-null` 非 0 说明有条目连 clone 指针都没有，属异常，需单独看。

## 产物

- DLL `a7069766…8b927c`，已部署。
- 回退：`dist/v180-census-split-20261205/CharacterPanel-pre-v179b.dll`。
- 离线测试 **21 + 8 + 10 + 2** 全过（新增 3 例：绑定/无绑定、包装器永不分配、行判据）。

## 采集

只看 `CLONE GATE` 行。流程同前：钉锤不在右手 → 开背包 → 开面板 → 装备钉锤 → 关背包 → 保存日志。

判读优先看 `graph=private` 那行的 `distinct-clone` 与 `shared-instance` 谁占多数——这直接回答"要不要重建独立树"。
