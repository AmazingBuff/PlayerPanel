# v154 站立装备投影：钩子自检失败，实验未进入隔离图（2026-12-02）

**结论：v154 没有崩溃，但投影实验一次也没有跑起来。`shared_callbacks_intact()` 用错了 vtable 槽的期望值，所有钩子安装在启动时被自己的自检拒绝，五次装备请求全部走 fallback。根因是一个 ID 常量写错（`58533` 应为 `58538`），已在 `ec062d9` 修正并重建为 v155。**

## 现场

- 身份 `CharacterPanel-scenegraph-panel-clip-projection-v154-isolated-graph-20261202-9447fb1382-cl94faaed0c6-20261202T142620Z`（干净树）。
- 进程 35576 启动阶段即告失败；实际游戏进程 20276 完成 5 次站立装备请求。
- 产物：`CharacterPanel-v154-session.log`（完整原始文件未随仓库归档）（986,238 B，SHA-256 `8d23d797…8c647f`）。
- 安装：DLL `95F0FF1F…` / PDB `EB8592FC…`，INI `PanelClipProjection=true`、`DisplayPose=false`、`ClipActivateWatch=true`、`DetailedAnimationTrace=true`、`IndependentGraph=off`。

## 日志

启动时唯一的投影行：

```
[22:34:24.770] [35576] [W] PANEL CLIP PROJECTION hooks=unavailable reason=shared-node-callbacks
[22:34:24.773] [35576] [I] SCENEGRAPH BUILD CharacterPanel-scenegraph-panel-clip-projection-v154-isolated-graph-20261202-9447fb1382-...
```

随后每一次装备请求都落在这里：

```
[22:38:58.211] [20276] [I] PANEL CLIP PROJECTION actor=00000014 request=2 posture=standing phase=equip outcome=fallback reason=hooks-unavailable-or-changed detail=''
[22:40:18.007] [20276] [I] PANEL CLIP PROJECTION actor=00000014 request=6 ... reason=hooks-unavailable-or-changed
[22:40:45.870] [20276] [I] PANEL CLIP PROJECTION actor=00000014 request=10 ... reason=hooks-unavailable-or-changed
[22:41:34.953] [20276] [I] PANEL CLIP PROJECTION actor=00000014 request=2 ... reason=hooks-unavailable-or-changed
[22:42:05.998] [20276] [I] PANEL CLIP PROJECTION actor=00000014 request=6 ... reason=hooks-unavailable-or-changed
```

**没有任何 `phase=paths` / `load-try` / `setup` / `dispatch` / `update` / `confirm` / `cleanup` 行**，即从未装载图、从未建壳、从未 teardown。进程正常结束，无崩溃报告。

## 根因

`shared_callbacks_intact()` 在 `install()` 末尾被调用一次（失败即 `hooks=unavailable`），在 `standing_equip_base()` 入口再被调用一次（失败即 `hooks-unavailable-or-changed`）。它逐条比对三个 vtable 的槽值与硬编码 RVA。

用解包镜像 `SkyrimSE.original.exe.unpacked.exe`（SHA-256 `843823C1…719A2B`）与地址库 `versionlib-1-6-1170-0.bin` 逐条核验：

| 断言 | 代码要求 | 镜像真值 | 结果 |
| --- | --- | --- | --- |
| `graph[4]` | `0xAB1780` | `0xAB1780` | 一致 |
| `graph[5]` | `0xAB1890` | `0xAB1890` | 一致 |
| `graph[6]` | `0xAB1F30` | `0xAB1F30` | 一致 |
| `graph[7]` | `0xAB1F70` | `0xAB1F70` | 一致 |
| `graph[12]` | `0xAB2160` | `0xAB2160` | 一致 |
| `reference[4..7]` | `0xAB7D00 / AB7E10 / AB7D80 / AB7D10` | 全同 | 一致 |
| `reference[12]` | `0xACCE30` | `0xACCE30` | 一致 |
| `reference[25]` | `0xACCE90` | `0xACCE90` | 一致 |
| `pose[4..7]` | 同 reference | 全同 | 一致 |
| `pose[12]` | `0xAEAF10` | `0xAEAF10` | 一致 |
| **`pose[25]`** | **`REL::ID(58533)` = `0xAC1B10`** | **`0xAC1C60`** | **不一致** |

`0xAC1C60` 的地址库 ID 是 **58538**；`58533` 是 `0xAC1B10`，属于 `hkbBehaviorGraph` vtable 的 slot 19。

两项机器码签名也对过，均匹配：`Graph_Update_Rva` (`0xAB1890`) 的 16 字节头 `48 8B C4 55 56 48 81 EC A8 00 00 00 48 83 7A 08`；`60079` (`0xB0FB70`) 的 10 字节头 `48 89 5C 24 10 4C 89 44 24 18`。另核对 `58522`(`0xAC1660`)、`58420`(`0xAB7E10`) 与 12 个 clone 钩子的入口签名，全部匹配。

因此 `shared_callbacks_intact()` 恒为 false，与运行环境无关，是**确定性缺陷**：v154 在任何 1.6.1170 进程上都不可能装上钩子。

## 本轮已排除的风险

- **v153 的 teardown 崩溃未复现**：本轮从未装载图，所以未走到 `63556`/`58331`；这不能证明隔离图方案安全，只说明失败点已前移到自检。
- 五个请求的 `actor/request` 编号（2/6/10/2/6）覆盖了站立与重复装备，但全部在自检处返回，未触及 `63585`、`58453`、`58377`、`58329`、`ProjectionScope`、`SourceControl`。

## 修复

`ec062d9`：`pose[Sync_Slot]` 的期望值改为 `REL::ID(58538)`。重建为 v155（`panel-clip-projection-v155-pose-sync-slot-20261202`），离线四组 10+7+3+2 全过。

**v155 尚未上机。** 下一次上机的判据与 [Animation § Standing equip clip projection](../../animation.md#standing-equip-clip-projection) 相同；本轮新增一条预置检查：`hooks=installed` 必须出现，否则不得解读后续投影行。
