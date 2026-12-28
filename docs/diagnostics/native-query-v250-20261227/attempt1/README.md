# `C-3B-GENCTX v1` 第 0 次 N0 · attempt1（REVISION-3 前无效基线）

- **日期**：2026-12-27
- **状态**：**作废，不参与 REVISION-3 修订后的任何计分或跨会话判定。**
- **归档原因**：本次运行暴露了冻结契约与判据的缺陷（N0 gate 输出/判据不清、W1 资格硬编码 `r-eq == 1`、负放时钟方向错误、双手装备手槽与意图未覆盖、开包换装操作约束不足）。用户批准 `C-3B-GENCTX v1` REVISION-3 后，本 attempt1 保留为历史证据；修订后必须从顶层重新跑基线。

## 本次运行与原始判读

- 运行文件（原位于归档目录顶层，现仅移入本目录）：
  - `run0-n0.log`（762,246 bytes）
  - `run0-n0.ini`（20,172 bytes）
  - `run0-n0.verdict.json`（11,040 bytes）
  - `run0-n0.verdict.txt`（1,415 bytes）
  - `run0-n0.verdict.stdout.txt`（1,415 bytes）
- 原始判读末行：`SESSION VERDICT: FAIL`（单会话 `FAIL`，退出码 1）。
- 失败摘要：`L1: FAIL (P-2=1, P-3=0, P-5=0, duplicate_epoch=0)`；`W1: PASS (failures=0)`。
- P-2 计数：`ANIMATION NATIVE PREDICTION` 出现 **2** 条，均为 `phase=gate`（原日志第 737、1343 行）；`SIGNOFF WINDOW=0`、`GENERIC CONTEXT APPLY=0`、`GENERIC CONTEXT NOTE=0`。
- W1 统计：`W1_segments=3`、`W1_batches=1`、`effective_W1_batches=1`；仅识别到剑收鞘 `seg_key=(1,9,1)`、`main_base=animations\1hm_unequip.hkx`；`N0_requirements: effective_W1_batches=1/3, distinct_main_bases=1/3`；`node_name_match=False`。

## 为何作废（与 REVISION-3 条款对应）

1. **N0 gate 缺陷（A）**：N0 档 `NativeQueryPredictionProbe=false`，原实现仍在两次 `InventoryMenu` 开包换装时输出 `ANIMATION NATIVE PREDICTION ... phase=gate`（`request=3` 的 `Magic_Equip` 与 `request=5` 的 `WeapOutRightReplaceForceEquip`），导致旧判据 P-2 失败。REVISION-3 明确 gate 仅在预测开启时输出，同时保留 N0 的 `ANIMATION NATIVE PREDICTION` 0 行禁令；本次属于契约/实现不一致的无效基线。
2. **W1 资格写死单武器图码（B）**：原契约以 `r-eq == 1` 判合格，只接受剑段（segment 3/4/6）；法杖三次收鞘段（segment 8/9/10，`r-eq=r-type=8`）和弩三次收鞘段（segment 12/13/14，`r-eq=r-type=12`）均被排除，因此永远达不到三类 N0 参照。
3. **负放时钟误判（C）**：弩收鞘实测 `speed=-1.0`、`local-time 1.4667→0.0000`，基为 `animations\dlc01\crossbow_equip.hkx`，按播放方向实际前进 `+1.4667`；旧 `local_exit-local_enter <= 0` 会将其误判为不前进。
4. **双手装备未建模（D）**：弩装备时日志手槽为 `(02000801,02000801)`（左右均为同一弩 FormID），固定左法术 `00043324` 被替换；卸下后为 `(0,0)`。旧通用意图与契约只描述单手槽，不支持对称双槽 `(X,X)↔(0,0)`。
5. **操作流程污染（E）**：本次在 `InventoryMenu` 开包期间做了计划外换装（剑→法杖、法杖→弩），产生上述两条 extra equip gate；REVISION-3 因此要求所有 Block 仅步骤③④开包卸当前武器，其余换装/重装必须关包用快捷收藏夹/数字键。

## 字节保留与 SHA-256 校验

移动仅使用显式文件 `Move-Item -LiteralPath`，未覆盖、未删除、未改写内容；移动前后 SHA-256 完全一致：

| 文件 | Bytes | SHA-256（移动前 = 移动后） |
|---|---:|---|
| `run0-n0.log` | 762246 | `b68a535ace7730fd7eb65898bd50c52bfe1400f54a0388fd92ea96864b5eef75` |
| `run0-n0.ini` | 20172 | `fd70984878d21d69eb566e361ba037e67d694ea04ed2a86bb4e6b0d56c68b08a` |
| `run0-n0.verdict.json` | 11040 | `86db4c0c1c25246ec0c59cbd6c1baa0987667a9cd38a19deaa60ffaa31c87567` |
| `run0-n0.verdict.txt` | 1415 | `eb629162ea903dd7ce45d0cd8eca5f4bf87c6d85e3ad419e19abebcf80a32158` |
| `run0-n0.verdict.stdout.txt` | 1415 | `eb629162ea903dd7ce45d0cd8eca5f4bf87c6d85e3ad419e19abebcf80a32158` |

## 隔离与后续基线

- 判读脚本 `--archive-dir` **只扫描归档目录顶层 `run*.log`**（留出仅另扫 `holdout/`），不会递归本 `attempt1/`；本目录所有文件不计入有效样本、重复日志、永久失败或跨会话统计。
- 归档目录顶层的 `.gitattributes`、`switch-ini.ps1`、`archive-and-switch.py`、`ROLLBACK.md` 保持原位，未移动或改写。
- 修订后重新运行的第 0 次及后续正式会话必须归档为归档目录**顶层新 `run*.log`/`.ini`**（按 §6.2 递增命名，绝不覆盖旧样本）；顶层新基线才是 REVISION-3 的有效计分来源。
- 本目录及移动文件保持原样，仅供审计追溯；不得删除、改写或为了“通过”而重新计分。
