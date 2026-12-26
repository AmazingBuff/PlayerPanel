# v246 B 档独立私有壳预测上机归档（2026-12-26）

## 结论

- **L1（安全与可达层）：PASS。** 3 次独立私有壳预测调用全部返回，真实世界图前后快照严格零变化（`snapshot-equal=true`、`world-snapshot-equal=true`、`source-control-ok=true`、`phase=snapshot equal=true changed=none`），进程内熔断未触发（0 条 `circuit-open`），`[E]` 0、exception 0，无 `refused`、无旧 32696 格式（`w0=` 为 0）。
- **L2（预测有效性层）：2/3 与面板投影完全一致，1/3 在源图 S0 变量下返回空（L2-EMPTY）。**
  - **request 2（`L2-CONSISTENT`）**：`WeapOutLeftReplaceForceEquip`（event-id 416）预测返回 `Shd_Equip_1HMOut`（权重 1.0），同请求面板投影 `phase=dispatch` 选出的也是 `node='Shd_Equip_1HMOut'`（资源 `Animations\Shd_Equip_1HMOut.hkx`）。
  - **request 8（`L2-CONSISTENT`）**：`WeapEquip`（event-id 2）预测返回 `DG_1hmEquip`（权重 1.0），同请求面板投影 `phase=dispatch` 选出的也是 `node='DG_1hmEquip'`（该节点绑定的资源文件名为 `Animations\1HM_Equip.hkx`——证明 63595 返回的是 `hkbClipGenerator` 节点名，不是 `.hkx` 文件名）。
  - **request 6（`L2-EMPTY`）**：`Unequip`（event-id 144）`returned=false count=0`，而同请求面板投影选出了 `node='1HM_Unequip'`（`Animations\1HM_Unequip.hkx`）。原因见 §4。
- **范围限定**：本轮在源图当前暂停（S0）变量状态下对私有壳调用 63595（只读遍历，不写目标手型变量、不驱动私有壳 `Update`/`DispatchEvent`）。结果证明“**引擎预测函数在私有壳上可微秒级运行、对世界图零污染、且能对部分意图给出与目标一致的片段节点名**”，**尚不等于 3B 全体验证通过**（还需覆盖依赖虚拟手型/收刀状态的意图并与 W1/W2 世界参照对齐）。

## 身份与输入

- 构建身份（日志第 56 行）：`CharacterPanel-scenegraph-v246-private-shell-20261226-fe756b6fbe-cl94faaed0c6-20261226T150015Z runtime=1-6-1170-0`，HEAD `fe756b6fbefda647158d078f14f7f7ccefecbd09`，无 `+dirty`。代码提交 `56cd654`。
- 安装位：
  - `CharacterPanel.dll`：2,524,160 B，SHA-256 `0F656D409FFBE19F123312BF3A590D0EF9AAC329856E786C30687771EC6907FF`
  - `CharacterPanel.pdb`：40,415,232 B，SHA-256 `61C01F412275561299F193AF99CB0AEB701C6D6FD338CE81E4CDFA7692C345CF`
  - `CharacterPanel.ini`：19,978 B，SHA-256 `E0AD9529994E61ECEDFD1FD91804748F83DA64DF787C540255A1D62BBC0FA802`（B 档）
- 日志实读配置：`IndependentGraph=off`、`NativeQueryProbe=true`、`NativeQueryPredictionGateProbe=true`、`NativeQueryPredictionProbe=true`、`PanelClipProjection=true`。
- 归档文件：
  - `CharacterPanel-v246-B-20261226.log`：3,824 行，1,078,742 B，SHA-256 `DFB2A16E48665F55014217571F408E0313B4A06C6D6666222974CEF058906544`（会话 `23:03:17`–`23:06:12`）
  - `CharacterPanel.v246-B.ini`：与安装位 INI 逐字节一致

## 预测探针记录

共 14 行 `ANIMATION NATIVE PREDICTION`：3 `gate` + 3 `scan` + 3 `call` + 3 `snapshot` + 2 `record`；`refused=0`、`circuit-open=0`、`w0=0`。

| request | event / panel-event（event-id） | query-event / query-source | gate / scan / call / snapshot / record 行号 | returned / count | snapshot-equal / world / source-control | private-prng-changed | elapsed-us | 预测 `name`（weight） | 同请求投影 `node` / `base` |
| ---: | --- | --- | --- | --- | --- | --- | ---: | --- | --- |
| 2 | `WeapOutLeftReplaceForceEquip`（416），同 panel-event | `WeapOutLeftReplaceForceEquip` / `panel-event` | 406 / 407 / 415 / 416 / 417 | true / 1 | true / true / true | false | 13 | `Shd_Equip_1HMOut`（1.0） | `Shd_Equip_1HMOut` / `Shd_Equip_1HMOut.hkx` |
| 6 | `Unequip`（144），同 panel-event | `Unequip` / `panel-event` | 2898 / 2899 / 2907 / 2908 / — | false / 0 | true / true / true | false | 15 | 无 | `1HM_Unequip` / `1HM_Unequip.hkx` |
| 8 | `WeapEquip`（2），同 panel-event | `WeapEquip` / `panel-event` | 3430 / 3431 / 3439 / 3440 / 3441 | true / 1 | true / true / true | false | 16 | `DG_1hmEquip`（1.0） | `DG_1hmEquip` / `1HM_Equip.hkx` |

每次预测的内部 `SourceControl` 检查（在私有壳析构完成后采样）：
- 三次 `phase=source-control when=after-cleanup` 全部为 `outcome=stable`：`active-count` 不变（`114->114`、`109->109`、`109->109`），`word-hash`、`active-identities`、`queue-header-21` 与 `field-hash` 7 项与 `when=before` 完全相等。
- 全日志其余非预测窗口出现的 `fields-moved='cloneState' accepted=true` 属于面板投影既有的可接受 `cloneState` 位翻转，均标记 `accepted=true`，非预测副作用。

## 判据逐项核对

| 判据 | 结果 | 依据 |
| --- | --- | --- |
| P-1 身份与配置 | PASS | 构建身份无 `+dirty` 且含 `v246`，DLL/PDB/INI SHA-256 一致，实读开关正确 |
| P-2 隔离与调用完整性 | PASS | 3 次 `call` 各对应唯一一条 `snapshot`；0 `refused`；`w0=` 0 条；探针源码无 32696 调用 |
| P-3 世界图零变化（硬判据） | PASS | 3 条 `phase=snapshot` 全为 `equal=true changed=none`；预测过程 `SourceControl` 全部 `outcome=stable` |
| P-4 私有壳可达（硬判据） | PASS | 3 次 gate-ok 全部进入并实际调用 63595，0 私有壳准备拒绝 |
| P-5 进程安全 | PASS | `[E]` 0、exception 0、无 `circuit-open`；三次关包后动作正常完成（request 2 装盾后进盾待机，request 6 收剑后空手待机 `h2h_idle`，request 8 拔剑后 `1hm_idle`） |
| P-6 预测有效性（L2） | 2 `CONSISTENT` + 1 `EMPTY` | request 2/8 与投影节点名一致；request 6 `count=0` |

## §4 `Unequip`（request 6）为何在 S0 变量下返回空

对比三次请求的 `phase=domain` 和 `phase=virtual-context` 变量：

- **request 2（装盾成功）**：S0 `setup-ready` 为 `iRightHandEquipped=1, iLeftHandEquipped=9, bMLh_Ready=1, bMRh_Ready=1`，`WeapOutLeftReplaceForceEquip` 在 S0 下即可沿图走到 `Shd_Equip_1HMOut`。
- **request 8（装剑成功）**：S0 `setup-ready` 为 `iRightHandEquipped=0, iLeftHandEquipped=0, bMLh_Ready=0, bMRh_Ready=0`，`WeapEquip` 在 S0 下即可走到 `DG_1hmEquip`。
- **request 6（收剑为空）**：源图 S0 `setup-ready` 显示 `iRightHandEquipped=1, iLeftHandEquipped=10`（图变量里左手仍记着盾 10），但 `bMLh_Ready=0, bMRh_Ready=0`；而面板在 `phase=virtual-context` 中明确推导出收剑前手型应为 `virtual-hands=(560c2a4c,00000000)`（右手剑、左手空，`hand-override=true`），并在投影驱动过程中把 `iLeftHandEquipped` 等推进到目标状态（`phase=dispatch` 中 `left-type=0 left-equipped=10` 后 `trail='0->1->12->0'`）。

63595 只做**当前图状态 + 当前变量表下的静态前向遍历**，不会像面板投影那样先把图状态/变量准备到与动作意图匹配的语境。因此 `Unequip` 在 S0 下 `count=0` 是**输入语境（变量/状态机位置）未对齐**导致的预期现象，不是私有壳预测失效。

## 对“3B 是否可行”的回答与下一步

1. 结合 v243–v246 的证据，现在可以对最初的问题给出明确答案：
   - **在真实世界图上调用 32696/63595 且要求零副作用**：**不可行**（PRNG 消耗是随机分支/随机起始状态选择的内在动作，且映射与状态条件动态变化，静态 admission 挡不住）。
   - **3B 预测能力本身**：**可行且高效**。在独立私有壳上调用，耗时仅 13–16 µs，对世界图零污染，已能在两个代表性意图上返回与面板私有图投影**逐字相同**的片段节点名。
2. 下一步（v247 候选方向，须先写预注册契约）：
   - **虚拟目标语境（仅写私有壳）**：在私有壳激活后、调用 63595 前，仅向**私有壳**的 `variableValueSet` 写入该请求推导出的“动作前虚拟手型/意图变量”（如 `Unequip` 对应 `iLeftHandEquipped` 由面板 virtual-hands 推导为 0 等，或通过只读遍历已验证的变量映射表写入私有 words），世界图仍保持零变化；同时增加每条返回记录的 `.hkx` 资源路径映射，与世界参照 W1 对齐。