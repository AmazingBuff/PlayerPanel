# v234　原生行为图与面板并行对照

[完整上机清单与配置](../game-tests-20261214/README.md)中，02 对应 A 基线，03 是加载对照，04 对应 B 并行。

2026-12-14，AE 1.6.1170。代码和离线用例已实现，游戏内待验证。沿用 SceneGraph 副本、v233b 挂点和面板播放器。没有创建第二个 Actor，没有新增全局钩子。默认关闭并行实验。

## 为什么先对照

- [v127](../idle-loop-v127-session-20261124/README.md#L36) 使用候选图的 `poseLocal` 时，画面丢失了 Smooth 等 OAR 替换。原来的 `DisplayPose=true` 分支应用候选姿态后提前返回，跳过控制器的时钟、注释与待机边界。
- [G6 收敛](../g6-con-v3-contract-20261122/README.md#L63)验证了三个稳定域的片段家族。它根据世界图的状态字同步候选。在暂停背包内，装备已经更新时，世界图可能仍停在旧状态。不能据此假设两个图正在执行同一次换装。
- [G6 生命周期](../g6-contract-20261122/README.md#L16)允许每进程保留一张已装载候选图。[v153](../panel-equip-projection-20261204/README.md#L22) 曾在清理冷图时崩溃。后来的临时投影有自己的释放路径和线程局部隔离，不能靠删掉 `scratch.reset()` 把整套临时对象带到下一帧。

## 这次改了什么

**临时投影**　[standing_transition_clip](../../../src/animation/behavior_graph/panel_clip_projection.cpp) 仍在当前调用内构建、派发、推进三步并清理。开启详细跟踪或并行实验时，`ProjectedClip` 携带选中的 base、原请求号、节点编号、激活后和第 1 / 3 步的播放数据，包括有界触发器副本。清理后的源检查通过才返回。多个最浅节点同名时保留 base，丢弃有歧义的时钟。不同名仍按既有规则回退。

[AnimationController](../../../src/animation/controller.cpp) 让数据随同一次过渡的提案、异步加载、重查与混出传递。详细跟踪打开后，查 `phase=binding-comparison`。按 `actor + origin + slot` 回查原投影，再按 `actor + request` 对应实际接受的 `ANIMATION PANEL`。比较原始文件、索引、最终绑定、时长、方向与触发器完整性。原生字段取自激活后，`trend` 包含后续更新。仅当 `native-control=bound` 时解释原生时长。替换资源时长不同就不能直接挪用原始秒数。相同索引也不能证明跨图资源相同。

**常驻候选图**　[DisplaySession](../../../src/animation/behavior_graph/independent_graph.cpp) 复用旧实验的加载与原生步进，`DisplayShadow=true` 仅在暂停、当前请求已经接受且身份有效时随面板推进。面板继续消费自己的 OAR、DAC、挂点和姿态。常驻图不会消费临时图的指针，也不会将姿态写到显示副本。

每个请求或重捕获视图最多运行 120 个 1/60 秒步长，每次绘制最多补 6 步。首次推进及跨过 30、60、90、120 步时，按当次绘制最后一步记录，零步不重复。原图身份或姿态哈希在一次调用前后变化时，停止本进程后续候选步进。身份拒绝、无效姿态或不可用的活动表停止该窗口。该检查只能发现已观测的差异，无法回滚引擎调用。

## 上机方法

1. 保留现有 DLL、PDB、INI，核对启动身份含 `v234-native-shadow-20261214`。每组完全重启，同一存档和 OAR 配置，不覆盖存档。保持 `ClipActivateWatch=false`、`WorldEquipProbe=false`、`SourceTimeline=off`、`DisplayPose=false`。如出现崩溃，保存本次日志，按[探针隔离条例](../world-staff-crossbow-20261213/README.md#probe-isolation)另做对照。
2. **A 基线**　先用 `panel` 配置。设 `PanelAnimationMode=equipment`、`PanelClipProjection=true`、`DetailedAnimationTrace=true`，关闭 `IndependentGraph`、`DisplayStep`、`DisplayShadow` 和两项 CandidateDomain 开关。空手进入背包，先等 3 秒。分别测试一次单手、弩、法杖的装备和卸至空手，每次等动作结束并再等 3 秒。保存完整日志。
3. **B 并行**　换 `shadow` 配置，重复 A。下列键相对 A 发生变化。只有此配置显式开启并行测试。若要区分启动与逐帧开销，另启一次同样的 B，只将 `DisplayShadow` 设回 false。

```ini
[Experiment]
IndependentGraph=inject
DisplayStep=true
DisplayShadow=true
CandidateDomainSync=true
CandidateDomainDispatch=true
```

**实验代价**　B 沿用旧 `inject` 路径，首次打开时已有一次测试事件派发和独立的 120 步初始化，可能增加开包耗时。图保留至进程结束。该初始化独立于本次按帧预算。仅关闭 `DisplayShadow` 不会关闭 `inject`。退出实验时恢复原 INI 并重启。域同步仍有旧的每进程 32 次上限。

## 判读与下一步

核对 B 有 `DisplayShadow=true`、`phase=end constructed=true loaded=true assembly=true separated=true source-stable=true retained=true`。保留以下记录。

```powershell
Select-String -LiteralPath .\CharacterPanel.log -Pattern 'SCENEGRAPH BUILD|EXPERIMENT setting|INDEPENDENT GRAPH .*phase=end|G6 SYNC|ANIMATION SHADOW|ANIMATION DISPLAY source-control|phase=(playback-summary|binding-comparison|source-control)|ANIMATION (PANEL|HANDOFF|ANNOTATION)|SCOPY MOUNT-SWITCH'
```

按 `actor + request + view` 分组。检查 `ANIMATION SHADOW` 的 `applied=false`、`source-drift=none`，并确认普通面板选择、注释和待机边界仍发生。若有 `status=stopped`、`window=rejected`、`G6 SYNC status=disabled` 或截断，单列原因。快速换装、F7 重捕获、关包重开、读档分别验旧请求是否停止，不能拼接缺失的步数。

| 观察 | 首先检查 |
| --- | --- |
| 面板已换装，候选仍在旧域 | 对照 G6 的源状态与派发。下一步用面板确认的前后手部输入驱动候选 |
| 域正确，候选 base 不同 | 检查进入状态前的输入、左右手类型和事件。活动集不能直接证明某个片段具有最终权重 |
| base 一样，面板使用替换，候选保留原版 | 核对资源绑定寿命和 OAR 身份，再实验私有绑定。禁止修改共享绑定表 |
| 绑定和时间对应，手部仍有差异 | 按相位配对复核混合、附加层和挂点事件 |

`clips` 每行最多 8 个活动条目，格式为 `片段名#绑定索引@局部时间x速度`。`joint-deltas` 为左右手、WEAPON 和 SHIELD 的局部平移距离及旋转夹角（度）。`missing` 代表无法对照。同帧读数没有做相位对齐，不能当作 G5 等价性验收。弩反放需另对照[世界侧 F7 记录](../world-staff-crossbow-20261213/README.md#L313)。在同输入和 OAR 绑定得到验证前，候选图不接管画面。
