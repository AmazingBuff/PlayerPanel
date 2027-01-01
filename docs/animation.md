# 面板动画

**feature/mt-idle-only 分支** 只循环待机，不播放装备过渡。旧 INI 的 `equipment` 设置不会恢复过渡。当前实现在循环边界向 OAR 求值，不再镜像来源角色图中已经激活的 clip；下文“主线历史记录”起保留清理前提交 `a02331e` 的行为供对照。

## 当前显示路径

1. **真实 OAR 查询。** [查询闭包](../src/animation/oar/hooks.cpp)在 `kPostPostLoad` 安装条件、Numeric 值、条件集与 replacement 求值钩子。安装前核对 OAR DLL 的 PE timestamp、`SizeOfImage`、PDB GUID/age、`Evaluate` 与 `NumericValue::GetValue` 入口前缀，以及 14 个查询函数的 RVA 与前缀；只接受 profile `3.1.6` 与 `3.2.1`。版本或任一前缀不符时关闭查询并回退基础动作。查询只包装当前来源 Actor 与临时 `PreviewClip`，世界侧求值原样透传；第三方 provider、未知或尚未验证的 condition 会被保守拒绝并写入诊断。纯火把的主体与左臂两次查询都使用线程局部覆盖，让 OAR 看到“右手为空、左手实际火把、`WeaponDrawn=0`”；覆盖不修改来源角色，也不影响世界侧求值。

2. **待机上下文。** [控制器](../src/animation/controller.cpp)只按左手是否装备 `TESObjectLIGH` 区分上下文：

| 上下文 | 主体层 | 左臂层 |
| --- | --- | --- |
| 无火把 | OAR `MT_Idle` | 无 |
| 左手火把（任意实际右手装备） | OAR `MT_Idle` replacement；无替换或查询失败时回退基础 `MT_Idle` | OAR `TOR_Idle` replacement；无替换或查询失败时回退基础 `TOR_Idle` |

   面板中右手武器、法杖、法术或盾牌都只影响已背挂或隐藏的模型，不参与动作上下文。左火把时不再分类实际右手，也不调用 `1hm_idle`、法杖或 `Tor_1HMPose` 路径。主体只查询 `MT_Idle`，左臂只查询 `TOR_Idle`；基础回退也各自保持同家族，不能把 `TOR_Idle` 当作整身动作或把 `MT_Idle` replacement 当作完整火把姿态。基础动作扫描仍排除 OAR/DAR 条件目录。

3. **每轮边界重查与变体。** 主体与左臂各自维护独立时钟、播放时长和边界计数。跨过任一层末尾时，控制器先对旧 `clip_key` 执行条件与变体的 loop reset，再重新调用 OAR 求值条件、优先级与随机/序列变体；纯火把的每次主体/左臂重查都重新携带右手空覆盖。仅在结果真正被接受时执行变体 `commit`，失败或取消不消耗 PlayOnce。身份由层角色、家族、base/实际 index、replacement/clip key 和规范化路径共同决定：身份相同则保留回绕后的播放秒数，身份不同则在旧 active 继续显示期间异步加载新资源，就绪后再提升。若加载期间还有边界到来，该边界记为 debt，待 pending 提升或取消后按原上下文补查；上下文已经变化时丢弃旧 debt。

4. **姿态合成与混合。** [姿态底层](../src/animation/pose.h)以 `e_full_body` 铺入主体姿态，再用 `e_left_arm` 覆盖左臂；左臂 mask 只接受 `NPC L ` 前缀且名称含 `Clavicle`、`UpperArm`、`Forearm`、`Hand` 或 `Finger` 的骨骼，不写躯干和右臂。旧 active 成为 outgoing 后继续按自己的时钟采样，与新 active 在 0.3 秒内按骨骼做短弧四元数 nlerp，并对平移、缩放线性插值；完成后释放 outgoing。进入火把时若主体仍是同一 `MT_Idle` 选片，主体资源与播放时间直接复用，只让 `TOR_Idle` 左臂层淡入；卸下火把时左臂淡出并清除，主体继续同一时钟。[轨道采样](../src/animation/clip.cpp)保留节点缩放，校准固定采样第零帧，播放不向玩家派发事件。

5. **加载、回退与生命周期。** replacement 的绑定不合格或两秒内未就绪时，有限回退到同次查询的基础动作；纯火把主体的失败链为 `MT replacement → 基础 MT`，左臂为 `TOR replacement → 基础 TOR`。左臂回退耗尽时丢弃该层并保留主体，不把整身切换到 `TOR_Idle`。装备组装连续四次采样稳定后刷新副本与挂点；换装或 handover 仅在主体身份实际变化、发生 body fallback 或 behavior graph 恢复时重新校准，仅新增或清除左臂层不触发重居中。纯火把下只更换右手武器/法杖时上下文仍是 `torch-only` 且主体/左臂身份不变，因此只刷新模型和挂点，继续当前动作与时钟。`retarget` 会清掉旧场景树节点并重绑 active/pending/outgoing，保留各层时钟。行为图指针变化时保存原请求并在来源恢复后自动重发。缺少挂点的武器隐藏。

6. **`IdleTime` 预览语义。** 面板用独立的 `panel-session` 待机秒数回答 OAR `IdleTime`，不读取也不写入来源角色在 OAR 内部的 reference 状态。首次打开或新引用从 0 开始；同一引用的换装、刷新与源图恢复保留计时；移动、攻击、格挡、拔武器状态下的施法/法杖 `iState == 10`、`IsShouting` 会清零。纯火把上下文忽略真实右手法杖/施法信号，避免右手装备通过 reset 间接改变选片。面板位于暂停界面时仍随面板帧累计，以便 `Idle_Base_Delay` 与 `Rain_Shelter` 等阈值在面板会话内推进。缺失或不支持的条件保持保守拒绝。

离线覆盖见[上机与离线测试](testing.md#mt-idle-tests)：七项独立测试中的 `oar_query_logic_test` 覆盖 profile 拒绝、右手空覆盖、条件白名单、`IdleTime`、共享变体 scope 与 base fallback；`pose_layer_test` 覆盖左臂 mask、主体/左臂合成、卸层与短弧混合。

<a id="facegen"></a>

## 面板表情调查

目标是在世界暂停时让副本独立眨眼、改变视线和表情，保留原角色的脸型与贴图。先验证一次可逆的双眼眨眼。已完成基础头模的离线眨眼验证，尚未添加运行时读写。

### 运行时优先复用引擎 FaceGen

首要验证是暂停时能否仅向独立副本提供经过的时间，由引擎自行决定眨眼阶段、视线、表情过渡并完成网格更新。面板负责实例生命周期、时间输入和绘制。下文自制时间轴与 TRI 计算仅用于离线对照，不接入插件。若证实某一阶段必须依赖真实 Actor，先记录依赖及可分离范围，再决定是否补充输入。

1. **确认状态归属**。对比 [MiddleHighProcessData](../extern/CommonLibSSE/include/RE/M/MiddleHighProcessData.h#L192) 的 `faceAnimationData`、源面部节点和副本节点的 `animationData`。先查 getter 是否懒初始化，避免观察时改动玩家。单个关键帧的 Clone 不能证明整个动画状态独立。
2. **区分驱动与应用**。追踪谁推进 `eyesBlinkingStage/Timer`，谁更新最终 `modifier3`，谁把结果应用到网格。重点检查 26985 是否只消费已有结果。若遇到外部调用，继续核对该函数及其时间来源。关键帧插值和表情覆盖都不能单独证明自动眨眼可用。
3. **最小实机验收**。在确认副本可独立写入后，对照冻结和正常面板时间。不给人工眨眼权重，观察完整的自然闭合与睁开，核对源角色保持冻结、同帧校准不重复推进、关包后无残留。眨眼、视线、情绪分别判定。

### 离线眨眼验证

[独立计算](../tests/expression/blink.h)与[测试](../tests/expression_test.cpp)只接受已验证格式的 FRTRI003 三角网格、密集差量和完整的 `BlinkLeft`、`BlinkRight` 通道。默认只读入这两个通道，跳过 `_alt`，也可显式请求其他具名差量。当前输出是头部网格位置，不包含眼球、独立睫毛、覆盖层、法线重建或游戏提交。

计算采用固定捕获顶点，加上左右眼各自的「目标权重减捕获权重」乘以对应差量。这样保留捕获时已有的脸型和其他线性表情。前提是顶点顺序相同，且掌握实际已烘焙到捕获顶点的权重。未知时不能假定为零。测试曲线使用 70 ms 闭合、20 ms 保持、110 ms 睁开，采用平滑插值，未标定原生时间。

| 本地基础 TRI | 顶点数 | 双眼权重为 1 时最大位移（模型单位） |
| --- | ---: | ---: |
| UBE U07 女 | 11498 | 0.67780 |
| 原版女样本 | 996 | 0.71135 |
| 男头样本 | 898 | 0.53634 |
| High Poly Head 1.4 女 | 3832 | 0.71135 |
| High Poly Head 1.4 男 | 3598 | 0.53633 |

- 0、35、80、145、200 ms 的 C++ 输出与独立 NumPy 解析计算逐点相同。五份样本均恢复初始顶点。另用 50% `MoodHappy` 合成输入，恢复后与该输入逐点相同。两份缺少标准通道对的扩展文件被拒绝。
- 模拟开包时左眼已闭合 50%、右眼 25%，直接从捕获点求全闭与从中性求全闭的最大坐标误差为 0.00000763。30、60、120、144 FPS 采样均达到 0.99 以上。30 FPS 可能跨过全闭平台。
- 按[构建指南](build.md)运行独立测试。可向 `expression_test.exe` 依次传入本地头部 TRI 和一个尚不存在的输出文件名，额外验证该样本并导出上述五帧。每帧按顶点顺序保存小端 float32 XYZ，无文件头。原始模型与导出数据保留在本地。

### NIF 与 TRI 部件联动验证

用 SkyrimFaceConverter 的 `extract` 读取中性 NIF，按顶点编号比较三角面集合（忽略面顺序与绕向），扣除整体平移后计算逐点距离。沿用该工具的头模标准，最大值不超过 NIF 包围盒对角线的 0.5%，均方根不超过 0.1%。这只验证基础资产的对应关系，不能拿捏脸后的顶点直接与中性头比距离。

| 部件 | 数量 | 结果 |
| --- | ---: | --- |
| UBE、原版和 HPH 头部 | 5 | 均通过。HPH 两个头的 Z 原点差约 120.34，必须保留 NIF 坐标，只加 TRI 差量 |
| UBE 眼球、外层、眼影、左右镜片及对应 Dummy | 7 | 均通过。眼球、外层和镜片的眨眼差量为零，但 LookLeft 有效。眼影随眨眼移动 |
| UBE 嘴部、HPH 男女眉毛 | 3 | 均通过。嘴部 Aah 最大位移约 0.632 |
| UBE 默认睫毛和 Zoe 睫毛 | 2 | 索引匹配，均方根分别为 0.18445% 和 0.15039%，超出头模阈值。只作离线观察，未批准运行时绑定 |

`UBE_AllRace.esp` 的 `00UBE_EyeLashesZoe` 确实使用 `EyeFemaleLashesZoe.nif` 和共用 `EyeFemaleLashes.tri`。以 NIF 为基准给头、睫毛和眼影施加同一眨眼权重，各自读取各自的差量。局部正交投影中，忽略睫毛和材质，眼球在头部前方的像素从 19,751 降到 9,773 再到 12（600×260，权重 0、0.5、1）。此指标仅描述一个视角的几何遮挡，不证明完全闭合、睫毛根部贴合或没有穿插。眼影网格与 RaceMenu 的 `Face [Ovl*]` 是不同对象，后者待实机核查。

每对部件对眨眼单独测试，再对实际包含的 `MoodHappy`、`BrowDownLeft`、`LookLeft`、`Aah` 分别和组合施加 0.5 权重。每段 21 帧，步长 10 ms。C++ 与 NumPy 逐坐标最大偏差 0.00000763，末帧恢复该段初始值。重复、缺失通道，顶点数不匹配和等顶点数错面表均被拒绝。测试覆盖线性组合，未验证游戏内权重规则。

复测时先按[离线检查](build.md)编译 `expression_test.exe`。使用 NumPy、SkyrimFaceConverter 和一对同源的单形状资产运行[部件对照](../tests/expression_mesh.py)。诊断输出 `POSITION_MISMATCH` 返回失败，即使差量计算正确也不放宽位置校验。

```powershell
python tests/expression_mesh.py ../SkyrimFaceConverter/build/release/skyrim-face.exe build/checks/expression_test.exe $nif $tri
```

下一步用真实角色捕获数据核对动态网格顶点顺序、睫毛与覆盖层绑定、原始表情权重和可写缓冲区归属。

### 独立待机表情时间轴

[时间轴](../tests/expression/timeline.h)按会话种子与累计可见秒数生成左右眼眨眼、水平及垂直视线、轻微微笑。每帧求一次目标，所有部件共用。暂停显示时保持累计值不变。换装和 F7 只更新网格与已知的捕获权重，继续用同一时刻采样。不能用循环回绕的身体片段时间作输入。归属未知的通道不能当成已知零值，缺少方向通道的部件不自动借用其他网格差量。

初始设计参数仅供离线评估。每 4 秒窗口随机安排一次 200 ms 眨眼。每 2 秒窗口选择新视线或回正，在 180 ms 内平滑过渡，水平上限 0.23、垂直上限 0.13。每 9 秒窗口安排一次轻微微笑，峰值 0.10–0.22。未使用语音或随机口型。

- [C++ 测试](../tests/expression_test.cpp)固定种子 42，分别用 30、60、120、144 FPS 采样 120 秒，各出现 30 次闭眼峰值（越过 0.96）。检查公共时刻完全相同、相反方向互斥、时间冻结和重采样一致，并用带残留表情的合成输入核对重新绑定。
- [部件对照](../tests/expression_mesh.py)对上述 17 对网格分别运行 10 秒、60 Hz 的时间轴，每组含首尾 601 个样本。五项输入权重跨部件一致，C++ 顶点与 NumPy 独立合成的最大坐标偏差 0.00000763。15 组通过位置校验，两组睫毛仍未通过。该数值只验证差量合成，未测量与游戏原生表情的相似度。
- 本地 UBE 几何预览按 30 FPS 输出头部、眼球、左右镜片和嘴部共五个部件。未加载透明材质或睫毛，不修改游戏角色。复测可按上一节命令运行，临时文件 `timeline.bin` 每帧先写五个小端 float32（左右眨眼、水平、垂直、微笑），后接目标 XYZ。
- 实机前仍需确认副本 FaceGen 数据归属、捕获权重和渲染提交时序。当前未接入插件运行路径。

### 当前数据路径

- [复制和审计](../src/character/scene_graph_capture.cpp)使用 `NiObject::Clone`。已核对动态网格的非空 `dynamicData` 起始地址与源侧不重复。捕获随后移除节点和着色器属性的控制器及碰撞，清空节点用户数据。没有检查 FaceGen 权重数组、模型内部引用或基准顶点的所有权。
- [v241 C 组日志](diagnostics/native-query-onsite-v241-20261223/CharacterPanel-M2-3a-v241-C-resource-run-20261223.log)中 21 次捕获均为 `shared-buffers=0`。两侧动态网格数量相同，10、11、12 个分别出现 6、7、8 次。UBE 头部、睫毛、眼球、眼影、嘴和 `Face [Ovl0]` 每次都有，额外覆盖层数量会变。按部件身份配对，不能使用固定序号。旧日志没有记录表情值和顶点变化。
- [场景刷新](../src/character/scene_graph.cpp)在常规帧用零时间和 `kDirty` 调用根节点 `UpdateDownwardPass`，校准也会调用。之后 [MT_Idle](../src/animation/clip.cpp) 写局部旋转和平移并重算世界变换。没有独立的面部时钟。不能由零时间推断引擎是否使用其他时钟，也不能由控制器被移除推断 FaceGen 一定停止。
- [面部节点](../extern/CommonLibSSE/include/RE/B/BSFaceGenNiNode.h)另持有 `animationData`、`lastTime` 和 Actor 句柄。节点重写复制和向下更新。即使节点地址不同，也要查 [关键帧](../extern/CommonLibSSE/include/RE/B/BSFaceGenAnimationData.h) 的 `values`、过渡目标、对话数据，以及 [模型](../extern/CommonLibSSE/include/RE/B/BSFaceGenModel.h) 的 `faceNode`、`faceShape` 是否还指向源侧。只读资源可共享，可写数据和回写目标必须独立。

### AE 1.6.1170 核查

仅适用于 [仓库镜像](../asset/README.md) SHA-256 `c434208894f07f604b852f29b8edc3a58c4de63de783373733e72b2b73f33be9`。下表按本地 Address Library、镜像虚表指针和 PE 展开信息交叉定位。范围为 RVA，含尾字节。尚未采集这些函数的运行时指令。

| 对象与虚表槽 | AE ID | 范围 | 要确认的问题 |
| --- | --- | --- | --- |
| Character / PlayerCharacter 0x63 | 40260 | 7277C0–7277E2 | 表情状态来自节点还是角色过程，是否存在延迟初始化 |
| Actor 0x63 | 37655 | 689080–689166 | 基类取值和初始化路径，仅在实际调用时纳入结论 |
| BSFaceGenKeyframeMultiple 0x05 | 26797 | 42A790–42A82C | Clone 的数组所有权和释放要求 |
| BSFaceGenKeyframeMultiple 0x0A | 26802 | 42AA80–42AC8B | TransitionUpdate 如何使用时间和目标关键帧 |
| BSFaceGenNiNode 0x17 | 26980 | 431E50–43201D | 新节点的动画数据、句柄、子节点怎样初始化 |
| BSFaceGenNiNode 0x2C | 26985 | 432230–432272 | 调用普通节点更新前后做什么，是否转交其他函数 |
| BSDynamicTriShape 0x17 | 70939 | D385B0–D38765 | 动态顶点缓冲区的复制和更新标记 |

`BSFaceGenAnimationData`、`BSFaceGenBaseMorphExtraData` 与 `NiObject` 的 0x17 槽都指向 AE 70180，RVA D17D80。[CommonLib 对基类的声明](../extern/CommonLibSSE/include/RE/N/NiObject.h)返回自身。存在共享风险，仍需查 26980 是否另行构造或清空数据。

沿用[非侵入式 WinDbg 步骤](testing.md#windbg)核对进程、版本和哈希，只执行下列本轮命令。结束后单独执行 `qd`，检查游戏恢复。此轮不需要旧动作探针。

```text
.logopen /t C:\PPTrace\PlayerPanel-FaceGen-AE1170.txt
.expr /s masm
lmvm SkyrimSE
.echo ==== Player and character face data 40260 ====
u SkyrimSE+0x7277C0 SkyrimSE+0x7277E2
.echo ==== Actor face data 37655 ====
u SkyrimSE+0x689080 SkyrimSE+0x689166
.echo ==== Keyframe clone 26797 ====
u SkyrimSE+0x42A790 SkyrimSE+0x42A82C
.echo ==== Keyframe transition 26802 ====
u SkyrimSE+0x42AA80 SkyrimSE+0x42AC8B
.echo ==== Face node clone 26980 ====
u SkyrimSE+0x431E50 SkyrimSE+0x43201D
.echo ==== Face node update 26985 ====
u SkyrimSE+0x432230 SkyrimSE+0x432272
.echo ==== Dynamic shape clone 70939 ====
u SkyrimSE+0xD385B0 SkyrimSE+0xD38765
.echo ==== Base clone 70180 ====
u SkyrimSE+0xD17D80 L2
.echo ==== PP_CAPTURE_END ====
.logclose
```

### 验证顺序

1. 先做只读对照。捕获前、复制后、清理后和暂停稳定帧分别记录节点类型、上述引用关系、左右眨眼输入和最终权重、动态网格大小与帧标记。比较正常睁眼和半闭眼开包。若副本缺数据、与源共享或模型回指源节点，保持静态，禁止直接写入。按[新增探针隔离](testing.md#probe-isolation)做开关对照。
2. 若状态独立且能确定副本局部求值入口，用面板时钟推进一次双眼闭合和恢复。[BlinkLeft / BlinkRight](../extern/CommonLibSSE/include/RE/B/BSFaceGenKeyframeMultiple.h) 属于 modifier 的 0、1。分别检查输入、最终权重、动态顶点和画面。确认头部、眼睑、睫毛及覆盖层同步，世界角色不变。不能用玩家的表达式覆盖接口或推进整棵场景树代替。
3. 换装重捕获和 F7 后重新绑定，旧引用全部丢弃。每个显示帧只推进一次，校准不得额外推进。关包、重开和读档检查残留。若原生求值依赖世界角色，记录具体阻塞，保持副本静态表情。

## 主线历史记录

以下内容对应清理前的提交 `a02331e`，不参与本分支运行。

[卸右手保留左手](#retained-left) · [弩](#crossbow) · [法杖、盾牌和火把](#offhand) · [世界侧参照](#world) · [待机起手](#idle-start-replay) · [日志编号](log-index.tsv)

**面板负责顺序，各段复用原生能力。** 以左手法术、右手剑为例，卸剑时保留旧双手与副本模型，执行右手收回，交接后隐藏剑，直接衔接新双手的法术待机。世界直接换装可能插入法术 Equip。完整判据见[动作编排](native-animation-query-feasibility.md#m2)。

| 顺序 | 责任与失败边界 |
| --- | --- |
| [观察装备](../src/character/scene_graph.cpp) | 使用来源句柄、图代次和请求号。双手武器占两槽但只处理一次。开包按当前装备进入待机，刷新不重播过渡 |
| [决定过渡](../src/animation/controller.cpp) | `equipment` 按装备变化查询。开启 `PanelClipProjection` 时用临时私有图取基片段与方向，失败回当前待机。关闭时走旧候选，不能假定两路一致。`mt_idle` 用收鞘展示 |
| [OAR](oar-hooks.md) | 卸装查询使用前一组合和匹配的旧挂点。v238 对卸下武器提供持出及收鞘中状态。资源未就绪时保留可用画面，过期结果不得提交 |
| [采样](../src/animation/clip.cpp) | 在场景副本上按骨名映射。基础姿势、身体、可选左臂层、出入片段混合依次处理，随后更新子树。待机和换装不得修改世界姿态 |
| [事件与模型](../src/animation/idle_policy.h) | weaponDraw 释放背部挂点，weaponSheathe 处理收回。缺失时记录中点或片尾回退。只改变需要交接的手，不能在整段结束时重复派发 |
| [DAC](dac.md) | 仅对当前有效请求消费允许的注释，关包检查恢复。下一段按目标装备重新查询，不继承旧手位 |

<a id="fixed-base-indices-and-project-readiness"></a>

## 资源与时钟

基名按项目身份缓存，重新加载或替换项目须失效。固定表见 [action.h](../src/animation/action.h)，动态投影基名按请求补查。表索引、文件名、实际绑定和替换内容分别核对。不能用裸名推断方向，不能以请求成功代替数据可采样。

控制器时钟递增。反向片段按资源时长减逻辑时间采样，混出的片段也要保留方向。核对 `phase=binding-comparison` 时先用 actor、origin、slot 回查投影，再用 actor、request 对应 `ANIMATION PANEL` 实际接受项。只有 `native-control=bound` 时才可解释原生时长。OAR 替换资源时长不同时不能直接套用原始秒数。

<a id="retained-left"></a>

## 右手卸武器，左手不变

[卸装路由](../src/animation/behavior_graph/panel_clip_projection_policy.h)按旧右手分域。普通武器预置后派发 `Unequip` 到状态 12，右手杖走魔法域 13。预置时 `armed=false`。有效收回点只隐藏右手，下一次待机清空旧手位。左手法术应进 `MLh_Idle`，盾牌或左手武器进 `1hm_idle`，火把进 `TOR_Idle`。卸剑触发 `weaponDraw` 即失败。

- L184 的 v235 请求 4、6、24 在保留左手法术时卸剑或斧，误播装备动作。请求 9 左手为空时能选中 `1HM_Unequip`。v236 先修法术分支，未见独立原日志。v237 扩展到其他左手物品。
- [L183 原日志](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/diagnostics/v237-retained-left-unequip/CharacterPanel-v237-run-20261218-0015.log)中 26 次投影清理全为 stable，25 次取得基名。请求 18 单独装火把未获过渡，直接进入待机。以下只统计 12 次卸右手。

| 右手 / 左手 | 请求 | 实际绑定与交接 |
| --- | --- | --- |
| 剑 / 法术、火把 | 2、20 | Smooth，weaponSheathe 约 0.933 秒 |
| 剑 / 盾牌 | 7、9、12 | Gunslicer，约 1 秒。Smooth 盾剑基础候选在 IsWeaponDrawn 失败，另有历史挂点拒绝 |
| 钉锤 / 法术、盾牌、火把 | 4、15、17、22、25、27 | 6 次均为原版 Mac_Unequip，约 0.967 秒 |
| 法杖 / 火把 | 30 | 状态 13，MRh_Unequip，缺收回注释，按 0.367 秒片尾隐藏 |

11 次普通武器均触发 `weaponSheathe`，没有 `weaponDraw`。含杖在内 12 次都只隐藏右手，再接受左手待机。v238 离线重放 12/12 保持对应域和交接手；2026-12-19 上机确认盾+剑卸装 Smooth 替换、法杖+火把 TOR_Idle 层生效，右手法杖+左手法术缺 `MLh_Idle` 层已由 v239 补上（[v239 记录](diagnostics/v239-left-spell-arm-layer/README.md)）。[盾剑和钉锤](oar-hooks.md#placement)的实际替换、卷轴、左手杖及双持仍需上机。

<a id="crossbow"></a>

## 弩的挂点与反放

**装备看模型跟随，卸装看时间方向。** 弩的 `Weapon` 轨道在取出和持握待机都驱动 `WEAPON`。v233b 曾额外混合到 `SHIELD`，造成片尾翻转。v235 删除这次切换。背部优先 `WeaponCrossBow`，没有才尝试 `WeaponBow`。

| 操作 | [L184 上机证据](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/diagnostics/world-crossbow-v235-20261217/CharacterPanel-v235-crossbow-20261217-0105.log) | 还需核对 |
| --- | --- | --- |
| 装弩，2、10 | `weaponDraw@0.5333` 从 WeaponBow 回到 WEAPON，随后 `crossbow_idleheld`，没有切到 SHIELD | 录像确认背部取出、随右手移动到左手承托全程连续。普通弓应仍在 SHIELD |
| 卸弩，11 延续至 12 | `CrossBow_Equip.hkx` 的原生 `speed=-1`、`flags=16`、`trend=decreasing`。面板 `reversed=true`，`weaponSheathe@0.9333` 后隐藏 | 只计一次卸装。旧候选路径没有同等方向证据。状态进入事件与片段内注释分开验收 |

当前反放会镜像注释时间并互换拔出和收回名称，DAC 和交接使用同一方向。作者图进入收鞘状态时有 `BeginWeaponSheathe` 和 `bowReset`，面板记录的 `BeginWeaponSheathe@1.467` 在片尾。方向已确认，事件相位仍待查。

**世界对照**　用 [01-world](../config/test-profiles/01-world.ini) 核对角色第三人称项目名，样例为 DefaultFemale。弩已装备并收起，在面板外按一次 F7，等 2 秒后拔出，稳定再主动收回。20 秒内不开包、不换装、不再按 F7。检查 `SOURCE TIMELINE`、`graph-census`、`pose-snapshot clip`、`clock-sample` 和 `window-closed`。若有 `selector-miss-fallback` 先纠正项目。对照状态 12 的速度、局部时间、模型和录像，再以 [02-panel](../config/test-profiles/02-panel.ini) 从空手装卸同一把弩。

<a id="offhand"></a>

## 法杖、盾牌和火把

- **右手杖**　v217 世界报告为装备 0→11→2、收回 13→0。L185–187 的基名命中从 0/14、0/7 到 5/5。v231 有 23 条活动链被 Default_Behavior 阻断。v232 接受实际目标过渡并取最浅合法链，3 次 `StaffRight_Equip` 和 2 次 `MRh_and_MLh_Unequip`。三步内仍为 held 不能证明完整退出。[同轮关包崩溃](testing.md#probe-isolation)单列。
- **杖配火把**　L183 请求 29 的[世界快照](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/diagnostics/v237-retained-left-unequip/CharacterPanel-v237-run-20261218-0015.log#L33434)有 StaffRight_Idle 与 Tor_Idle，[面板](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/diagnostics/v237-retained-left-unequip/CharacterPanel-v237-run-20261218-0015.log#L33633)只接受前者。v238 用 `TOR_Idle` 的左臂轨道覆盖身体对应部分，单手剑或钉锤仍用 `Tor_1HMPose`。需检查手指、左臂、挂点及卸火把后清层。原生混合权重待证。
- **左手法术或卷轴（v239）**　右手单手武器、法杖或法术身体待机且左手法术/卷轴时，面板以 `MLh_Idle` 作为左臂层（`panel_left_arm_bases`）；左手法杖、法杖+火把等层位不变。v239 已上机但用户反馈仍有多项待处理，记录见 [v239 左手法术左臂层](diagnostics/v239-left-spell-arm-layer/README.md)。
- **仅左手杖**　依据[作者图分支](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/diagnostics/g5-transition-probe-v5-20261119/hkx/0_master_default_state_subtree.txt#L1151)，v238 依次尝试 `Staff_Idle`、`StaffLeft_Idle`、`StaffRight_Idle`。右手杖首选保持不变。
- **只切左手**　收鞘态右手空时装火把可在状态 0 内派发 `torchEquip`，无可信过渡就进待机。只装盾、单卸盾或火把刷新模型并进入待机。固定右手剑，分别切换空手、盾、火把，查 `layer-refresh`、左臂姿态及右手动作是否连续。

<a id="r4-session"></a>

L134–135 的 r1/r2 暴露了手位与模型交接问题。L001 的 r4 有 7 次装备、4 次卸装、19 次待机交接，6 个请求共 7 行火把合成。追加弓换斧加火把、卸斧交接前改装剑、单独卸火把，确认旧模型不闪回。

<a id="world"></a>

## 世界侧参照与采样误区

背包换装、持出时换物品、主动拔出与主动收鞘可能产生不同事件，暂停图还可能滞后。按 [M2](native-animation-query-feasibility.md#m2) 分段对照同一意图。下文未附日志的轮次为历史报告摘录。

- [v169 写入记录](https://github.com/AmazingBuff/PlayerPanel/blob/4bddf1dd7e6366a854565ba465a2af7271e5d470/docs/diagnostics/v169-writer-attribution-20261203/README.md) 显示背包改变右手类型。钉锤激活约 484 ms 后才写已装备值。v196 报告另一次世界开窗，714 ms 进入 10 并观察两条 Mac_Equip，1221 ms 已装备值变 4，1619 ms 进入 1，5628 ms 进入 12。旧记录的两次激活不等于画面重播两次。
- v206 用 panel-close 代替世界换装，结论撤回。v207 采双手，v208 在派发时打时间戳，v209 消除窗口重叠。v210–212 的法术误报源于读到了 Candlelight 的关包快照。v213 增加真正的左手触发。
- 收鞘时装火把见 `torchEquip`（203），装盾、卸盾和卸火把在开窗后未捕获事件。持出时装盾或火把见 `WeapOutLeftReplaceForceEquip`（416），单卸见 `WeapSoloEquip`（20）。417 出现在持出态更换、魔法切回武器等特定路径，不能推广至所有右手请求。
- 探针读行为图槽 6 的入口，原版对应 58330，满足条件后才转交 58377。以[原生驱动层复核](native-animation-query-feasibility.md#driver)为准。事件到达、状态迁移、片段激活、实际绑定、可见动作分别记录。

L137–145 中弓和斧的目测问题分别在 v135、v137 关闭。斧有专用基名，通用 1HM 不能代替。v130 的 242、156 条轨道不能按骨数解读。投影的采集时机、首步复位和模式过滤见[私有图](independent-behavior-graph.md#projection)。

<a id="idle-start-replay"></a>

## 待机起手

若过渡正确却反复播放 Start，先确认 `DisplayPose=false`，再按 [DAC 标记与实际选片](dac.md#smooth-moveset-compatibility-boundary)检查。禁止为切到 Loop 手动清掉玩家的起手标记。
