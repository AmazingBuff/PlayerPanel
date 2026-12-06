# v181 判读：两个 BFR 的子图都没有值表（2026-12-05）

**结论：`WeapEquipBFR` 与 `MT_BehaviorBFR` 的子图**都是** `no-values`。对照失败——BFR 子图普遍不持有 `variableValueSet`，这与"装载器漏了 equip"的假设不符。**

## 证据

日志 [CharacterPanel-v181-reference.log](CharacterPanel-v181-reference.log)（SHA-256 `f62a09af…954ee`，247,044 B）。DLL `473b887b…3150a9`。

```
[23:16:39.400] REFERENCE CHILD tag=private-after-dispatch index=7  name='WeapEquipBFR'
               ref=0x204b48f9d30 clone-state=0 child=0x204b5602070 child-words=0x0 child-vars=19  state=no-values
[23:16:39.400] REFERENCE CHILD tag=private-after-dispatch index=29 name='MT_BehaviorBFR'
               ref=0x204b48efee0 clone-state=3 child=0x204b54a3120 child-words=0x0 child-vars=75  state=no-values
```

两个子图都声明了变量数（19 / 75），但都没持有 word 数组。

## 两点值得注意

### 1. `clone-state` 不同：0 vs 3

`WeapEquipBFR` 是 `kDefault(0)`，`MT_BehaviorBFR` 是 `kShareable(3)`。这个差异说明它们是**被不同路径处理的**：

- `kShareable(3)` 是克隆槽写入的值（`movb $0x3`）——说明 `MT_BehaviorBFR` **走过**克隆槽；
- `kDefault(0)` 没被写过——`WeapEquipBFR` 连克隆槽都没进。

这与 v178 的 `unk88=1` 不矛盾：`unk88` 是活动集条目的标志，与是否进克隆槽是两回事。

### 2. `SELECTOR WALK` 的 `value=0` 是空表读数

复读 `selector_walk.cpp:374-377`：

```cpp
const RE::hkbVariableValueSet* const values = graph.behavior->variableValueSet.get();
log_selector_detail(..., values ? read_at<std::uintptr_t>(values, 0x10) : 0,
                         values ? read_at<std::int32_t>(values, 0x18) : 0);
```

`variableValueSet` 为空时 `value_words = 0`，`log_selector_detail` 里 `variable < word_count`（`word_count` 也是 0）直接不成立，输出 0。所以那三行 `var=12 value=0` **不携带任何信息**——不是"读到 0"，是"没有表可读"。

这一条修正了 v174/v177/v181 判读里的一个隐含误读：那三行不能作为"选择器看到 0"的证据。

## 修正记录

| 说法 | 状态 |
| --- | --- |
| v181 README 预期"MT_BehaviorBFR 子图会是 runnable" | **否证**。两者都是 `no-values` |
| "差异在装载器漏了 equip" | **不成立**。两个文件的装载结果相同 |
| `SELECTOR WALK` 的 `value=0` 表示选择器读到 0 | **不成立**。空表时恒输出 0 |
| v180："私有图克隆了 106 个节点" | 仍成立（`inst[clone=106]`） |

## 现在的事实集

1. 私有图**正常克隆**了 106 个节点（v180）。
2. 只有 BFR 及其 `.hkb` 容器不克隆（v180，与源图一致）。
3. 所有 BFR 的 `+0x50` 子图**都没有 `variableValueSet`**（v181）。
4. 但子图内部的节点是**被克隆的**（`Mac_Equip`、`Weap_Equip_MSG` 等在 v180 里 `distinct=1`）。

第 3 与第 4 并存，是本轮最值得注意的一点：**子图的节点被克隆了，子图本身却没有值表。** 这意味着把子图当作独立运行图来读值，可能是错的方向——引擎里这些子图节点克隆后，变量从**父图**的表读。

## 下一步：必须测源图同一点

v181 只测了私有图。判断"BFR 子图普遍没有值表"是否**正常**，要看世界侧同一个 BFR 的子图在装备时是什么状态。

已部署 **v182**（`619e7e9a…6c64e5d`），在 `after-dispatch` 时同时输出：

```
REFERENCE CHILD tag=private-after-dispatch ...
REFERENCE CHILD tag=source-after-dispatch  ...
```

判读：

| 源图子图 | 私有图子图 | 结论 |
| --- | --- | --- |
| `runnable` | `no-values` | 私有图确实缺值表，问题在激活/装载 |
| `no-values` | `no-values` | **BFR 子图本来就没有值表**，选名不靠子图的值数组——投影的整个方向要改 |

第二种情形会推翻"给子图建值表"这条思路，意味着 `iRightHandType` 是通过别的路径到达选择器的（例如引擎在激活时把父图的值直接写进选择器的 `selectedGeneratorIndex` 成员，而不是通过子图的值表）。

## 产物

- v181 DLL `473b887b…3150a9`（本轮证据）。
- v182 DLL `619e7e9a…6c64e5d`，已部署，待跑。
- 回退：`dist/v182-source-children-20261205/CharacterPanel-pre-v181.dll`。
- 离线测试 **22 + 8 + 10 + 2** 全过（v182 只加了调用点，无新判据）。
