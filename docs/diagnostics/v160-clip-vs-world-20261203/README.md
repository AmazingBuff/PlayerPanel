# v160 站立装备投影：投影链路完全打通，但与世界选了不同的 clip（2026-12-03）

**结论：投影第一次走到 `outcome=preferred-base`，判定链全绿（`captured=1`、`single-play=1`、`source-control stable`、`1HM_Equip.hkx` 带完整作者节点证据）。但实机观感与日志都表明它选错了动作：世界装备钉锤时播的是 `Mac_Equip.hkx`，投影选的是 `1HM_Equip.hkx`。根因是 v159 把 `iRightHandType` 硬写成 1，而源图在该装备状态下本来就是 4（钉锤的 WEAPON_TYPE）。Unequip 则是另一回事——投影从未参与，一直走旧的策略表。**

## 现场

- 身份 `CharacterPanel-scenegraph-panel-clip-projection-v160-no-confirm-20261203-ab72124070-cl94faaed0c6-20261202T160742Z`。
- 进程 32152 启动、22872 跑多轮装备/卸下。
- 产物：`CharacterPanel-v160-session.log`（完整原始文件未随仓库归档）（SHA-256 `0f9660be…62157e2a`）。

## 投影链路已全部打通

```
phase=dispatch event=WeapEquip id=2 right-type=1 right-equipped=1
phase=dispatch step=0 base='Animations\1HM_Equip.hkx' node='DG_1hmEquip' node-id=31506
  owner='WeapEquip.hkb' posture-node='Weap_EquipBehavior' standing-state=0 new-active=true
phase=drive-done steps=3 captured=1 armed=true capture-calls=1 single-play=1 active=97
phase=equip outcome=preferred-base reason=original-project base='Animations\1HM_Equip.hkx'
phase=source-control when=after-cleanup outcome=stable
```

v160 移除 drive 后 confirm 复查的修正生效，`preferred-base` 第一次出现。这是从 v151 起追了十几轮的目标。

## 但它选的 clip 与世界不同

同一日志里，世界侧（`ANIMATION WORLD`，request 13/14，`hands=(000139b8,00000000)`）：

```
original='Animations\Mac_Equip.hkx' index=11116
  bound='...Smooth Moveset - Mace\Mace Equip Base\mac_equip.hkx'
  oar-result=replacement  oar-mod='Smooth Moveset - Mace'
```

**世界装备同一把钉锤，选中并播放的是 `Mac_Equip.hkx`。** 投影给的是 `1HM_Equip.hkx`。用户观感"Equip 使用了其他的动作"与此完全一致：`1HM_Equip.hkx` 这个泛用名被 `Gunslicer Animations OAR\Sword\1hm_equip.hkx` 命中，播出了**剑**的替换。

`canonical_animation_path` 会把路径全部转小写，所以 `1HM_Equip.hkx` 与 `1hm_equip.hkx` 在 OAR 查找中是同一个 key —— 投影给的名字大小写再准，也无法避开剑 mod 对这个泛用名的抢占。

## 根因：`iRightHandType` 被硬写成 1

v160 日志的两行直接给出答案：

```
phase=setup-ready active=97 sneak=0 locomotion=0 right-type=4 right-equipped=0
phase=dispatch event=WeapEquip id=2 right-type=1 right-equipped=1
```

`setup-ready` 读的是**源图当前值**：`right-type=4`。这是引擎为已装备钉锤写入的真实 `iRightHandType`。v159 的实现把它覆盖成 1，于是隔离图走了一单手剑分支，选出 `1HM_Equip.hkx`。

`iRightHandType` 的值域与 `TESObjectWEAP::WEAPON_TYPE` 对齐（1 剑 / 2 匕首 / 3 战斧 / 4 钉锤），可由 `one_handed_typed_base` 的既有 case 2/3/4 与 `setup-ready` 读数共同印证。

K2/D3 记录的 `iRightHandType=1` 是**单手剑**的观测，同一文档写明"不得把 1/9 硬编码成通用默认"。v159 正是违反了这条。

`iRightHandEquipped` 不同：它是装备标志，值 1；v158 曾把它写成 weapon_type，也是错的。

## 修复（v161）

- `iRightHandType = weapon_type`（恢复按武器类型写入，与源图一致）。
- `iRightHandEquipped = 1`（装备标志）。
- 其余槽保持源图观察值。

## Unequip 是另一个独立问题

投影的入口条件含 `!unequip`，卸下请求从不进入隔离图，一直走旧的 `panel_transition_bases` 策略表。日志：

```
pending-action=unequip target=none source-hands=(00000000,00000000)
  bases='Animations\Mac_Unequip.hkx|Animations\1HM_UnequipMace.hkx|Animations\1HM_Unequip.hkx|Animations\1hm_unequip.hkx'
ANIMATION proposal base='Animations\mac_unequip.hkx' index=850
  first-query-rejection=IED_GearNodeEquippedPlacementHint ... has no snapshot for a changed historical hand
ANIMATION PANEL accepted action=3 original='Animations\mac_unequip.hkx' status=base
```

`Mac_Unequip` 排在首位且被 OAR 当作 base 接受（`status=base`，不是 replacement），IED 条件因"changed historical hand 没有快照"而拒绝。世界侧同一请求实际激活的是：

```
CLIP ACTIVATE phase=unequip predicted='Animations\Mac_Unequip.hkx'
  activated='Animations\H2H_Unequip.hkx' match=mismatch adopt=true
```

即世界播的是 **`H2H_Unequip.hkx`**（徒手卸下）。这本身就值得单独查：装备钉锤卸下时世界为何用 H2H 的卸下动画。

**v161 不改 Unequip。** 原因：它的根因（`!unequip` 门禁 + IED 历史手快照缺失 + 世界自身选 H2H）与 Equip 不是同一问题，混在一起改会让下一轮读数无法归因。

## 本轮边界

- 未验证 `weapon_type` 在剑/战斧上的表现；v160 只测了钉锤（`000139b8`）。
- 未验证改用 weapon_type 后投影是否与世界的 `Mac_Equip.hkx` 一致；这要等 v161 上机。
- 未解释世界装备钉锤时 `iRightHandType=4` 但选中 `Mac_Equip` 而非 `1HM_EquipMace` 的完整机制；本轮只确认了同值域映射能够对齐，具体分支选择仍由图决定。
