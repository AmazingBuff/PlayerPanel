# v192 判读：`Mac_Equip` 激活了两次，但归属的是 BFR 子图（2026-12-06）

**诊断成功了——它把「clip 没播」直接否定成「播了，但图身份不匹配」。**

## 一、决定性读数

日志 [CharacterPanel-v192-run.log](CharacterPanel-v192-run.log)（SHA-256 `76e64e93…b4ff94d`，264,574 B）。

```
23:01:18.334  status=window graph=000001F1F3647400 vars=652 active=106
23:01:24.339  status=clip-attribution seen=39 ctx-field=39 via-character=0 unresolved=0
              watched=1 watched-dropped=0 missed=16
23:01:24.339  status=clip-miss index=2  graph=0x1f1b53c2070  name='Animations\Mac_Equip.hkx'
23:01:24.339  status=clip-miss index=3  graph=0x1f1c4f8ca70  name='Animations\Mac_Equip.hkx'
```

三件事同时成立：

1. **`Mac_Equip` 的确激活了，而且两次**（`index=2`、`index=3`）。
2. **它的 `context.behavior` 是 `0x1f1b53c2070` / `0x1f1c4f8ca70`，都不是探针在盯的世界根图 `0x1F1F3647400`。**
3. **`ctx-field=39`**：`hkbContext::behavior` 在世界侧一直有值，不是空的。

第 3 条纠正了 v191 的推断。上一轮在**投影**路径看到 `ctx-behavior=0x0`，我据此判断"context 字段为空导致全部丢弃"。世界侧的实际情况是：字段有值，值是**子图**，而过滤器只接受根图。

## 二、为什么归属是子图

`hkbNodeInfo::behavior`（`+0x60`）本来就为每个活跃节点记录它所属的图。BFR 把子图节点展开进父图的活跃集（v180/v181 测过 `Mac_Equip`、`Weap_Equip_MSG` 都在里面），但**这些节点激活时，`hkbContext::behavior` 报的是子图自己**。

所以 `Mac_Equip` 两次激活分别归属两个不同的 BFR 子图——这符合它同时出现在 `WeapEquip.hkb` 和 `MT_Behavior.hkb` 两条引用链下的结构。

## 三、v193 的修正

### watch 目标从「一个图」改成「一个集合」

```cpp
void watch_graphs(std::span<RE::hkbBehaviorGraph* const> a_graphs);
```

探针在窗口首帧用 `collect_watched_graphs()` 收集：

- 世界根图本身；
- 活跃集里每个 `nodeInfo.behavior` 指向的不同图（上限 64，去重）。

输出改为：

```
status=window graph=<root> vars=652 active=106 watched-graphs=<n>
status=clip-attribution seen=<n> ctx-field=<n> via-character=<n> unresolved=<n>
                       watched-graphs=<n> watched=<n> watched-dropped=<n> missed=<n>
```

`missed` 现在只统计**真正的图集合之外**的激活，所以 `missed=0` + `watched>0` 才能证明归因完整。

### 匹配逻辑改成集合扫描

不分配、不哈希：最多 64 个指针线性扫描，空集合时一次 load 直接返回。

## 四、产物

- **v193 已部署**：DLL `1a651002…300e9681`。
- 回退：`dist/v193-graph-set-20261206/CharacterPanel-pre-v192.dll`（v192，`244dca4a…cbfcbccee`）。
- 离线测试 **14 + 24 + 8 + 10 + 2 + 7** 全过。
- 开关不变：`WorldEquipProbe=true`。

## 五、现在的完整事实集

| 事实 | 证据 | 版本 |
| --- | --- | --- |
| 世界侧播 `Mac_Equip` | `Mac_Equip` 在活跃集第 0 项；`draw` 状态 427→1207 ms | v190/v191 |
| selector 链完整 | `Weap_Equip_MSG[4] → MacEquipMSG[0] → Mac_Equip` | v191 |
| `selected` 必须按字节读 | `member-offset=0x59`；`selected-byte=4` vs `selected-word=1028` | v191 |
| `Mac_Equip` 激活两次 | `clip-miss index=2`、`index=3` | v192 |
| 归属是 BFR 子图 | `graph=0x1f1b53c2070` / `0x1f1c4f8ca70` ≠ 根图 | v192 |
| 投影能进转段 | `after-dispatch currentDefaultState=10 IsEquipping=1 active=111` | v191 |
| 投影留不住转段 | 第一次 Update 后 `active` 111→97，状态回落 0 | v191 |

## 六、下一步

v193 跑一次，`status=clip-attribution` 应该出现 `watched>0` 且 `missed=0`，`channel=clips` 里能看到 `Mac_Equip` 的激活时刻。

拿到时刻后就能回答最后一个问题：**世界侧 `Mac_Equip` 的激活相对于 `currentDefaultState` 10→1 落在哪里**——这决定投影要在哪一步补什么。

投影侧「转段进了但一次 Update 就塌」仍然是独立问题，与 clip 归因无关。同一窗口的两次 `channel=settle` 快照横跨世界侧 106→93→95 三个活跃集状态，可以一起读。
