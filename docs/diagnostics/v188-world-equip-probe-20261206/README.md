# v188：面板关闭时的世界侧装备基线（2026-12-06）

**目的：测出「面板关着、在世界里装备钉锤」时，世界角色自己的行为图做了什么。**

这一轮不再问投影为什么选不到 `Mac_Equip`。它问的是上一轮才暴露出来的事实：

> 从 v170 到 v187，**每一条探针都只在面板打开时执行**。
> `SceneGraph::update_monitor` 在 `!open` 时直接 `return`（[scene_graph.cpp:345](../../../src/character/scene_graph.cpp#L345)），
> `AnimationController` 及其上的 `selector_equip_bases()`、`WORLD SELECTOR`、`CONTEXT TABLE`、`SELECTOR BINDING` 全部挂在这条路径上。
> 所以 2026-12-06 那次 00:20:17 的装备记录，证明的是**面板展示层**的行为，不是世界角色的行为。

## 已有日志能证明什么、不能证明什么

`00:20:15.866 ANIMATION actor=00000014 request=1 reason='panel-open'`
`00:20:17.182 ANIMATION actor=00000014 request=2 reason='equipment'`
`00:20:19.205 ANIMATION PANEL actor=00000014 request=2 accepted action=2 original='Animations\mac_equip.hkx' index=11119`

- **能证明**：面板展示层从世界 `weaponDraw` 事件接管后，播了完整的 `Mac_Equip`（1.23 s，annotations 在 0.4/0.5/0.833，正常到 boundary）。
- **不能证明**：同一时刻**世界角色本体**播了什么。面板一开，展示层就在接管显示；而 `!open` 那条路径从来没有任何探针。

这不是"世界侧没选到"，也不是"世界侧选到了"。是**从来没有测过**。

## 本轮探针

新增 `src/animation/behavior_graph/world_equip_probe.{h,cpp}` + `world_equip_probe_policy.h`，挂在 **post-UI 帧钩子**（`renderer.cpp` `post_ui_draw`），面板开关都会跑。

### 触发

每帧读一次右手武器的 `(WEAPON_TYPE, FormID)`。变化时按 `classify_world_equip_arm()` 分类：

| 情形 | 分类 | 行为 |
| --- | --- | --- |
| 首次观测（读档后） | `kNotArmed` | 只建立基线 |
| 右手没变 | `kNotArmed` | — |
| 两侧都是「无武器」（法术/火把/空手） | `kNotArmed` | 没有 WEAPON_TYPE 可测 |
| 面板**打开**时变化 | `kPanelOpen` | 不计窗口（那属于投影，已有探针覆盖） |
| 面板**关闭**时变化且有武器 | `kArmed` | **开窗** |

### 窗口内容（2500 ms，行预算 1200）

| 通道 | 行格式 | 回答什么 |
| --- | --- | --- |
| `status=window-open` | `trigger=mace\|other previous-type= current-type= previous-weapon= current-weapon= pre-window-ring=` | 开窗的精确时刻与两侧武器身份；`pre-window-ring` 是开窗时环里已有的激活数；首次采样仍会列出它们并标 `pre-window=1` |
| `status=window` | `graph=<p> vars=<n> active=<n>` | 世界图本体（不是投影图） |
| `channel=words` | `t=..ms name='iRightHandType' index=.. value=.. first=0/1` | **世界图的 `iRightHandType` 何时变成 4**，以及 `iRightHandEquipped`/`IsEquipping`/`currentDefaultState`/`iLeftHandType` 同步变化 |
| `channel=clips` | `t=..ms ring-index=.. pre-window=0/1 name='Animations\Mac_Equip.hkx' clip=<p>` | **世界图自己激活了哪些 clip、按什么顺序**。用 `ClipActivateWatch` 的环，只认 `context->behavior == 世界图` 的条目。**首次采样报全环**（因为装备在钩子之前的同一帧内处理，`Mac_Equip` 往往已在环里），之后只报增量 |
| `channel=settle`（600 ms） | `kind=mace-node / kind=selector / kind=binding / kind=equip-node` | 世界图里到底有没有选 `Mac_Equip` 的 MSG，它绑哪个变量，`selectedGeneratorIndex` 读多少，`picked` 是哪个子节点 |
| `status=window-close` | `previous-type= current-type= elapsed= frames= word-rows= activation-rows= foreign-activations= pre-window-ring= active= rows=` | 窗口自终止；`foreign-activations` 是被排除掉的、属于别的图的激活；`pre-window-ring` 是开窗时环里已有的激活数（用来对照首次采样里的 `pre-window=1` 行） |

### 三处必须按事实读、不能凑的地方

1. **`channel=clips` 靠 `ClipActivateWatch`**。那条 watch 只在 INI 里 `ClipActivateWatch=true` 时才装。没装时窗口会打 `status=unavailable reason=ClipActivateWatch-not-installed` —— 不是"没有激活"，是"没在听"。
   **并且首次采样故意报告整个环**：装备是在同一帧内、本钩子之前处理的，所以 `Mac_Equip` 的激活经常在"观测到变化"之前就已经入环。若按窗口水位线硬切，会把要找的那条直接滤掉。每行都带 `ring-index` 与 `pre-window`，由读的人判断哪些早于变化、哪些晚于变化——本窗口不对顺序做无据的断言。
2. **`channel=settle` 按 vtable 分类**。`+0x48/+0x50/+0x58` 这三位是 `hkbManualSelectorGenerator` 自己的布局。v184 的日志在非选择器节点上读出过 `count=65537 selected=745`，就是盲读的产物。本轮 `shape_of()` 用 vtable 区分 `kManualSelector` / `kClip` / `kOther`：只有真选择器才读那三位，其余只报绑定。
3. **`graph-ok` 只认精确指针**。`world_equip_activation_in_graph()` 要求 `context->behavior == 世界图`，且两侧都非空。`0 == 0` 不算匹配——否则无边界的激活会被算成世界图的。

## 判读

| 观测 | 结论 | 下一步 |
| --- | --- | --- |
| 窗口里有 `channel=clips name='Animations\Mac_Equip.hkx'` | **世界角色确实播了 `Mac_Equip`**；投影缺的只是"自己驱动那条路径"的能力 | 输出侧问题；查投影为什么必须靠 `selector_equip_bases()` 而不是复用世界路径 |
| 窗口里 `channel=clips` 只有别的 clip（如 `1HM_Equip`），没有 `Mac_Equip` | 世界侧本身就没走 mace 专门分支；"游戏里看到 Mac_Equip" 需要重新确认是哪个层在播 | 查面板展示层与世界的接管关系，以及 OAR 替换在那条 clip 上做了什么 |
| `channel=words iRightHandType` 全程是 1 或 0，没到 4 | 世界图里那个变量根本不是 mace 路径的驱动 | 回到 `world-equip-truth-20261203` 的写入者证据，重定变量 |
| `channel=words iRightHandType` 到了 4，但 `channel=clips` 没有 `Mac_Equip` | 变量对了、选择没发生 → 世界侧的 selector 绑定/条目状态有问题 | 读 `channel=settle kind=selector` 的 `var=`/`selected=`/`picked=` 三列 |
| `channel=settle` 有 `kind=selector` 但 `picked` 不是 mace 子节点 | 世界侧选的是别的分支 | 比 `count=`/`selected=` 与 `Mac_Equip` 的索引位置 |
| 整个窗口 `status=window` 里 `vars=-1` 或 `active=0` | 拿到的不是真世界图 | 查 `world_graph_of()` 的 `rootNode`/`projectName` 解析 |
| 没有 `status=window-open` | 触发没成立 | 看是否有 `status=baseline`（首次），或变化发生时面板是开的（`kPanelOpen` 静默计数） |

## 采集步骤

1. 进游戏读档，确认日志里有
   `WORLD EQUIP actor=00000014 status=baseline type=<n> weapon=<id> panel-open=0`
   以及启动时的 `WORLD EQUIP probe=installed clip-channel=clip-activate-watch`。
   若显示 `clip-channel=absent`，说明 `ClipActivateWatch` 没开，clip 通道会缺。
2. **不要开面板**。在正常游玩状态把一把**钉锤（mace）**装到右手（用控制台 `player.equipitem` 或背包都行，只要不打开角色面板）。
3. 等 3 秒，确认日志按顺序出现：
   `status=window-open` → `status=window` → `channel=words ... iRightHandType` → `channel=clips` → `channel=settle` → `status=window-close`。
4. 再卸下该武器重复一次（测 unequip 方向）。
5. 若想对照面板侧，再开面板装同一把钉锤——那条路径会同时打出 `ANIMATION PANEL` 与本次的 `kPanelOpen` 静默计数（不占行预算）。

## 已知边界（不要当成结论）

- **`status=baseline` 只报一次**。读档/换角色会重置；中途不重置基线。
- **同类型换武器**也算变化（`FormID` 参与比较），会开窗。这是有意的：换 mace 与换 sword 都要测。
- **`channel=clips` 的首次采样含 `pre-window=1` 行**。那些激活发生在观测到装备之前（同一帧内），列出来是为了不漏 `Mac_Equip`，不表示它们是本窗口触发的。
- **`channel=settle` 只扫活跃集**。不在活跃集里的选择器（例如 `WeapRightReplace_ForceEquipMSG`，v184 已确认两侧活跃集都没有）不会出现——这本身就是判读信息。
- 本探针**不写任何图形数据、不分发事件、不装 detour**。`ClipActivateWatch` 的 detour 是既有基础设施，非本轮新增。

## 产物

- DLL `5fea72f6…158a7928`，已部署。
- 回退：`dist/v188-world-equip-probe-20261206/CharacterPanel-pre-v187.dll`（`CharacterPanel-pre-v187.ini` 对应旧配置）。
- 离线测试 **11 + 24 + 8 + 10 + 2 + 7** 全过（新增 `world_equip_probe_policy_test` 11 例，`build/offline-v188/run_tests.bat`）。
- 开关：`[Experiment] WorldEquipProbe=true`（新键，默认 off；已写入部署 INI）。`ClipActivateWatch=true` 保持开启以提供 clip 通道。

## 后续：本轮判读为「未采到」

首跑日志（21:15:04–21:16:24）只有 2 行 `WORLD EQUIP`，零个 `window-open`：唯一一次装备发生在面板打开期间，按设计静默。触发条件与这个 mod 的工作流（背包内装、世界侧出鞘）冲突，已由 v189 → v190 修正。详见 [v189 判读](../v189-panel-close-trigger-20261206/README.md) 与 [v190 世界侧出鞘窗口](../v190-draw-window-20261206/README.md)。
