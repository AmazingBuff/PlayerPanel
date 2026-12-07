# v196 判读：世界侧装备时间线完整，`Mac_Equip` 与状态转段同帧（2026-12-06）

**探针的观测目标全部达成。世界侧的装备流程现在是一条完整、带时刻的时间线。**

## 一、完整时间线

日志 [CharacterPanel-v196-run.log](CharacterPanel-v196-run.log)（SHA-256 `452d9a18…0c6d4cca`，184,220 B）。窗口参数：`seen=39 recorded=39 recorded-dropped=0`。

```
t=0 ms     iRightHandType=4   iRightHandEquipped=0   IsEquipping=0   currentDefaultState=0
           weapon-state=0 (sheathed)
t=223-641  clips: MT_TurnLeft60 / MT_TurnLeft360 / MT_WalkForward*      ← 常规移动残留
t=714 ms   IsEquipping=1      currentDefaultState=10    weapon-state=2 (drawing)
t=714 ms   ★ clips: Mac_Equip  graph=0x22535002070
t=714 ms   ★ clips: Mac_Equip  graph=0x2253594B470
t=714 ms   ★ clips: MT_Idle    graph=0x22534FBAD60
t=892 ms   clips: MT_WalkForward*
t=1221 ms  iRightHandEquipped=4                          weapon-state=3 (drawn)
t=1396 ms  clips: MT_WalkForwardLeft*
t=1619 ms  currentDefaultState=1
t=1619 ms  clips: 1HM_Idle / SCAR_1hmReadyDummy  graph=0x2253503B6C0
t=1835 ms  IsEquipping=0
t=4476 ms  clips: Shd_BlockIdle
t=5628 ms  currentDefaultState=12                        weapon-state=5 (sheathing)
t=5628 ms  clips: Mac_Unequip  graph=0x2253739AFA40 / 0x225373472500
```

## 二、核心发现：`Mac_Equip` 与状态转段同帧

```
t=714 ms  currentDefaultState  0 → 10          （状态机进入 Weap_Equip_State）
t=714 ms  Mac_Equip 激活                         （同一帧，两次，两个不同图）
t=714 ms  weapon-state  0 → 2 (drawing)
t=1221 ms iRightHandEquipped  0 → 4              （晚 507 ms）
```

**这三件事同时在 t=714 ms 发生，而 `iRightHandEquipped` 到 t=1221 ms 才变成 4。**

这推翻了一个一直隐含的假设——**不是「变量全部就位，selector 再去选」，而是「状态机转段的同时激活 clip」**：

- `Mac_Equip` 的激活不依赖 `iRightHandEquipped=4`（那时它还是 0）
- 它只依赖 `currentDefaultState` 进入 10（= `Weap_Equip_State`）
- `iRightHandType=4` 在窗口开始（t=0）就已经是 4，比转段早 714 ms

## 三、对投影的直接含义

v191 的投影数据：

```
after-dispatch   currentDefaultState=10  IsEquipping=1  active=111   ← 状态写对了
step=1           active=97                                          ← 一帧后掉出
drive-done       currentDefaultState=0                              ← 状态被回滚
```

**投影把 `currentDefaultState` 写成了 10，但没能让状态机「真的处在 `Weap_Equip_State`」。**

世界侧的证据说明这两件事必须同时成立：
1. 状态机内**真实的当前状态 ID** 指向 `Weap_Equip_State`；
2. 该状态下的 generator 被激活（`Mac_Equip`）。

投影的 dispatch 只触发了（2）的表象——它让活跃集短暂变成 111，但没有（1）。所以下一次 `Update` 时状态机按自己的当前状态重新求值，把 111 换回 97，并把 `currentDefaultState` 回写成 0。

## 四、clips 通道的最终形态

`seen=39`、`recorded=39`、`recorded-dropped=0`——**39 条激活全部录进 512 容量的环，零丢弃。** v190 那个 `foreign-activations=1589` 确认是每帧重数同一环造成的假象，不是真实事件量。

`channel=clips` 现在每条都带 `graph=`，能直接看出同一 clip 在不同图下的多次激活：

```
Mac_Equip  graph=0x22535002070   ← WeapEquip.hkb 子图
Mac_Equip  graph=0x2253594B470   ← 另一个引用链
Mac_Unequip graph=0x2253739AFA40 / 0x225373472500
```

这也解释了 v192/v193/v194 为什么用一个身份过滤器永远抓不到：**同一个 clip 会以多个图身份激活**，而哪个身份出现取决于当时的活跃集组合，无法预判。

## 五、已收口的事实集

| 事实 | 版本 | 状态 |
| --- | --- | --- |
| 世界侧播 `Mac_Equip`，两次，t=714 ms | v196 | 完整 |
| `Mac_Equip` 激活与 `currentDefaultState` 0→10 同帧 | v196 | 新 |
| `iRightHandEquipped` 晚 507 ms，不是激活条件 | v196 | 新 |
| selector 链 `Weap_Equip_MSG[4] → MacEquipMSG[0] → Mac_Equip` | v191 | 已定 |
| `selected` 按字节读（`member-offset=0x59`） | v191 | 已定 |
| `nodeInfo.behavior` = `context.behavior` | v195 | 已定 |
| 窗口内 Activate 总量 ~26–39，无需过滤 | v196 | 已定 |
| 投影能写 `currentDefaultState=10` 但一帧后回滚 | v191 | 待解 |

## 六、下一步

**世界侧的观测这条线到此收口。** 剩下的问题完全在投影侧：

> 投影通过 dispatch 把 `currentDefaultState` 写成 10，但状态机内部的当前状态 ID 没有真的指向 `Weap_Equip_State`，所以下一次 `Update` 就把它回滚。

要验证这一点，需要在投影的 `drive-done` 时刻读 `hkbStateMachine` 的 `currentStateID`（`+0x80`）和内部索引（`+0x102`），确认它到底停在哪个状态。世界侧在同一时刻应该停在 `Weap_Equip_State`。

这是下一个探针该做的事，但它属于投影线，与 v188–v196 这条世界侧观测线是两件不同的工作。
