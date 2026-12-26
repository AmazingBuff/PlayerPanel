# v243 B 组 3B 预测调用实测（2026-12-26）

对应构建：v243，commit `23e640f`，构建 `CharacterPanel-scenegraph-v243-prediction-call-20261226-23e640f1e1-cl94faaed0c6-20261226T065250Z`（DLL `E3C3FF8D9809029CEE8A0224CE18C134072998CED1769AA5CA3DAC4577451F9F` 2,476,032 B / PDB `78F56BD9CA49EB5574A1261DA12C34ED623DC83F43E315350ECE2E5A6992B02B` 39,784,448 B）。环境 AE 1.6.1170、MO2 `AE-Track2`。

配置：v242-B 档 + `NativeQueryPredictionProbe=true`（实读 INI [CharacterPanel.v243-B.ini](CharacterPanel.v243-B.ini)，19,978 B，SHA-256 `E0AD9529994E61ECEDFD1FD91804748F83DA64DF787C540255A1D62BBC0FA802`；`DetailedAnimationTrace=true`、`NativeQueryProbe=true`、`NativeQueryPredictionGateProbe=true`、`NativeQueryResourceProbe=false`、`NativeQueryMatrixProbe=false`、`IndependentGraph=off`、`SourceTimeline=off`）。

日志：[CharacterPanel-v243-B-20261226.log](CharacterPanel-v243-B-20261226.log)（5,000,255 B / 15,549 行，SHA-256 `2A39FB54B8A20B1D24EC9AB108DBA8AACC9CCED07A9DBC92F78B7E844C459898`），15:01:27–15:09:22，5 次面板开合，请求 1–18（45 条 `phase=intent`、13 条 `phase=default-object`）；`[E]` 0、exception 0、`[W]` 16（常见 Studio lights / DAC 预览告警）。

## 判据 R-1..R-6

| 项 | 结果 |
| --- | --- |
| R-1 身份/配置 | PASS：构建身份 v243（`…23e640f1e1…`），启动日志 `EXPERIMENT setting NativeQueryPredictionProbe=true`、`NativeQueryPredictionGateProbe=true`、`NativeQueryProbe=true`、`DIAGNOSTICS setting DetailedAnimationTrace=true` |
| R-2 门控一致 | PASS：13 条 `phase=gate` 全 `reason=ok`（request 2,3,4,5,6,7,9,11,12,13,14,16,18），同一 13 个 request 各 1 条 `phase=call`；`phase=refused` 0 条；仅 intent 的请求无 call |
| R-3 调用与记录 | PASS：13 条 `phase=call` 全 `prediction-called=true`；12 条 `returned=false count=0 truncated=false`；1 条（request 9）`returned=true count=2 truncated=false`，对应 2 行 `phase=record`（≤16） |
| R-4 快照 | **FAIL**：request 9 `phase=snapshot equal=false changed=prng`；其余 12 条 `equal=true changed=none` |
| R-5 安全 | 日志 `[E]` 0、exception 0；世界可见动作需用户观察。**停止规则未执行**：request 9 之后仍有 6 次调用（request 11,12,13,14,16,18） |
| R-6 归档 | 本目录（日志、INI、README） |

## request 9 细节（唯一失败点）

- gate：`event='ShdEquip' panel-event='WeapOutLeftReplaceForceEquip' event-id=21 active-index=0 graphs=2 project='DefaultFemale' lookup=ok current-bindings=[12219] partial=false reason=ok`
- call：`returned=true count=2 truncated=false snapshot-equal=false elapsed-us=41`
- snapshot：`equal=false changed=prng`（`hkbBehaviorGraph::pseudoRandomGenerator` 所指对象 `+4` 的 LCG 状态）
- record：
  - `seq=0 w0=0x000001c674105510 w1=0x000001d14cb39140 f0=0x3f800000 f1=0x3f800000 b0=0x00`
  - `seq=1 w0=0x000001d14af62e48 w1=0x000001d14cb3d3a8 f0=0x3f800000 f1=0x00000000 b0=0x00`

## 判读

- 按 C-3B-PRED v1 §6/§7，R-4 失败即本轮 **FAIL**，应立即停止并回退。已回退安装位：v242 DLL `B195C449…` / PDB `72BFF0DE…` / v242-B INI `9BBB5016…`；v243-B 的运行三件套备份在 `dist/deploy-backup-20261226-v243B-before-rollback/`。
- 13 次调用中只有 request 9（event-id 21，`ShdEquip`）返回了记录（count=2），而它也是唯一一次 PRNG 状态变化——正对应九段判读 §7.2 的“唯一 graph 内写：`0xADECA0` 仅在 `eventID == stateMachine+0x70 (randomTransitionEventID)` 时推进 PRNG LCG”。调用前的 admission 扫描（只看 `activeNodes` 里的 `hkbStateMachine` 克隆）没有发现 `randomTransitionEventID == 21` 的状态机，因而未挡住该分支。
- 其余 12 次（event-id 144 Unequip / 2 WeapEquip）`returned=false count=0 snapshot-equal=true`：无副作用，也无返回记录。
- 结论：v243 不通过；在补上“预判并阻断 randomTransitionEventID 分支”的新契约前，不再调用 32696。
