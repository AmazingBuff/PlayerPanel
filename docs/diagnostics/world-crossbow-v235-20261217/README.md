# v235 上机验证：弩的挂点与反向播放（2026-12-17）

> 目的：确认 v235 对 2026-12-16 会话留下的两处弩缺陷的修复。
> 代码改动见 [CHANGELOG v235](../../../CHANGELOG.md#fixed)；上一轮证据见
> [world-staff-crossbow-20261213](../world-staff-crossbow-20261213/README.md)。

## 一、验证的两个问题

| # | 2026-12-16 观察 | 2026-12-16 日志读数 |
| --- | --- | --- |
| 1 | 面板内 Equip 结束时弩模型翻转一次 | `SCOPY MOUNT-SWITCH WEAPON → SHIELD`，`draw-weight=0.0000`，装备起点后 1.86 s（衔接混合 0.3 s）；`crossbow_idleheld.hkx` 的 `Weapon` 轨道仍落在 `WEAPON` 节点（右手的 `Weapon` 骨骼），两段之间该节点 local 相同 |
| 2 | Unequip 播成装备动作 | 私有图 `CrossBow_Unequip` 状态激活 `CrossBow_Equip.hkx`，原生 `speed=-1.00000 flags=16`；面板用递增时钟正向采样 |

## 二、v235 改了什么

- **挂点**：删除 v233b 的 `WEAPON → SHIELD` 交接混合（`crossbow_to_idle`、`HeldCopyMount::draw_hand`、
  `blend_draw_mount` 与其测试文件 `crossbow_draw_mount_test.cpp`）。弩在装备与持握待机期间都挂
  `WEAPON`（右手一对一）；弓 / 左手 / 盾 / 法杖路径不变。
- **反向播放**：`standing_transition_clip` 始终捕获请求内播放样本；
  `reversed_playback()` 读激活后速度符号；`ActionPrototype::reversed` 带入被接受的过渡；
  控制器对反向片段做镜像：注释 `duration - t`、`weaponDraw ↔ weaponSheathe` 等名称互换、
  采样时间 `duration - t`（active 与 outgoing 都处理），`weapon_handoff`、DAC 派发与姿态探针
  全部走镜像后的方向。

## 三、上机会话（2026-12-17 01:05–01:08）

日志归档：[CharacterPanel-v235-crossbow-20261217-0105.log](CharacterPanel-v235-crossbow-20261217-0105.log)
（3,736,860 字节，SHA-256 `43e5cf73bbea8e3673845e0b738314697baf0fb14c5d2c4fae9d7f0b33d30cc2`）。

启动行：

```
SCENEGRAPH BUILD CharacterPanel-scenegraph-v235-crossbow-reverse-20261217-37e44dc3c7+dirty-cl94faaed0c6-20261216T170026Z runtime=1-6-1170-0
```

配置沿用 02-panel（`DetailedAnimationTrace=true`、`PanelClipProjection=true`、`DisplayShadow=false`），
全程 **0 条 `[E]`**；`source-control` 17 个请求 before=`recorded`、cleanup=`stable`。

### 3.1 弩 Equip（request 2 / 10）—— 翻转消失

- 挂点切换只有两次，没有指向 `SHIELD`：
  - `request=2`：`WEAPON → WeaponBow`（sheathed=true，`weaponDraw` 释放）；
    `WeaponBow → WEAPON`（sheathed=false，`draw-weight=0.0000`）。
  - `request=10`：同样两次，无 `WEAPON → SHIELD`。
- `ANIMATION HANDOFF`：`action=equip ... handoff-seconds=0.5333 source=weaponDraw reversed=false`；
  进入待机 `action=weapon-idle ... crossbow_idleheld.hkx`。
- 即：装备片段结束不再做节点交接，模型始终跟随 `Weapon` 轨道所在的 `WEAPON` 节点。

### 3.2 弩 Unequip（request 11 / 12）—— 反向播放生效

- `phase=playback` 全部四行：`action=unequip ... base='Animations\DLC01\CrossBow_Equip.hkx'
  mode=0 flags=16 speed=-1.00000`，`trend=decreasing`（与 Equip 的 `speed=+1.00000 flags=0`、
  `trend=increasing` 对照）。
- `ANIMATION HANDOFF request=11 action=unequip ... handoff-seconds=0.9333 source=weaponSheathe reversed=true`。
- 注释按镜像后的顺序触发（`request=12`）：`FootScuffRight@0.300` → `FootScuffLeft@0.467`
  → `weaponSheathe@0.933` → `BeginWeaponSheathe@1.467`；其中 `weaponSheathe` 经 DAC 派发，
  随后 `SCOPY WEAPON ... state=hidden`（模型在 0.933 s 收起）。
- 与前一轮对照：之前同请求是 `BeginWeaponDraw@0.000` → `weaponDraw@0.533` 的正向序列。

### 3.3 其它武器回归（v236 复核更正）

- 左手保留同一法术时，卸剑（请求 [4](CharacterPanel-v235-crossbow-20261217-0105.log#L2214)、[6](CharacterPanel-v235-crossbow-20261217-0105.log#L2923)）和卸斧（请求 [24](CharacterPanel-v235-crossbow-20261217-0105.log#L11684)）都正向播放了装备片段，触发 `weaponDraw`。此前按回到待机判定通过，漏检了过渡方向。见 [当前复测步骤](../v238-unequip-staff-torch/README.md)。
- 左手为空时卸剑（请求 [9](CharacterPanel-v235-crossbow-20261217-0105.log#L3850)）选中 `1HM_Unequip.hkx`。弓（13–15）和法杖（16/17、19/22）未见同类问题。
- 全程无崩溃，末尾 `ANIMATION ... lifetime reset` 正常收尾。

## 四、结论

| 项 | 结果 | 依据 |
| --- | --- | --- |
| Equip 末尾翻转 | **已修复** | 挂点不再出现 `WEAPON → SHIELD`；`reversed=false`；两段均跟随 `WEAPON` |
| Unequip 正向重播 | **已修复** | 私有图 `speed=-1` 被采用，`reversed=true`，镜像注释与 `weaponSheathe@0.933` 生效 |
| 左手保留法术时卸剑或斧 | **失败** | 三次卸装都选中正向装备片段 |

## 五、边界

- 本轮只覆盖站立面板 `equipment` 模式、`PanelClipProjection=true`、`DisplayShadow=false`；
  未覆盖 `mt_idle` 模式、双持/盾/火把及中途换装。
- `reversed` 仅由投影捕获的 `speed < 0` 决定；若某个武器族的卸载资产本身以 `speed > 0`
  正向播放，则仍按原方向处理（与 v235 之前一致）。


进入时机仍待核对。[作者图](../g5-transition-probe-v5-20261119/hkx/0_master_default_state_subtree.txt#L304) 在进入卸装状态时给出 BeginWeaponSheathe 和 bowReset，面板在片尾才记录 BeginWeaponSheathe。方向通过不能推出完整事件语义一致。
