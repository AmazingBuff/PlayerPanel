# 会话总结：站立装备投影隔离图路线（2026-12-02 / 12-03）

> 本文档记录本次会话从「读取 CharacterPanel 文件夹，确定现在需要做什么」到收官的全部工作。逐轮原始日志、判读与构建身份见 [build.md 的 v154–v165 段](build.md) 与 `docs/diagnostics/v15x-*` / `v16x-*`；本文只做高层汇总，不改写任何历史段落。

## 一、会话开始时发现的状态

工作树 HEAD `39b8a60`（`fix(animation): evaluate standing equip clips in an isolated graph`），与 `origin/oar-idle3` 同步。这份提交把站立装备投影从 v153 的「装载后销毁」改成隔离图路线，但**从未构建、从未测试、从未上机**：

- `build/Release/CharacterPanel.dll` 停在 12-01 22:52（v153），CMake label 仍是 `v153-race-paths`
- `dist/` 最新只到 v153
- 安装位是 v150（`747D251C…`），`PanelClipProjection=false` —— v153 teardown 崩溃后的回滚状态
- [animation.md](animation.md#standing-equip-clip-projection) 与 CHANGELOG 已同步更新，但整套答案只是代码和文档

上一轮上机结论是：v153 装载成功但 teardown 崩溃，回滚 v150，继续前须先解决三个取证问题（未激活装载图能否销毁、共享 `rootGenerator` 是否污染源图、能否绕开 `63556`）。HEAD 正是对这三个问题的设计回答。

## 二、本次会话做了什么

### 1. 构建与依赖修复

- 按 [build-and-verify 清单](build.md) 用 **VS 自带 CMake 4.3.1-msvc1** 构建（standalone 3.31.4 建不了 `Visual Studio 18 2026` 生成器）。
- 首次构建失败在依赖库：`REX/LOG.cpp` C2665。查明 docs 提交 `0775de9` 夹带了 submodule gitlink 升级 `94faaed0`(v11) → `92a4f91b5`(v17)。试过保留 v17 + 开 `SPDLOG_WCHAR_TO_UTF8_SUPPORT`，但 v17 还重写了 `hkbVariableBindingSet::Binding`、把 `hkbCharacterSetup` 从 0x68 缩到 0x58 并删掉 `criticalSection`，与 1.6.1170 实测布局冲突。
- **按用户裁定回退 v11**，提交 `9447fb1`。v151–v153 全部基于 v11，保持证据链一致。v17 升级列为独立待办。

### 2. 12 轮上机（v154 → v165）

每轮都是「干净树构建 → 离线四组测试 10+7+3+2 → 备份三件套 → 部署 → 用户上机 → 判读 → 归档」，全程哈希逐位验证、双 teardown 路径无崩溃。

| 轮 | 关键发现 |
| --- | --- |
| v154 | 钩子自检 `shared-node-callbacks` 失败。用解包镜像核对 26 条断言，唯一错误是 `pose[25]` 写成 `58533`(0xAC1B10) 应为 `58538`(0xAC1C60) |
| v155 | 装载成功，但 `preflight_authored` 以 `child-limit` 拒绝 `BillyysGroup_Root`。反汇编确认它是 `hkbStateMachine`，slot 9 (`0xAD86D0`) 在 flags=0 时枚举全部 state，子节点数超 512 |
| v156 | 上限 512→32768 后**首次跑通完整链路**：`authored-walk nodes=35447 widest-children=2878`、`setup-ready → dispatch → cleanup path=active-stop`。但仍无投影片段，且 request 2 报 `source-control changed` |
| v157 | 四项只读诊断。**源图安全**：四次请求里只有 `cloneState` 动（且仅一次），六个指针/身份字段全恒定 → 无共享模板写入。`private-character` 同址是 `std::optional` 栈槽复用。定位到驱动配方不完整 |
| v158 | 换成 G2 已验证的完整帧配方（`63602` + `updateActiveNodes` + `63587` + `63581`），`update` 第一次生效；`SourceControl` 排除 `cloneState` 后 `outcome=stable` |
| v159 | 按 K2/D3 五字集写入后**首次捕获作者 clip**：`Animations\1HM_Equip.hkx` 带完整节点证据（`DG_1hmEquip` / `WeapEquip.hkb` / `standing-state=0`） |
| v160 | 去掉 drive 后 confirm 复查 → **第一次 `outcome=preferred-base`**。但实机 Equip 用了剑的动作，世界播的是钉锤 `Mac_Equip.hkx` |
| v161–v164 | 逐层排查差异：写回 `weapon_type` 反而不捕获 → 域变量诊断（10 个全存在但 `WeapEquip` 不动任何域量）→ `bIsInMT` 写 0 被覆盖（dump 证实是 kGet 输出）→ `IsNPC=0`/`IsPlayer=1` 门通过 → 发现 `iRightHandType` 是 `hkbManualSelectorGenerator` 的 0..12 索引而非 `WEAPON_TYPE` |
| 世界真值 | 用 `SourceTimeline` transient 采到决定性数据：`iRightHandType 0→4`、`iRightHandEquipped 0→4`、`currentDefaultState 0→10→1`、`IsEquipping 0→1→0`、`bIsInMT 1→0` |
| v165 | `iRightHandEquipped=weapon_type` 修正。**Equip 修好**：面板播 `Smooth Moveset - Mace\Mace Equip Base\mac_equip.hkx`。投影仍返回 `no-standing-equip-activation`，正确结果由旧 selector 路径给出 |

### 3. 结论与开放项

**已证**：源图不会被污染（六个指针/身份字段全恒定，仅 `cloneState` 一次性落定）、`active-stop`/`cold-release` 双 teardown 路径无崩溃、完整 G2 驱动配方可跑、作者树遍历规模 35447 节点、玩家标记与各转移门全部通过、首次捕获到带完整证据的作者装备 clip。

**钉锤投影回退。** v165 的驱动前后快照都显示 `currentDefaultState=0`。新增反汇编确认右手拔出处理器会写装备类型，世界记录的写入晚于进入装备态。隔离图是否因提前写 `iRightHandEquipped` 而回退，留给[测试机 A/B 复核](diagnostics/v165-equip-verdict-20261203/README.md#测试机复核)。

**用户报告的两个播放问题**：
- Equip 用错动作 → **已修复**（v165）
- Unequip 完全错 → 更正判断：三轮稳定证据显示世界播 `Mac_Unequip.hkx`（`match=equal`），面板播同名但 `status=base` 缺 OAR 替换；v160 那次 `H2H_Unequip` 是时序态。属 OAR 层独立问题。

**开放项**。钉锤投影的写入时序和实际状态机分支、Unequip 的 OAR 替换缺失、CommonLibSSE v17 升级（须先重核 1.6.1170 布局）。长期项 K5-5 / K2-C1 / A17 / 1stP 超集 / `currentDefaultState=11` 瞬态等保持后置。

## 三、方法论上的教训（供后续会话参考）

1. **不要在没有运行时真值时猜变量语义**。本次连续三轮（v159 写 1、v161 写 4、v163 写 `bIsInMT`）都在猜「这个变量该填什么」，前两次被实机否定、第三次证伪了假设本身。最后用现成的 `SourceTimeline` 一次采集就拿到了全部真值。**先取证、再改代码**应作为默认顺序。
2. **D3 五字集是单手剑的观测，不是通用常量**。文档自己写着「不得把 1/9 硬编码成通用默认」，但被抄成了常量，导致所有单手武器被当成剑。
3. **输出型变量不能写**。`bIsInMT` 是 `MT_Behavior_State::isActive` 的 kGet 绑定，写 0 会被下一帧覆盖。区分输入/输出型变量要先查 graph dump 的绑定方向。
4. **用户的主观观察是最高优先级判据**。两轮「Equip 用了其他动作 / Unequip 完全错」直接推翻了我基于日志的「投影成功」判断，逼出了世界真值采集。

## 四、最终状态

| 项 | 值 |
| --- | --- |
| 分支 | `oar-idle3`，远端 `origin` = `https://github.com/AmazingBuff/PlayerPanel.git` |
| 安装 DLL | v165 `F0DD6F93426D4D06F2F4FDD4280B4DBD0C2B234D71468C4415FA9C1011BDE696` |
| 运行 INI | `PanelClipProjection=true`、`IndependentGraph=off`、`DisplayPose=false`、`DetailedAnimationTrace=true`、`ClipActivateWatch=true`、`SourceTimeline=false` |
| 回退链 | `dist/v165-*/CharacterPanel-pre.*` → v164 → … → `dist/v154-*/CharacterPanel-pre.*` → v150 |
| 离线测试 | 10+7+3+2 全过 |
| 文档 | [build.md](build.md) v154–v165 段、[CHANGELOG.md](../CHANGELOG.md) Added/Fixed、12 份 `docs/diagnostics/*/README.md`、本文 |

**待用户裁定**：投影线是否收官（关 `PanelClipProjection`）；是否转去查 Unequip 的 OAR 替换缺失。本次会话未擅自改动这两项。
