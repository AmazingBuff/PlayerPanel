# v188 首跑判读 + v189 触发修正（2026-12-06）

**结论：v188 没采到目标场景。它的触发条件与这个 mod 的实际工作流冲突，已修正为 v189。**

## 一、日志事实

日志 [CharacterPanel-v188-first-run.log](CharacterPanel-v188-first-run.log)（SHA-256 `a6eed6d2…2373e63`，21:15:04 – 21:16:24，118,083 B）。

```
21:15:04.818  WORLD EQUIP probe=installed clip-channel=absent window=2500ms settle=600ms budget=1200
21:15:04.875  WORLD EQUIP actor=00000014 status=baseline type=-1 weapon=00000000 panel-open=0
21:16:13.900  Panel menu opening=true  revision=1
21:16:14.924  CharacterManager equipment actor=00000014 revision=1 equipped=true
21:16:17.888  Panel menu opening=false revision=2
21:16:19.344  VARIABLE WRITE holder=0x1fde016a0b8 name='iRightHandType' value=4
21:16:19.345  VARIABLE WRITE holder=0x1fde016a0b8 name='iRightHandEquipped' value=4
21:16:24.777  VARIABLE WRITE holder=0x1fde016a0b8 name='iRightHandEquipped' value=0
```

- **`WORLD EQUIP` 全日志 2 行**：`probe=installed` 与 `status=baseline`。**零个 `window-open`**。
- 唯一一次装备（21:16:14.924）发生在**面板打开期间** → 按设计归入 `kPanelOpen` 静默。
- 面板关闭后没有任何第二次装/卸落在观测窗口内。

## 二、两个探针缺陷

### 缺陷 1：`clip-channel=absent` 是假的

`main.cpp` 里 `install_world_equip_probe()` 排在 `clip_activate::install()` **之前**，装的时候 watch 还没挂上，所以启动行报 `absent`。实际上 21:15:04.818 同一行组里 `CLIP ACTIVATE watch installed` 紧随其后就装好了；运行时 `sample_activations()` 重新查 `installed()`，**采集不受影响，只有启动声明是错的**。

**已修**（v189）：安装调用移到 clip watch 之后。

### 缺陷 2（致命）：触发条件与工作流冲突

v188 只在右手 `(WEAPON_TYPE, FormID)` **逐帧变化**时开窗，且要求变化瞬间面板关闭。

但这个 mod 的面板**就是装备 UI**：玩家的实际流程是「开面板 → 在面板里换装 → 关面板」。等面板关上时，右手已经变了 3 秒，逐帧基线早就吸收了这次变化——**按帧轮询在结构上永远抓不到这个工作流**。

## 三、本轮顺带拿到的真事实

`21:16:19.344` 那批 `VARIABLE WRITE`（面板关闭后 1.46 s）：

| 变量 | 值 | 写入栈（1–3 帧） |
| --- | --- | --- |
| `iRightHandType` | **4** | `0xced9dd, 0x7b7fd7, 0x6b19b9, 0x6b1990` |
| `iRightHandEquipped` | **4** | `0x6c70ae, 0x74e192, 0x7b8044, 0x6b19b9, 0x6b1990, 0x69f4c8` |
| `iLeftHandType` | 0 | — |
| `iMagicEquipped` | 0 | — |
| `iLeftHandEquipped` | 0 | — |

**面板关闭后，世界图确实被引擎写入了 `iRightHandType=4`（mace）与 `iRightHandEquipped=4`。**

这证明变量通道在面板关着时是通的、值是对的。但它**只证明"变量被写"**，仍不说明世界图里的 selector 是否因此选中了 `Mac_Equip`——那需要 `channel=clips` 与 `channel=settle`，而这两条通道这次一条都没触发。

## 四、v189 的修正

### 触发：改为「面板关闭」这一事件

面板打开时先抓一份右手快照（`status=panel-open pre-type= pre-weapon=`），面板关闭时与之比较：

| 关面板时的观测 | 开窗 outcome | 说明 |
| --- | --- | --- |
| 手变了，且有武器 | `verified-change` | 面板确实换了装备 |
| 手没变 | `unverified` | 仍需开窗：暂停菜单下 `post_ui_draw` 可能不跑，抓不到开面板快照时"没变"无法证明 |
| 开面板快照缺失 | `unverified` | 同上，宁可开一次有界窗口也不漏掉唯一一次转段 |

两种情况**都开窗**。窗口仍是有界的 2500 ms / 1200 行，代价可控；`pre-panel-known=` 字段让读的人知道这次比较是否可信。

### 启动行的 clip-channel 修正

安装移到 `clip_activate::install()` 之后，`probe=installed clip-channel=` 现在反映真实状态。

## 五、判读（v189 跑完后）

| 观测 | 结论 |
| --- | --- |
| `channel=clips` 里出现 `Mac_Equip.hkx` | 世界角色确实播了；问题在"投影不能复用世界路径" |
| `channel=words` 有 `iRightHandType=4`，但 `channel=clips` 没有 `Mac_Equip` | 变量对了、选择没发生 → 读 `channel=settle kind=selector` 的 `selected=` / `picked=` |
| `channel=settle` 有 MSG，`picked` 不是 mace 子节点 | 世界侧走的是别的分支 |
| `trigger=panel-close outcome=unverified` 且 `settle status=no-active-nodes` | 世界图在关面板瞬间还没重建完；需把 `World_Equip_Settle_Ms` 调大 |

## 六、产物

- v188（首跑）：DLL `5fea72f6…158a7928`。已判读，已废弃。
- **v189（当前部署）**：DLL `efa369ff…724bded3`。
- 回退：`dist/v189-panel-close-trigger-20261206/CharacterPanel-pre-v188.dll`。
- 离线测试 **12 + 24 + 8 + 10 + 2 + 7** 全过（新增 1 例：面板关闭比较快照）。
- 开关不变：`WorldEquipProbe=true`。

## 七、采集步骤（v189）

1. 读档，确认 `WORLD EQUIP probe=installed clip-channel=clip-activate-watch`（这次应为 `clip-activate-watch`，不再是 `absent`）。
2. **打开面板**（角色面板/背包），确认 `status=panel-open pre-type=<n> pre-weapon=<id>`。
3. 在面板里把钉锤装到右手。
4. **关闭面板**，确认 `status=window-open trigger=panel-close outcome=verified-change`，随后 `channel=words` / `channel=clips` / `channel=settle`。
5. 等 3 秒看 `status=window-close`。
