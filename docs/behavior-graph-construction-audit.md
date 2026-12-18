# 行为图静态审计索引

适用 AE 1.6.1170。地址身份与校验见 [asset](../asset/README.md) 和[原生驱动层调用点](diagnostics/native-action-driver-ae1170/sites.tsv)。下面只列可用于维护的结论。完整 32 轮反汇编、字段偏移、反例和复现命令保存在[原审计](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/behavior-graph-construction-audit.md)，本地可用 `git show 13f5832:docs/behavior-graph-construction-audit.md`。

| 审计阶段 | 已核对的边界 |
| --- | --- |
| 所有权与装载 | 空壳 63555 与项目装载 63585 是不同阶段。冷壳、活动实例和已装载保留候选的清理不可互换。v3、v153 的崩溃限制继续有效 |
| 激活与更新 | 58315 构造上下文。角色图槽 6 在此镜像为 58330，满足条件才调用 58377，面板投影直接调内层。旧探针标签不证明内部派发成功 |
| 管线与显示 | 63602 的实参角色不同。投影的空壳与目标分离，更新和采样分别核对 63587、63581。对冒充实际角色的壳数据不能推断世界姿态相等 |
| 变量写入 | 按名 setter 能写不代表它是唯一来源。装备类型、持出状态、历史类型和图反馈有不同寿命 |
| 采集 | 旧 detour 参数槽问题影响 G4 正控，v69 后重跑。63856 是场景应用入口，区分采样入口、应用完成和实际可见帧。按同代、有效轨数与容量限定比较 |

<a id="audit22"></a>

## 事件预测与姿态生成

`63374 → 63595 → 63859 → 65232 / 65237` 可用于按事件访问图。适配器决定输出类型。预测片段的 32 字节记录不能当骨骼数组，`+0x18` 也不能直接按公开声明当浮点时间。输出有效性必须核对角色、图、缓冲、帧与写入者。详见[调用链和 ABI 限制](native-animation-query-feasibility.md)和[独立图结果](independent-behavior-graph.md)。

<a id="audit27"></a>
<a id="audit32"></a>

## 复核顺序

先确认运行时、镜像和地址库，再验证槽位、入口字节、参数方向和对象寿命。实测必须有正控、闭窗、无截断证据及明确的源图身份。变更探针后按[崩溃隔离条例](diagnostics/world-staff-crossbow-20261213/README.md#probe-isolation)单独回归。
