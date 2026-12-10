# v206 世界侧事件取证结果（2026-12-10 → 12-11）

> 运行身份 `CharacterPanel-scenegraph-v206-world-probe-left-20261210-802551fd0f-cl94faaed0c6-20261210T155554Z`。
> 探针装上（`event-channel=dispatch-58377`），27 个窗口、1144 行事件记录。

## 一、结论一：世界侧只有四个装备事件

`in-world-graph=1` 的事件全部记录按 id 归并：

| id | 名称 | 次数 |
| --- | --- | --- |
| 144 | `Unequip` | 7 |
| 417 | `WeapOutRightReplaceForceEquip` | 5 |
| 2 | `WeapEquip` | 3 |
| 208 | `Magic_Equip` | 1 |

**`ShdEquip(21)`、`torchEquip(203)`、`WeapOutLeftReplaceForceEquip(416)`、`WeapSoloEquip(20)` 一次都没有出现。**

这否定了 `equipment_route` 左手/盾/火把分支的前提。那些事件名来自静态 HKX dump 的 wildcard 表，
但 wildcard 的 `cond` 与运行期输入组合从未成立，所以引擎不走它们。

## 二、结论二：左手装盾/火把走 `WeapEquip`

| 用例（时间） | 世界侧事件 | `currentDefaultState` |
| --- | --- | --- |
| 左手空 → 盾（00:06:34） | `WeapEquip`, `Unequip` | `0→10→1→12→0` |
| 左手盾 → 火把（00:07:57） | `WeapEquip` | `0→10→1` |
| 左手盾 → 空（00:05:58） | `WeapOutRightReplaceForceEquip`, `Unequip`×2 | `1→10→1→12→0` |

盾和火把在行为图里没有专属事件；它们和右手武器共用 `WeapEquip`。

## 三、结论三：卸装一律 `Unequip`

| 用例 | 事件 | 轨迹 |
| --- | --- | --- |
| 右手卸装（00:12:42） | `Unequip` | `10→1→12→0` |
| 左手盾 → 空（00:05:58） | `Unequip` ×2 | `1→10→1→12→0` |

## 四、结论四：法术域正确

| 用例 | 事件 | 轨迹 |
| --- | --- | --- |
| 空手 → 法术（00:11:03） | `Magic_Equip` | `0→11→2` |

`11 → 2` 与 C-G6-CON v3 的魔法域签名一致。

## 五、未解决：`417` 的触发条件

00:10:11 与 00:11:28 两轮右手事件是 `417(WeapOutRightReplaceForceEquip)`，但**轨迹起始状态是 `1` 不是 `0`**：

```
00:10:11 right empty->weapon ev=[WeapOutRightReplaceForceEquip] state=[1, 10, 1]
00:11:28 right empty->other  ev=[WeapOutRightReplaceForceEquip] state=[1, 10, 1]
```

私有图每次请求都从 `currentDefaultState=0` 开始，所以这两轮不是同一场景。可能解释：

1. 世界侧当时处于拔刀态（`1`），空手→武器的替换确实走 `417`；
2. 或探针窗口跨越了上一次转换的尾部。

**这一点必须在第二轮取证里澄清**，否则 v205 的第 1 条修复可能对「从拔刀态换武器」这种情况不成立。

## 六、探针缺陷（v207 已修）

| 缺陷 | 表现 | 修法 |
| --- | --- | --- |
| 手部快照取在 open 帧 | `empty->empty` 窗口却有完整 `0→10→1` 轨迹 | 窗口内逐帧 `sample_hands()`，只打印变化 |
| `panel-close` 日志缺字段 | 10 个窗口无 `hand=`/`kind=` | 补 `hand=` 与 `event-capture=` |
| kind 与实际不符 | `right shield->shield` 却派了 `WeapEquip`+`Unequip` | 同第一项：改为窗口内采样 |

事件 id 的结论不受这些缺陷影响——`channel=events` 直接读 58377 实参。

## 七、下一轮要回答的

1. `417` 在什么 `currentDefaultState` 起始值下出现？（对照 `channel=words` 的 `currentDefaultState` 首行）
2. 左手装盾时，`WeapEquip` 之前是否还有别的 id？
3. 窗口内 `channel=hands` 的实际变化序列，与事件的时间对应关系。
