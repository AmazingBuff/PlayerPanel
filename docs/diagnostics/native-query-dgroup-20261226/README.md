# v242 D 组资源矩阵复测（2026-12-26）

对应构建：v242，commit `412ef99e0bebb6d35a9a7b03d1dd1e706496ebbc`，部署 DLL `B195C4493EE565D25AF41BCDDB0AC0F79D8A44C4EAD424E7745EE1B2B2CDA795`（2,461,696 B）/ PDB `72BFF0DEB9C2D4468BCE0CFAFC97C2B501D56193F89C7C70A2AC7BA0E89DBB7C`。环境 AE 1.6.1170、MO2 `AE-Track2`、第三人称站立。

配置：以 [v241-C 档](../native-query-onsite-v241-20261223/CharacterPanel.v241-C.ini) 为底，**仅 `NativeQueryMatrixProbe=true`**（逐行 diff 只此一处；`NativeQueryProbe=true`、`NativeQueryResourceProbe=true`、`SourceTimeline=off`、`NativeQueryPredictionGateProbe=false`）。实读 INI 见 [CharacterPanel.dgroup-20261226.ini](CharacterPanel.dgroup-20261226.ini)（19,534 B，SHA-256 `BF1573957DD4C3D772F502C3618F652B898E3AD85306F47314A3FC6776A9C1DE`，与归档 v241-C 仅差 `NativeQueryMatrixProbe` 一行）。

日志：[CharacterPanel-v242-dgroup-20261226.log](CharacterPanel-v242-dgroup-20261226.log)（4,102,360 B / 13,408 行，SHA-256 `857395F71E2DED9C0661CD740E49744BEE5BF2086387F976ED936FA36B755877`），覆盖 14:50:33–14:56:03；`[E]` 0、exception 0、`[W]` 16（均为此前常见的 Studio lights / DAC 预览告警）、`phase=matrix skipped` 0。

## 4 张完整网格（各 pairs=169、tested=338，无跳过）

| event | event-source | dobj | hits-two | hits-three | gained | lost |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| `Unequip` | both | 68 | 0 | 0 | 0 | 0 |
| `WeapEquip` | both | 67 | 0 | 49 | 49 | 0 |
| `ShdEquip` | actor | 81 | 169 | 169 | 0 | 0 |
| `WeapOutLeftReplaceForceEquip` | projection | 81 | 0 | 44 | 44 | 0 |

- `hits-three` 为补第三参数 `iWantMountedWeaponAnims=0` 后的命中数；`gained` 表示仅补 0 才新增的命中。WeapEquip 49 / WeapOutLeftReplaceForceEquip 44 / Unequip 0 与离线回放预测（49/44/0）一致。
- `segment-filter` 共 33 行（每个 `phase=result` 请求各有 2 项、3 项 0、3 项 1 三档）：`WeapEquip` 值 1 命中 57（另一组）、`WeapOutLeftReplaceForceEquip` 值 1 命中 0、`Unequip` 值 0/1 均 0 命中、`ShdEquip` 值 1 与值 0 相同（1 条 `94bf43b8:hk:b6aaba92`）。命中条数超过 64 的 ids 以 `<over-cap>` 省略（日志显示上限，不是采集缺失）。
- 真实角色 `phase=result` 共 10 条：9 条 `queried=false count=0`；`request=8` 的 `ShdEquip`（dobj=81）`queried=true count=1 ids=[94bf43b8:hk:b6aaba92]`。
- 已知残留：`project-dump records=362 dumped=362 partial=1 truncated=true reason=partial-row`（与 C 组相同的 row 0 截断，非本次新增）。
- 未做（可选、不属第三参数问题）：空手单装火把（`torchEquip`）网格、单独装盾网格。
