# 早期测试与证据恢复

## 从原型保留的结论

这些结论来自当时的报告与目测，不能按当前版本重新计入样本。[旧资料目录](history-sources.md)覆盖 77 份报告与 67 个日志。后续游戏测试见[结果汇总](diagnostics/README.md)和[独立图验证](independent-behavior-graph.md)。

| 实验 | 观察和判定 | 保留的限制 |
| --- | --- | --- |
| M0 渲染接入 | AE 1.6.1170、SKSE 2.2.6、CS 开启时，暂停背包能观察到合成链。早期借用共享 branch pool 大块分配触发断言 | 入口地址可读不能证明实际提交。无 CS 需单测 |
| P-instance、灯光、StudioHome | 深拷贝尝试未取得有效根。物品 pass 灯光裸指针跨切换失效，曾在常量上传中崩溃。v6.60–68 的独立宿主只验证当时窗口 | 不跨帧借用灯光、pass 或旧宿主 |
| S0 静态副本 | CBBE、UBE 两个存档观察到独立根、源对象集稳定、旋转隔离和手动重捕外观刷新 | 动态物理、未知骨架与安全释放未通过 |
| AFP9 与 UBE | 真实根的 palette 解引用曾崩溃。同纹理 RTV/SRV 冲突会出现黑屏。眉眼轮廓黑块涉及透明顺序，修复读取 NiAlphaProperty、按深度分组和恢复常量缓冲 | 比较绘制、合成与最终截图三个阶段。地点相关发色亮度差仍待测 |
| S2、HKX1–25 | pose 前写入会被覆盖。第三人称 116 项中名字桥命中 109。错误采样入口、空数组和 arena 中已有资源导致误判。HKX23 在同一绑定索引上看到实际填充 | 不能用 Queue/Load 返回、数组长度或空指针单独证明加载状态 |
| HKX28、36 | 同相位 37/37 比较骨在 1° 内，最大约 0.15°。H05 在 2 存档、7 会话、64 操作中取得 128 次普查 | 限当时资产和已监测来源，不适用于所有替换包 |
| HKX37–41、AFP1–8 | 暂停中第二个 Actor 的手动推进达 3360 帧，绑定有变化。AFP1e 来源 poseLocal 对名 109/109，boneNodes 仅 50/106，双态微抖不能证明连续运动 | 第二个 Actor 的换装、生命周期和姿态一致性未闭环。当前方案不创建第二个 Actor |
| OAR 与 DAC | 可查询替换、使用原生标记并恢复受控效果。r1/r2 与 r4 的差异见[换装回归](diagnostics/display-issues-2026-10-22.md) | 不能把命中替换等同于相位、骨骼和模型全都正确 |

<a id="puppet"></a>
<a id="final-output"></a>

## 恢复与追溯

本轮清理前的完整提交为 `13f5832b3b2241a16b8eafb60f7e5372c39a56c1`。原始版本留在 Git 历史，未清理提交历史。[归并清单](archive.tsv)列出移出当前目录的原路径、Git blob、工作树字节和 SHA-256。哈希以当时的工作树换行为准，Git blob 可能已规范化，不能混用。简写后的同名文档也可在该提交中查阅全文。

从仓库根目录查看原件或在 build 下生成原档 ZIP，不覆盖当前文件。

```powershell
git show 13f5832:docs/build.md
git ls-tree -r 13f5832 -- docs/diagnostics
git archive --format=zip --output=build/docs-13f5832.zip 13f5832 docs
```

| 更早归档 | 恢复入口 |
| --- | --- |
| 10 月渲染与动画原件 | `719c90bfe115a67ac64b80271dc8afced780290f` 的 docs。逐项映射见旧资料目录 |
| S4/S5 写入后相位不动的四轮对照 | `ae5dac28356d0ebb1a5fd754ddb4882a8dae26f3` 的 docs/diagnostics |
| 11 月 18 日退役的 7 份会话总结与 6 份无效或不完整日志 | `f937d350c518092bb5d4efd8b4759d335ffecb67`。精确身份见 `git show 13f5832:docs/diagnostics/README.md` |
| 仅有判读、没有原日志的版本 | 按原报告的提交和哈希追溯。无法从报告还原缺失的原始日志，不以预测补值 |

[旧动画专题](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/history-animation.md) · [旧渲染专题](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/history-rendering.md) · [参考项目与未实施方案](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/community-reference-supplement.md)
