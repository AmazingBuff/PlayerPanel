# v238 卸装查询、历史挂点与法杖配火把

**已上机（2026-12-19 12:42–12:53，日志 [CharacterPanel-v238-run-20261219-1253.log](CharacterPanel-v238-run-20261219-1253.log)，sha256 `904d993a…`，70030 行，请求 1–96，0 条 `[E]`，无崩溃）。** 通过项：IED 历史挂点 `available phase=data-loaded`（L40）；盾+剑卸装两轮完整（请求 3/5：`projected-drawn=true`、`IsUnequipping=1`、Smooth `1hm_unequip.hkx` 替换、`weaponSheathe`、`cleared=unequip-complete`、待机 `hand-override=false`）；剑/钉锤+火把仍为 `Tor_1HMPose`；弩卸装 `reversed=true` / `speed=-1`；待机 `IsUnequipping=0`。部分通过：7 条 `source=historical`（盾+剑 3/5/8、火把+剑/钉锤 46/50/53/57），配盾卸钉锤与配法术卸钉锤未测，中途换武器 `cleared=equipment-change` 仅弩 1 次；法杖+火把 `outcome=composed` 5 次（body=`staffright_idle.hkx`、arm=`tor_idle.hkx`），但 `transition=unequip form=staff` 为 0，卸杖未测；左手杖/双持/卷轴卸剑/普通弓未测；5 次配剑/钉锤卸盾落 `unequip-route-unavailable`。**实机发现**：右手法杖 + 左手法术/卷轴（请求 85–91）只播 `StaffRight_Idle`，缺世界侧的 `MLh_Idle` 左臂层 → [v239](../v239-left-spell-arm-layer/README.md)。

- 构建标识 `CharacterPanel-scenegraph-v238-unequip-staff-torch-6f2aa0eb1b+dirty-cl94faaed0c6-20261218T025718Z`
- DLL SHA-256 `F75B7918C6B88405A59F37163F415A5B6A14BD72F4B998C4D184EE32BA12D142`
- INI SHA-256 `B45B77EE22815767A87EE0529D58DCF60D8DADDE780C535A23593C60C21AA964`

## v237 的对照证据

| 现象 | 原始记录 | v238 调整 |
| --- | --- | --- |
| 盾剑卸装 | [请求 7](../v237-retained-left-unequip/CharacterPanel-v237-run-20261218-0015.log#L4428) 用旧双手和未持出状态查询。两个 Smooth 非战斗候选缺历史挂点，基础候选在 [IsWeaponDrawn](../v237-retained-left-unequip/CharacterPanel-v237-run-20261218-0015.log#L4444) 失败 | 卸下武器时提供持出和收鞘中状态。普通装备、仅卸配件、待机保持原逻辑。最终替换仍由 OAR 决定 |
| IED 历史挂点 | [启动记录](../v237-retained-left-unequip/CharacterPanel-v237-run-20261218-0015.log#L6) 为 unavailable。12 次卸装有 109 条候选拒绝记录，不含提案汇总。钉锤 6 次均用原版卸装 | [IED 在 PostPostLoad 发布接口](https://github.com/SlavicPotato/ied-dev/blob/master/ImmersiveEquipmentDisplays/IED/Main.cpp)，旧版同阶段查询可能过早。保留原有读取钩子，改在 DataLoaded 校验并安装，失败时保留拒绝策略和具体原因 |
| 法杖和火把 | [请求 29 世界快照](../v237-retained-left-unequip/CharacterPanel-v237-run-20261218-0015.log#L33434) 同时有 StaffRight_Idle 与 Tor_Idle，[面板](../v237-retained-left-unequip/CharacterPanel-v237-run-20261218-0015.log#L33633) 仅有 StaffRight_Idle | 右手杖配左手火把时，用 TOR_Idle 的左臂轨道覆盖身体片段的左臂。普通单手武器继续用 Tor_1HMPose。沿用现有左臂遮罩，未验证与原生混合权重等价 |
| 左手杖 | [原生图转储](../g5-transition-probe-v5-20261119/hkx/0_master_default_state_subtree.txt#L1151) 的左手切换分支引用 Staff_Idle。v237 未实测仅持左手杖 | 左手优先查询 Staff_Idle，再尝试 StaffLeft_Idle 和 StaffRight_Idle。右手首选不变 |

## 上机顺序

完全重启游戏，确认 `PanelClipProjection=true`、`DetailedAnimationTrace=true`、`IndependentGraph=off`。保持 `ClipActivateWatch`、`WorldEquipProbe`、`DisplayShadow` 关闭。与 v237 使用同一存档和加载顺序。每一步等到待机后再等 3 秒，记录请求号。

- [ ] **启动**　查找 `OAR IED historical placement available phase=data-loaded`。若 unavailable，保留完整的 `reason` 和错误码或提供方版本。其余场景可继续，历史挂点项记为未通过。`ShowIEDDisplays` 控制额外模型显示，不能代替此检查。
- [ ] **盾牌 + 剑**　保留盾牌，装备、卸下右手剑两轮。查看 `pending-action=unequip` 的 `projected-drawn=true`、`IsUnequipping=1` 和 `override-hands`。核对绑定路径、收剑方向、`weaponSheathe`、模型隐藏和盾牌待机。与世界侧同装备收鞘录像比较，分别记录 Smooth 与其他候选被拒的原因。
- [ ] **历史挂点**　分别配盾牌、火把和法术卸钉锤。查找 `OAR IED PLACEMENT ... source=historical`，核对武器 ID 和手位。完整播放后查 `cleared=unequip-complete`，再测中途换武器的 `cleared=equipment-change`。只看到 available 仍不足以确认条件实际使用了历史挂点。
- [ ] **法杖 + 火把**　先持火把，装备右手杖，等到待机，关包再开包，卸杖。观察左臂、手指、火把位置和右手动作。持杖时应见 `ANIMATION TORCH ... outcome=composed`，核对手臂片段来自 TOR_Idle 或其 OAR 替换。卸杖后火把独立待机，重装杖后单独卸火把应清除左臂层。
- [ ] **回归**　剑或钉锤配火把仍使用 Tor_1HMPose。补测左手杖、双持和卷轴保留时卸剑。对照普通弓和弩的卸装方向及注释。核对待机恢复 `hand-override=false` 和 `IsUnequipping=0`。

每次关包核对 DAC 恢复，观察至少 10 秒。保存实际 INI、完整日志、录像和异常时间。若崩溃，暂停该组并按[隔离条例](../world-staff-crossbow-20261213/README.md#probe-isolation)保留现场。本轮未改变原生查询路线或图的生命周期。
