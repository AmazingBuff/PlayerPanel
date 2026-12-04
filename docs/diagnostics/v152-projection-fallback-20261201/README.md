# v152 站立装备投影首轮：不崩，但装载全被拒（2026-12-01）

**结论：v152 的崩溃修复生效（零崩溃），但 3/3 次投影都在 `63585` 装载处被拒 → `outcome=fallback reason=project-load-unavailable detail='DefaultFemale'`。根因是候选路径不完整，v153 已按验证过的 race 字段顺序补齐。**

## 现场

- 身份 `CharacterPanel-scenegraph-panel-clip-projection-v152-load-recipe-20261201-b48e15d9d8-cl94faaed0c6-20261201T144238Z`，`runtime=1-6-1170-0`。
- 实验档：`PanelClipProjection=true`、`ClipActivateWatch=true`、`DetailedAnimationTrace=true`、`DisplayPose=false`、`IndependentGraph=off`。
- **零崩溃**：`crash-2026-12-01-22-27-18.log` 仍是 v151 那一份，本轮无新 crash 文件。
- 日志 [CharacterPanel-v152-projection-fallback-20261201.log](../CharacterPanel-v152-projection-fallback-20261201.log)（621,762 B）。

## 投影行（全部四条）

```
[22:48:15.449] PANEL CLIP PROJECTION hooks=installed activate-route=native-bypasses-oar
[22:49:34.785] PANEL CLIP PROJECTION actor=00000014 request=3 posture=standing phase=equip outcome=fallback reason=project-load-unavailable detail='DefaultFemale'
[22:49:52.045] PANEL CLIP PROJECTION actor=00000014 request=6 ... 同一 reason/detail
[22:50:09.631] PANEL CLIP PROJECTION actor=00000014 request=9 ... 同一 reason/detail
```

对比 v151：那时只有 1 行（`hooks=installed`），因为崩在函数第一条日志之前。**这次走到了 `outcome=` 行，说明 58341 崩溃点已被彻底移除，`63555` 构造 + 私有 character 检查都通过了。**

## 根因

v152 只试了两个候选：

1. `stringData->behaviorPath + projectName`
2. 裸 `projectName`

而 2026-10-24 的 loader 审计（`independent_graph.cpp:1715-1763`）记录了两个关键事实，我漏掉了：

- 源工程的 **`stringData` 行为路径是空的**、`projectName` 是**无扩展名的 `DefaultFemale`**；
- 因此路径必须**优先从 holder 的 race 字段取**：`behaviorGraphs[sex].model` → `behaviorGraphProjectNames[sex]` → `rootBehaviorGraphNames[sex]`，最后才是 `stringData` 重建。

我拼出的 `rebuilt` 在 `behaviorPath` 为空时就退化成裸 `DefaultFemale`，两个候选实际上是同一个字符串，`63585` 自然都解析不到 → 拒。`detail='DefaultFemale'` 正是这个退化值。

## 修复（v153，`45ab223`）

完整复刻验证过的候选序列，并按预注册顺序逐个尝试、每个都打日志：

1. `race->behaviorGraphs[sex].model`
2. `race->behaviorGraphProjectNames[sex]`
3. `race->rootBehaviorGraphNames[sex]`
4. `stringData->behaviorPath + projectName`

去重，上限 4 个，任一接受即停。新增两条诊断行：

```
PANEL CLIP PROJECTION ... phase=paths sex=… behavior-path='…' project-name='…' candidates=N
PANEL CLIP PROJECTION ... phase=load-try i/N source=race-bg-model|race-project-name|race-root-name|string-data-rebuilt path='…' outcome=accepted|rejected
```

这样下一轮若仍失败，能直接看出是哪个字段为空、哪个候选被拒。

## 构建与测试

干净树 HEAD `45ab223`、submodule `94faaed0`，无 `+dirty`。身份 `CharacterPanel-scenegraph-panel-clip-projection-v153-race-paths-20261201-45ab223656-cl94faaed0c6-20261201T145158Z`。

| 件 | 字节 | SHA-256 |
|---|---:|---|
| CharacterPanel.dll | 2,148,864 | `A7B90D19FBD471E1A1DE2FEE9E9FF0C38482DFC72CA0D3B09A580089A1608660` |
| CharacterPanel.pdb | 57,798,656 | `9876C0C33AF71D79000992DDB1D4A7E644C11CD2220DC4C9827A3D30388789F7` |

离线测试 `10+7+3+2` 全过。

## 旁证：面板其余路径未受影响

同轮 `ANIMATION QUERY` / `ANIMATION PANEL` 全部正常：`request=1` 取到 `1hm_idle`（`status=replacement`），`request=2` 取到 `1hm_unequip`。也就是说投影 fallback 后**回落到既有选择器**的行为符合设计——面板动画没有因实验失败而中断。

## 状态

- v152 **不再崩溃**，这是本轮最重要的结论：58341 的错误调用已被移除，`63555` 构造路径在游戏里实测安全。
- 投影本身**尚未成功**：三次全部 fallback。`ActivateCharacter`(58453)、`UpdateGraph`(58329)、`DeactivateGraph`(58331) 与 clip 收集这条链**仍然完全未验**——因为一次都没走到。
- v153 已构建、已部署、**未上机**。
