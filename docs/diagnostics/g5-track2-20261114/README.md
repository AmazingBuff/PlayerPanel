# Track 2 同资源配对

历史判据摘录，保留原节号。[完整预注册与逐轮记录](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/diagnostics/g5-track2-20261114/README.md) · [实际裁定](../../independent-behavior-graph.md)

## 三、Run 0：新档 census 重登记与重验（姿态采集前置门）

**顺序**：① 用户建 `AE-Track2` 并停用 4 模组，登记新 modlist → ② 离线 winner-map 重 diff + 闭包走链复跑（复用 gitignored `build/k1-c1/enum_k1c1.py` 与 `build/hkx-audit/HkxInventory`，零游戏运行；锚点校验先行：SCAR dummy `8728A54A50D85C22`、Vanargand female `F56EE1500EB5A3D0` 在新档磁盘视图仍须命中——两模组未停用，仅验证映射方法）→ ③ 派生 Track 2 运行档（§六）→ ④ Run 0a / Run 0b 上机 → ⑤ 新档断言集合登记进 `tools/k5_reconcile.py` Track 2 表。

**协议**：Run 0a = v101 候选协议逐字（inject 档 + `ClipIdentityCensus=true` + `EquipmentStateDump=true`，K5 三键 off；Save116）；Run 0b = v101b 源协议逐字（source 档 + census，自然游玩 F7 窗口，触发收敛与 cap 沿 v101b 现行为）。

**判据（全部预先固定；任一失败 → 停止）**：

| # | 判据 | 通过条件 |
| --- | --- | --- |
| T2-C1 census 完整 | 两侧 K1C-1/2/4 自相对成立：四段图身份齐全、`bones==parents==reference`、`recorded==bones`、`invalid-parent=0`、`nonfinite=0`、`overflow=0`、一次实验零 `[E]` | 全过 |
| T2-C2 clip 身份自相对 | 每活动 clip `identity=true`、`unique==clips`、`missing=0`、`overflow=0`（**不要求** Track 1 的 `1HM_Equip`/`1HM_Unequip` 名集合） | 全过 |
| T2-C3 家族逐相位两侧相等 | equip 相位与 unequip 相位两侧活动 clip 裸名族一致；相位序列完成（equip 预算跑完、unequip 完成事件，或如实登记差异） | 全过 |
| T2-C4 跨侧资源相等（B 路线核心） | 两侧同族 clip `data FNV` **逐族相等**；任一族不等 → 停止 | 全过 |
| T2-C5 装备初态重验 | dump 行 hands/drawn/armor 与 [K2-C1 登记](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/diagnostics/g5-k2c1c2-20261114/README.md#三离线账本本轮登记内容) 逐字一致（armor 31 槽 9 件全表）；OAR 相关字段（oar-api/oar-project/命中）按新档实际输出**单独登记**、不参与逐字比对；另判全日志零 `oar-result=replacement` | 全过 |
| T2-C6 行为闭包不变 | 新档闭包走链 23/23 与 A1 / K1-C1 登记逐位一致 | 全过 |
| T2-C7 落位 | census 报出的全部 (data FNV, 字节) 在新档 winner-map diff 中有唯一或显式"多选一"落位 | 全过 |

**裁定语义**：T2-C1..C7 全过 = **确定性资源条件成立**，新档断言集合（按相位分列的 FNV 集合 + 已声明栈名集）登记进 reconcile 工具 Track 2 表；任一失败 = 批次停止，修订方案 → 预注册修订版 → 重跑 Run 0，**已收数据不进入姿态批次**。

## 四、Run 1 / Run 2：姿态采集与 C 分组账本

**协议复用**：Run 1 = v103 run 1 协议逐字（k5-inject 档，Save116，v96a 链：inject → 同帧 5 写 prime + `WeapEquip` → equip 120/120 → settle → `Unequip` id=144 → unequip → 关窗）；Run 2 = v103 run 2 协议逐字（k5-source 档，SamplingLiveness + K5，F7 20 s 窗口）。判据 = **K5-1..K5-8 逐字复用**，唯一修订：K5-7 断言集合换为新档集合（候选侧出集 → INVALID；源侧出集但裸名 ∈ 新档已声明栈名集 → 声明缺口登记，规则同 K6 §10.5）。

**C 分组账本（离线，`tools/k5_reconcile.py` Track 2 版本）**：跨侧族对照表——每族输出 {裸名, 候选 FNV 集, 源 FNV 集, 交集, 配对资格 PAIRED/NOT-PAIRED, 同名多实例的 stable-id 消歧计数}；Run 0 之后出现的新 FNV 按 C 规则排除出配对资格并登记。**预期：T2-C4 已证逐族相等，账本应全族 PAIRED；任何 NOT-PAIRED 如实登记并解释。**

**交付**：两侧完整姿态/身份工件（K5 格式 v1）+ 跨侧族对照表 + 配对资格账本。这批数据是门 4（完整协议冻结）设计配对规则时的输入材料；**本批不消费它做任何等价判断**。

## 五、层/权重/混合资格转移声明（Track 1 → Track 2）

- **声明**：v103 两侧的 K5-5 层/混合资格结论（含 `hkbBlendingBehavior` 等显式缺项清单）转移至 Track 2 批次。
- **依据**：行为闭包 23 文件逐位一致（T2-C6 复验）；OAR 替换只作用于动画数据、不改图结构（K6 计划 §二已登记事实）；混合语义由图结构决定，不随动画数据变化。
- **复核**：T2-C6 失败 → 转移声明失效，K5-5 结论退回 Track 1 限定范围，Track 2 层/混合资格须重采；缺项清单随转移，仍是门 1 未闭合子项。

## 十五、Run 0a run 3（2026-11-15 00:11，**PASS——Run 0a 关闭**）

**运行身份**：v103 DLL `8c3857a3…` + census-inject 档 `c05b9b91…`（安装位复核一致）+ 修订 v2/v3 环境（Track2Dummy + RaySenseEsp 占位，AE-Track2 modlist 979 项、plugins.txt 含 `*RaySense.esp` 第 182 行）。日志 [归档](../CharacterPanel-g5track2-census-inject-run3-20261115-0011.log)（205,761 B，SHA-256 `6ee1c9843fca9c2c…`）。

| # | 判据 | 读数 | 裁定 |
| --- | --- | --- | --- |
| T2-C1 | census 完整 | 两侧 116 骨 `recorded=116 invalid-parent=0 nonfinite=0`；四段齐全；一次实验；`[E]` 唯一 = 豁免行（`failed to get plugin info for OpenAnimationReplacer`，00:11:25 启动期） | PASS |
| T2-C2 | clip 身份 | 三摘要全 `missing=0`；dummy `identity=true data-fnv=8728A54A50D85C22` | PASS |
| T2-C3 | 家族/相位 | equip-clips 含 `1HM_Equip`、unequip-clips 含 `1HM_Unequip`；equip 120/120 `fixed-equip-budget`；unequip **completed=129 `state-12-to-0` first-return-zero=129 last-state=0**（与 Track 1 v96a/v103 同值）；H2H=0；drift=none ×5 | PASS |
| T2-C5 | 装备初态 | `hands=(560c2a4c,00043324) drawn=false`（= v96a L604 逐字）；`armor=slots=31 worn=9 1:0201989e,2:fe030801,3:5f006643,5:000f1b33,6:fe032823,7:fe030800,12:0201989e,17:fe01280b,20:fe0fe81b`（= K2-C1 v102 登记逐字）；OAR 停用签名齐全（`oar-api=unavailable oar-result=unavailable-unknown` 五字段空、全日志零 `oar-result=replacement`） | **PASS** |
| T2-C6 | 行为闭包 | 已登记（§12.5，+1 行视图下 23/23） | PASS |
| T2-C7 | 候选侧落位 | census 六 FNV = {`F56EE150…`(Vanargand female loose)、`DAD1F1C9…`(Pretty Combat mlh loose)、`12A77CD1…`/`4DED5EAF…`/`C62C233B…`(原版 BSA，§11.1)、`8728A54A…`(Track2Dummy 普通路径)}——全部落位（BSA 来源按 §11.1 归属登记进断言集合） | PASS（候选侧） |
| T2-C4 | 跨侧资源相等 | **待 Run 0b**（源侧 equip/unequip 相位）；旁证：source pre-activate MT_Idle `data-fnv=F56EE150…` 与候选一致 | 待定 |

**裁定：Run 0a = PASS（T2-C1/C2/C3/C5/C6/C7 候选侧），T2-C4 待 Run 0b。** 候选侧断言集合登记：六 (裸名, data FNV) —— MT_Idle=`F56EE150…`、MLh_Idle=`DAD1F1C9…`、1HM_Equip=`12A77CD1…`、1HM_Unequip=`4DED5EAF…`、1HM_Idle=`C62C233B…`、SCAR_1hmReadyDummy=`8728A54A…`（来源：3 普通路径 loose + 3 原版 BSA + 1 Track2Dummy 占位）。

## 十六、Run 0b run 1（2026-11-15 00:19，**PASS——T2-C4 达成，Run 0 收官**）

**运行身份**：v103 DLL `8c3857a3…` + census-source 档 `2964009c…`（安装位换档由 Agent 执行并核验，备份 `dist/deploy-backup-20261115-run0apost/`）。日志 [归档](../CharacterPanel-g5track2-census-source-run1-20261115-0019.log)（65,344 B，SHA-256 `9766edf88c0ce828…`）。

**协议读数**：Save116 加载成功（占位 esp 生效）；一次 F7 窗口 20 s 正常 `expired lines=72`；`window-open` 1 次 + `settle` 10 次（= v101b 覆盖形态）；`[E]` 唯一 = 豁免行；零 census-cap；skeleton `bones=116 recorded=116 invalid-parent=0 nonfinite=0`；11 个 clips-summary 全部 `missing=0`、`overflow=0`；dummy `identity=true` ×5。

**T2-C4 跨侧资源相等（B 路线核心判据）：六族全部逐字节相等**：

| clip | 源侧（Run 0b） | 候选侧（Run 0a run 3） | 相等 |
| --- | --- | --- | --- |
| MT_Idle | `F56EE150…` | `F56EE150…` | ✓ |
| 1HM_Equip | `12A77CD1…` | `12A77CD1…` | ✓ |
| 1HM_Unequip | `4DED5EAF…` | `4DED5EAF…` | ✓ |
| MLh_Idle | `DAD1F1C9…` | `DAD1F1C9…` | ✓ |
| 1HM_Idle | `C62C233B…` | `C62C233B…` | ✓ |
| SCAR_1hmReadyDummy | `8728A54A…` | `8728A54A…` | ✓ |

源侧六族无一来自 OAR 替换内容（Smooth/SVFI/Elden Rim/Ashe 零出现）——与 [K1-C4 NOT MATCHED](../g5-k1-census-20261114/README.md#八k1-c4-源候选资源对照与裁定)（六族中五族不同）完全反转，**确定性资源条件成立**。1HM_Unequip 覆盖 ×4（unequip 相位在窗口内）；graph=`DefaultFemale`。

**裁定：Run 0b = PASS；T2-C1..C7 全部成立（T2-C4 六族相等）→ Run 0 收官，确定性资源条件（B 路线）正式成立。** 新档断言集合 = 候选/源共用六 (裸名, data FNV)（§十五登记 + 本表源侧确认）；K5-7 断言集合按此执行（裸名 ∈ {MT_Idle, 1HM_Equip, 1HM_Unequip, MLh_Idle, 1HM_Idle, SCAR_1hmReadyDummy}，data FNV ∈ 上述六值；出集 → drift 行 + C 规则排除）。

**下一步：Run 1/2 姿态采集**（K5-1..K5-8 逐字复用，K5-7 用本集合）：Run 1 = k5-inject 档（`76f2bebb…`）Save116 + panel 窗口一次；Run 2 = k5-source 档（`21bd938b…`）F7 20 s 窗口。

## 十九、C 分组跨侧配对资格账本（Track 2 收官交付）

键 = `data FNV`（资源身份）+ 裸名族；同名多实例按进程内 stable-id 消歧（本批两侧各一个 dummy 实例 + MT_Idle 各一实例，无同名并行实例）；IDUN 目击（候选 2、源 1）排除出配对样本、不进任何误差分布。

| 族 | 候选 FNV | 源 FNV | 交集 | 配对资格 |
| --- | --- | --- | --- | --- |
| MT_Idle | `F56EE150…` | `F56EE150…` | 非空 | **PAIRED** |
| 1HM_Equip | `12A77CD1…` | `12A77CD1…` | 非空 | **PAIRED** |
| 1HM_Unequip | `4DED5EAF…` | `4DED5EAF…` | 非空 | **PAIRED** |
| MLh_Idle | `DAD1F1C9…` | `DAD1F1C9…` | 非空 | **PAIRED** |
| 1HM_Idle | `C62C233B…` | `C62C233B…` | 非空 | **PAIRED** |
| SCAR_1hmReadyDummy | `8728A54A…` | `8728A54A…` | 非空 | **PAIRED** |

**裁定：六族全 PAIRED（预期达成）**——与 Track 1"C-only 仅 SCAR dummy 可配对"形成完整反转。K1-C4 NOT MATCHED 在 Track 2 环境下不再成立：两侧 poseLocal 可按"同一动画资源的两次采样"进入后续配对设计。

## 二十、Track 2 批次收官裁定

| 交付 | 状态 |
| --- | --- |
| 确定性资源条件（B） | **成立**：OAR 引擎停用（运行时证明 §15）、六族两侧同 FNV（§16 T2-C4） |
| census 重登记 | **完成**（Run 0a/0b：两侧 116 骨、四段/窗口齐全、missing=0） |
| 新档重验 | **完成**（T2-C5 逐字 = K2-C1；占位 esp 修复后 Save116 连续性保留） |
| 两侧完整姿态/身份证据 | **完成**（Run 1 候选 249 代 + Run 2 源 1065 apply，全 116 轨、双读全等、零丢失） |
| C 分组配对资格账本 | **完成**（§十九：六族全 PAIRED，IDUN=3 记账排除） |
| 层/混合资格转移声明 | **生效**（T2-C6 闭包 23/23 两次复验；K5-5 结论转移，缺项清单随移） |

**边界（不得外推）**：不产生 `tau_p/tau_r/tau_s/epsilon_t`；不做姿态等价裁定（配对/比较协议属门 4 完整冻结，本批数据是其输入材料）；不做同刻逐代配对（K3 收官裁定另立契约）；IDUN 瞬时不可读是有界伴生（equip 边界 2 条 + 源侧 1 条），不计入误差样本；Track 1 全部历史裁定（K1-C4 NOT MATCHED 等）保持原样，本批仅在其限定环境（OAR 停用新档）内建立新事实。

**下一阶段入口**：门 4 配对/比较协议设计（输入 = 本批两侧工件 + §十九 账本）与 CAL2 三进程协议预注册（独立推进）。
