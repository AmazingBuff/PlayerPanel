# 独立行为图与站立投影

[构造与清理](#audit22) · [临时投影](#projection) · [逐轨精度](#accuracy) · [生命周期](#g6) · [常驻图对照](#shadow) · [离线复验](#replay)

<a id="current-status"></a>

**可用范围**　AE 1.6.1170 的候选图能在暂停期间步进，特定输入可使相位与稳定片段族跟随来源。严格的逐轨精度检验失败，后续在明确例外下验收。未证明可替代 OAR 播放器、销毁已装载候选或在任意骨架上复现全身运动。

日志编号见[逐份读数](log-index.tsv)。历史操作步骤与旧判据按[恢复说明](README.md#archive)查看。新工作按[分段验收](native-animation-query-feasibility.md)判断。3B 原生预测（63595）在独立私有壳上的最新进展：**v248（[C-3B-WREF v1](diagnostics/native-query-v248-contract-20261227/README.md)，[归档](diagnostics/native-query-v248-20261227/README.md)，代码 `c3eb773`）上机 `PASS (C-3B-WREF v1)`**——在去面板化输入（固定意图 `Unequip` + 动作前 `previous_hands` 的 `GraphHandType` 图码 `(1,9)`）下，探索轮 2 次非暂停主动收鞘 W1 与 2 次开包 `Unequip` 预测的原始 `.hkx`（`Animations\1HM_Unequip.hkx`）与播放方向（`+1.0`）一致并与 P 三方一致；L1 监控快照零变化（3/3 `equal=true`），路径索引耗时由 v247 的 38–49 s 降至 **4.2–6.3 ms**（单次预测总耗时 0.017–0.344 s）。**v249（[C-3B-SIGNOFF v1](diagnostics/native-query-v249-contract-20261227/README.md)，[归档](diagnostics/native-query-v249-20261227/README.md)，代码 `7a3942a`）已对声明方向 `DIR-UNEQUIP-M2` 完成正式签收：`PASS (DIR-UNEQUIP-M2, C-3B-SIGNOFF v1)`**——1 次 N0 无查询对照冷启动（0 预测调用）+ 3 次独立 SIGNOFF 冷启动（每次 2/2/3 个有效窗口，每窗口同一冻结期 3 个全新私有壳 trial）全部通过：21 次声明 `Unequip` 预测全部三 trial 严格一致地返回 `Animations\1HM_Unequip.hkx`（`playbackSpeed=+1.0`）并与非暂停主动收鞘 W1 一致；33/33 `snapshot` 满足 `equal=true changed=none` 及新增 `oar-active-paths-equal=true active-node-ids-equal=true`，0 `refused` / `circuit-open`。**边界**：这仅是站立非潜行右剑(1)+左法术(9) `Unequip` 的方向级过渡选片签收，**不是 M2 整段无私有图替代、不是全范围 3B 替代私有图**（M2 S1 待机与阶段 4 播放交接、2a–2d 手型/潜行泛化矩阵、3B 侧 OAR 条件求值与阶段 5/6 移除复测仍开放）。

<a id="audit22"></a>
<a id="audit27"></a>
<a id="audit32"></a>

## 构造与清理

适用 AE 1.6.1170。地址身份与校验见 [asset](../asset/README.md) 和[原生驱动层调用点](native-animation-query-feasibility.md#sites)。下面只列可用于维护的结论。完整 32 轮反汇编、字段偏移、反例和复现命令保存在[原审计](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/behavior-graph-construction-audit.md)，本地可用 `git show 13f5832:docs/behavior-graph-construction-audit.md`。

| 审计阶段 | 已核对的边界 |
| --- | --- |
| 所有权与装载 | 空壳 63555 与项目装载 63585 是不同阶段。冷壳、活动实例和已装载保留候选的清理不可互换。v3、v153 的崩溃限制继续有效 |
| 激活与更新 | 58315 构造上下文。角色图槽 6 在此镜像为 58330，满足条件才调用 58377，面板投影直接调内层。旧探针标签不证明内部派发成功 |
| 管线与显示 | 63602 的实参角色不同。投影的空壳与目标分离，更新和采样分别核对 63587、63581。对冒充实际角色的壳数据不能推断世界姿态相等 |
| 变量写入 | 按名 setter 能写不代表它是唯一来源。装备类型、持出状态、历史类型和图反馈有不同寿命 |
| 采集 | 旧 detour 参数槽问题影响 G4 正控，v69 后重跑。63856 是场景应用入口，区分采样入口、应用完成和实际可见帧。按同代、有效轨数与容量限定比较 |

`63374 → 63595 → 63859 → 65232 / 65237` 按事件访问图，适配器决定输出。32 字节预测记录不能当作骨骼数组。调用前先核对[原生查询的 ABI 限制](native-animation-query-feasibility.md#driver)。

<a id="projection"></a>

## 临时图怎样选片

[站立投影](../src/animation/behavior_graph/panel_clip_projection.cpp)只在当前调用内构建、派发、推进三步和清理。预置和采集分开，按激活时机取得候选。多个最浅节点同名时保留基名并丢弃有歧义的时钟，不同名时回退。清理后检查来源，后续播放由[面板控制器](animation.md)负责。`10→1` 和 `12→0` 可以是正常完成，旧日志的 rolled-back 标签不能单独判负。

| 失败表现 | 证据与修正 |
| --- | --- |
| 枚举有名字，派发没取到 | L146–161 与历史记录中，v138f 遍历中断，v153 冷图拆除崩溃。v156 才跑完链路。v159 派发当时有剑，尾部已丢失。v160 起在派发时捕获，v165 画面对只是回退命中 |
| 写入成功，片段仍不符 | v166–197 曾混读模板、子图和根图值表。子图局部表为空不能推出无输入。根图过滤漏子图，600 ms 快照也可能过早。v196 放宽过滤后才读到完整顺序 |
| 状态复位或候选被滤掉 | L175–182 的钉锤 4/4 与 4/0 都回退。v200/201 首步 same-instance-wrote，v202 让 63602 使用独立空壳后保住状态 10，仍无片段。v204 放行单次和循环两种模式才得到 1/1、5/5 个基名 |
| 模式或槽号推断错误 | `Mac_Equip` 的 mode=1 来自作者资产。按运行时名字和对象身份确认 `Weap_Equip_MSG`，其 13 槽由右手类型选择，槽 4 是 MacEquipMSG，下一层再看左手。不能依赖转储路径名。见[槽位原表](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/diagnostics/panel-equip-ab-20261208/weap-equip-msg-slots.md) |

## G1–G4　构造、驱动与隔离

早期实验在暂停中手动推进第二个 Actor 达 3360 帧，绑定有变化，但换装、释放和姿态一致性都未验证。AFP1e 的 poseLocal 按名命中 109/109，boneNodes 只有 50/106。当前面板使用场景副本，不创建第二个 Actor。

| 阶段 | 判断依据 | 有效结论 |
| --- | --- | --- |
| G1 · L002–007 | 先分别验空壳配对释放、项目装载和已装载图拆除。前两次拒绝后 v3 装载成功，但拆除崩溃。v4 保留候选，源对照无漂移 | 只允许已验的保留策略。v35 的 registry 计数解释撤回，不据此释放或判定无泄漏 |
| G2 · L008–047 | 对比 0/60/120 步哈希与显示期间语义变化。早期输出缺失或恒定，v8e 事件可达仍未产生运动。v20a 后观察到三个不同哈希 | [v33](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/diagnostics/CharacterPanel-g2v33-display-session-20261028-2228.log#L242) 语义变化 120/120，实际映射 109/116。v34 验证重开、F7、重置与读档回退。哈希变化不能单独证明显示 |
| G3 · L048–056 | v37/v38 预算耗尽。v41 的 index 113 给出 0→10→1→12→0。事件和写入捕获曾为零，S3 到第 120 步仍为 1。S4/S5 变量写入无效 | S6 与 F 卸装走 12→0，验证相位顺序。旧零计数不证明世界无事件 |
| G4 · L057–065 | A4 的 72 次 numeric 全为 type 0，B 的同族对照稳定。早期计数有参数槽问题，v69 双派发正控 64/64，源事件和丢失均为 0 | 仅覆盖已监测路径。不能推广至随机历史、共享回调或所有第三方条件 |

<a id="g2-v20-generation-entry"></a>

**故障样本**　L037–038 的 v6 在激活附近中断，L040–043 的 v8/v8b 事件名扫描崩溃，L020–021 的 v20 输出观察崩溃。后续改用图自身事件表与经验证的观察链。L092、095、116 的采样中断独立保留。不得把崩溃轮短日志的零错误行当作成功。参见[原生边界](#audit22)。

<a id="c-g5-cal-v1"></a>
<a id="c-g5-cal-a-run1-20261111"></a>

## G5　采样与资源资格

| 日志 | 判据与结果 |
| --- | --- |
| L079–085 · E1 | 区分插件路径、世界引擎和真正完成点。v71 的 424 次 pinned completion 全配对，transport 完整。967 个采样入口配对是另一计数 |
| L086–102 · E2 | v84/85 有丢行。v97/a 检查数为零，v97b/c 稳定但相等数为 0/1167、0/894，v97d 才有 B3 稳定且 B4 相等 739/739。后续 906 帧对照支持已采位置 |
| L103–111 · E3/E4 | 输入序数对照 2/2，完整源快照含 116 轨。第三轮 4 个快照、88 行时钟，不能用按稀疏样本算的变化率推断播放速度 |
| L068–073、112–114 · 初态 | D1/D2 未命中预期族，D3 补分支输入才得到 1HM，v96a 卸下延至 129 步。23/23 行为闭包与 14/14 实测 FNV 可定位。v102 的 31 槽和 9 条穿戴仅针对当次角色 |
| L115–125 · K3–K6 | 候选 249 条。v99a 容量 1024、写失败 26，v99b 源 1151 条无溢出。Track 1 候选 249、源 906，OAR 资源未对齐。Track 2 排除占位资源，按 data FNV 对齐六族，资格批次 249/1065，身份失败各 2/1 单列 |
| L066–067、074–076 · 校准 | 离线 A 三轮各 120 分量。控制 B1 逐位失败，B2 的 8910 分量在量化界内。CAL2 三进程各 121 代，三对分别 119790/119790 逐位一致。仅限控制数据 |

冻结门 4 使用 [99 主轨与 17 附加轨](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/diagnostics/g5-g4-cov-20261115/coverage.json)。时间界 0.0333960 秒，平移、旋转和缩放界分别为 0.000476592、6.03341e-8、0.00000386264。附加轨只描述。预演 247 对不等于正式样本。

<a id="accuracy"></a>

## G5　精度、归因与最终裁定

| 批次 | 有效样本 | 平移 / 旋转 / 缩放超差次数 | 裁定 |
| --- | --- | --- | --- |
| [v103 原门 5](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/diagnostics/g5-gate5-20261116/formal/gate4-pair-summary.txt) | 候选 249、源 849，各排除 1 个 IDUN。248 对，12 边缘对，0 缺伙伴。装备锚点 97 对预期 96，保留偏差 | 3826 / 16755 / 352 | G4P-7 失败 |
| [v122 冻结容差复验](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/diagnostics/g5-ver-formal-20261122/verdict/gate5-ver-summary.txt) | 249 个候选记录，取 29 个端点，排除 2 对后计 27 对 | 117 / 1278 / 0 | 严格精度仍失败 |
| [同一批次逐轨界](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/diagnostics/g5-tol-contract-20261122/verdict/gate5-ver-summary.txt) | 同 27 对。采用源对源噪声界，声明项另列 | 0 / 28 / 0 | [有界签收](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/diagnostics/g5-tol-contract-20261122/README.md)。28 笔旋转超差仍存在，涉及 9 轨，最高约 17.41° |

- **状态假设**　历史报告中 v106 复制 116/116 轨仍被首帧覆盖。v107/108 的节点前缀没有随组内姿态变化的字段。v109 的 12 次子对象扫描无发现且缺逐代行。只能排除这些读法。
- **过渡探针 L168–173**　v110 的 249 条头均带 0x0002，v111 的 747 条中仍有 72 条，v112 后 747 条清零。10→1 相关性成立。v113 排除 modifier 解释，v114 的 114 条 BFR 非空，v115 父链 26/26 可读，未见 State3 进入活动链。
- **时钟与混合 L163–167**　每轮 50 个目标记录。取样姿态不等于单 clip，单片段权重恒定。窄扫贴边无结论，v120 宽扫解释装备前 12 帧为约 0.2 秒的线性混合，每次增加 1/11。源侧过渡曲线不同。离线删除首 12 对后仍有 236 对，超差 3012 / 15805 / 0，不能为消除超差任意删帧。
- **L077–078、L174**　肩链受来源 WeaponAdjustment 影响，MLh 分支缺失与附件定位另计。t11、t56/57 及手指例外按已登记机制接受。旧报告的 244/272 分类与超差次数口径不同，不能当作逐帧通过率。K5-5 分通道权重及跨骨架等价仍未证实。

<a id="g6"></a>

## G6　生命周期与稳定状态

| 日志 | 验证结果 |
| --- | --- |
| L126–127 | 按历史登记 S1–S5 有界通过，包括关闭、重捕获和读档拒绝。读档后 unbound-retained 属已知限制。同 controller 来源更换、frozen-only 两类未触达 |
| L128 | 变量写成功，12 个快照均未跟随，写后 120 步不变。仅同步变量失败 |
| L129–131 | 世界侧记录拔出、收回首事件。加入 WeapEquip 与 Unequip 后两稳定域对齐，旧域退出 |
| L132 | 8 次同步，四种实际事件加三次无派发。加入 MagicForceEquipRight 和 WeapOutRightReplaceForceEquip 后，收鞘、持武器和魔法三域的归一化片段族一致。9 次 DAC 恢复匹配 |

这些结果不证明暂停时世界手型及时更新，也不证明 OAR 替换、逐骨混合和资源回收等价。现有 1 张装载候选保留、普通副本累计停放是两项不同的生命周期成本。

<a id="shadow"></a>

## 常驻图并行验证

v234 已实现并行记录，03/04 的同环境实机对照仍待做。`DisplayPose` 曾绕过 OAR，所以常驻图只随已接受且身份有效的请求推进，不能接管画面。它不保留临时图指针。删除临时图的清理调用不能获得安全的常驻图。

1. 按[测试配置](testing.md#profiles)每组冷启动，保持同一 DLL、存档和 OAR。02 关闭独立图，03 启用 inject、DisplayStep 和两项 CandidateDomain 开关，04 仅在 03 基础上开启 `DisplayShadow`。三组均关闭 `DisplayPose`、SourceTimeline 和两项全局探针。
2. 空手开包，分别装卸单手剑、弓、弩、法杖，每步稳定后再等 3 秒。02 与 03 比较首次加载成本，03 与 04 比较逐帧开销。inject 首开已有一次派发与独立 120 步初始化。域同步每进程上限 32 次。
3. 查 `phase=end` 中 constructed、loaded、assembly、separated、source-stable、retained 全为 true。按 actor、request、view 分组，04 需有 `ANIMATION SHADOW`、`applied=false`、`source-drift=none`，且面板仍有正常选片、注释和待机边界。每个视图最多 120 个 1/60 秒步长，每次绘制最多 6 步。停止、拒绝、截断和同步禁用单列。
4. 另测取弩中途换剑、面板内 F7 重捕、关包走动再开、读档。旧请求应停止，读档拒绝旧候选后面板仍可用。若源图身份或姿态漂移，停止该进程实验，按[隔离条例](testing.md#probe-isolation)保存证据。

`clips` 最多列 8 个活动条目。域旧先查事件，基名不同查手位，替换不同查绑定寿命。禁止改共享表。`joint-deltas` 是双手、WEAPON 和 SHIELD 的局部平移与旋转差。`missing` 表示无法比较，同帧差值未经相位对齐，不计入 G5。

<a id="replay"></a>

## 离线复验

当前 K5 采样仍可用 [k5_reconcile](../tools/k5_reconcile.py) 核对登记的资源身份、[gate4_pair](../tools/gate4_pair.py) 配对、[gate5_ver](../tools/gate5_ver.py) 检查端点精度。资源集合和容差只适用于对应的登记批次。姿态分量、填充和日志格式由[姿态测试](../tests/behavior_graph_pose_content_test.cpp)直接验证。

旧版校准脚本、固定的 v104 数据和阶段分析工具已随原件归档。复现时先[恢复 4bddf1d 的 docs 和 tools](README.md#archive)，使用同版路径。若需要校准 A 的 C++ 采集程序，同步提取该提交的 tests 和 src。以下命令从当前仓库根执行。

```powershell
python -X utf8 -B build/docs-4bddf1d/docs/diagnostics/g5-transition-window-rejudge-20261121/rejudge.py
python -X utf8 -B build/docs-4bddf1d/docs/diagnostics/g5-tol-contract-20261122/measure_null.py
```

历史复核以同一组 v122 输入分别使用冻结容差和逐轨容差运行 `tools/gate5_ver.py`。两组 summary 和 detail 均逐字节匹配存档。退出码为零只代表计算完成，判定见[超差次数和例外范围](#accuracy)。
