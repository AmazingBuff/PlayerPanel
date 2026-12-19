# v239 左手法术左臂层

**已上机（2026-12-19 15:03–15:13，日志 [CharacterPanel-v239-run-20261219.log](CharacterPanel-v239-run-20261219.log)，sha256 `1542c285…`，8502 行，构建身份 `…v239-left-spell-arm-layer-20261219-13f5832b3b+dirty…`）。** 用户反馈：仍存在多处问题（含右手法杖 + 左手其他装备的 idle 与世界侧不一致），暂缓处理，日志保留备查。Release 构建通过，受影响离线测试全部通过（animation_controller 13/13、animation_repair 4、panel_clip_projection 10/10、ab_policy 36/36、torch_shield 9/9、ied 3/3、transition_probe）。

## 问题（v238 实机）

v238 运行（[日志](../v238-unequip-staff-torch/CharacterPanel-v238-run-20261219-1253.log)）中，右手法杖 + 左手法术/卷轴时面板只播 `StaffRight_Idle.hkx` 单个全身片段，没有查询或合成 `MLh_Idle`；世界侧同时 active `StaffRight_Idle` + `MLh_Idle`（`MagicReady_Standing` 的 `DualMagicReady_BoneSwitchGen`，OAR 下由 DAR `16031907/16031899` 替换）。右手单手武器 + 左手法术同样缺少 `MLh_Idle`（请求 38）。

根因：左臂层合成只在 `observed.left_torch` 时触发，`SourceObservation` 没有左手法术字段，`panel_torch_arm_bases` 只按 `WeaponForm` 返回火把臂基。

## 改动

- `src/animation/controller.h`：`SourceObservation` 新增 `left_spell`。
- `src/character/scene_graph.cpp`：`observe_source` 填充 `left_spell`（Spell 或 Scroll）。
- `src/animation/action.h`：新增 `panel_left_arm_bases(form, left_torch, left_spell)`；左手火把保持原火把臂基（kOneHanded→`Tor_1HMPose.hkx`、kStaff→`TOR_Idle.hkx`），左手法术/卷轴对 kOneHanded / kStaff / kMagic 返回 `MLh_Idle.hkx`。`panel_torch_arm_bases` 保留为 `panel_left_arm_bases(form, true, false)`。
- `src/animation/controller.cpp`：左臂层查询条件从 `observed.left_torch` 改为 `panel_left_arm_bases(action.form, observed.left_torch, idle_action && observed.left_spell && !observed.left_primary)`；法术层只用于待机动作（过渡片段自带双臂），火把层行为不变。
- 测试：`animation_repair_test.cpp`、`animation_controller_test.cpp` 增加左手法术臂基与 form 组合断言。

## 复测

同一存档与加载顺序，`PanelClipProjection=true`、`DetailedAnimationTrace=true`、`IndependentGraph=off`，其余探针关闭。

- [ ] **右手杖 + 左手法术**　装备右手杖、左手法术，等待机后查 `ANIMATION TORCH ... outcome=composed body='Animations\staffright_idle.hkx' arm='Animations\mlh_idle.hkx' mask=left-arm`（或 OAR 替换后的路径）。对照世界侧 `StaffRight_Idle` + `MLh_Idle` 的左手/左臂姿态与手指。
- [ ] **右手单手武器 + 左手法术**　右手剑或钉锤 + 左手法术，确认同样出现 `MLh_Idle` 左臂层（v238 请求 38 无此层）。
- [ ] **右手杖 + 左手火把回归**　仍为 `arm='Animations\tor_idle.hkx' index=1598`（或 OAR 替换）。
- [ ] **右手单手武器 + 左手火把回归**　仍为 `Tor_1HMPose.hkx`。
- [ ] **右手杖 + 左手盾**　不应出现 `ANIMATION TORCH composed`（世界侧无盾左臂层）。
- [ ] **右手法术 + 左手法术**　`MRh_Idle` 身体 + `MLh_Idle` 左臂层，对照世界。
- [ ] 补测 v238 未覆盖项：卸杖（`transition=unequip form=staff`）、左手杖、双持、卷轴保留时卸剑、普通弓卸装方向。

## 构建与部署

- 构建身份 `CharacterPanel-scenegraph-v239-left-spell-arm-layer-20261219-13f5832b3b+dirty-cl94faaed0c6-20261219T064408Z`（改动未提交）
- DLL SHA-256 `12bd27be584ffe817a421ca4ada161d3d9c3160ced4082de66a5bfc442338859`（2,405,888 B）
- PDB SHA-256 `7c206e5898e7178d13ea8d50908a640b29ba021eae268bef4388570fb40f8df3`
- INI 保持 02-panel（`B45B77EE22815767A87EE0529D58DCF60D8DADDE780C535A23593C60C21AA964`）
- 产物存档 `dist/v239-left-spell-arm-layer-20261219/`；v238 安装备份 `dist/deploy-backup-20261219-v238-v239pre/`；已部署到 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\`。
