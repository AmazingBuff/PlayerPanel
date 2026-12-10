# 站立装备投影排查总结（v198–v204，2026-12-08 → 12-09）

> 目标：让面板在暂停的背包里解决「站立右手单手装备的片段名」，供 OAR 查询使用。
> 结果：**闭环**。`captured=1`，投影返回原项目的 `Animations\Mac_Equip.hkx`，产品侧接受 Smooth Moveset 的钉锤替换。
>
> 本文是这七轮的排查总结；逐轮原始读数和日志在 [A/B 判读](README.md)，clip 模式取证在 [clip-mode-origin.md](clip-mode-origin.md)。

## 一、最终结论

投影线卡住的是**两个互不相关的缺陷**，不是一个。

| # | 缺陷 | 根因 | 修复版本 |
| --- | --- | --- | --- |
| 1 | 状态回退：派发后 `currentDefaultState=10`，首步更新回 0 | `63602` 的尾段作用在**壳**上；投影把同一个已加载壳传给两个参数，导致尾段复位真实图 | v202 定位 / v203 设为默认 |
| 2 | 采集拒收：`captured=0`、`single-play=0` | 采集门只收 `kModeSinglePlay`，而作者资产的站立装备片段本来全是 `MODE_LOOPING` | v204 |

两者必须分开修：先修 1，才看得见 2；修 2 之前，1 的表现会掩盖它。

## 二、排查顺序与每步的排除项

每一轮都先**推翻一个候选**再进下一个，没有靠改资产或加条件绕开。

| 版本 | 问的问题 | 结论 | 性质 |
| --- | --- | --- | --- |
| v199 | 预写 `iRightHandEquipped`（4/4 vs 4/0）是不是原因？ | **不是。** 两组 `request=2` 的 38 行投影记录归一化后只有 `dispatch` 与 `drive-done` 两行不同，且正是自变量本身 | 排除 |
| v200 | 回退是「换了实例」还是「同一实例写回」？ | **同一实例。** 首步四个边界 `nodeClone` 指针不变（`instances='1==='`），`10→0` 只发生在 `63602` 内部 | 收窄 |
| v201 | 是清队列丢掉了自己派发的 `WeapEquip` 吗？ | **不是。** 清队列前一刻环内 16 条全是进入 `MT_Behavior_State(0)` / `Weap_Equip_State(10)` 的 ENTER 事件，`holds-weap-equip=0`，且逐条核对 HKX 后无一条能触发九状态机的 `10→0`（通向 0 的唯一边是 `ReanimateExit(1066)`） | 排除 |
| v202 | 是 `63602` 的调用形态吗？ | **是。** `shared` → `state=0 nodes=97`、队列清空、`trail='0->10->0'`；`separate` → `state=10 nodes=111`、队列保留、`trail='0->10'`、`bIsInMT 1→0` | 定位 |
| 离线 | `mode=1` 是谁造成的？ | **作者资产。** 实际加载的 `Pandora_Output/0_Master.hkx` 里站立选择器 13 个子项中装备片段全是 `MODE_LOOPING`（仅弩为 0）；同一资产在移动路径另一父链下是 `MODE_SINGLE_PLAY` | 定位 |
| v203 | — | 把 `separate` 设为代码与 INI 的共同默认 | 修复 1 |
| v204 | — | 采集门放宽为「single-play 或 looping」 | 修复 2 |

## 三、缺陷一：`63602` 的两参形态

### 事实

```
63602 prologue:  mov [rsp+8], rcx    ; 参数 1 = 壳
                 mov r13, rcx        ; 壳留在 r13
                 mov rsi, rdx        ; 参数 2 = 目标图
  0xBB4CBC:      mov byte [r13+0x243], 1     ; 零时间标志 → 写在【壳】上
  0xBB62AE:      cmp qword [r13+0x208], 0    ; 检查【壳】的图是否已加载
  0xBB6371:      mov rax, [r13+0x208]        ; 目标图取自壳
  0xBB6378:      mov byte [rax+0x12e], 1     ; 置 updateActiveNodes
  0xBB63B8:      call 63587 (dt=0)           ; 内部零时间更新
  0xBB63BD:      mov byte [r13+0x243], 0     ; 复位标志
  0xBB63C8:      call 63584                  ; 重置输出计数
```

| | 参数 1 | 参数 2 |
| --- | --- | --- |
| 已签收的独立图配方 | 临时空壳 | 目标图 |
| 投影（v158–v201） | `&shell` | `&shell` ← 同一个 |

### 后果

合并后 `+0x243`（壳字段）与 `+0x12e`（图字段）落在同一对象，尾段用真实图跑完了整条收尾，结果是：

- 状态机 `10 → 0`
- 活动集 `111 → 97`（装备 BFR 离开）
- 事件队列被清空（容量 16 → 32 重建）
- `bIsInMT` 卡在 `1`，与世界侧的 `1→0` 时序不符

### 修复

`separate`：`63555` 构造空壳 → `pipeline(&empty_shell, &shell)` → `63556` 销毁。

### 判据

| 读数 | 含义 |
| --- | --- |
| `substep-summary path=held`、`states='10>10>10>10'` | 尾段没有碰真实图 |
| `after-pipeline` 的 `nodes` 仍为 111、队列 `count` 仍为 16 | 同上，两个独立旁证 |
| `sm-summary trail='0->10'` | 状态机停在装备态 |
| `bIsInMT 1→0` | 域同步恢复正常（与世界侧一致） |

## 四、缺陷二：采集门的 `kModeSinglePlay`

### 事实

直接读游戏**实际加载**的行为图（不是归档副本）：

| 项 | 值 |
| --- | --- |
| 文件 | `Pandora_Output/meshes/actors/character/behaviors/0_Master.hkx` |
| 为何是它 | `profiles/AE/modlist.txt` 第 28 行 `+Pandora_Output`，覆盖了 BFCO 的 `0_master.hkx` |
| 读数来源 | `hkbClipGenerator.mode`（HKX 序列化字段，偏移 114，`PlaybackMode` 枚举） |

站立选择器 `WeapRightReplaceDefault_ForceEquipState/msg`（n=13）：

| 片段 | mode |
| --- | --- |
| `Dag_Equip.hkx` / `Axe_Equip.hkx` / **`Mac_Equip.hkx`** / `2HC_Equip.hkx` / `Bow_Equip.hkx` | `1 MODE_LOOPING` |
| `DLC01\CrossBow_Equip.hkx` | `0 MODE_SINGLE_PLAY` |

同一个 `Mac_Equip.hkx` 在移动路径的另一个父链（`WeapForceEquip_Locomotion3rdP/msg/b/msg/State3/b/State3`）下是 `MODE_SINGLE_PLAY`——所以模式是**每个 `hkbClipGenerator` 节点各自声明**的，不是文件属性。

### 后果

`kModeSinglePlay` 这个判据筛的是错误属性：它拒绝了钉锤/斧/弓/匕首等常见武器，只放行弩。它从来没在做「筛掉错误片段」的活——那是站立父链与唯一候选校验的职责。

### 修复

采集门改为接受 `single-play` 或 `looping`；`user-controlled(2)` / `ping-pong(3)` 仍拒绝；站立父链与唯一候选校验不变。

**没有**去改资产里的 mode：它由 Pandora 生成、属于用户的模组，且站立/移动两条路径本来就该不同。

## 五、新引入的诊断设施

这些是排查产物，`shared` / `single-play` 两个旧分支保留为复现用途。

| 开关 | 作用 |
| --- | --- |
| `[Experiment] PanelClipProjectionEquipped` | 4/4 或 4/0 的预写值 |
| `[Experiment] PanelClipProjectionShell` | `separate`（默认）/ `shared`（复现回退） |
| `[Experiment] PanelClipProjectionModeGate` | `looping`（默认）/ `single-play`（复现拒收） |

| 日志行 | 内容 |
| --- | --- |
| `phase=sm` | 九状态机 `currentStateID(+0x80)`、`+0x102` 拆出的索引与 entered、`syncVariableIndex(+0x7C)` 及解析槽值 |
| `phase=selector` | `Weap_Equip_MSG` / `MacEquipMSG` 的 `+0x58` 请求索引与 `+0x59` 生效索引 |
| `phase=substep` | 首步四个边界（`before-pipeline` / `after-pipeline` / `after-engine-update` / `after-sample`）：实例指针、状态、活动节点数、队列头哈希与环内事件 ID |
| `phase=substep-summary` | `path=`（`held` / `same-instance-completed` / `same-instance-reverted` / `instance-replaced` / `instance-absent` / `never-entered`）、`exited-state=`、`completed=`、`states` 与 `instances` 逐项对齐的轨迹。v205 起按目标状态判完成/回退；v200–v204 的旧日志只有 `same-instance-wrote` |
| `phase=sm-summary` | `trail=`、`outcome=`、`captured=`、`mode-gate=`、`prefilter-modes=` |

## 六、证据索引

| 版本 | 日志 / 文档 | 结论 |
| --- | --- | --- |
| v198 | `CharacterPanel-v198-group44-run1.log` | 4/4 组基线：selector `4→0`、进 `10` 后回退 |
| v199 | `CharacterPanel-v199-group44-run1.log`<br>`CharacterPanel-v199-group40-run1.log` | 4/4 与 4/0 逐位相同 → 排除输入词 |
| v200 | `CharacterPanel-v200-substep-run1.log` | 同一实例、回退限于 `63602` 内部 |
| v201 | `CharacterPanel-v201-queue-run1.log` | 队列里无 `WeapEquip`，无可用 `10→0` 边 → 排除清队列 |
| v202 | `CharacterPanel-v202-separate-run1.log` | `separate` 保持 `state=10`、`trail='0->10'`、`bIsInMT 1→0` |
| — | [clip-mode-origin.md](clip-mode-origin.md) | 站立装备片段本就是 `MODE_LOOPING` |
| v204 | `CharacterPanel-v204-mode-gate-run1.log` | `captured=1`、`preferred-base`、产品侧替换一致 |

## 七、边界与遗留

- **只覆盖站立右手单手装备**（`kOneHandSword`…`kOneHandMace`）。潜行、移动、双手、左手、魔法域未在投影线内验证。
- **只覆盖 AE 1.6.1170**。投影钩子本身即按该运行时门控。
- **依赖当前行为框架**。若用户更换 Pandora 输出或改用 BFCO 原版/Nemesis，站立选择器的 mode 需要重新取证（复现命令见 [clip-mode-origin.md §四](clip-mode-origin.md)）。
- **`prefilter-modes='1'` 仍会出现在日志里**，它现在是观测值而非阻断条件。
- 回退修复只在此一条私有图路径上验证；`IndependentGraph` 的 `inject`/`drive` 路径不受影响（它们本来就用两参形态）。
