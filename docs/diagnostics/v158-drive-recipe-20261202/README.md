# v158 站立装备投影：驱动配方生效，输入字写错（2026-12-02）

**结论：G2 驱动配方替换成功——`update` 第一次真正推进私有图，`active` 从 111 变成 97。源图判据放宽也生效（`cloneState` 被接受）。但装备子树仍未展开：`dispatch` 后 `active` 到 111，而 G2 在同一位置记录的是 `125`，`capture-calls=1`、`single-play=0` 未变。原因已由 K2/D3 的历史验证直接给出：投影把 `iRightHandType` 和 `iRightHandEquipped` 都写成了 `weapon_type`(4)，而这两个槽分别是手型类别（1=单手）与装备标志，不是武器类型。**

## 现场

- 身份 `CharacterPanel-scenegraph-panel-clip-projection-v158-drive-recipe-20261202-15d2d81c7b-cl94faaed0c6-20261202T153851Z`。
- 进程 4256 启动、23336 执行两次装备请求（request 2 / 6）。
- 产物：[完整面板日志](CharacterPanel-v158-session.log)（SHA-256 `11a3eeb6…8cba872d5`）。

## 已生效的两项改动

**① 驱动配方（`63602` + `updateActiveNodes` + `63587` + `63581`）**

```
phase=setup-ready  active=97
phase=dispatch     active=111
phase=step step=1  active=97      ← v157 这里是 111 且三次恒定
phase=step step=2  active=97
phase=step step=3  active=97
```

v157 的 `111/111/111/111` 是 `58329` 空转的证据；v158 的 `111 → 97` 说明完整帧配方第一次真正驱动了图。这是本轮最实质的进展。

**② 源图判据排除 `cloneState`**

```
phase=source-control when=after-cleanup outcome=stable
phase=source-control fields-moved='cloneState' accepted=true
```

`cloneState` 变动被记录但不再否决，request 2 不再因一次性状态落定进入 `source-control-mismatch` fallback。

## 仍未打开装备子树

| 位置 | G2 v17（2026-10-26） | v158 |
| --- | --- | --- |
| 激活后 | 97 | 97 |
| `WeapEquip` 后 | **125** | 111 |
| update 后 | 111 | 97 |

G2 的 `97 → 125 → 111` 里，**125 是装备子树展开的中间态**，v158 从未出现。`capture-calls=1`、`single-play=0`、`captured=0` 与 v157 完全一致。

## 根因：两个输入槽写错

K2/D3（[independent-behavior-graph.md](../../independent-behavior-graph.md)，2026-11-11）已把这条链查清：

> D3 候选**五字 pre-event prime** 使候选从 `H2H_Equip` 转为 `1HM_Equip`/`1HM_Unequip`（clip-family PASS）

五字是 `iMagicEquipped=1`、`iRightHandEquipped=1`、`iLeftHandEquipped=9`、`iRightHandType=1`、`iLeftHandType=9`。同一记录写明：

> `0_Master` 的 `root/Root/mg` manual selector 由 `iRightHandType`(35) 选支……候选图的 authored 默认是 0/0；D2 只写了三个 `*Equipped` 变量……**所以仍走 `H2H_Equip`**

`iRightHandType` 是**手型类别选择字**（1 = 单手），`iRightHandEquipped` 是**装备标志**（1 = 有武器）。v158 的实现：

```cpp
window.inputs[Right_Type].value = weapon_type;      // 钉锤 = 4
window.inputs[Right_Equipped].value = weapon_type;  // 4
```

日志确认 `phase=dispatch ... right-type=4 right-equipped=4`。手型选择器收到 4，自然不走单手分支，装备子树不展开，活动节点停在 111。

v157 的逐字段诊断还顺带排除了另外两个疑点：`private-character` 同址是 `std::optional` 栈槽复用（构造与析构四次严格成对），源图六个指针/身份字段全程恒定。

## 修复（v159）

- `iRightHandType` 写 `1`（单手类别），`iRightHandEquipped` 写 `1`（装备标志）。
- 其余输入槽保持源图观察值；装备前的 seed 也从 `previous_weapon_type` 改为源值。
- 投影入口本就只允许单手剑/战斧/钉锤，正是 D3 验证过的范围。

**未验证**：五字中的 `iLeftHandType=9` 与 `iLeftHandEquipped=9` 取自 D3 的特定左手状态。本次沿用源图观察值，若玩家左手状态与那轮不同，预期值也会不同 —— 这需要看 `phase=dispatch` 行里 `left-type` / `left-equipped` 的实际读数。

## 本轮边界

- 只验证了两次请求（request 2 站立、request 6 潜行），`setup source-sneak` 分别为 0 和 1，与预期一致。
- 未验证 `125` 是否会在修好输入后出现；也未验证修复后 `standing_branch` 是否能正确识别 posture 节点。
