# v174 判读：缺的是状态机转移，不是变量值（2026-12-04）

**结论：投影 `captured=0` 的根因是 `WeapEquip` 事件没有让状态机真正进入装备态。投影 `currentDefaultState` 全程 0、`bIsInMT` 全程 1；世界侧是 `currentDefaultState 0→10→1`、`bIsInMT 1→0`。这不是「子图读哪份值」的问题——子图根本没活到能读值的那一刻。**

## 现场

日志 [CharacterPanel-v174-sample.log](CharacterPanel-v174-sample.log)（SHA-256 `b80510eb…fd16c`）。

```
CHILD SAMPLE tag=before-dispatch   status=no-reference-node active=97
CHILD SAMPLE tag=after-dispatch    ref-name='WeapEquipBFR' child=0x295350c2070 values=null
CHILD SAMPLE tag=after-update-1    status=no-reference-node active=97
```

`after-dispatch` 找到了正确的 BFR（`child` 与 `SELECTOR WALK ... referenced` 一致），但它引用的子图 `variableValueSet` 为空；第一次 update 后 BFR 又从活动集消失。

投影域快照：

```
setup-ready   iState=0 currentDefaultState=0 iRightHandEquipped=0 ... bIsInMT=1 iRightHandType=4
drive-done    iState=0 currentDefaultState=0 iRightHandEquipped=4 ... bIsInMT=1 iRightHandType=4
```

各步 `active=97→111→97→97→97`，`capture-calls=1 single-play=0`，`fallback no-standing-equip-activation`。

## 与世界侧的逐项对照

| 项 | 投影（v174） | 世界（v169 实测） |
| --- | --- | --- |
| `currentDefaultState` | **全程 0** | `0→10→1` |
| `bIsInMT` | **全程 1** | `1→0`（进 state 10 后 0.18s） |
| `IsEquipping` | 从不写 | `0→1→0` |
| `iRightHandType` | 4 ✓ | 4 ✓ |
| `iRightHandEquipped` | 4（提前） | 0→4（晚 0.49s） |
| active | 97→111→97 | 106→121→93→94→123→109 |
| 结果 | `captured=0` | `Mac_Equip` 激活 |

## 本轮查证的三条事实

1. **`currentDefaultState` 从未经 `AE32886` 写入**。`SourceVariableWriteProbe` 本轮监听名单包含它，`grep -c "VARIABLE WRITE tsc.*currentDefaultState"` = **0**。所以它是图内写的，不是引擎 setter。
2. **它是状态机的输出**。`0_master_v3.txt:11607/11609` 有 `BIND ... hkbStateMachine member=currentStateId var[113]=currentDefaultState`——`currentStateId` 必然是 kSet 方向（状态机把当前态写回变量）。主图另有 `11271` 的 `selectedGeneratorIndex ← var[113]` 读绑定，以及多处 `EXPR[currentDefaultState ...]` 转移条件。
3. **`WeapEquip → toState=10` 属于内层 `MT_Behavior_State`，不是外层 `Default_State`**。`8836` 行在 `SM root/.../Default_State/MT_Behavior_State states=9 startStateId=0` 之内；外层 `SM root/Root/mg/msg/msg/msg states=68 startStateId=14` 才对应 `currentDefaultState`。两条状态机的 state 10 不是同一个 state。

## 修正后的机制图景

```
WeapEquip 事件
  → 内层 MT_Behavior_State 转移（投影里这一步发生了：active 97→111）
  → 但外层 Default_State 没走到装备态（currentDefaultState 停在 0）
  → bIsInMT 仍为 1，装备子图刚激活就被收回
  → 无 equip clip 存活到 collect
```

世界侧 `currentDefaultState 0→10` 是**外层状态机的转移结果**，由引擎的多帧图更新驱动。投影只跑 3 次 `drive_step`，派发后立即回到 97，转移没机会完成。

## 这修正了此前两处判断

- v166 写「世界不激活 Mac_Equip」——已作废（暂停态数据）
- 本次之前一直追「子图读哪份值」——方向偏了。子图在投影里连值数组都没建立，问题在更上游的状态机转移

## 下一步（需用户裁定）

三条路线，按风险从低到高：

**A. 复刻外层状态机的转移条件**
查 `Default_State`（68 states）里 `toState=10`/`toState=1` 的转移表与条件，把缺失的前置变量（可能是 `bEquipUnequip`、`IsEquipping`、`bAttached` 中的一个或组合）在派发前补齐。只读查 dump 即可先确定条件。

**B. 增加 update 步数**
投影目前 3 步，世界侧转移跨约 0.9 s（约 50+ 帧）。把 `Update_Steps` 从 3 提到足够大，让状态机自己走完。改动小，但可能触发 teardown / 预算问题（v155 曾因遍历规模调整过上限）。

**C. 直接把 `currentDefaultState` 写成 10**
它是输出型变量，写它属于「伪造引擎输出」，v163 写 `bIsInMT=0` 被图覆盖的教训表明这条路不稳；但若只是为了让选择器/子图激活一帧，可能够用。风险最高，且与「独立图真实运作」的目标相悖。

**推荐 A**：先离线查 dump 确认 `Default_State` 的装备转移条件，再决定要不要写、写哪个。这符合「先取证再改代码」的既定顺序，且零运行风险。

## 构建

- v174 DLL `82F340D2…0d528bc`（本轮用，已装）
- 离线 10+7+3+2+7+8+5
- 归档：`dist/v174-sample-after-update-20261204/`
