# v190：把观测点对齐到「世界侧出鞘」（2026-12-06）

**用户纠正：背包里只是把武器装上手（`equipped=true`、`drawn=false`），真正的 Equip 动作是关背包后在世界侧拔刀那一刻才播的。**

## 一、日志印证了这个纠正

```
21:16:14.924  CharacterManager equipment revision=1 equipped=true
21:16:14.952  ANIMATION WORLD ... hands=(000139b8,00000000) drawn=false      ← 只是装上手，未出鞘
21:16:17.888  Panel menu opening=false                                        ← 关背包
21:16:19.344  VARIABLE WRITE iRightHandType=4 / iRightHandEquipped=4          ← +1.46s，世界侧拔刀
21:16:24.777  VARIABLE WRITE iRightHandEquipped=0                             ← 收刀
```

`drawn=false` 出现在装备后的世界快照里，直接证实了「背包内不出鞘」。`iRightHandType=4` 的写入在关背包后 **1.46 s**，不是关背包那一帧。

## 二、v188/v189 错在哪

| 版本 | 触发 | 错处 |
| --- | --- | --- |
| v188 | 右手 `(type, FormID)` 逐帧变化 | 装备发生在面板内，按设计静默 → **零窗口** |
| v189 | 面板关闭事件 | 触发点对了，但 **`settle=600 ms` 采样太早**：真正的 equip 写入在 +1.46 s，600 ms 时世界侧还没开始拔刀 |

v189 的触发逻辑（面板关闭开窗）是正确的一半；缺的是**窗口必须覆盖世界侧拔刀那一段**。

## 三、v190 的改动

### 1. 窗口拉长

| 常量 | v189 | v190 | 依据 |
| --- | --- | --- | --- |
| `World_Equip_Window_Ms` | 2500 | **6000** | 关闭后 1.46 s 才开始拔刀，拔刀 clip 约 1.2 s，加上 idle 交接 |
| `World_Equip_Settle_Ms` | 600 | **1200** | 拔刀已开始，selector 应已提交 |
| 新增 `World_Equip_Settle_Repeat_Ms` | — | **2200** | clip 已进入，交接未完成 |
| `World_Equip_Line_Budget` | 1200 | **2400** | 两次 settle 行数翻倍 |

### 2. 新增 `channel=draw` 通道

不再靠变量写入时间反推。直接每帧读 `Actor::IsWeaponDrawn()`：

```
channel=draw t=0 ms state=sheathed at-window-open=1
channel=draw t=1466 ms state=drawn transition=sheathed-to-drawn (this is the instant the Equip action belongs to)
channel=draw t=5746 ms state=sheathed transition=drawn-to-sheathed
```

`world_equip_draw_started()` 只认 `false -> true`。**收刀不会被误记为拔刀**（离线测试钉住）。

### 3. 两次 settle 快照

第一次在 1200 ms（selector 应已提交），第二次在 2200 ms（clip 已进入）。v188 用 600 ms 是一次错误的时机假设；现在把两个时刻都打出来，让读的人自己判断哪一次显示了真实的提交状态。

### 4. `window-close` 增加时间轴

```
draw-started-at=<ms>ms draw-settled-at=<ms>ms
```

## 四、判读（v190 跑完后）

关键看 **`channel=draw` 的 `state=drawn` 那一行的时间戳**，把它当作时间零点 T：

| 相对 T 的观测 | 结论 |
| --- | --- |
| `channel=words iRightHandType` = 4 出现在 T 之前 | 变量在拔刀前就已就位 → selector 在拔刀瞬间应已能选到 mace 分支 |
| `channel=words iRightHandType` = 4 出现在 T 之后 | 变量滞后于拔刀 → 那一刻 selector 读到的还是旧值 |
| `channel=clips` 在 T 之后出现 `Mac_Equip` | **世界侧确实播了** |
| `channel=clips` 在 T 之后只有别的 equip clip | 世界侧走的是别的分支，不是 mace 专用 |
| `channel=settle` 第一个快照（1200 ms）`picked` 为空/错，第二个（2200 ms）正确 | selector 提交晚于 1200 ms，说明变量到达时机是瓶颈 |
| 两次快照 `picked` 都对 | selector 提交早于 1200 ms |

## 五、产物

- **v190（当前部署）**：DLL `55255361…e9487eb`。
- 回退：`dist/v190-draw-window-20261206/CharacterPanel-pre-v189.dll`（v189，`efa369ff…724bded3`）。
- 更早回退：`dist/v189-panel-close-trigger-20261206/CharacterPanel-pre-v188.dll`（v188）。
- 离线测试 **14 + 24 + 8 + 10 + 2 + 7** 全过（新增 2 例：拔刀边沿只认 sheathed→drawn、两次 settle 顺序）。
- 开关不变：`WorldEquipProbe=true`。

## 六、采集步骤

1. 读档，确认 `WORLD EQUIP probe=installed clip-channel=clip-activate-watch`。
2. **打开面板** → `status=panel-open pre-type= pre-weapon=`
3. 在面板里把钉锤装到右手（此时不会出鞘）。
4. **关闭面板** → `status=window-open trigger=panel-close outcome=verified-change`。
5. **在世界里按拔刀键（R）** → 等 6 秒，看完整的 `channel=draw` / `channel=words` / `channel=clips` / 两次 `channel=settle`。
6. 可选：再按 R 收刀，观察 `drawn-to-sheathed`。
