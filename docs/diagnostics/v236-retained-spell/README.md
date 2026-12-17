# v236 上机复测 · 左手保留法术，右手卸下单手武器

**待上机。** 世界侧实机观察为右手收剑，接着进入左手法术待机。[v235 复核](../world-crossbow-v235-20261217/README.md#33-其它武器回归v236-复核更正)发现卸剑和卸斧时把原右手类型交给了 `WeapEquip`，因此重新拔出武器。v236 复用武器就绪预置和 `Unequip`，控制器仍按卸装后的双手选择待机。未改默认配置。

## 环境

Skyrim AE 1.6.1170，使用同一存档、骨骼和 OAR 动作包。测试包的 `SKSE/Plugins` 含 DLL 和 [02-panel 配置](../game-tests-20261214/profiles/02-panel.ini)，建议作为单独的临时模组加载。完全重启后核对日志的构建名含 `v236-retained-spell`，并确认 `PanelAnimationMode=equipment`、`PanelClipProjection=true`、`DetailedAnimationTrace=true`。保持 `DisplayShadow`、`ClipActivateWatch`、`WorldEquipProbe` 关闭。

## 操作

每步等到待机稳定。卸装时只点右手武器，记录收回动作、模型消失时机和最终左手姿势。

- [ ] 左手保留同一法术，右手装备单手剑再卸下，重复两轮。应先收剑，再直接进入左手法术待机。留意是否重播拔剑或跳过收剑。
- [ ] 保持同一法术，右手依次换成单手斧、匕首、钉锤，每件单独装备再卸下。分别对照世界侧表现。
- [ ] 左手清空后重复卸剑，再以左手法术、右手法杖复测。法杖仍应进入魔法卸装状态 13。
- [ ] 对照左手盾牌、火把、另一把武器和卷轴。核对卸右手时左手模型及动作与此前一致。

## 日志判据

1. 同一请求中允许 `phase=unequip-prime` 出现 `WeapEquip`，预置完成应有 `state=1 armed=false`。随后应见 `phase=dispatch event=Unequip`、`target-state=12`、`action=unequip`。
2. 查看 `phase=binding-comparison` 的原始片段与实际替换。剑应选到 `1HM_Unequip.hkx` 对应的卸装动作。记录 `ANIMATION HANDOFF` 与 `SCOPY WEAPON`。若缺少 `weaponSheathe` 而回退到 `duration-end`，单独标记并核对画面。卸装中再次出现拔武器动作或 `weaponDraw` 判失败。
3. 下一次待机查询应为 `target=magic`、`hand-override=false`，优先 `MLh_Idle.hkx`。仅回到待机、直接跳过过渡或只有零错误日志均不足以判通过。

重启前保留该进程的完整 `CharacterPanel.log`、实际使用的 INI 和各组目测结果。发生崩溃时保留崩溃日志，按[探针隔离条例](../world-staff-crossbow-20261213/README.md#probe-isolation)处理。
