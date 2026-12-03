# v168：补齐世界侧探测（2026-12-03）

**目标：回答「原角色为什么选到 mace 的 clip」。v166 第一次尝试失败于两处装置缺陷，本轮同时修掉：settle 规则对单帧节点的系统性盲区，以及从未被验证过的写入方。**

## v166 为什么没能回答

两处，一处是装置缺陷，一处是概念遗漏。

### 缺陷一：settle-3 对单帧变化系统性失明

`sample_nodes` 要求 count 连续 3 次采样相同才认为「落地」。若某个 clip 只存在 1–2 帧就被替换，**它永远不会被观测到**——不是被丢弃，是根本不进入比较。

装备转移恰好可以是这个形状：clip 激活、播完、退出，中间可能只有一两帧。v166 里 `01.602 count=120 → 01.731 count=93`（移除 27）正是这个嫌疑区间。

**修复**：节点 delta 通道改为**每帧比对**，不再经过 settle。count 行保留 settle（它喂 G5 配对账本，不能改语义）。

### 缺陷二：写入方从未被观测

v166 日志证实名字来自选择器：

```
SELECTOR WALK detail role=1 kind=msg name='Weap_Equip_MSG' var=12 value=0 count=13 selected=0 picked='H2HEquipMSG'
SELECTOR WALK query type=4 phase=equip candidates=1 first='Animations\Mac_Equip.hkx'
```

注意 `value=0` → `picked='H2HEquipMSG'`：选择器读的是 `iRightHandType`，值 0 选 H2H 分支，值 4 才选 `Mac`。所以「选到 mace」的充分必要条件是 **`iRightHandType` 变成 4**。

但**谁写的 4**，从未有运行时证据。2026-10-31 的 v56 探针挂的是 REL 63607/63609（`BShkbAnimationGraph::SetGraphVariableBool/Int`），零命中；它自己在裁定里推断真实路径「更可能是 manager 层 AE32886」，而这个函数从未被挂过。

**修复**：新增 `SourceVariableWriteProbe`，挂 `AE32886`（`0x54B7B0`，序言 `44 89 44 24 18 48 83 EC 28`，9 字节，RIP 无关）。

## 实现

| 组件 | 内容 |
| --- | --- |
| `variable_write_probe.h/.cpp` | AE32886 detour，记录名字/值/holder/浅调用栈 |
| `variable_write_probe_policy.h` | 名字过滤（纯逻辑，5 例离线测试） |
| `source_timeline.cpp` | 节点 delta 改为每帧比对 |

**为什么要名字过滤**：`AE32886` 是通用整数 setter，游戏所有动画变量都经过它。不过滤会把整条日志淹没。监听集是选择器输入 + 世界真值里观察到的状态词，共 10 个：

```
iRightHandType, iRightHandEquipped, iLeftHandType, iLeftHandEquipped,
iMagicEquipped, IsEquipping, IsUnequipping, currentDefaultState, bIsInMT, bAttached
```

**调用栈只取 6 帧**：判读只需要区分两个来源——`RightHandWeaponDrawHandler`（`0x7B803E`）还是 `Actor::OnItemEquipped`（`0x66BA85`）。两者都在 setter 上一层。更深的帧是噪声。

**计数三分离**：`seen`（总调用）、`matched`（名字命中）、`dropped`（预算拒绝）。这样「没有写入」和「有写入但被过滤」不会混为一谈。

## 采集步骤

配置已设为：

```ini
[Experiment]
SourceTimeline=on
SourceTransientWatch=true
SourceNodeTrace=true
SourceVariableWriteProbe=true   ← 本轮新增
PanelClipProjection=false
IndependentGraph=off
```

1. 同一测试存档，钉锤 `000139B8` 不在右手，站立不动。
2. **面板外 F7** 开窗（20 秒）。
3. 开背包 → 开面板 → 装备钉锤 → 等 3 秒 → 卸下 → 关背包。
4. 保存完整 `CharacterPanel.log`。

## 判读要点

### 一、写入方（VARIABLE WRITE 行）

```
VARIABLE WRITE tsc=… holder=0x… name='iRightHandType' value=4 frames=[7ff6b1…,7ff6b1…,0,0,0,0]
```

`frames[0]` 是 setter 的直接调用者。减去 `SkyrimSE.exe` 模块基址后对照：

| 偏移 | 来源 | 含义 |
| --- | --- | --- |
| `0x6C70A9` 附近 | `AE38821` 自身 | 经 `RightHandWeaponDrawHandler` 路径 |
| `0x7B803E` | `RightHandWeaponDrawHandler` | 拔出武器处理器 |
| `0x66BA85` | `Actor::OnItemEquipped` | 装备物品路径 |
| 其他 | 未知 | 需要对照地址库 |

**三种结果**：

| 观察 | 含义 | 下一步 |
| --- | --- | --- |
| `iRightHandType=4` 有写入行，`frames[0]` 指向拔出处理器 | 静态推断成立，装备走 draw handler | 投影需复刻该写入时机 |
| 有写入行，但来源是 `OnItemEquipped` 或未知 | 静态推断不完整 | 按新来源重做投影时序 |
| **零写入行**，但值确实变成 4 | 写入不经 AE32886（可能直接写字数组） | 转挂 `0xBB683D`（实际写入指令） |

### 二、单帧节点（node-delta）

每帧比对后，若 `Mac_Equip` 曾存在哪怕 1 帧，现在会出现：

```
SOURCE TIMELINE node-delta kind=added … name='Mac_Equip'
```

紧接着是 `kind=summary added=0 removed=N`。若仍全程没有 `Mac_Equip`，则**世界确实不激活它**，装备名完全由选择器 + OAR 决定，投影的图内捕获路线应当在原理上判死。

### 三、交叉验证

写入行与节点行的 `tsc` 可直接对齐（同一 TSC 基准）：`iRightHandType=4` 的写入时刻 vs `Mac_Equip` 节点出现时刻 vs `currentDefaultState 0→10` 的时刻。三者顺序能确定因果链。

## 构建身份

- DLL `1059E00D…2109e4e6`，2,196,480 B。
- 离线 **10+7+3+2+7+5**（新增 `variable_write_probe_policy_test` 5 例）。
- 回退：`dist/v168-world-probe-complete-20261203/CharacterPanel-pre.dll`（v167 `73FE0245…`）。
