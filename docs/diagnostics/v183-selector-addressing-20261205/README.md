# v183：绑定到底读哪个图（2026-12-05）

**目的：`0xAE5080` 应用一条绑定时，变量取自 `nodeInfo->nodeClone` 指向的对象。查清那个对象是谁。**

## 静态依据

镜像 `SkyrimSE.original.exe.unpacked.exe`（`843823C1…`），基址 `0x140000000`。

`hkbBehaviorGraph::Update`（58329）对每个活动节点先做绑定同步再调节点 `Update`：

```asm
140ab1bec: call 0x140ac1660      ; hkbBindable 同步（遍历 variableBindingSet）
...
140ab1c36: call *0x28(%rax)      ; 槽 5 = hkbNode::Update
```

`0xAC1660` 逐条转给 `0xAE5080`，后者开头：

```asm
140ae50ac: mov  (%rdx),%rbx        ; rbx = hkbNodeInfo 记录
140ae50b6: mov  0x58(%rbx),%r14    ; r14 = nodeInfo->nodeClone
140ae50ba: cmp  %rdi,0x88(%r14)    ; nodeClone->+0x88 = hkbBehaviorGraph::data
140ae50c1: je   0x140ae52c6        ; data 为空 → 直接返回，绑定不应用
140ae50cb: mov  0xd8(%r14),%rax    ; rax = nodeClone->variableValueSet
```

**结论：绑定读的是 `nodeInfo->nodeClone` 当作 `hkbBehaviorGraph` 时的 `variableValueSet`。**

这与 v181 测的 BFR `+0x50` 子图**不是同一个指针**——那个是引用目标，这个是"节点所属的图"。

## 三层判据

```cpp
binding_can_apply(clone_is_graph, graph_data_present, graph_words)
    = 三者全部成立
```

任一不成立，`0xAE5080` 就在 `0x140ae50c1` 返回，`selectedGeneratorIndex` 成员保持原值（初值 0）。

## 本轮探针

`log_selector_addressing(private, source, "WeapRightReplace_ForceEquipMSG", tag)` 对两张图各输出一行：

```
SELECTOR ADDR tag=<tag> graph=<private|source> index=<i> name='<名>'
              template=<p> clone=<p> behavior=<p>
              clone-is-template=<0|1> clone-is-graph=<0|1>
              graph-data=<p> graph-words=<p> graph-vars=<n> tmpl-clone-state=<n>
```

安全措施：`nodeClone` 只有在 **vtable 确认是 `hkbBehaviorGraph`** 之后才按图读 `+0x88`/`+0xD8`，否则只报 `clone-is-graph=0` 不触碰偏移。

## 判读

| 观测 | 含义 | 下一步 |
| --- | --- | --- |
| `clone-is-graph=1` + `graph-words` 非 0 | 绑定本可应用 → 变量却在别处丢 | 查 `variableBindingSet` 是否真的挂在 MSG 上，以及 `bindingType` |
| `clone-is-graph=1` 但 `graph-data=0` | `je 0x140ae50c1` 短路 | 查该图的 `data` 为何为空 |
| `clone-is-graph=1`、`graph-data≠0`、`graph-words=0` | 有 data 无值表 | 值表未分配（回到 58346 的分配条件） |
| `clone-is-graph=0` | `nodeClone` 不是图对象，`+0x88/+0xD8` 读法不成立 | 说明绑定路径对这类节点无效，`selectedGeneratorIndex` 只能由别处写 |

`source` 那行是基线：世界侧同类绑定若 `graph-words` 非 0，则私有图缺的就是同一张表。

## 产物

- DLL `6abe4f74…f86b7c`，已部署。
- 回退：`dist/v183-selector-addressing-20261205/CharacterPanel-pre-v182.dll`。
- 离线测试 **23 + 8 + 10 + 2** 全过（新增 1 例：`binding_can_apply` 三条件）。
- 开关沿用 `CandidateCloneGateProbe=true`。

## 采集

看两行 `SELECTOR ADDR`（`graph=private` / `graph=source`）。流程同前。
