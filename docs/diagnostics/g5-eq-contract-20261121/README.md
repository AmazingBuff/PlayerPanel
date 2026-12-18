# C-G5-EQ v1：正式姿态对照的声明差异契约（C′/B，2026-11-21 预注册）

> **状态**：判据契约，预注册定稿；**不授权任何实现、构建、部署或上机**。消费方 = G5 新正式验证协议（联合验收 → 独立校准 → 协议冻结之后）。对应诊断：[C-G5-TRANS §八](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/g5-transition-window.md)（离线拆分）、[C-G5-CHAIN v1](../g5-idle-chain-probe-20261121/README.md)（v121 探针 run1/run2 运行时归因）、[C-G5-E2-B](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/independent-behavior-graph.md#c-g5-e2-b)（源侧后处理三链：足/布料/手臂-挂点）。

## 范围

G5「完整姿态对照」的正式比较（G4P-7 于 2026-11-18 FAIL）已把超差归因为四个成分：A′ 过渡衰减尾（源侧语义未取证，**不在本契约**）、B 挂点槽位平移、C′ 右肩链旋转偏移、时钟阶梯（配对协议层）。本契约只预注册 **B 与 C′ 的声明差异集**（declared divergence set）、其**适用性判据**（每会话复测）与**等值主张的形状**；阈值归属独立校准（CAL），本契约不定任何数值容差。

## 一、问题

正式对照若把"候选 pose ≠ 源 pose"一律判 FAIL，则引擎层差异（武器握持校正、挂点定位）会永远判负，而它们不是候选回放语义的缺陷；反之若无预注册声明集，任何"豁免"都是事后放宽（反模式 13/15 的豁免形态）。契约要回答：**哪些轨、哪些通道、由什么机制、凭什么适用性判据，可以从等值主张中显式声明排除**——且声明集封闭、扩充必须走新契约。

## 二、证据基础（先于契约定稿，防反模式 12）

| # | 证据 | 来源 | 状态 |
| --- | --- | --- | --- |
| EV-1 | 离线拆分：E_p 恒定子组 = t60–66 七条武器槽挂点（spread ≈1e-5，236/236 对）；E_r 尖峰三分类（equip 过渡尾 / unequip 持续右臂差 / idle 稳定右肩差） | C-G5-TRANS §八.1 + [逐轨落名](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/diagnostics/g5-bone-name-mapping-20261121/README.md) | 闭环 |
| EV-2 | 源图 pose 对**自身** MT_Idle 采样：身体/头/脊/双臂/Weapon 逐位一致，**唯 t60 Quiver dpos=4.1958 且旋转逐位同**；t6（L Thigh）2.19° 腿部独有偏差 | C-G5-CHAIN run1 §八 | 闭环（单状态） |
| EV-3 | 源图 pose 对**自身** 1HM_Idle 采样（持武器 idle）：t30/31/58/59/45 = 10.2–10.3 / 29.6–30.0 / 17.0–17.5 / 8.5–8.6 / 6.4–6.6°，跨两冻结时刻稳定；t32/56/57/39/43 **逐位 0**；t38（62.9°）/t6（11.6–15.3°）/t25（9.5°）＝MLh 分支混合贡献 | C-G5-CHAIN run2 §9.1 | 闭环 |
| EV-4 | census 名集差：`WeaponAdjustment_OffsetAnimationGen` + MLh/魔法分支 21 节点**仅源图** activeNodes；候选克隆无 | C-G5-CHAIN run2 §9.2 | 闭环 |
| EV-5 | gate-5 离线 cand-vs-src 常量 = EV-3 同值（t31 30.3/29.6、t58 17.3/17.0、t30 10.2/10.2、t59 8.5/8.5、t45 6.4/6.6） | C-G5-TRANS §八.1 × EV-3 | 咬合 |
| EV-6 | 源侧后处理三链（足/布料/手臂-挂点）先于本契约独立成立；B3/B4 证源图 58423→63856 管线内部一致 | C-G5-E2-B、B3/B4 PASS | 闭环 |

EV-3 + EV-4 + EV-5 三链咬合 ⇒ C′ 机制归因闭环；EV-2 ⇒ B 机制方向（**源侧相对 authored 数据**的恒定平移，非候选缺陷）。

## 三、声明差异集（预注册，封闭；扩充必须另立契约）

| # | 轨集 | 通道 | 机制（在场条件） | 声明内容 |
| --- | --- | --- | --- | --- |
| **EQ-DECL-1** | t30（RClv）、t31（RUar）、t58（RUt1）、t59（RUt2）、t45（R Pauldron） | **rotation**；t45 另含 translation | 源图 `WeaponAdjustment_OffsetAnimationGen`（仅源图 activeNodes；持武器状态在场） | 候选↔源在该五轨的旋转差**不进入 FAIL 计数**；其逐会话实测值必须记录并与本表基准量级比对 |
| **EQ-DECL-2** | t60–66（Quiver、WeaponAxe、WeaponBack、WeaponBow、WeaponDagger、WeaponMace、WeaponSword） | **translation**（rotation 逐位等值主张保留） | 源侧引擎挂点定位（源 pose 对自身采样恒定平移偏移） | 同上，仅平移分量 |

**封闭性**：轨集、通道、机制三者一一绑定。t45 双通道归属 EQ-DECL-1（同机制）。t44（L Pauldron）、手指微差（~0.8–3.7°）、C″（unequip 段持续右臂差）、A′（过渡尾）**均不在声明集**——它们是 residual（见 §六）。

**基准值性质**：§二 EV-2/EV-3 的常量是**该会话/该装备/该状态的实测基准**，契约不把它们冻结为普适值；正式验证每会话重测并报告，量级显著偏离（机制证据冲突）触发 §六停点。

## 四、适用性判据（每个正式验证会话先复测，任一失败 ⇒ 声明集不适用）

| # | 判据 | 通过条件 | 测量点 |
| --- | --- | --- | --- |
| **EQ-C1 状态同域** | 两侧行为分支/家族集一致；census 名集差 ⊆ 声明机制的节点集（EQ-DECL-1 ⇒ WeaponAdjustment 节点 + 其宿主链；MLh 分支差 ⇒ 见 EQ-C1a） | run1 的状态失配形态（分支滞留/缺失）即 INVALID | 复用 C-G5-CHAIN census（IDLE CHAIN CENSUS 模式） |
| **EQ-C1a MLh 分支** | 两侧 mlh 家族集必须一致；不一致时该会话对 L Hand/腿/脊**不豁免**——这是克隆收敛缺口（G6），判 FAIL 且记录，不是声明差异 | 家族集逐项一致 | K5/家族对照 + census |
| **EQ-C2 机制在场（C′）** | 源 pose 对源自身贡献 clip 采样在 EQ-DECL-1 五轨 ≥ 现场重测基准（徒手状态源侧逐位一致 ⇒ DECL-1 不适用，自动收窄） | C-G5-CHAIN run2 三方对照模式 | IDLE CHAIN 采样对照 |
| **EQ-C3 候选忠实（B/C′ 无同向偏移）** | 候选 pose 对候选自身贡献采样在 DECL-1/DECL-2 轨集无机制性偏移（已测状态界 ≤1.1°；正式阈值归 CAL） | 同上 | 同上 |
| **EQ-C4 节点在场性** | census 确认 `WeaponAdjustment_OffsetAnimationGen` 仅源侧且 active（持武器状态） | census 行差 | 同上 |
| **EQ-C5 无新恒差** | 声明集之外**不得**出现新的逐对恒定偏差（含 t44、手指、unequip 域） | 出现 ⇒ 契约对该会话不适用，回评审 | 正式明细逐轨归因（rejudge 模式） |

## 五、等值主张形状与阈值归属

1. **等值主张**：除 EQ-DECL-1/2 外，候选↔源逐分量等值（轨集 = 99 主轨 − 5 − 7 = **87 条主轨全通道** + DECL-1 五轨的 translation（t45 除外）+ DECL-2 七轨的 rotation）。
2. **阈值归属**：正式阈值得自 CAL 的 N/Q 推导与独立校准，**本契约不定任何数值容差**；既有 `tau_p/tau_r/tau_s`（门 4 冻结）不改、不放宽；新正式验证若采用新阈值，必须走 CAL 契约，不得引用本契约放权。
3. **测量形状**：EQ-C2/C3 要求"每侧对自身贡献 clip 采样"的三方对照——C-G5-CHAIN 的 IDLE CHAIN 模式已验证可行（v121）；扩展到完整回放序列属新仪器工作，**本契约不授权实现**（见 §八）。
4. **A′（过渡尾）**：等值主张在装备/卸下命令过渡窗的处置（排除窗界或显式建模 `w=k/11`）仍待 [C-G5-TRANS §八.3/§八.6](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/g5-transition-window.md) 源侧语义取证；本契约不预注册任何过渡窗豁免。

## 六、residual（不豁免、逐会话必须如实计 FAIL）

| 项 | 现状 | 去向 |
| --- | --- | --- |
| t44（L Pauldron）恒定平移（gate-5 E_p 211/236） | 未归因到节点级 | EQ-C5 监视；若正式验证确认恒差 → 回评审另立声明 |
| 手指微差（~0.8–3.7° varying） | 疑似握持层但未定名 | 同上 |
| C″（unequip 域右臂差 84/129 对、衰减） | 疑似 WeaponAdjustment 衰减但节点级未证 | 同上 |
| MLh 分支缺失（克隆） | 克隆收敛缺口（G6 证据三连之一） | G6 修复项；对照会话中按 EQ-C1a 判 FAIL |
| 时钟阶梯 | 候选 0.05s 步进 vs 源连续 | 配对协议层处置（E3/CAL 既有范围），不入相等性契约 |

## 七、停点与回传

出现下列任一，停止并保留原始记录回评审：声明集外恒差（EQ-C5）、机制证据冲突（EQ-C2 基准量级显著偏离且方向改变）、状态失配（EQ-C1/C1a）、节点在场性翻转（EQ-C4：克隆出现 WeaponAdjustment 或源侧消失）、非有限值/读取失败影响判据覆盖。**不得**：事后扩轨集、把 residual 升格为豁免、以单会话零计数扩大声明、改写历史裁定。回传：每会话 census 差集、三方对照逐轨表、DECL 集逐轨实测值、声明集内/外超差计数、匹配 DLL/PDB/INI 身份与完整日志。

## 八、实现影响面（评审用，本节不授权实现）

- EQ-C2/C3/C4 的会话复测可复用 v121 的 IDLE CHAIN 探针（已部署、INI 键 `IdleChainProbe`），无需新 detour；扩展到完整回放序列（逐步三方对照）需新探针契约，另行评审。
- 正式验证协议需在批次清单中加入：census 差集核对（EQ-C1/C1a/C4）、三方对照快照（EQ-C2/C3）、逐轨归因复核（EQ-C5）。
- 本契约不新增任何 INI 键、不改 CPK5/CPK5S 布局、不改既有冻结判据。

## 九、边界

- 单运行时 AE 1.6.1170、`AE-Track2`、DefaultFemale 骨架、单存档族；轨索引绑定该骨架（bone-map.json），换骨架须重解析轨集。
- EV-2/3 的基准值来自 2 个状态（MT idle / 1hm idle）× 1 装备族；其它武器类型/左手配置的 DECL 常量未测，正式验证按会话重测。
- 本契约不证明候选↔源整体姿态等价、不关闭 G5、不关闭 K1/K2/K3/K5-5/K6、不构成任何 PASS。
