# v151 站立装备投影首轮：崩溃判读（2026-12-01）

**结论：v151 的 `PanelClipProjection` 在第一次站立装备时崩溃，根因是 `REL::ID(58341)` 不是深克隆。已修（v152），安装位回退到 v150。**

## 现场

- 构建身份 `CharacterPanel-scenegraph-panel-clip-projection-20261201-535aa9225a-cl94faaed0c6-20261201T141830Z`，DLL `D59AB494…`，INI `226B5F2E…`（`PanelClipProjection=true`、`ClipActivateWatch=true`、`DetailedAnimationTrace=true`、`DisplayPose=false`）。
- 操作：站立、背包界面（暂停）内右手装备单手武器。
- 结果：`EXCEPTION_ACCESS_VIOLATION`，`mov rax, [rcx]`，`rcx = 0`。进程存活 2:41。

产物：`crash-2026-12-01-22-27-18.log`（完整原始文件未随仓库归档） · `CharacterPanel-v151-crash-20261201.log`（完整原始文件未随仓库归档）。

## 栈

```
[0] 0x7FF6EFA372F0  SkyrimSE.exe+0A972F0  mov rax,[rcx]   rcx=0   → 57620+0x60
[1] 0x7FF6EFAB3841  SkyrimSE.exe+0B13841                        → 60121+0x1E1
[2] 0x7FF6EFA529CE  SkyrimSE.exe+0AB29CE                        → 58341+0xDE
[3] 0x7FFAC241130C  CharacterPanel.dll+006130C  panel_clip_projection.cpp:468  standing_equip_base
[4] 0x7FFAC245B241  CharacterPanel.dll+00AB241  controller.cpp:1050            AnimationController::request
[5] … scene_graph.cpp:329 schedule_animation → 362 update_monitor → 230 update → character_manager.cpp:101
```

三帧在 address library 上逐字节咬合（1.6.1170 数据库按 delta 编码解出）：

| ID | RVA | 栈内地址 | 差 |
|---|---|---|---|
| 58341 | `0xAB28F0` | `0xAB29CE` | +0xDE |
| 60121 | `0xB13660` | `0xB13841` | +0x1E1 |
| 57620 | `0xA97290` | `0xA972F0` | +0x60 |

`58341` 的函数体是 `0xAB28F0`–`0xAB2DB0`（下一 ID 58342 = `0xAB2DB0`），崩溃点 `+0xDE` 在函数内。**这不是地址/ID 错误，是签名与语义错误。**

## 根因

`panel_clip_projection.cpp:467` 把 58341 声明成

```cpp
using CloneGraph = RE::hkbBehaviorGraph* (*)(RE::hkbBehaviorGraph const*, bool, bool, bool,
    void const*, void const*, RE::hkbGenerator*, void*);
```

并在 `:468` 以 `(source_graph, true, true, true, nullptr, nullptr, nullptr, nullptr)` 调用。真实函数在 `+0xDE` 处调用 60121、后者调用 57620 并对接收者做虚调用，接收者为空 → 崩。也就是说：**58341 不是 `hkbBehaviorGraph` 的深克隆入口**，它是一个需要非空接收者的例程。这条假设此前从未取证——全仓库仅此一处引用，`docs/` 里除本轮的构建记录外也没有任何静态或运行证据。

**关键旁证**：面板日志全文只有 1 行 `PANEL CLIP PROJECTION`（`hooks=installed`），**没有任何 `phase=equip` / `phase=setup` / `outcome=fallback` 行**。崩溃发生在 58341 内部，早于函数内第一条日志，所以既没有 `phase=setup` 也没有 fallback——与"崩溃点比所有日志点都早"完全一致。

## 同轮发现的第二处签名偏差

`BuildContext`（58315）被声明为返回 `RE::hkbContext*`，且代码写成 `return *build(...)`。而 G2 已验证的 `context_builder_t` 是 **`void` 返回、填充调用者传入的 context**（`independent_graph.cpp:170`）：

```cpp
using context_builder_t = void (*)(RE::hkbContext*, RE::hkbCharacter*, void* world,
    void* attachment_manager, void* animation_cache);
```

原写法把 RAX 里残留的任意值当返回值解引用。即便克隆问题不存在，这里也会是第二个隐患。

## 修复（v152，`b48e15d`）

不再猜 58341，改用 G2 已在游戏里验证过的构造/装载配方：

1. `ScratchShell` 照旧用 **63555** 构造空壳（该 ID 有 G2 全程验证）。
2. 用 **63585** 装载工程：优先 `stringData->behaviorPath + projectName` 拼出的完整路径，失败回退裸 `projectName`。63585 的签名 `bool(BShkbAnimationGraph*, const char*, bool)` 来自 2026-10-24 的 loader 审计（`independent_graph.cpp:168`）。
3. 装载后校验 `behaviorGraph` 非空、`rootGenerator` 不等于源、未激活、无 activeNodes——任何一条不成立即 `outcome=fallback`，绝不带着半成品往下走。
4. `58315` 改为 void 返回、填调用者 context 的正确形态。

被删掉的 58341 路径连同 `CloneGraph` 声明一并移除。

**行为不变的部分**：入场条件、六个输入变量、`WeapEquip` 派发、三次 `UpdateGraph`、唯一名收集、`ProjectionScope` 守卫、teardown 顺序全部保留。

## 构建

干净树 HEAD `b48e15d`、submodule `94faaed0`，无 `+dirty`。身份 `CharacterPanel-scenegraph-panel-clip-projection-v152-load-recipe-20261201-b48e15d9d8-cl94faaed0c6-20261201T144238Z`。

| 件 | 字节 | SHA-256 |
|---|---:|---|
| CharacterPanel.dll | 2,143,744 | `36D019B0F4C49FDC6C9F46450D83F8732EA8C0C77A2C09E96B2C83B66B514BD3` |
| CharacterPanel.pdb | 57,798,656 | `45FBB542C8BD519F9440F803D916F431442C78A30BC34E1991A5262EF547647F` |

离线测试 `10+7+3+2` 全过（与 v151 同一组驱动）。

## 状态与边界

- **安装位已回退到 v150** 三件套（`747D251C…` / `0B3DDD51…` / `5716965F…`），即崩溃前的已知良好组合；v151 备份仍在 `dist/v151-panel-clip-projection-20261201/`。
- v152 **已构建、未部署、未上机**。
- 本次判读的全部依据是崩溃栈 + address library 解码 + 源码对照。**没有**做静态反汇编：`SkyrimSE.exe` 的 `.text` 在这台机器上是加密的（字节分布均匀、零个标准函数序言、零 int3 填充），磁盘字节无法反汇编，这也与 [C-G5-TRANS v5](../g5-transition-probe-v5-20261119/README.md) 记录的"vtable 只能靠运行时读"一致。
- 修复后是否真的能走通（装载成功、私有图激活、拿到唯一名、teardown 安全）**全部未验**，须下一次上机。
