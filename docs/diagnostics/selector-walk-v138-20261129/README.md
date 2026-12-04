# v138 第一步：图数据走读离线验证（2026-11-29）

**目的**。不用第二图、不用运行拦截，把行为图自己的按类型选名逻辑"拎出来"：验证选择器结构、变量绑定与候选名能否从 dump 数据完整复原，并与 F7 地面真值对齐。原型 [tools/selector_walk_probe.py](../../../tools/selector_walk_probe.py)（解析 dump 文本流，SM/MSG 两类选择器 + BIND 绑定 + 候选 clip 名），对 `build/hkx-audit/0_master_v3.txt`（补丁后 0_master）运行。

## 结论：全部成立

**equip 侧（右手）**——`WeapRightReplaceDefault_ForceEquipState`（MSG，n=13）：

```
BIND gen[...] member=selectedGeneratorIndex var[12]=iRightHandType
生成器顺序 = type code：0=H2H_Equip, 1=Staff_Idle, 2=Dag_Equip, 3=Axe_Equip,
4=Mac_Equip, 5/6=2HC_Equip, 7/8=2HW_Equip, 9=CrossBow_Equip
```

locomotion 变体 `WeapForceEquip_Locomotion3rdP`（同样 var[12]，idx=3=Axe_Equip）。

**unequip 侧**——父选择器 `WeapDefault_Unequip`（SM，states=11）：

```
BIND sm[...] member=startStateId var[35]=iRightHandType
state id 3 = Axe_UnequipState → 内层 MSG（var[60]=iLeftHandType，n=12 变体选择）→ Axe_Unequip.hkx
```

**地面真值 4/4 PASS**（probe 输出）：F7 equip=`Axe_Equip.hkx`（iRightHandType=3 → idx 3 ✓）、F7 unequip=`Axe_Unequip.hkx` ✓、钉锤名=`Mac_Equip` ✓、映射一致性 ✓。

## 直接收益：纠正一个策略错误

补丁图的钉锤 equip 名是 **`Mac_Equip.hkx`**——v136/v137 策略表写的原版 `1HM_EquipMace.hkx` 对本装载**是错的**（走读自动发现，无需上机）。v138 的走读实现将以此为准；策略表只作兜底。

## v138 第二步的运行时配方（由本验证落定）

1. 读 `hkbBehaviorGraphData` 的变量绑定集：`member=startStateId`（SM）与 `member=selectedGeneratorIndex`（MSG/ManualSelectorGenerator），得到"变量 → 节点"绑定；
2. 对绑定节点收集候选：SM 的各状态生成器、MSG 的生成器数组的 clip 名（数组顺序 = 变量值语义）;
3. 面板预览时按当前变量值解析出"当前应选名"排最前，**全部候选名随后**组成 superset 查询列表（防 weaponDraw 事件处理置位变量的时序差）；
4. 现策略表降级为兜底：图里没有这些绑定/节点结构时行为与 v137 完全一致；
5. 遗留：`Bow_Unequip` 在本 dump 的 MSG 候选中未附着（弓卸装子树在 dump 里的表示待查）——运行时走读做全图扫描，不依赖单份 dump 的完整性；`iLeftHandEquipped_DG`(var[17]) 等 DG 后缀变量的置位时机在第二步上机时核对。
