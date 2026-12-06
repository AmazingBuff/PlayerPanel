# v181：所有 BFR 的子图对照（2026-12-05）

**目的：判定 `WeapEquipBFR` 子图没有值表，是"装载器没递归"，还是"这个文件特殊"。**

对照组是 `MT_BehaviorBFR`：它同样是包装器（v180 实测 `distinct=0 shared=1`），但它的子图内部节点（`MT_LeftHandOverride`、`MT_RootBehavior` 等）在 v180 里是 `distinct=1`，说明那个子图是活的。

## v180 已确认的基线

```
graph=private active=111 distinct-clone=106 shared-instance=5 tmpl[template=106] inst[clone=106]
graph=source  active=106 distinct-clone=95  shared-instance=11 tmpl[template=102] inst[clone=95]
```

**私有图确实克隆了 106 个节点，全部 `kClone(2)`。** v179 的"整树没克隆"是测量口径错误（读了模板侧字节）。真正不克隆的只有包装器类：

```
kind='WeapEquip.hkb'   distinct=0 shared=1
kind='WeapEquipBFR'    distinct=0 shared=1
kind='MT_Behavior.hkb' distinct=0 shared=1
kind='MT_BehaviorBFR'  distinct=0 shared=1
```

源图同样如此（`shared-instance=11`），所以这是引擎设计，不是私有图缺陷。

## 本轮新增

`log_reference_children()`（`src/animation/behavior_graph/child_sync_probe.{h,cpp}`）遍历私有图活动集里**每一个** `hkbBehaviorReferenceGenerator`，读它 `+0x50` 的子图，输出：

```
REFERENCE CHILD tag=<tag> index=<i> name='<节点名>' ref=<ptr> clone-state=<n>
                child=<ptr> child-words=<ptr> child-vars=<n> state=<runnable|no-values|no-data|missing>
```

判据固化在 `child_sync_probe_policy.h`：

```cpp
enum class ReferenceChildState { kMissing, kNoData, kNoValues, kRunnable };
classify_reference_child(child_present, child_words, child_var_count)
```

- `kMissing`：`+0x50` 为空，引用未解析
- `kNoData`：无 `data`（`child_var_count < 0`）
- `kNoValues`：有数据、声明了变量，但没有 word 数组 → **v177/v178 在 `WeapEquipBFR` 上测到的形状**
- `kRunnable`：两者都有

## 判读

| 观测 | 结论 | 下一步 |
| --- | --- | --- |
| `MT_BehaviorBFR` 的子图 `state=runnable`，`WeapEquipBFR` 是 `no-values` | 差异在**装载**：同一个 BFR 机制，两个文件的装载结果不同 | 查 `63585` 的递归装载，或 `weapequip.hkx` 的装载触发条件 |
| 两者都是 `no-values` | BFR 子图普遍不装载，`MT_*` 内部节点的克隆来自别处 | 需要重新定位 `MT_LeftHandOverride` 的归属图 |
| 两者都是 `runnable` | 子图有值表，问题在别处（写入口 / 读取时机） | 回查 `INPUT TABLES` 的 `child-words` 是否真为 0 |
| `no-data` 或 `missing` | 引用未解析 | 查 `+0x50` 的填充时机 |

## 产物

- DLL `473b887b…3150a9`，已部署。
- 回退：`dist/v181-reference-children-20261205/CharacterPanel-pre-v180.dll`。
- 离线测试 **22 + 8 + 10 + 2** 全过（新增 1 例：四种子图状态分类）。
- 开关沿用 `CandidateCloneGateProbe=true`（`log_reference_children` 与 census 共用该开关）。

## 采集

只看 `REFERENCE CHILD` 若干行，重点比 `WeapEquipBFR` 与 `MT_BehaviorBFR` 两行的 `state=`。流程同前。
