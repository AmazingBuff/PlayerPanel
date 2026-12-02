# v162 域变量诊断：事件派发了，状态机没有响应（2026-12-03）

**结论：十个域变量全部存在于隔离图（无 `missing`），但 `WeapEquip` 派发后 `iState` 与 `currentDefaultState` 完全没有变化，`bIsInMT` 全程为 1。对照 G6 记录的真实世界装备序列，世界在装备开始时写 `currentDefaultState 0→10` 与 `bIsInMT 1→0`，而我们的图停在这两个前置条件之外，所以事件被状态机忽略。**

## 现场

- 身份 `CharacterPanel-scenegraph-panel-clip-projection-v162-domain-dump-20261203-e698878833-cl94faaed0c6-20261202T164810Z`。
- 进程 17108 启动、37876 执行三次装备请求（request 2 / 6 / 9）。
- 产物：[完整面板日志](CharacterPanel-v162-session.log)（SHA-256 `03e101c1…d678a526`）。

## 域变量快照

三次请求的 `setup-ready` 与 `drive-done` 完全同构：

```
setup-ready  iState=0 currentDefaultState=0 iRightHandEquipped=0 iLeftHandEquipped=0
             iMagicEquipped=0 bMLh_Ready=0 bMRh_Ready=0 bIsInMT=1 iRightHandType=4 iLeftHandType=0
drive-done   iState=0 currentDefaultState=0 iRightHandEquipped=1 iLeftHandEquipped=0
             iMagicEquipped=0 bMLh_Ready=0 bMRh_Ready=0 bIsInMT=1 iRightHandType=4 iLeftHandType=0
```

唯一变化是 `iRightHandEquipped` 从 0 到 1，那是投影自己写的。

要点：

1. **十个变量全部命中**，没有一个是 `missing` —— 隔离图的变量表是完整的。
2. **`iState` 全程 0**；`currentDefaultState` 全程 0；`bIsInMT` 全程 1。
3. 事件派发前后**没有任何域量变化**，说明 `WeapEquip` 没有被状态机消费。

## 与世界序列的逐项对照

G6 记录的真实装备（[independent-behavior-graph.md](../../independent-behavior-graph.md)，v41 运行）：

| 世界时刻 | 变化 | 隔离图 |
| --- | --- | --- |
| 装备起点 | `IsEquipping 0→1`、**`currentDefaultState 0→10`** | 仍是 0 |
| +0.19 s | `bVoiceReady 1→0`、**`bIsInMT 1→0`** | 仍是 1 |
| +0.13 s | `iLeftHandEquipped 0→9` | 仍是 0 |
| +1.12 s | `iMagicEquipped 0→1`、`iRightHandEquipped 0→1` | 只写了后者 |
| 装备完成 | `IsAttackReady 0→1`、`bVoiceReady 0→1`、`bMLh_Ready`/`bMRh_Ready 0→1`、**`iState 0→9`**、**`currentDefaultState 10→1`**、nodes 81 | 全部未发生 |

世界装备的第一步是**把 `currentDefaultState` 推进到 10（域瞬态）**，并把 `bIsInMT` 清 0。这两步在隔离图里都没有发生。

## 机制归属

G6-CON v1 的裁定写明：

> H-STRUCT 成立……机制指向事件驱动……候选的装备状态转换由 58377 事件派发驱动、变量是伴随态（"the event alone still selects H2H_Equip"）；**仅同步终值变量不触发转换链**。

即：事件是主驱动。投影已经在派发 `58377` + `WeapEquip id=2`（日志 `phase=dispatch event=WeapEquip id=2`），事件本身是发出去的了，但状态机没有动。

两种可能，本轮无法区分：

- **A**：事件被状态机的入口条件挡住（`bIsInMT=1` 或 `currentDefaultState=0` 不满足 `WeapEquip` 的可达前置）。
- **B**：事件被消费了，但缺少后续的域推进（世界是引擎在事件之外写入 10 → 1 的）。

v160 写 `iRightHandType=1` 时 `active` 曾从 97 变到 112，说明那次状态机确实动了一点。v161/v162 写 4 时停在 111。这个差异至今没有解释，且与 `iRightHandType` 的值有关，不能排除状态机对输入值敏感。

## 下一步（待裁定）

最小增量验证：在派发前补写 `bIsInMT=0`（世界装备起点会清这一位），保留其余输入不变，看：

- `currentDefaultState` 是否从 0 开始变化；
- `iState` 是否出现 9；
- `active` 是否越过 111。

若 `bIsInMT=0` 单独就能打开通道，说明 A 成立，缺口是这一位；若仍无变化，则落在 B，需要按 G6-CON v3 的四域方向规则补域推进，那属于行为设计而非单点修正。

**本轮未做任何写入改动**：v162 的全部代码只增加两条只读日志行。
