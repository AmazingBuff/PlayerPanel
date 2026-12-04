# v163 bIsInMT 清 0 无效：它是输出，不是输入（2026-12-03）

**结论：`bIsInMT` 写 0 后立刻被图覆盖回 1，域量依然全静止。graph dump 证明它是 `MT_Behavior_State` 状态机 `isActive` 的 kGet 绑定，属于输出型变量。顺着 dump 继续查，`WeapEquip` 进入 state 10 的转移条件写的是 `EXPR[IsNPC == 0]` —— 隔离壳是否被识别为玩家角色，是下一个待验证的门。**

## 现场

- 身份 `CharacterPanel-scenegraph-panel-clip-projection-v163-clear-mt-20261203-351cd7409c-cl94faaed0c6-20261202T170012Z`。
- 进程 27988 启动、11600 执行两次装备请求。
- 产物：`CharacterPanel-v163-session.log`（完整原始文件未随仓库归档）（SHA-256 `05aaf628…6254c31`）。

## 写入被覆盖

```
dispatch    ... right-type=4 right-equipped=1 ... in-mt=0     ← 写进去了
drive-done  ... iState=0 currentDefaultState=0 ... bIsInMT=1  ← 读回是 1
```

`iRightHandEquipped` 从 0 到 1 保留下来了，说明写入机制本身没问题；`bIsInMT` 被图自己写回 1，说明它是状态机关心并维护的输出，不是可设的输入。

`iState` 与 `currentDefaultState` 仍为 0，`captured=0`、`single-play=0`、`active` 111→97，与 v162 完全一致。

## dump 证据

`build/hkx-audit/0_master_v3.txt`：

```
8838: BIND gen[root/Root/mg/msg/msg/msg/Default_State/MT_Behavior_State]hkbStateMachine
        member=isActive var[200]=bIsInMT type=0 bit=-1
8841: BIND sm[.../MT_Behavior_State] member=isActive var[200]=bIsInMT type=0 bit=-1
```

`type=0` 是 kGet（变量 ← 成员），即 `bIsInMT` 反映 `MT_Behavior_State` 是否激活。它由状态机运行决定。

同一文件里 `WeapEquip` 的转移：

```
8836:  TRANS toState=10 ... eventId=2(WeapEquip) cond=null                  (MT_Behavior_State)
8946:  TRANS toState=10 ... eventId=2(WeapEquip) cond=null
9234:  TRANS toState=10 ... eventId=2(WeapEquip) cond=EXPR[IsNPC == 0]      (Weap_Equip_State)
```

8836 是 `bIsInMT` 绑定的那个状态机，它接受 `WeapEquip` 的条件是 **`cond=null`**——无条件。所以 `bIsInMT=1` 不但不是门，反而是"MT 状态机处于激活态"的正常状态，正是这条转移所在的位置。

`IsNPC` 在 dump 里只有 `type=0` 绑定（第 77217 行，`root/Cart_State` 的 `enable`），**没有任何 `type=1` 写入点**，说明它的值由创建 character 的一方设置。隔离壳由 `63555` 新建，是否继承到玩家标记未知。

## 下一步（v164）

只读诊断：把 `IsNPC`、`IsPlayer`、`iIsPlayer` 三个名字的索引与值加进 `phase=domain` 行。判读：

- `IsNPC=missing` 或 `IsNPC=1` → 隔离壳没有被识别为玩家，`WeapEquip` 在 `9234` 那条被 `IsNPC == 0` 挡住，这就是门。
- `IsNPC=0` → 这条门是通的，需要继续排查其他分支。

保留 `bIsInMT=0` 的写入：它被覆盖不影响判定，但日志里"写 0 → 读 1"这一对本身就是输出型的证据，值得留档。

## 本轮边界

- 未验证 `IsNPC` 在源图（真实角色）中的值；若能同时打印源图值，可直接对照。
- 未验证 `9234` 那条转移所属状态机在隔离图中是否可达；`Weap_Equip_State` 是否在 111 节点的活动集内未知。
- `8836` 的 `cond=null` 与 `9234` 的 `EXPR[IsNPC == 0]` 分属不同状态机；若两条都可达，前者本应无条件放行，因此 `IsNPC` 之外可能还有别的阻塞，本轮数据不足以排除。
