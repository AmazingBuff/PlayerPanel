# v159 站立装备投影：首次捕获作者原版装备 clip（2026-12-03）

**结论：五字集修复完全生效，投影第一次捕获到 `Animations\1HM_Equip.hkx`，并带完整的作者节点证据（`DG_1hmEquip` / node-id 31506 / `WeapEquip.hkb` / `Weap_EquipBehavior` / `standing-state=0` / `new-active=true`）。这正是从 v151 起追了两天的目标。唯一剩下的阻塞是 drive 之后的 confirm 复查——equip clip 在第一次 update 后即结束（active 112→97），复查找不到它，于是把正确结果判成了 `projected-clip-no-longer-active`。v160 移除该复查。**

## 现场

- 身份 `CharacterPanel-scenegraph-panel-clip-projection-v159-five-word-prime-20261202-ca3eb23d5d-cl94faaed0c6-20261202T155711Z`。
- 进程 6636 启动、37784 执行两次装备请求（request 2 站立、request 6 潜行）。
- 产物：[完整面板日志](CharacterPanel-v159-session.log)（SHA-256 `2d0770e3…ec8ebebf7`）。

## 捕获行（目标达成）

```
phase=dispatch event=WeapEquip id=2 sneak=0 locomotion=0 right-type=1 right-equipped=1
  left-type=0 left-equipped=0 magic=0 left-ready=0 right-ready=0
phase=dispatch step=0 base='Animations\1HM_Equip.hkx' node='DG_1hmEquip' node-id=31506
  owner='WeapEquip.hkb' owner-address=0x22955902070 posture-node='Weap_EquipBehavior'
  standing-state=0 new-active=true
phase=drive-done steps=3 captured=1 armed=true capture-calls=1 single-play=1 active=97
```

两次请求（站立 `source-sneak=0`、潜行 `source-sneak=1`）产出**逐字段相同**的捕获行：

| 字段 | request 2 | request 6 |
| --- | --- | --- |
| `base` | `Animations\1HM_Equip.hkx` | 同 |
| `node` | `DG_1hmEquip` | 同 |
| `node-id` | 31506 | 同 |
| `owner` | `WeapEquip.hkb` | 同 |
| `posture-node` | `Weap_EquipBehavior` | 同 |
| `standing-state` | 0 | 0 |

这满足 `docs/animation.md` 里"Standing branch"判据的全部五项：`owner` 与 `posture-node` 在两次姿态试验中一致、`standing-state=0`、`new-active=true`。

## 输入修正的效果

v158 写 `right-type=4 right-equipped=4`，活动节点停 111、无 clip；v159 写 `right-type=1 right-equipped=1`：

| 观测 | v158 | v159 |
| --- | --- | --- |
| `dispatch` 后 active | 111 | 112 |
| `single-play` | 0 | **1** |
| `captured` | 0 | **1** |
| 捕获到 base | 无 | **`1HM_Equip.hkx`** |

`1` 是手型类别（单手）与装备标志，与 K2/D3 的结论一致；`4` 是钉锤的 `WEAPON_TYPE`，被手型选择器当作"非单手"处理，因此从前一直走 `H2H_Equip`。

## 剩余阻塞：drive 后的 confirm 复查

```
phase=step step=0 active=112 captured=1
phase=step step=1 active=97  captured=1     ← equip clip 已结束，图回到 idle 集
phase=step step=2 active=97  captured=1
phase=step step=3 active=97  captured=1
outcome=fallback reason=projected-clip-no-longer-active
```

`projected-clip-no-longer-active` 来自驱动循环之后的复查：它把捕获列表重新交给 `collect_standing_clips`，要求该 clip 仍能在活动节点里找到。但 equip clip 是 single-play，第一次 update 后就结束，`active` 从 112 回落到 97（idle 集），复查自然找不到。**复查否掉的是一次正确的结果。**

这条复查在本轮之前从未被走到——v157/v158 都在更早的地方 fallback，所以它的时序缺陷一直没暴露。

## 修复（v160）

移除驱动后的 confirm 复查。判定依据改为：

- `phase=dispatch step=0` 的捕获行（`new-active=true`、`standing-state=0`、`posture-node` 命中）；
- `UniqueBase` 的单名规则（多个不同名 → `ambiguous-base`）。

两者合起来已经覆盖"该请求产出了一个明确且唯一的作者装备 clip"这一命题，无需再要求它在驱动结束后仍然活跃。

## 本轮边界

- 捕获只发生在 **dispatch 阶段**；三次 update 未产生新的捕获（`capture-calls` 全程为 1），说明 equip clip 的激活由事件派发直接触发。
- 未验证 `ProjectionScope` 拆除后 OAR 查询是否正常返回 `preferred-base` 与 `ANIMATION PANEL ... accepted`；这要等 v160 上机。
- 未验证非钉锤武器（剑/战斧）与不同左手状态下 `left-type`/`left-equipped` 的实际读数；本轮两次都是 `left-type=0 left-equipped=0`（空左手），与 D3 那轮的 `9` 不同，但捕获仍然正确，说明右手分支的解锁不依赖 `iLeftHandType=9`。
