# 世界侧装备行为（2026-12-06 定稿）

> 本文是 v188–v197 十轮实测的结果汇总。全部结论都有日志与版本号可查，不是推断。
> 起点是一条纠正：**背包里只是把武器装上手，Equip 动作在世界侧拔刀时才播。**

## 一、一句话结论

**世界侧装备是一个由状态机驱动的三阶段过程，`Mac_Equip` 的激活与状态转段同帧发生，不依赖 `iRightHandEquipped`。** 面板投影把 `currentDefaultState` 写成了 10，却没有让状态机真的停在 `Weap_Equip_State`，所以下一次 `Update` 就回滚——这是投影线当前唯一待解的问题。

## 二、完整时间线

实测窗口：面板关闭后 6000 ms，`status=panel-close outcome=verified-change`，`seen=39 recorded=39 recorded-dropped=0`。日志 [CharacterPanel-v196-run.log](diagnostics/v197-world-timeline-20261206/CharacterPanel-v196-run.log)（`452d9a18…0c6d4cca`）。

| 时刻 | 变量 / 状态 | clip 激活 |
| --- | --- | --- |
| t=0 | `iRightHandType=4` `iRightHandEquipped=0` `IsEquipping=0` `currentDefaultState=0`；`weapon-state=sheathed` | — |
| t=223–641 | — | `MT_TurnLeft60` / `MT_TurnLeft360` / `MT_WalkForward*`（移动残留） |
| **t=714** | `IsEquipping=1` **`currentDefaultState=10`** `weapon-state=drawing` | **`Mac_Equip` ×2**（`graph=0x22535002070`、`0x2253594B470`）+ `MT_Idle` |
| t=1221 | **`iRightHandEquipped=4`** `weapon-state=drawn` | — |
| t=1619 | **`currentDefaultState=1`** | `1HM_Idle` / `SCAR_1hmReadyDummy` |
| t=1835 | `IsEquipping=0` | — |
| t=5628 | `currentDefaultState=12` `weapon-state=sheathing` | `Mac_Unequip` ×2 |

`currentDefaultState` 的完整轨迹：**0 → 10 → 1 → 12**（收起 → 拔刀中 → 已拔出 → 收刀中）。

## 三、四条硬结论

### 1. `Mac_Equip` 与状态转段同帧

`currentDefaultState` 从 0 变 10、`weapon-state` 从 sheathed 变 drawing、`Mac_Equip` 激活，三件事**全部在 t=714 ms 同一帧**。

### 2. `iRightHandEquipped` 不是激活条件

它在 t=1221 ms 才变成 4，**比 `Mac_Equip` 激活晚 507 ms**。

所以顺序不是「变量全部就位 → selector 选 clip」，而是「状态机转段 → 激活该状态的 generator」。`iRightHandEquipped` 是转段过程的结果，不是前提。

### 3. `iRightHandType` 比转段早 714 ms

t=0 时就已是 4。它是转段的**输入条件**之一（决定进哪个状态），但光有它不会触发转段——否则 t=0 就该播了。

### 4. 同一个 clip 会以多个图身份激活

```
Mac_Equip   graph=0x22535002070   ← WeapEquip.hkb 子图
Mac_Equip   graph=0x2253594B470   ← 另一条引用链
Mac_Unequip graph=0x2253739AFA40 / 0x225373472500
```

哪个身份出现取决于当时的活跃集组合。**这解释了为什么按图身份过滤的方案（v191/v193/v194）永远抓不到它。**

## 四、selector 链（世界侧实际路径）

```
Weap_Equip_MSG   count=13  selected-byte=4  →  picked='MacEquipMSG'
MacEquipMSG      count=12  selected-byte=0  →  picked='Mac_Equip'
```

**`selected` 必须按字节读。** binding 的 `member-offset=0x59` 说明引擎写的是 `+0x58` 这个 int 的**第二个字节**；按 int32 读 `+0x58` 得到的是两个相邻字节的拼接（`1028 = 0x0404`、`-210763776 = 0xF3700000`），看不出真实值。

这条链推翻了此前「真正的 mace 选择器是 `WeapRightReplace_ForceEquipMSG`、但它不在活跃集」的判断——`Weap_Equip_MSG` 就是，且一直在活跃集里。

## 五、字段身份（消除一个常见误判）

`hkbNodeInfo::behavior`（`+0x60`）与 `hkbContext::behavior`（`+0x08`）**是同一个地址**：

```
node-behavior tag=settle index=0 name='Mac_Equip'  nodeInfo.behavior=000001E8B5682070
clip-miss      index=0  graph=0x1e8b5682070  name='Animations\Mac_Equip.hkx'
```

所以活跃集记录的归属图是对的。抓不到不是因为字段异源，而是因为**激活先于任何能发现它的采样帧**。

## 六、探针（`world_equip_probe`）的最终形态

| 项 | 值 |
| --- | --- |
| 开关 | `[Experiment] WorldEquipProbe`（默认 off） |
| 挂载点 | `renderer.cpp` 的 post-UI 帧钩子，面板开关都跑 |
| 触发 | 面板关闭时比较开面板快照与关面板时的右手 `(WEAPON_TYPE, FormID)` |
| 窗口 | 6000 ms，行预算 2400 |
| 通道 | `channel=words`（选择器/状态词逐次变化）、`channel=draw`（`WEAPON_STATE` 原始枚举）、`channel=clips`（该窗口内全部 `Activate`，带 `graph=`）、`channel=settle`（两次快照，MSM 的 `var`/`selected-byte`/`picked`）、`channel=node-behavior`（活跃集条目的 `behavior` 字段） |

### clip 通道的关键教训

**不要按图身份过滤。** 窗口内 `Activate` 总量只有 26–39 次，环容量 512 绰绰有余；四个版本的过滤（v190 共享环、v191 单图、v193 活跃集集合、v194 增量集合）全部失败，因为它们都在解决一个不存在的问题——`foreign-activations=1589` 是每帧重数同一环的假象。

v196 起改为 `arm_recording()` / `disarm_recording()` 两个布尔开关：武装时全收，读的人按 clip 名挑。

## 七、待解（属投影线，不在本文范围）

> **2026-12-09 已解决，见 [站立装备投影排查总结](diagnostics/panel-equip-ab-20261208/projection-line-summary.md)。** 下面保留当时的待解描述，不改写。

v191 的投影数据：`after-dispatch currentDefaultState=10 active=111` → `step=1 active=97` → `drive-done currentDefaultState=0`。

**投影写对了变量，但状态机没有真的停在 `Weap_Equip_State`。** 验证方法：在投影的 `drive-done` 时刻读 `hkbStateMachine` 的 `currentStateID`（`+0x80`）与内部索引（`+0x102`），与世界侧同一时刻对照。

按此验法实测后确认是两个独立缺陷：`63602` 的调用形态把尾段作用到了真实图（v202/v203），以及采集门只收 `kModeSinglePlay` 而资产本来就是 `MODE_LOOPING`（v204）。

## 八、证据索引

| 版本 | 诊断目录 | 结论 |
| --- | --- | --- |
| v188 | [v188-world-equip-probe](../diagnostics/v188-world-equip-probe-20261206/README.md) | 首跑未采到（触发条件错） |
| v189 | [v189-panel-close-trigger](../diagnostics/v189-panel-close-trigger-20261206/README.md) | 触发改为面板关闭；settle 太早 |
| v190 | [v190-draw-window](../diagnostics/v190-draw-window-20261206/README.md) | 窗口拉长到 6000 ms；首次看到世界侧 `Mac_Equip` |
| v191 | [v191-per-graph-ring](../diagnostics/v191-per-graph-ring-20261206/README.md) | selector 链 `Weap_Equip_MSG[4]→MacEquipMSG[0]→Mac_Equip`；`selected` 按字节读 |
| v192 | [v192-clip-attribution](../diagnostics/v192-clip-attribution-20261206/README.md) | `Mac_Equip` 激活两次，归属 BFR 子图 |
| v193 | [v193-graph-set](../diagnostics/v193-graph-set-20261206/README.md) | 集合匹配生效但集合太小 |
| v194 | [v194-live-watch-set](../diagnostics/v194-live-watch-set-20261206/README.md) | 每帧增量扩集合；`Mac_Equip` 仍追不上 |
| v195 | [v195-node-behavior-field](../diagnostics/v195-node-behavior-field-20261206/README.md) | `nodeInfo.behavior` = `context.behavior`；`seen=26` 揭示过滤无必要 |
| v196 | [v196-no-filter](../diagnostics/v196-no-filter-20261206/README.md) | 弃用过滤，39/39 全收 |
| v197 | [v197-world-timeline](../diagnostics/v197-world-timeline-20261206/README.md) | 时间线定稿：`Mac_Equip` 与转段同帧 |
