# v237 上机验证 · 左手保留任意装备，右手卸下武器

**已上机（2026-12-18 00:11–00:15，日志 [CharacterPanel-v237-run-20261218-0015.log](CharacterPanel-v237-run-20261218-0015.log)，sha256 `9e5b294a…1508d4`，构建身份 `CharacterPanel-scenegraph-v237-retained-left-unequip-20261218-6e65134b9e+dirty-cl94faaed0c6-20261217T160725Z`）。**

**复核更正**　原日志仅覆盖左手法术、盾牌和火把。剑与钉锤共 11 次走状态 12，均触发 `weaponSheathe`。右手法杖配火把的请求 30 走状态 13，交接依据为 `duration-end`。卷轴、左手杖、双持仍待实机取证。盾牌配剑的 3 次卸装均选中 Gunslicer，左手法术或火把配剑的 2 次选中 Smooth。另有 IED 历史挂点不可用和法杖配火把缺少左臂层，见 [v238 复测](../v238-unequip-staff-torch/README.md)。

面板需求：**世界侧不会在持出状态下单独卸下右手武器**（直接卸下时右手武器直接消失）；面板内所有“右手武器卸下、左手保留任意装备”的情况统一表现为：先执行右手武器的 `Unequip` 动作，再过渡到右手为空、左手对应装备的 idle。

## 改动

- [unequip_route](../../../src/animation/behavior_graph/panel_clip_projection_policy.h#L104) 删除 v236 的法术特判和 v216 的保留左手装备时重播 `WeapEquip` 的分支。普通武器沿用武器域预置和状态 12，右手法杖沿用魔法域预置和状态 13。
- `EquippedHand::is_scroll` 删除，`read_equipment_hands` 同步简化；卷轴不再特殊化。
- 卸装后按新双手选择待机。v237 为左手法杖首选 `StaffLeft_Idle.hkx`，离线测试只校验候选名，未确认资源可用。
- 离线测试：`panel_clip_projection_test` 10/10、`animation_controller_test` 13/13、`panel_clip_projection_ab_policy_test` 36/36、`torch_shield_policy_test` 9/9、`ied_display_policy_test` 3/3、`transition_probe_test` 通过。

## 操作

每步等到待机稳定；卸装时只点右手武器，记录收回动作、模型消失时机和最终左手姿势。

- [ ] 左手保留同一法术，右手剑装/卸两轮（v236 已过，回归）。
- [ ] 左手保留盾牌，右手剑装/卸；确认先收剑、不再触发 `weaponDraw`，随后进入左手盾牌待机（`1hm_idle`）。
- [ ] 左手保留火把，右手剑装/卸；确认先收剑，随后 `TOR_Idle`，火把层保留。
- [ ] 左手保留另一把武器（双持），只卸右手；确认先收右手剑，随后左手武器待机。
- [ ] 左手保留卷轴，右手剑装/卸；确认先收剑，随后左手卷轴待机。
- [ ] 左手法杖保留、右手剑装/卸；确认先收右手剑，随后左手杖待机。

## 日志判据

1. 普通武器应有 `phase=dispatch event=Unequip`、`target-state=12`、`action=unequip`。右手杖则检查魔法域状态 13。两者预置期间均应为 `armed=false`。
2. `phase=binding-comparison` 原始片段为对应的 `*_Unequip.hkx`（剑 `1HM_Unequip.hkx`、斧 `Axe_Unequip.hkx` 等），不再出现 `1HM_Equip.hkx`；`ANIMATION HANDOFF` 源为 `weaponSheathe`，`weaponDraw` 判失败。
3. 下一次待机查询 `hand-override=false`，目标为保留左手装备对应的 idle（法术 `MLh_Idle.hkx`、盾/左手武器 `1hm_idle.hkx`、火把 `TOR_Idle.hkx`、杖 `StaffLeft_Idle.hkx`）。
