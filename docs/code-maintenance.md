# 维护入口

| 现象 | 先查 | 核对 |
| --- | --- | --- |
| 配置不生效、版本混用 | [启动顺序](../src/main.cpp) · [构建](build.md) | SCENEGRAPH BUILD、DLL/PDB、实际 INI、开关与安装状态 |
| 换装漏掉或重播 | [装备快照](../src/character/equipment_state.cpp) · [控制器](../src/animation/controller.cpp) | 来源代次、请求号、接受号、新旧双手、当前段和目标待机 |
| 私有图不返回基名 | [投影](../src/animation/behavior_graph/panel_clip_projection.cpp) | 预置与采集分开。读 dispatch、选中链、playback、source-control 和最终 outcome |
| 基名正确但动作不符 | [OAR](oar-hooks.md) · [DAC](dac.md) | 条件拒绝、实际绑定、速度、局部时间、注释与恢复 |
| 模型错位或消失 | [场景树](scene-graph.md) | 模型身份、父节点、手位、可见性、局部变换和最终提交 |
| 崩溃 | [隔离步骤](diagnostics/world-staff-crossbow-20261213/README.md#probe-isolation) | 先保存日志、同次构建和异常签名，功能与稳定性分开 |

## 修改边界

- 观察状态与显示状态分开。只修改副本及允许的临时效果，回调不能使用过期请求、跨代指针或失效 Actor。
- 热路径不要引入无界日志或每帧重查全集。只对明确版本和组件布局使用适配器。版本不符应安全跳过。
- 进程内组合键使用 [hash_combine](../src/base/def.h) 和由 Plugin_Author 推导的 Amazing_Hash，逐字段按固定顺序组合。持久证据用文件 SHA-256 或 Git 对象，不能拿指针或进程键跨会话比较。
- 更改接口同步源清单、测试和当前文档。历史复现用[旧版本](history.md)，原始日志和冻结数据不做换行转换。
