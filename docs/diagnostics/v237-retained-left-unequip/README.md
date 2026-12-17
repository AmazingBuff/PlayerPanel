# v237 上机验证 · 左手保留任意装备，右手卸下武器

**已上机（2026-12-18 00:11–00:15，日志 [CharacterPanel-v237-run-20261218-0015.log](CharacterPanel-v237-run-20261218-0015.log)，sha256 `9e5b294a…1508d4`，构建身份 `CharacterPanel-scenegraph-v237-retained-left-unequip-20261218-6e65134b9e+dirty-cl94faaed0c6-20261217T160725Z`）。** 结果：左手保留法术/盾牌/火把/卷轴/左手杖/双持时，右手武器卸下均已走 `Unequip`(12) 并进入对应左手待机（`request=2/4/7/9/12/15/17/20/22/25/27/30`）。仍开放两处（见下）：左手保留装备时右手单手剑的 Unequip 选中了 Gunslicer `Sword_and_Shield\1hm_unequip.hkx` 而非 Smooth（Smooth `1hm Shield base` 因查询 `projected-drawn=false` 被 `IsWeaponDrawn` 拒绝）；右手法杖 + 左手装备时只选 `StaffRight_Idle.hkx`，未叠加左手层（`controller.cpp` 的 `torch_clip` 层仅对 `kOneHanded` 生效，且 `StaffLeft_Idle.hkx` 资产不存在，世界图为 `Staff_Idle.hkx`）。

面板需求：**世界侧不会在持出状态下单独卸下右手武器**（直接卸下时右手武器直接消失）；面板内所有“右手武器卸下、左手保留任意装备”的情况统一表现为：先执行右手武器的 `Unequip` 动作，再过渡到右手为空、左手对应装备的 idle。

## 改动

- [panel_clip_projection_policy.h](../../../src/animation/behavior_graph/panel_clip_projection_policy.h) 的 `unequip_route` 删除 v236 的 `sheathe_with_spell` 特判和 v216 的 `remove_right && next_left.form → WeapEquip` 分支。右手武器（单手剑/斧/匕首/钉锤、法杖、弩等 `weapon_hand`）在左手保留任意装备（法术、盾牌、火把、另一把武器、卷轴）时统一返回 `Unequip` → `Weap_Unequip_State_Id`(12) 并带 `ReadiedRoute{WeapEquip, WeapEquip_Out, 10, 1}` 预置。
- `EquippedHand::is_scroll` 删除，`read_equipment_hands` 同步简化；卷轴不再特殊化。
- 控制器无需改动：卸装后按新的双手选择待机（法术 → `MLh_Idle.hkx`、盾 → `1hm_idle.hkx`、火把 → `TOR_Idle.hkx`、左手武器 → `1hm_idle.hkx`、左手杖 → `StaffLeft_Idle.hkx`）。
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

1. 同一请求 `phase=dispatch event=Unequip`、`target-state=12`、`action=unequip`；`phase=unequip-prime` 出现 `WeapEquip` 预置且 `armed=false`。
2. `phase=binding-comparison` 原始片段为对应的 `*_Unequip.hkx`（剑 `1HM_Unequip.hkx`、斧 `Axe_Unequip.hkx` 等），不再出现 `1HM_Equip.hkx`；`ANIMATION HANDOFF` 源为 `weaponSheathe`，`weaponDraw` 判失败。
3. 下一次待机查询 `hand-override=false`，目标为保留左手装备对应的 idle（法术 `MLh_Idle.hkx`、盾/左手武器 `1hm_idle.hkx`、火把 `TOR_Idle.hkx`、杖 `StaffLeft_Idle.hkx`）。
