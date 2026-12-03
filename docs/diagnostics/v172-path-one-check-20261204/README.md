# v172：路径一验证——子图读的是哪份值（2026-12-04）

**问题：投影派发 `WeapEquip` 时，`weapequip` 子图自己的变量表里 `iRightHandType` 是几？**

## 背景

已确认的事实链：

| 事实 | 依据 |
| --- | --- |
| `weapequip` 是 shareable 子图（`copy=3`），不与父图复制值 | v171 实测 `CHILD SYNC ... copy-state=3 skipped=not-a-clone` |
| 私有图的 `rootGenerator` 就是源图那一个对象 | 装载校验 `candidate_graph->rootGenerator == source_graph->rootGenerator` |
| BFR 被显式排除在私有化之外 | `shared_wrapper()` 用 vtable 判定 |
| `weapequip` 对 `iRightHandType` 只有读绑定（38 处全是 `selectedGeneratorIndex`） | `weapequip_v3_full.txt` |

推论：子图的值数组属于源图，而投影写的是私有图自己的数组——**两者不是同一份**。

但世界侧引擎在背包期间已经写入 `iRightHandType 0→4`（`OnItemEquipped`，`0x66BA85`）。若子图直接读源图那份，它**本应已经看到 4**。

## 本轮改了什么

`sample_child_values(graph, tag)`：在私有图的 activeNodes 里按 vtable 找第一个 `hkbBehaviorReferenceGenerator`，读它的 `+0x50` 子图指针，再读子图自己的 `variableValueSet`，按名输出四个词的值。

调用点（`panel_clip_projection.cpp`）：

```cpp
sample_child_values(*graph, "before-dispatch");
window.armed = true;
dispatch(graph, scratch->context(), &event);
sample_child_values(*graph, "after-dispatch");
```

**纯只读**：不写任何值，不持有引用。

## 判读

输出形如：

```
CHILD SAMPLE tag=before-dispatch child=0x… copy-state=3 words=19 name='iRightHandType' child-index=12 child-value=?
```

| `before-dispatch` 的值 | 含义 | 下一步 |
| --- | --- | --- |
| `4` | 子图已读到引擎写的正确值 | **投影根本不需要写这个变量**——去掉写入即可，零风险 |
| `0`（或旧值） | 子图读的不是引擎写的那份 | 路径一失败，需评估彻底私有化子图（路径二） |
| `status=no-reference-node` | 派发前 BFR 不在活动集 | 采样点要移到 dispatch 之后 |
| `status=child-unavailable` | 子图指针为空 | BFR 未装载，需查装载阶段 |

## 配置

```ini
[Experiment]
PanelClipProjection=true     ← 必须开，否则走不到采样点
IndependentGraph=off
DisplayPose=false
SourceChildSyncProbe=true
SourceVariableWriteProbe=true
SourceNodeTrace=true
SourceTimeline=on
```

## 采集

同一测试存档，钉锤 `000139B8` 不在右手：

1. 开背包 → 开面板 → 装备钉锤
2. 观察面板预览
3. 关背包
4. 保存 `CharacterPanel.log`

## 构建

- DLL `1EB84375…bb306d`
- 离线 10+7+3+2+7+8+5
- 回退：`dist/v172-path-one-check-20261204/CharacterPanel-pre.dll`（v171）
