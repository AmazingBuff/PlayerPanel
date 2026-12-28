# 面板动画

**feature/mt-idle-only 分支** 固定循环基础 `Animations\MT_Idle.hkx`，跳过 OAR 选片和武器过渡。换装只更新副本的收鞘或背部挂载，源图未变时保留播放进度。旧 INI 的 `equipment` 设置不会恢复过渡。下文保留主线行为供对照。

## 当前显示路径

1. [控制器](../src/animation/controller.cpp)取得源角色第三人称图，优先选择基础路径，允许带性别目录的待机，跳过 OAR 和 DAR 替换目录。加载器持有一份绑定，关包或更换源图时释放。
2. [轨道采样](../src/animation/clip.cpp)按绑定表写入副本节点的局部旋转和平移，保留节点缩放。校准使用第零帧，播放使用面板时钟。两者均不向玩家派发事件。
3. [模型刷新](../src/character/scene_graph.cpp)先隐藏过期武器及其鞘。装备组装连续四次采样稳定后重捕获副本，[挂载](../src/character/held_equipment.cpp)按手位选择鞘或背部节点。重新绑定副本节点时保留播放时间。缺少挂点的武器隐藏。

## 主线历史记录

以下内容对应清理前的提交 `a02331e`，不参与本分支运行。

[卸右手保留左手](#retained-left) · [弩](#crossbow) · [法杖、盾牌和火把](#offhand) · [世界侧参照](#world) · [待机起手](#idle-start-replay) · [日志编号](log-index.tsv)

**面板负责顺序，各段复用原生能力。** 以左手法术、右手剑为例，卸剑时保留旧双手与副本模型，执行右手收回，交接后隐藏剑，直接衔接新双手的法术待机。世界直接换装可能插入法术 Equip。完整判据见[动作编排](native-animation-query-feasibility.md#m2)。

| 顺序 | 责任与失败边界 |
| --- | --- |
| [观察装备](../src/character/scene_graph.cpp) | 使用来源句柄、图代次和请求号。双手武器占两槽但只处理一次。开包按当前装备进入待机，刷新不重播过渡 |
| [决定过渡](../src/animation/controller.cpp) | `equipment` 按装备变化查询。开启 `PanelClipProjection` 时用临时私有图取基片段与方向，失败回当前待机。关闭时走旧候选，不能假定两路一致。`mt_idle` 用收鞘展示 |
| [OAR](oar-hooks.md) | 卸装查询使用前一组合和匹配的旧挂点。v238 对卸下武器提供持出及收鞘中状态。资源未就绪时保留可用画面，过期结果不得提交 |
| [采样](../src/animation/clip.cpp) | 在场景副本上按骨名映射。基础姿势、身体、可选左臂层、出入片段混合依次处理，随后更新子树。待机和换装不得修改世界姿态 |
| [事件与模型](../src/animation/idle_policy.h) | weaponDraw 释放背部挂点，weaponSheathe 处理收回。缺失时记录中点或片尾回退。只改变需要交接的手，不能在整段结束时重复派发 |
| [DAC](dac.md) | 仅对当前有效请求消费允许的注释，关包检查恢复。下一段按目标装备重新查询，不继承旧手位 |

<a id="fixed-base-indices-and-project-readiness"></a>

## 资源与时钟

基名按项目身份缓存，重新加载或替换项目须失效。固定表见 [action.h](../src/animation/action.h)，动态投影基名按请求补查。表索引、文件名、实际绑定和替换内容分别核对。不能用裸名推断方向，不能以请求成功代替数据可采样。

控制器时钟递增。反向片段按资源时长减逻辑时间采样，混出的片段也要保留方向。核对 `phase=binding-comparison` 时先用 actor、origin、slot 回查投影，再用 actor、request 对应 `ANIMATION PANEL` 实际接受项。只有 `native-control=bound` 时才可解释原生时长。OAR 替换资源时长不同时不能直接套用原始秒数。

<a id="retained-left"></a>

## 右手卸武器，左手不变

[卸装路由](../src/animation/behavior_graph/panel_clip_projection_policy.h)按旧右手分域。普通武器预置后派发 `Unequip` 到状态 12，右手杖走魔法域 13。预置时 `armed=false`。有效收回点只隐藏右手，下一次待机清空旧手位。左手法术应进 `MLh_Idle`，盾牌或左手武器进 `1hm_idle`，火把进 `TOR_Idle`。卸剑触发 `weaponDraw` 即失败。

- L184 的 v235 请求 4、6、24 在保留左手法术时卸剑或斧，误播装备动作。请求 9 左手为空时能选中 `1HM_Unequip`。v236 先修法术分支，未见独立原日志。v237 扩展到其他左手物品。
- [L183 原日志](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/diagnostics/v237-retained-left-unequip/CharacterPanel-v237-run-20261218-0015.log)中 26 次投影清理全为 stable，25 次取得基名。请求 18 单独装火把未获过渡，直接进入待机。以下只统计 12 次卸右手。

| 右手 / 左手 | 请求 | 实际绑定与交接 |
| --- | --- | --- |
| 剑 / 法术、火把 | 2、20 | Smooth，weaponSheathe 约 0.933 秒 |
| 剑 / 盾牌 | 7、9、12 | Gunslicer，约 1 秒。Smooth 盾剑基础候选在 IsWeaponDrawn 失败，另有历史挂点拒绝 |
| 钉锤 / 法术、盾牌、火把 | 4、15、17、22、25、27 | 6 次均为原版 Mac_Unequip，约 0.967 秒 |
| 法杖 / 火把 | 30 | 状态 13，MRh_Unequip，缺收回注释，按 0.367 秒片尾隐藏 |

11 次普通武器均触发 `weaponSheathe`，没有 `weaponDraw`。含杖在内 12 次都只隐藏右手，再接受左手待机。v238 离线重放 12/12 保持对应域和交接手；2026-12-19 上机确认盾+剑卸装 Smooth 替换、法杖+火把 TOR_Idle 层生效，右手法杖+左手法术缺 `MLh_Idle` 层已由 v239 补上（[v239 记录](diagnostics/v239-left-spell-arm-layer/README.md)）。[盾剑和钉锤](oar-hooks.md#placement)的实际替换、卷轴、左手杖及双持仍需上机。

<a id="crossbow"></a>

## 弩的挂点与反放

**装备看模型跟随，卸装看时间方向。** 弩的 `Weapon` 轨道在取出和持握待机都驱动 `WEAPON`。v233b 曾额外混合到 `SHIELD`，造成片尾翻转。v235 删除这次切换。背部优先 `WeaponCrossBow`，没有才尝试 `WeaponBow`。

| 操作 | [L184 上机证据](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/diagnostics/world-crossbow-v235-20261217/CharacterPanel-v235-crossbow-20261217-0105.log) | 还需核对 |
| --- | --- | --- |
| 装弩，2、10 | `weaponDraw@0.5333` 从 WeaponBow 回到 WEAPON，随后 `crossbow_idleheld`，没有切到 SHIELD | 录像确认背部取出、随右手移动到左手承托全程连续。普通弓应仍在 SHIELD |
| 卸弩，11 延续至 12 | `CrossBow_Equip.hkx` 的原生 `speed=-1`、`flags=16`、`trend=decreasing`。面板 `reversed=true`，`weaponSheathe@0.9333` 后隐藏 | 只计一次卸装。旧候选路径没有同等方向证据。状态进入事件与片段内注释分开验收 |

当前反放会镜像注释时间并互换拔出和收回名称，DAC 和交接使用同一方向。作者图进入收鞘状态时有 `BeginWeaponSheathe` 和 `bowReset`，面板记录的 `BeginWeaponSheathe@1.467` 在片尾。方向已确认，事件相位仍待查。

**世界对照**　用 [01-world](../config/test-profiles/01-world.ini) 核对角色第三人称项目名，样例为 DefaultFemale。弩已装备并收起，在面板外按一次 F7，等 2 秒后拔出，稳定再主动收回。20 秒内不开包、不换装、不再按 F7。检查 `SOURCE TIMELINE`、`graph-census`、`pose-snapshot clip`、`clock-sample` 和 `window-closed`。若有 `selector-miss-fallback` 先纠正项目。对照状态 12 的速度、局部时间、模型和录像，再以 [02-panel](../config/test-profiles/02-panel.ini) 从空手装卸同一把弩。

<a id="offhand"></a>

## 法杖、盾牌和火把

- **右手杖**　v217 世界报告为装备 0→11→2、收回 13→0。L185–187 的基名命中从 0/14、0/7 到 5/5。v231 有 23 条活动链被 Default_Behavior 阻断。v232 接受实际目标过渡并取最浅合法链，3 次 `StaffRight_Equip` 和 2 次 `MRh_and_MLh_Unequip`。三步内仍为 held 不能证明完整退出。[同轮关包崩溃](testing.md#probe-isolation)单列。
- **杖配火把**　L183 请求 29 的[世界快照](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/diagnostics/v237-retained-left-unequip/CharacterPanel-v237-run-20261218-0015.log#L33434)有 StaffRight_Idle 与 Tor_Idle，[面板](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/diagnostics/v237-retained-left-unequip/CharacterPanel-v237-run-20261218-0015.log#L33633)只接受前者。v238 用 `TOR_Idle` 的左臂轨道覆盖身体对应部分，单手剑或钉锤仍用 `Tor_1HMPose`。需检查手指、左臂、挂点及卸火把后清层。原生混合权重待证。
- **左手法术或卷轴（v239）**　右手单手武器、法杖或法术身体待机且左手法术/卷轴时，面板以 `MLh_Idle` 作为左臂层（`panel_left_arm_bases`）；左手法杖、法杖+火把等层位不变。v239 已上机但用户反馈仍有多项待处理，记录见 [v239 左手法术左臂层](diagnostics/v239-left-spell-arm-layer/README.md)。
- **仅左手杖**　依据[作者图分支](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/diagnostics/g5-transition-probe-v5-20261119/hkx/0_master_default_state_subtree.txt#L1151)，v238 依次尝试 `Staff_Idle`、`StaffLeft_Idle`、`StaffRight_Idle`。右手杖首选保持不变。
- **只切左手**　收鞘态右手空时装火把可在状态 0 内派发 `torchEquip`，无可信过渡就进待机。只装盾、单卸盾或火把刷新模型并进入待机。固定右手剑，分别切换空手、盾、火把，查 `layer-refresh`、左臂姿态及右手动作是否连续。

<a id="r4-session"></a>

L134–135 的 r1/r2 暴露了手位与模型交接问题。L001 的 r4 有 7 次装备、4 次卸装、19 次待机交接，6 个请求共 7 行火把合成。追加弓换斧加火把、卸斧交接前改装剑、单独卸火把，确认旧模型不闪回。

<a id="world"></a>

## 世界侧参照与采样误区

背包换装、持出时换物品、主动拔出与主动收鞘可能产生不同事件，暂停图还可能滞后。按 [M2](native-animation-query-feasibility.md#m2) 分段对照同一意图。下文未附日志的轮次为历史报告摘录。

- [v169 写入记录](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/diagnostics/v169-writer-attribution-20261203/README.md) 显示背包改变右手类型。钉锤激活约 484 ms 后才写已装备值。v196 报告另一次世界开窗，714 ms 进入 10 并观察两条 Mac_Equip，1221 ms 已装备值变 4，1619 ms 进入 1，5628 ms 进入 12。旧记录的两次激活不等于画面重播两次。
- v206 用 panel-close 代替世界换装，结论撤回。v207 采双手，v208 在派发时打时间戳，v209 消除窗口重叠。v210–212 的法术误报源于读到了 Candlelight 的关包快照。v213 增加真正的左手触发。
- 收鞘时装火把见 `torchEquip`（203），装盾、卸盾和卸火把在开窗后未捕获事件。持出时装盾或火把见 `WeapOutLeftReplaceForceEquip`（416），单卸见 `WeapSoloEquip`（20）。417 出现在持出态更换、魔法切回武器等特定路径，不能推广至所有右手请求。
- 探针读行为图槽 6 的入口，原版对应 58330，满足条件后才转交 58377。以[原生驱动层复核](native-animation-query-feasibility.md#driver)为准。事件到达、状态迁移、片段激活、实际绑定、可见动作分别记录。

L137–145 中弓和斧的目测问题分别在 v135、v137 关闭。斧有专用基名，通用 1HM 不能代替。v130 的 242、156 条轨道不能按骨数解读。投影的采集时机、首步复位和模式过滤见[私有图](independent-behavior-graph.md#projection)。

<a id="idle-start-replay"></a>

## 待机起手

若过渡正确却反复播放 Start，先确认 `DisplayPose=false`，再按 [DAC 标记与实际选片](dac.md#smooth-moveset-compatibility-boundary)检查。禁止为切到 Loop 手动清掉玩家的起手标记。
