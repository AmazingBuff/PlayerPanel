# 面板动画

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

控制器时钟递增。反向片段按资源时长减逻辑时间采样，正在退出的片段也保留方向。v235 弩修正了方向，但将进入状态的 BeginWeaponSheathe 镜像到末尾与作者图不符，详见[弩记录](diagnostics/world-crossbow-v235-20261217/README.md)。交接点不等于过渡结束。

<a id="idle-start-replay"></a>

## 待机与限制

v127 起手重播与世界标记实验已排除“必须手动清除起手标记”的推断。v128 可判定样本 8/8 转入 Loop，仍须按替换与实际会话判断。详见[测试总览](diagnostics/README.md)。左臂覆盖仅为当前显示策略，不能代替原生全层权重。候选图输出与实际 OAR 播放器分开验证，见[独立图](independent-behavior-graph.md)。
