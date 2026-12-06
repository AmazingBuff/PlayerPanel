# v194 判读：clip 通道终于有数据，但集合追不上 `Mac_Equip` 的归属图（2026-12-06）

**v194 修好了 v193 的两个 bug，clip 通道第一次产出真实数据——也因此把最后一个未知量摆到了明面上。**

## 一、读数

日志 [CharacterPanel-v194-run.log](CharacterPanel-v194-run.log)（SHA-256 `aa37f6f3…da3e85c6`，300,210 B）。

```
23:23:47.558  status=window graph=0000018574C67A40 vars=652 active=106 watched-graphs=3
23:23:47.558  words t=0     iRightHandType=4  IsEquipping=0  currentDefaultState=0
23:23:47.558  draw  t=0     weapon-state=0 (sheathed)
23:23:47.574  watched-graphs t=16 ms count=3 active=106
23:23:47.710  clips t=151 ms ring-index=0 pre-window=1 graph=0x18536163120 name='MT_WalkForwardLeft.hkx'
23:23:47.710  clips t=151 ms ring-index=1 pre-window=1 graph=0x18536163120 name='MT_WalkForwardLeft.hkx'
23:23:47.751  watched-graphs t=193 ms count=4 active=121
23:23:47.752  words t=193 ms IsEquipping=1  currentDefaultState=10        ← 拔刀开始
23:23:47.752  draw  t=193 ms weapon-state=2 (drawing)
23:23:48.242  words t=683 ms iRightHandEquipped=4
23:23:48.242  draw  t=683 ms weapon-state=3 (drawn)
23:23:48.686  watched-graphs t=1127 ms count=5 active=126
23:23:48.686  words t=1127 ms currentDefaultState=1                     ← 拔刀完成
23:23:53.569  clip-attribution seen=16 ctx-field=16 via-character=0 unresolved=0
              watched-graphs=5 watched=8 watched-dropped=0 missed=8
23:23:53.569  clip-miss index=2 graph=0x185362c2070 name='Animations\Mac_Equip.hkx'
23:23:53.569  clip-miss index=3 graph=0x18536c73d70 name='Animations\Mac_Equip.hkx'
```

### 已确认的部分

1. **clip 通道工作正常。** `channel=clips` 打出了真实行（`MT_WalkForwardLeft`），带 `graph=` 归属和 `pre-window` 标记。
2. **集合增长机制生效。** `count=3 → 4 → 5`，随活跃集 `106 → 121 → 126` 同步扩展。
3. **`Mac_Equip` 两次激活都在**，`index=2`、`index=3`。
4. **世界侧时序完整**：`currentDefaultState` `0 → 10 → 1`，`weapon-state` `0 → 2 → 3`。

### 未解决的部分

**`Mac_Equip` 的归属图 `0x185362c2070` / `0x18536c73d70` 从头到尾没进过集合。** 集合长到 5，而这两个地址从未出现在 `watched-graphs` 的加入路径里。

## 二、这是一个必须验证的分歧

v194 的集合来自**活跃集的 `hkbNodeInfo::behavior`（`+0x60`）**。而 `clip-miss` 打印的 `graph=` 来自**激活时的 `hkbContext::behavior`（`+0x08`）**。

两者如果没有交集，说明：

- **要么** 活跃集采样时刻与激活时刻错开，节点在采样时不在表里（时序问题 → 采样更密）；
- **要么** `nodeInfo.behavior` 与 `context.behavior` 记录的**不是同一个东西**——前者可能是"引用该子图的父图"，后者是子图自己（来源错误 → 扫活跃集这条路根本发现不了）。

这两种情况的修法完全不同，不能靠猜。

## 三、v195 加的诊断

新增 `channel=node-behavior`，在两次 settle 快照时打印活跃集里每个 equip 相关条目的**两个字段并列**：

```
channel=node-behavior tag=<settle|repeat> index=<i> name='<名>'
                       nodeInfo.behavior=<p> nodeTemplate=<p> nodeClone=<p>
channel=node-behavior tag=<...> status=done active=<n> matched=<n> shown=<n>
```

判读方法：把 `nodeInfo.behavior=` 的地址和同一窗口 `clip-miss ... graph=` / `channel=clips ... graph=` 的地址对比。

| 观测 | 结论 |
| --- | --- |
| `nodeInfo.behavior` 里出现 `0x...2c2070` / `0x...c73d70` | 同源，只是采样时刻没赶上 → 提高采样密度即可 |
| 只有根图或别的地址，从不出现那两个 | 异源，`nodeInfo.behavior` 不是归属图 → 集合必须改为**从激活结果反向收集** |
| `status=matched=0`（活跃集里没有 equip 节点） | `Mac_Equip` 在采样时已离开活跃集 → 快照时机要提前 |

## 四、产物

- **v195 已部署**：DLL `ad1c2e8c…f4d9ed1b`。
- 回退：`dist/v195-node-behavior-field-20261206/CharacterPanel-pre-v194.dll`（v194，`e0830a5b…670b8cc9`）。
- 离线测试 **14 + 24 + 8 + 10 + 2 + 7** 全过。
- 开关不变：`WorldEquipProbe=true`。

## 五、此外已锁定的事实（不再需要验证）

| 事实 | 版本 |
| --- | --- |
| 世界侧确实播 `Mac_Equip`，两次 | v192/v194 |
| selector 链 `Weap_Equip_MSG[4] → MacEquipMSG[0] → Mac_Equip` | v191 |
| `selected` 必须按字节读（`member-offset=0x59`） | v191 |
| 投影能进转段（`after-dispatch currentDefaultState=10 IsEquipping=1 active=111`） | v191 |
| 投影留不住转段（第一次 Update 后 111→97，状态回落 0） | v191 |
| `Mac_Equip` 激活归属 BFR 子图，不是世界根图 | v192 |

**投影侧的问题已经与 clip 归因无关。** 归因这条链现在只为确认"世界侧激活的精确时刻"，用于对齐 `currentDefaultState` 的转段窗口。
