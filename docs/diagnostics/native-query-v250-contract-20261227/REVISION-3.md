# `C-3B-GENCTX v1` 冻结契约修订记录 · REVISION-3

- **修订编号**：REVISION-3
- **修订日期**：2026-12-27
- **用户批准依据**：用户在第 0 次 N0（`run0-n0.*`）暴露契约/判据缺陷后，明确批准 `C-3B-GENCTX v1` REVISION-3，范围包括：A. N0 gate 输出澄清；B. W1 资格与主过渡动态/结构提取；C. 负放方向时钟；D. 双手武器槽位与通用意图；E. InventoryMenu/GENCTX 操作流程；F. 旧尝试作废归档并重测。
- **修订前置基线**：初始冻结 `1720dbbc84828da7d0b30ab8fe30ceda317b0b80` → REVISION-1 `e963b1e41345f474e462c049dcbe2c9e0ebdaf4e` → REVISION-2 `bf062dd7cd0f4beaae027255fe6e14fc3af4854a`；第 0 次尝试使用 REVISION-2 后实现提交 `da33c59230b698442740fa8162b9093af8f6006f` 构建（identity `CharacterPanel-scenegraph-v250-genctx-20261227-da33c59230-cl94faaed0c6-20261227T145307Z`），仅作 attempt1 构建背景。
- **修订范围声明**：**只修改下述 A–F 相关条款、对应测试/流程描述与归档隔离说明；其余冻结判据、样本量规则、全部既有失败码语义、退出码映射、`10000 ms` 快照年龄上限，以及 REVISION-1 批准的会话 4 `A→B→C→HOLD` 顺序均保持不变。** 状态行保持 `> **状态：已冻结（2026-12-27），待实现与上机验证。**` 不改；`audit-notes.md`、`REVISION-1.md`、`REVISION-2.md` 不改。

## 第 0 次 N0 日志证据（attempt1）

- 剑、法杖、弩各完成 3 次主动收鞘：剑 segment 3/4/6、法杖 segment 8/9/10、弩 segment 12/13/14；对应起始 `r-eq` 实测依次为 `1/8/12`，且均满足 `r-eq == r-type != 0`。原契约写死 `r-eq == 1`，只识别到剑段（3 段、1 个有效批次、1 个 `main_base`）。
- 法杖收鞘 `MRh_and_MLh_Unequip` 的 `local-time 0.0000→0.0389`、`speed=1.0`；旧判据可过，修订后必须继续通过。
- 弩收鞘 `CrossBow_Unequip` 基为 `animations\dlc01\crossbow_equip.hkx`，`speed=-1.0`、`local-time 1.4667→0.0000`；按播放方向前进 `+1.4667`，旧 `local_exit-local_enter<=0` 会误判。
- 两个 `InventoryMenu` 开包期间发生换装，产生两条 `ANIMATION NATIVE PREDICTION ... phase=gate`：`request=3`（`Magic_Equip`，剑→法杖）与 `request=5`（`WeapOutRightReplaceForceEquip`，法杖→弩）。当时 N0 档 `NativeQueryPredictionProbe=false`，旧判读据此报 `L1-FAIL`（P-2=1，计数 2）。
- 弩装备时 `ANIMATION WORLD ... hands=(02000801,02000801)`，左右槽为同一武器 FormID，固定左法术 `00043324` 被替换；弩收鞘段起始 `r-type=12, l-type=12, r-eq=12`，卸下后双手槽回到 `(0,0)`。

## 修订条款

### A. N0 gate 仅随预测开启输出，保留 0 行禁令

- `probe_equipment_request` 的 `log_prediction_gate`/`phase=gate` 仅在 `NativeQueryPredictionProbe=true` 时输出；N0（`NativeQueryPredictionProbe=false`）不输出任何 `phase=gate`。
- §5.2(b) 对 N0 日志中 `ANIMATION NATIVE PREDICTION`、`SIGNOFF WINDOW`、`GENERIC CONTEXT APPLY`、`GENERIC CONTEXT NOTE` 的 **0 行硬禁令不变**；N0 若出现 `phase=gate` 仍判 P-2 `FAIL`。
- `gate-only` 组仅在预测开启的 `signoff` 语境成立；N0 不存在 `gate-only` 组。§6.1/§6.3 与自测（N0 无 gate 仍 `N0-PASS`；注入一条 gate 仍 `L1-FAIL`）同步。

### B. W1 结构式资格、全日志动态待机排除与结构优先主过渡

- 合格 `segment-start` 条件改为：`trigger-source == "is-unequipping-rise" && paused == 0 && r-eq == r-type && r-type != 0`。`r-eq` 是已装备武器图码而非布尔位；实测 1/8/12 只作证据示例，脚本不得写死图码。
- `ALL_IDLE_BASES` 从**全日志所有 WREF segment（含 `OUT-OF-SCOPE-SEGMENT`）的 `phase=idle-stable` 行**动态收集，并纳入 `is_transition_candidate` 排除；因此实测 `StaffRight_Idle`、`CrossBow_IdleHeld` 等非固定 5 项待机 base 会被排除（脚本源码不得硬编码这些名称）。既有 `IDLE_LEAF_EXACT`、`mt_idle*`、`scar_*` 排除保留。
- 主过渡仍从日志动态提取；基础候选为 `dur_ms >= 250` 且通过候选排除的实例。结构优先子集要求 `enter.r-eq == segment-start.r-eq` 且配对 `clip-exit.r-eq == 0`（必须有配对 exit）；该子集非空时只在其中按 `(t_ms, seq)` 最小选主过渡，排除同段卸下后的重装过渡；为空时回退到基础候选全体按同序选择，不新增失败码。未配对 exit 的 `local_exit` 旧回退规则不变。
- 同批 `len(WB_k.segments) >= 2` 时 `main_base` 或 `sign` 不一致仍永久失败 **`W1-HETEROGENEOUS`**。
- `seg_key=(r-type,l-type,r-eq)` 与 EQ 代号对照仍完全动态，不写死 A/B/C/HOLD 的图码或 `l-type`。

### C. 按播放方向判定的负放时钟

- `main_speed == 0` 仍判 `W1-ZERO-SPEED`；否则令 `advance_sec = (main_local_exit - main_local_enter) * sign(main_speed)`，严格要求 `advance_sec > 0`（无容差；`<=0` 或 NaN 判 `W1-CLOCK-NOT-ADVANCING`）。
- 弩负放 `speed=-1.0, local 1.4667→0` 得 `+1.4667`、法杖 `+0.0389` 均通过；同步 §3、§5.2(c)、§7 单测与自测说明。`PRED-W1` 的 weight 符号仍随 `WB.sign`，`f1>0`、`f3`、`count`、`base-status` 等判据不变。

### D. 双手武器槽位、意图与 EQ 分类

- EQ-A（单手剑）/EQ-B（单手法杖）保持单手语义：`(weapon, spell) → (0, spell)`，固定左手法术不变。
- EQ-C（弩）/EQ-HOLD（弓）按 Skyrim 双手类处理：装备时 `(X,X)`、左手法术自动离开属预期；开包卸下后 `(0,0)`，不再要求 C/HOLD 期间保持或恢复左手法术。每次新冷启动进入 Block A 前仍须持有/重新装备固定左手法术。
- `infer_intent_dobj` 增加对称双槽分支：`(X,X)→(0,0)`（`X != 0`）返回 `68`（ActionSheath），`(0,0)→(X,X)` 返回 `67`（ActionDraw）；恰一槽变化沿用单手分支；其它双槽变化（非对称/不等双槽变化、`(X,X)→(Y,Y)` 且 `X!=Y`、`(X,X)→(Y,0)` 等）与无变化仍返回 `nullopt`。C++ 单测与 Python 自测同步正反例。

### E. InventoryMenu / GENCTX 操作流程

- 明确只有 `InventoryMenu` 打开期间发生装备变化才会产生预测窗口。会话 1–4 每个 Block 只在步骤③④打开 `InventoryMenu` 两次，每次只卸下本 Block 当前武器。
- 步骤①的准备、步骤④的重新装备及 Block 间换装**必须使用关包快捷收藏夹/数字键**，绝不能在 `InventoryMenu` 重装；否则会产生额外 equip 预测窗口并与同一 `WB_k` 的计划窗口形成不同 `pre-hands`，触发 `W1-CONTEXT-MIXUP`。每次换装后关包站稳 3 秒，确保至少一个非暂停帧刷新稳态快照。
- 会话 0 不需也不安排开包卸武器，如需换武器优先用关包收藏夹/数字键；N0 不产生任何 prediction/gate 行。
- 所有步骤的槽位确认条件、异常停止规则、会话 4 的 C→HOLD 衔接均按单手/双手分类更新：C/HOLD 左手法术离开不再作为“误换法术”异常；卸下后应回到 `(0,0)`；C 卸弩后双手为空，直接用关包快捷键装备 HOLD 弓，无需在 C/HOLD 间恢复左手法术。

### F. 旧 attempt1 作废隔离与新基线

- REVISION-3 前 `docs/diagnostics/native-query-v250-20261227/run0-n0.*` 及 verdict 全量移入同归档目录 `attempt1/`，逐文件记录移动前后一致 SHA-256（详见 `attempt1/README.md`）；不覆盖、不删除、不改写字节。
- `attempt1/` 是 REV-3 前因契约缺陷作废的历史证据，**不参与修订后计分、重复日志或永久失败统计**；`--archive-dir` 仅扫归档目录顶层 `run*.log`（留出另扫 `holdout/`），不递归 `attempt1/`。
- 顶层 `.gitattributes`、`switch-ini.ps1`、`archive-and-switch.py`、`ROLLBACK.md` 保持原位。修订后重测的第 0 次及正式会话必须写入顶层新 `run*.log`/`.ini`，才是新基线。

## 未变更声明

除上述 A–F 所直接涉及文字外，`C-3B-GENCTX v1` 其余冻结判据、失败码集合及永久失败语义、退出码 0/1/2/3/4、`10000 ms` 年龄上限（含 `-50 ms` 下界与离线 `0..10000`）、样本量与留出独立性要求、`PRED-W1` 数值条件、归档/部署纪律均保持不变；REVISION-1 的会话 4 五冷启动与 `A→B→C→HOLD` 四 Block 流程继续有效。本修订只整理契约文档与归档，不包含源码、脚本或安装位改动。
