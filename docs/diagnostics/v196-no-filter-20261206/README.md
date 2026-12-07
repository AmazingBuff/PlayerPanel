# v195 判读：`nodeInfo.behavior` 与 `context.behavior` 是同一个地址（2026-12-06）

**v195 回答了这个唯一的分歧点，并且顺带否定了整个过滤思路的必要性。**

## 一、决定性对比

日志 [CharacterPanel-v195-run.log](CharacterPanel-v195-run.log)（SHA-256 `f36ec699…4577202a`，271,466 B）。

```
23:29:46.475  channel=node-behavior tag=settle index=0 name='Mac_Equip'
              nodeInfo.behavior=000001E8B5682070 nodeTemplate=000001E8B5688750 nodeClone=000001E8F36CE3C0
23:29:51.149  clip-miss index=0 graph=0x1e8b5682070 name='Animations\Mac_Equip.hkx'
```

**`nodeInfo.behavior` = `context.behavior` = `0x1E8B5682070`。同一个地址。**

这排除了 v194 提出的第二种可能（异源）。活跃集记录的归属图是对的，两个字段一致。

## 二、为什么仍然 missed —— 时序

同一窗口的时间线：

```
23:29:45.146  status=window graph=000001E8F3911400 active=106   watched-graphs=3
23:29:45.579  watched-graphs count=4 active=121
23:29:46.475  node-behavior tag=settle  active=94  matched=10
              ├ Mac_Equip  index=0  nodeInfo.behavior=0x1E8B5682070   ← 此刻在活跃集里
              └ WeapEquipBFR index=7 nodeInfo.behavior=0x1E8F3911400
23:29:46.601  watched-graphs count=5 active=126                 ← 集合最后一次扩展
23:29:51.149  clip-attribution watched-graphs=5 ... missed=7
              clip-miss index=0 graph=0x1e8b5682070              ← 但从未进集合
```

**`Mac_Equip` 在 settle 快照里（t≈1326 ms）确实在活跃集第 0 项，`behavior=0x1E8B5682070`。而集合最后一次扩展是 t=1454 ms，`count=5`，仍然没有这个地址。**

这说明 `collect_watched_graphs()` 在 t=1454 扫活跃集时，`Mac_Equip` 已经不在里面了（`active=126` 是另一套节点）。而它的激活（`clip-miss index=0`）发生在更早。

**结论：激活先于任何能发现它的采样。** 提高采样率只能缩小窗口，不能消除。

## 三、更重要的发现：过滤根本不需要

```
status=clip-attribution seen=26
```

**整个 6 秒窗口只有 26 次 `Activate` 调用。**

v190 那次 `foreign-activations=1589` 是假的——每帧重新数同一个环累积出来的。真实事件量是 26，而环容量 512，绰绰有余。

**所以整个「按图身份过滤」的设计从头就是多余的。** 三次尝试（v191 单图、v193 集合、v194 增量集合）都是在解决一个不存在的问题，反而制造了三个新 bug：

| 版本 | 方案 | 结果 |
| --- | --- | --- |
| v190 | 共享环 + 每帧重数 | `foreign=1589` 假象 |
| v191 | 单图过滤（`context.behavior`） | 全被丢弃（子图 ≠ 根图） |
| v193 | 活跃集建集合（首帧固定） | 集合只有 3，追不上 |
| v194 | 每帧增量扩集合 | 集合到 5，仍追不上 |
| **v196** | **不过滤，全收，读的人按名字挑** | 26 条 vs 512 容量 |

## 四、v196 的改动

### 弃用整个身份过滤

```cpp
void arm_recording();     // 窗口开：清环 + 置位
void disarm_recording();  // 窗口关：清位
bool recording_armed();
```

`record()` 变成：未武装时只维护共享环（`latest_for()` 和普通预览依赖它）；武装时**额外**把所有激活拷进 watched 环，不做任何身份判断。

### 删掉的

- `watch_graphs` / `watch_graph` / `unwatch_graph` / `extend_watched_graphs` / `watched_graph_count`
- `Watched_Graph_Cap`、`s_watched_set`、`s_watched_set_size`
- `collect_watched_graphs()`（探针侧）
- `status=watched-graphs` 行
- `status=clip-miss` 行（不再有 miss）

### 保留的

`channel=clips` 仍打印 `graph=`，因为归属图本身是有用的**结果**（不是过滤依据）。`status=clip-attribution` 简化为：

```
status=clip-attribution seen=<n> ctx-field=<n> via-character=<n> unresolved=<n>
                       recorded=<n> recorded-dropped=<n>
```

## 五、产物

- **v196 已部署**：DLL `70551f69…83fbb3c`。
- 回退：`dist/v196-no-filter-20261206/CharacterPanel-pre-v195.dll`（v195，`ad1c2e8c…f4d9ed1b`）。
- 离线测试 **14 + 24 + 8 + 10 + 2 + 7** 全过。
- 开关不变：`WorldEquipProbe=true`。
