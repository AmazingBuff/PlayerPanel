# SceneGraph 副本与渲染

当前单角色路径复制第三人称场景树，沿用玩家外观，在暂停的背包内展示。角色来源 O 仍由游戏管理，P 只负责预览。产品目标与未来多角色方案见 [PRD](player-panel-prd.md)。

| 环节 | 保留条件 | 失败处理 |
| --- | --- | --- |
| [观察与捕获](../src/character/scene_graph_capture.cpp) | 按来源、根、图、请求确认装配完成。只读资产允许共享，节点、skin、材质、动态缓冲和 pass 的可写关系须隔离 | 未完成时不提交半装配画面。来源失效立即停止借用，不能用旧根继续重捕 |
| [装备](../src/character/held_equipment.cpp) | 在副本上定位唯一模型。普通弓用 SHIELD，弩取出后与持握待机都用 WEAPON。背部弩优先 WeaponCrossBow，再尝试 WeaponBow | 缺节点或歧义须检查 SCOPY HELD。不能声称缺 WEAPON 自动回退到 SHIELD |
| [取景与运动](../src/character/scene_graph.cpp) | 校准使用固定站立基准，首帧再写实际姿态。交接后检查挂点及层级世界变换 | 避免复写已动画化的骨骼。比较注释、实际挂点切换与可见帧是否同相 |
| [摄影棚](../src/render/studio/) | 独立颜色和深度，先不透明和 alpha test，再按顺序混合。灯光按有效宿主及窗口更新 | 不长期保存引擎池化 pass、原装备灯光或未知 palette 指针 |
| [合成](../src/render/pass/composite.cpp) | 先切换输出再采样，恢复引擎缓存、D3D 状态与常量缓冲范围。只覆盖面板区域 | 分开查黑屏、透明边缘、取景、亮度和 UI 遮挡。地点相关头发亮度变化仍开放 |

`ShowIEDDisplays` 控制额外装备显示，默认关闭。它和 [IED 历史挂点读取](oar-hooks.md) 是两项功能。只卸右手时，副本上保留旧模型到有效交接点，不能删除未变手的模型。

<a id="retired-copy-accounting-v46"></a>
<a id="v46-manual-regression"></a>

## 生命周期与回归

v46 的历史实机记录显示 15 次接受、14 条 PARK，超过 12 的第 13 条告警一次，F7 重捕、F8、关包重开、读档后重新武装有观察。v237 累计到 29。停放以进程为界，尚无内存上限和安全销毁证明。单个常驻候选图另计。先检查 `SCOPY PARK`、`DAC restore` 和未完成任务，再决定是否做重复会话压力测试。

每次更换骨架、面板取景、CS 或透明路径，分别核对脸、头发、透明附件、装卸、首次打开、角色旋转、读档和关包后世界。历史样本范围见[早期记录](history.md)。
