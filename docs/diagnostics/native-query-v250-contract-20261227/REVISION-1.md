# `C-3B-GENCTX v1` 冻结契约修订记录 · REVISION-1

- **修订编号**：REVISION-1
- **发现日期**：2026-12-27
- **审批依据**：用户明确批准的最小修订——会话 4 仍为第 5 次冷启动、仍用档 GENCTX、仍归档到 `holdout/`，但改为依次执行 Block A（单手剑）→ Block B（单手法杖）→ Block C（弩）→ Block HOLD（普通弓），每个 Block 仍完整执行 ①–④ 四步。
- **修订前置冻结 commit**：`1720dbbc84828da7d0b30ab8fe30ceda317b0b80`
- **修订范围声明**：**未改变任何判据/样本量/失败码/退出码/§5 判据正文，仅修改 §6.3 会话 4 流程与相关一致性表述。**

## 冲突条款（修订前原文摘要）

- **§5.2(d) 第 5 条**：定义 `Keys(session) = { WB.seg_key : 归属于该 WB 的有效窗口数 >= 2 }`，并规定「若 `len(Keys(session)) >= 3` → **`SESSION-PASS`**（退出码 0）」。
- **§5.3 第 5 步**：留出文件须按 `signoff` 规则跑 §5.2 单会话；留出泛化命中要求存在一份留出 `SESSION-PASS` 文件与一个 `K3 ∈ K3_candidates`，使「该留出文件 `Keys` 中至少包含 **1 个 `seg_key ∉ K3`**」。
- **§6.3 会话 4（修订前）**：只执行「**弓版 Block（与 §6.3 会话 1–3 的 Block 完全同构）**，用右手普通弓（Bow，非弩）按以下 4 步严格顺序执行」，即整次留出会话只产生普通弓一个 `seg_key`，永远无法满足 §5.2(d) 的 `len(Keys(session)) >= 3`，因而无法成为 `SESSION-PASS`，与 §5.3 的留出判定前提冲突。

## 修订内容

- 将 §6.3 会话 4 改为依次执行 **Block A（单手剑，`EQ-A`）→ Block B（单手法杖，`EQ-B`）→ Block C（弩，`EQ-C`）→ Block HOLD（普通弓，`EQ-HOLD`）**；每个 Block 均独立完整执行原 ①–④ 四步，时间/等待要求与会话 1–3 的 Block 定义完全一致。
- 会话 4 仍为第 5 次冷启动、仍使用档 GENCTX，并仍归档到 `holdout/run-holdout.log` / `holdout/run-holdout.ini`；补跑仍递增为 `run-holdout-2.log` / `run-holdout-2.ini` 等且绝不覆盖旧文件。
- 在会话 4 中明确：共 **4 个 Block、8 个预期预测窗口**；完整 A→B→C→HOLD 是为了让该留出会话满足未修改的 §5.2(d) `len(Keys(session)) >= 3` 与 §5.3 要求，且 **`EQ-HOLD ∉ K3` 仍是唯一留出达标 key 约束**。
- 同步对齐 §6.3 会话 4 标题、步骤 1 首次装备普通弓时点、收尾句与补跑说明，移除“只做一套弓版 Block”的残留表述；会话 0–3 的规则不变。
- 不修改 `audit-notes.md`、代码或脚本；不改动任何判据、样本量、失败码、退出码或 §5 判据正文。
