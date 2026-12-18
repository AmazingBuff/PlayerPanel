# 站立投影 A/B 复核

对同一请求先核对预置、首步路径，再查 `phase=equip outcome` 和 OAR 绑定。钉锤案例中的 4/0 指右手类型与已装备值。下表列出全部 8 份会话。

| 日志 | 结果 |
| --- | --- |
| [v198 4/4](CharacterPanel-v198-group44-run1.log) · [v199 4/0](CharacterPanel-v199-group40-run1.log) · [v199 4/4](CharacterPanel-v199-group44-run1.log) | 分别回退 1、2、1 次。单改已装备值无法解决 |
| [v200](CharacterPanel-v200-substep-run1.log) · [v201](CharacterPanel-v201-queue-run1.log) | 首步均为 same-instance-wrote，均回退。队列变化不能解释全部现象 |
| [v202](CharacterPanel-v202-separate-run1.log) | 63602 使用独立空壳后保持 10，仍回退。v203 将 separate 设为默认 |
| [v204 模式](CharacterPanel-v204-mode-gate-run1.log) · [多武器](CharacterPanel-v204-three-weapons-run1.log) | 接受单次与循环模式后分别 1/1、5/5 返回 preferred-base。不能据此证明所有替换正确 |

**判据更新**　按目标方向看进入与退出。装备离开 10 进入 1 可以正常完成，卸装离开 12 进入 0 同样可以完成。旧版 rolled-back 名称不足以单独判负。仍要验证状态链、候选歧义、来源清理、手位与最终绑定。

[模式证据](clip-mode-origin.md) · [选择器槽位](weap-equip-msg-slots.md) · [投影历史](../../world-equip-behavior.md)
