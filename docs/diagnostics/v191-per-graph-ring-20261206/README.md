# v190 判读：世界侧确实播了 Mac_Equip，投影卡在 `currentDefaultState=0`（2026-12-06）

**你的判断成立：背包只把武器装上手（`drawn=false`），Equip 动作在世界侧拔刀时完成。这一轮第一次完整记录到它。**

## 一、世界侧完整时间线

日志 [CharacterPanel-v190-run.log](CharacterPanel-v190-run.log)（SHA-256 `e8c5ed5a…77e1d93`，136,693 B）。

```
22:09:17.130  Panel menu opening=true
22:09:17.136  status=panel-open pre-type=-1 pre-weapon=00000000
22:09:21.590  Panel menu opening=false
22:09:21.595  status=window-open trigger=panel-close outcome=verified-change
              pre-type=-1 → now-type=4 (mace)  weapon=000139b8
22:09:21.595  words t=0     iRightHandType=4       iRightHandEquipped=0
                            IsEquipping=0          currentDefaultState=0
22:09:21.596  draw  t=0     state=sheathed                              ← 关面板时仍未出鞘
22:09:22.193  words t=597   IsEquipping=1          currentDefaultState=10   ← 拔刀开始
22:09:22.672  VARIABLE WRITE iRightHandType=4 / iRightHandEquipped=4
22:09:22.674  words t=1078  iRightHandEquipped=4
22:09:22.802  settle t=1205 kind=mace-node name='Mac_Equip' index=0 clone-state=2
22:09:22.802  settle t=1205 kind=selector  name='MacEquipMSG' index=1
22:09:23.109  words t=1513  currentDefaultState=1                          ← 拔刀完成
22:09:23.337  words t=1741  IsEquipping=0
22:09:23.886  settle t=2205 status=done active=109 mace-nodes=0             ← 已进 idle
```

**世界图 `currentDefaultState` 走了完整的 `0 → 10 → 1`，`IsEquipping` `1 → 0`，`Mac_Equip` 在拔刀期间是活跃集第 0 项。** 你在游戏里看到的动作是真的。

## 二、投影为什么失败（新证据）

```
22:09:18.503  phase=setup-ready  right-type=4  right-equipped=0
22:09:18.503  phase=dispatch event=WeapEquip  right-equipped=4  in-mt=0
22:09:18.503  step=0  active=111    ← 派发瞬间确实激活到 111
22:09:18.503  CONTEXT TABLE char-graph=0x26df301f2c0 is-private=1 graph-words=0x26df2fcd000 right-type=4
22:09:18.503  INPUT TABLE iRightHandType private-value=4 source-value=4
              INPUT TABLE iRightHandEquipped private-value=4 source-value=0
              INPUT TABLE IsEquipping private-value=0 source-value=0
              INPUT TABLE currentDefaultState private-value=0 source-value=0
22:09:18.504  step=1  active=97     ← 下一帧就塌回去
22:09:18.504  step=2  active=97
22:09:18.504  step=3  active=97  captured=0
22:09:18.504  domain drive-done values='currentDefaultState=0 ... iRightHandEquipped=4'
22:09:18.504  phase=equip outcome=fallback reason=no-standing-equip-activation
```

**投影的 `currentDefaultState` 全程是 0，`IsEquipping` 全程是 0。**

世界侧要靠 `currentDefaultState` `0→10→1` 才能留住 `Weap_Equip_State`；投影写入了 `iRightHandType=4` / `iRightHandEquipped=4`，但**这两个变量不足以让状态机转段**。`step 0` 短暂到 111 说明链曾被激活，但 `IsEquipping=0` 让调制器门没开，下一帧就散了。

这是 **v176 静态结论的运行期证明**：`currentDefaultState` 是图内输出（状态机自己写的），外部写不进去。v154–v175 的「真实装备流程不经 58377 事件驱动」由此得到独立确认。

## 三、v190 探针的三个缺陷（本轮已修）

| # | 症状 | 根因 | 修法 |
| --- | --- | --- | --- |
| 1 | `channel=clips` 只 1 行，`foreign-activations=1589` | 环是**进程级**共享，容量 256，6 秒内被其它图挤爆；`pre-window-ring=1546` 说明开窗时环已远超容量 | v191：新增 `watch_graph()` 按图过滤的独立环（容量 512），dedicated 拷贝，无人争用 |
| 2 | `channel=draw` 只有 t=0 一行 | `IsWeaponDrawn()` 把 `kWantToDraw`/`kDrawing` 也算 false | v191：改读 `ActorState::GetWeaponState()` 原始枚举，每次状态变化都打行 |
| 3 | `selected=-210763776` / `1028` 是垃圾 | binding 的 `member-offset=0x59` 说明它按**字节**写，我按 int32 读 `+0x58` | v191：改读 `+0x59` 单字节，同时保留 `selected-word` 原始值以便对照 |

第 3 条的修正意义在于：`-210763776 = 0xF3700000`，低两字节是 `0x00 0x00` → 字节读出来是 **0**，即 `generators[0]`。也就是说 `MacEquipMSG` 的 `selected` 一直是 0，而 `Mac_Equip` 正好是第 0 个子节点——**它并没有在选择，而是固定指向第一个**。这与 v184「`MacEquipMSG` 由 `iLeftHandType` 驱动、不是 mace 选择器」一致，但更精确。

## 四、当前事实集

1. 世界侧拔刀时 `Mac_Equip` 正常播放，`currentDefaultState` 走 `0→10→1`（v190 首次完整记录）。
2. 投影能写入 `iRightHandType=4` / `iRightHandEquipped=4`，但不能写 `currentDefaultState` / `IsEquipping`。
3. 缺这两个状态词，`Weap_Equip_State` 留不住，3 步驱动后 `active` 从 111 塌回 97，`captured=0`。
4. `MacEquipMSG` 的 `selected` 恒为 0（`Mac_Equip` 是第 0 个子节点），它不做选择。

## 五、v191 已部署

- DLL `e0febf16…c66d13`。
- 回退：`dist/v191-per-graph-ring-20261206/CharacterPanel-pre-v190.dll`（v190，`55255361…e9487eb`）。
- 离线测试 **14 + 24 + 8 + 10 + 2 + 7** 全过。
- 开关不变：`WorldEquipProbe=true`。

## 六、下一步

本轮的核心结论已经把方向从"投影选不到 clip"改成 **"投影无法进入 `Weap_Equip_State`"**。判据是 `currentDefaultState`。

v191 的 per-graph 环是为了确认**世界侧 `Mac_Equip` 的激活次序**（哪个 clip 先、哪个后、`currentDefaultState` 变化相对激活的时刻）。跑一次即可收口这条通道。

之后真正要解决的是：投影要不要伪造 `currentDefaultState` 的转段，还是换一条不依赖状态机的驱动方式。这需要先看 v191 的 clip 次序数据。
