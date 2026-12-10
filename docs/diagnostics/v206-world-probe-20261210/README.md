# 世界侧左手 / 盾 / 火把 / 卸装事件取证（v206，2026-12-10）

> 目的：为投影的左手段、盾、火把、卸装四条路由取证——**引擎在世界侧到底派发哪个事件**。
> 背景：v205 上机显示除右手单手外全部 `Weap_Equip_MSG found=0`，即私有图里选择器不在活动集。
> 已知 `416/417` 是 `Default_State` 的 wildcard（都 `toState=10`），`ShdEquip(21)`/`torchEquip(203)`
> 的 wildcard 条件是 `bIsInMT == 1`——这些都只是静态结构，**从未在世界侧实测**。

## 一、这一轮改了什么

| 项 | 旧 | 新 |
| --- | --- | --- |
| 监视手 | 仅右手 `GetEquippedObject(false)` | 双手每帧采样 |
| 物品分类 | 只有 `WEAPON_TYPE` | `weapon` / `shield` / `torch` / `spell` / `empty` / `other` |
| 事件捕获 | **无** | 钩 `hkbBehaviorGraph` 虚表槽 6（ID 58377） |
| 监视词 | 5 个 | 9 个（加 `iLeftHandEquipped`/`iMagicEquipped`/`bMLh_Ready`/`bIsInMT`） |
| 窗口头 | 无手信息 | `hand=` / `previous-kind=` / `current-kind=` |
| 触发 | 仅右手变化 | 任一手 kind 或 FormID 变化 |

事件 id 用**图自己的事件名表**解析（`hkbBehaviorGraphStringData::eventNames`），不是手写映射——
所以日志里的名字就是这张图实际携带的。

## 二、部署状态

| 项 | 值 |
| --- | --- |
| DLL | `063ab30c…cf4ef1`，身份 `CharacterPanel-scenegraph-v206-world-probe-left-20261210-802551fd0f-cl94faaed0c6-20261210T155554Z` |
| INI | `WorldEquipProbe=true`、`DetailedAnimationTrace=true`、`PanelClipProjection=true` |
| 回退备份 | `dist/deploy-backup-20261210-v205/`（v205 三件套） |

**必须重启游戏**：`WorldEquipProbe` 只在 `DataLoaded` 读一次。

## 三、要跑的用例

每次操作前**先确认面板是关闭的**——探针只在面板关闭时开窗口。如果这一轮同时想测投影，
投影部分需要面板打开，两者会互相干扰，**建议本轮只跑探针取证，不改面板里的装备**。

| # | 操作 | 要回答的问题 |
| --- | --- | --- |
| 1 | 空手 → 左手装**盾** | 世界侧派 `ShdEquip` 还是别的？`bIsInMT` 是 0 还是 1？ |
| 2 | 空手 → 左手装**火把** | `torchEquip`？`bIsInMT`？ |
| 3 | 左手持盾 → 换成**匕首** | 左手武器替换走 `416` 还是 `WeapEquip`？ |
| 4 | 右手持剑 → 左手装**盾** | 右手有武器时左手装盾，事件是否不同？ |
| 5 | 右手**双手剑** → 卸掉 | 卸装派 `Unequip(144)`？`currentDefaultState` 到几？ |
| 6 | 右手**匕首** → 卸掉 | 同上，对比单手 |
| 7 | 双手持**法术**（左右各一） → 卸掉右手 | 走 `Unequip` 还是 `Magic_Unequip` 类事件？ |
| 8 | **对照**：空手 → 右手装剑 | 确认探针本身正常，应看到 `WeapEquip` + `found=1` 的对照 |

第 8 条是正控：如果它也拿不到 `WeapEquip`，说明探针没装好，前七条都不作数。

## 四、每轮要保留的行

```
WORLD EQUIP … status=window-open … hand=left|right previous-kind=… current-kind=… event-capture=on
WORLD EQUIP … channel=events t=… seq=… id=<n>(<名字>) graph=0x… in-world-graph=1
WORLD EQUIP … channel=events status=done total=… in-world-graph=… foreign=…
WORLD EQUIP … channel=words … name='currentDefaultState' value=…
WORLD EQUIP … channel=words … name='iLeftHandType' value=…
WORLD EQUIP … channel=words … name='bIsInMT' value=…
WORLD EQUIP … channel=clips … name='Animations\…'
WORLD EQUIP … status=window-close hand=… event-rows=…
```

判读顺序：先看 `event-capture=on`（探针装上了），再看 `channel=events` 里 `in-world-graph=1` 的
那几行——**这些 id 就是答案**。

## 五、判据

| 问题 | 怎么算回答 |
| --- | --- |
| 左手段用哪个事件 | 用例 1–4 里 `in-world-graph=1` 的首个非 ENTER 事件 id |
| 盾 / 火把是否依赖 `bIsInMT` | 用例 1–2 的 `bIsInMT` 值；若为 0 且仍走 `ShdEquip`，说明条件与静态 dump 不一致 |
| 卸装走 `Unequip` 还是别的 | 用例 5–7 的事件 id 与 `currentDefaultState` 轨迹 |
| 右手单手是否退化 | 用例 8 必须出现 `WeapEquip`（id=2） |

## 六、这一轮**不**做的事

不改 `equipment_route` 的左手段/盾/火把/卸装分支。v205 已经证明猜事件名会直接导致 `found=0`，
所以这四条必须等本轮的 id 落定再改。第 1 条（双手换装 → `WeapEquip`）已在本轮代码里修好，
用例 5 顺带能验证它。

## 七、已知风险

- 钩子装在 `hkbBehaviorGraph` 虚表槽 6。审计已确认该槽是 58377 的落体，但**本次是第一次在
  运行期装它**。若游戏启动后日志里没有 `event-capture=on`，说明钩子没装上，事件通道不可用，
  其余通道仍有效。
- 探针是只读的：记录后原样转调。不写图、不派发事件。
- 事件环容量 512，单窗口足够（v195 实测 6 秒窗口内 clip 激活仅 26–39 次）。
