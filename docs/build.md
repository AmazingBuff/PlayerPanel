# Build CharacterPanel

更新：2026-11-03。[当前证据交接](independent-behavior-graph.md#handoff-20261102-evidence)拥有运行结论：G1/G2 有界通过、G3-A 成立、G3-B/F 相位回放通过；G4 历史 PASSED 保留，A numeric 全窗覆盖由 [v63 运行](#v63-g4a4-numeric-types-2026-11-02)关闭，C 兼容源事件窗口由 [v66 运行](#v66-g4c1-pinned-graph-2026-11-02)关闭，范围见 [G4 收官](independent-behavior-graph.md#g4-closure)。[audit28](behavior-graph-construction-audit.md#audit28)完成 G5 首轮原生审计，门 1 NOT_READY；按 [E1→E2→E3→联合证据验收](independent-behavior-graph.md#g5-evidence-plan)继续，当前 E1 静态审计，三片探针均未实现。[G5 v2](independent-behavior-graph.md#g5-draft)仍须仪器→独立校准→完整冻结→新正式验证，G5 未冻结/未通过，G6 后置。本次仅修改文档。

最新记录安装为 [v66](#v66-g4c1-pinned-graph-2026-11-02)，DLL `190c7236…` / PDB `b4f2596d…`，C1 裁定后部署 INI 回 dormant `27f481f5…`；不是重新读取安装目录的核验。当前 `PLUGIN_SOURCES` 实数 **32**，保留的未跟踪 util.cpp 不在编译清单。v45 的 30 与 v60 叙述的 33 保留为日期记录，后者计数误差以前述当前清单为准。

[v46 正常工作流](scene-graph.md#v46-manual-regression)已于 2026-10-30 用同源重建身份观察，非 20261029 归档逐字节验证。以下日期段落描述工件生成/当次操作；历史“未部署/未上机”不代表后来仍未执行，source commit 不会重建或重标 DLL/PDB。

## Purpose

Build the current Windows DLL from this checkout. Release is the only configure/build preset and `CharacterPanel` is the only first-party target. The result is `build/Release/CharacterPanel.dll` with matching debugging symbols.

<a id="current-research-status-2026-10-26"></a>
<a id="current-research-status-2026-10-29"></a>
## Current research status (2026-11-03)

[G1/G2 的限定通过、G3-A 与 G3-B/F 相位通过](independent-behavior-graph.md#verification-matrix)均有留存运行证据。G2 的 109/116 写骨与三未知缺失名、同 controller 来源/generation 替换和 frozen-only 等限制不变；G3-B 不能替代完整姿态验收。

G4 的两项缺口已由 A4 全窗计数与 C1 并发钉图观察关闭，仍保留装备族/58377 路由等限定。共享 data/绑定与候选哈希复现不证明源候选完整姿态/时钟/层一致。[G5 v2](independent-behavior-graph.md#g5-draft)以有资格门的 R2 完整原生输出为正式主参照方向，R1 仅诊断；首轮审计后门 1 仍 NOT_READY，[E1–E3 方案及稍后验证前置/回传清单](independent-behavior-graph.md#g5-evidence-plan)拥有下一步。**记录安装 v66 不含新 E1–E3 探针，既有开关不能产生新证据；当前无新验证包或 INI 配方。** 未来实现须先评审 native 兼容性、通过聚焦检查并匹配归档/实际加载的 DLL/PDB、build identity、设置与资源，再按该片协议运行；完整仪器与独立校准后才冻结正式协议。G6 保持完整非豁免生命周期范围；装载 teardown NO-GO。

<a id="v18-frame-trace-build"></a>
## V18 bounded frame-trace verification (2026-10-26)

The [pre-registered observation contract](independent-behavior-graph.md#g2-v18-frame-trace) adds [FrameTrace](https://github.com/AmazingBuff/PlayerPanel/blob/b4c8c39b0ebffe2bfdd9e8f04721b14b636ed34b/src/animation/behavior_graph/frame_trace.cpp), its [engine-free policy/progress](https://github.com/AmazingBuff/PlayerPanel/blob/b4c8c39b0ebffe2bfdd9e8f04721b14b636ed34b/src/animation/behavior_graph/frame_trace_policy.h) and [two cases](https://github.com/AmazingBuff/PlayerPanel/blob/b4c8c39b0ebffe2bfdd9e8f04721b14b636ed34b/tests/behavior_graph_frame_trace_test.cpp). Only inject on exactAE1.6.1170 reads new fields. The original native call/write sequence is retained; no hook, dependency, settings or CMake target is added.

The selected verification is the two direct-compiled policy/progress cases and one Release configure/build with `CHARACTER_PANEL_BUILD_LABEL=behavior-graph-v18-frame-trace-20261026`, followed by DLL/PDB identity, hashes, ZIP entry checks and document/source checks. Actual commands/results and the isolated package manifest are under `build/behavior-graph-v18-trace-20261026/`; the two cases and the Release build passed. The 2026-10-26 rebuild ran with full file access, so the earlier MSB4184 SDK-metadata denial did not recur; the build emitted only the existing `cl` D9025 `/Ob2`→`/Ob3` warnings and configure only the existing install-rule/cache-toolchain warnings. No dependency update was required. The two engine-free cases were compiled with the local `g++` 15.1 (`C:/env/mingw64/bin/g++.exe`, C++23, `-Wall -Wextra -Werror`); the earlier record's `C:/env/llvm/bin/clang++.exe` does not exist in this environment. Repository `IndependentGraph` remains `off`; the test-package INI fragment enables the existing `inject` value for manual testing. The package does not install itself and contains no game binaries. New native writer/normal-frame/context/payload evidence remains UNVERIFIED; the [first v18 run](independent-behavior-graph.md#g2-v18-run) is recorded there and G2 is still NOT PASSED.

Build identity: `CharacterPanel-scenegraph-behavior-graph-v18-frame-trace-20261026-7ee4cce3bf-cl94faaed0c6-20261026T143615Z` (built 2026-10-26 22:36 local from clean HEAD `7ee4cce3bf1168c39fbcae4e61ae0277a6463685`, submodule `94faaed0c60eddd8347767f2d4d29a97c93bde8c`). Matching CodeView/PDB GUID `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}`, age 317; DLL SHA-256 `72c33a0e8c3416b2402f8b0b8ec432f5d12eaa476f765811e1b6f8ea31fe9b20` (1,249,280 bytes), PDB SHA-256 `1baceb553bdda16a8a0ad3b40ca0910f0c6c914871831e9f1e414e82840efbb8` (35,409,920 bytes). The isolated package is `build/behavior-graph-v18-trace-20261026/test-package/` and `CharacterPanel-behavior-graph-v18-frame-trace-20261026.zip` in its parent; per-file hashes, source hashes, toolchain and provenance are recorded in the manifest.

Rebuild reason: the first v18 record (identity `…-92a3ed071d+dirty-cl94faaed0c6-20261026T063108Z`, DLL `e24ad2a5…`, ZIP `cd364569…`) describes artifacts that are absent from this checkout — `build/` was still configured with label `scenegraph` and held only the v17 pair — so the same committed source was rebuilt at `7ee4cce`. Two inert differences follow: the label carries the post-commit identity instead of the pre-commit `92a3ed0+dirty` one, and the previously untracked, unreferenced `src/base/util.cpp`/`util.h` no longer exist here, so the unchanged CMake glob no longer compiles them (content search finds no reference). The earlier DLL/PDB/ZIP hashes therefore remain history only; the loaded `SCENEGRAPH BUILD` identity and this manifest are authoritative.

Deployment (2026-10-26): the on-disk v17 pair was preserved first (`build/backup-v17-20261026/`, DLL SHA-256 `904D6B5B…`, PDB `1B208E04…` — both match the v17 record), then backed up as `dist/deploy-backup-20261026-v17/` together with its `off` INI. The MO2 mod `CharacterPanel/SKSE/Plugins/` now holds this package's DLL (`72c33a0e…`, 1,249,280 bytes) and PDB (`1baceb55…`, 35,409,920 bytes) with `IndependentGraph=inject` in the deployed INI (1,042 bytes; only the value changed, all other keys untouched). The repository sample stays `off`. Reverting means restoring those two backups and restarting the game.

First v18 run (2026-10-26 23:01): the loaded `SCENEGRAPH BUILD` line reported exactly the identity above, so the run used this package. It produced the full 30 stage rows plus one summary, 40 INDEPENDENT GRAPH rows and 36 BEHAVIOR GRAPH rows, with no `[E]` and no crash; the raw log is archived verbatim as [CharacterPanel-g2v18-trace-20261026-2301.log](diagnostics/CharacterPanel-g2v18-trace-20261026-2301.log) (40,366 bytes, SHA-256 `D42DB99D…`). After adjudication the deployed INI was returned to `IndependentGraph=off`; the v18 DLL/PDB stay deployed and the v17 backups remain the documented revert. The [run record](independent-behavior-graph.md#g2-v18-run) and the [narrowed audit questions](independent-behavior-graph.md#next-audit) live in the experiment document; this guide records only the build/package/run facts.

The current ZIP is `CharacterPanel-behavior-graph-v18-frame-trace-20261026.zip` (9,763,102 bytes, SHA-256 `dad6b72ce17e53ae0d7e823bbe5bec28ad29aa0cf3f98dffa5885b42081c8ae2`); its five entries (`SKSE/Plugins/CharacterPanel.dll|.pdb|.ini`, `README-测试步骤.md`, `manifest.json`) were extracted and re-hashed against the manifest, and the DLL/PDB/INI hashes match. A later Git commit does not modify or rebuild a package; the `7ee4cce3bf` identity and manifest describe this build. The package stays frozen as the artifact of the adjudicated run recorded below; `completed` in that log counts returned 63581 calls, not successful sampling. No new experiment is scheduled before the next bounded audit.

Reproduction commands (two engine-free cases total, no old suites):

```powershell
C:/env/mingw64/bin/g++.exe -std=c++23 -Wall -Wextra -Werror -Isrc tests/behavior_graph_frame_trace_test.cpp -o build/behavior-graph-v18-trace-20261026/frame_trace_test.exe
build/behavior-graph-v18-trace-20261026/frame_trace_test.exe
cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=behavior-graph-v18-frame-trace-20261026
cmake --build --preset Release
```

<a id="v19-eye-arm-build"></a>
## V19 eye-arm experiment build (2026-10-26)

The [v19 contract](independent-behavior-graph.md#g2-v19-contract) adds one record field to the inject branch: a read-only `BSAnimationUpdateData::optionalEyePosition` (+0x18) pointing at the candidate root's `+0xA0..+0xA8` shifted +900 on Z, or a zero vector when the root is null. The trace becomes `GRAPH FRAME schema=v19` — three appended fields per stage row (`root218/b248/eye`) plus `arm-observed` in the summary — with the 30+1 and 40-row budgets unchanged. Drive/construct/load modes keep the v18 record.

Build identity: `CharacterPanel-scenegraph-behavior-graph-v19-eye-arm-20261026-e17d5d12f6-cl94faaed0c6-20261026T153952Z` (clean HEAD `e17d5d12f6`, submodule `94faaed0`); CodeView GUID `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}`, age 319; DLL SHA-256 `344d9abb8373292322e2e1216d85291fa218b4cea175cb171633777567fba274` (1,249,792 bytes), PDB SHA-256 `9848cd143671bd7c7d8b47a1ad1aff7e53b9ab8c53945f7020703f5af0185868` (35,418,112 bytes). Configure/build emitted only the existing D9025 `/Ob2`→`/Ob3` warnings and the existing install-rule warning; no dependency update.

The engine-free case set is now three: the v18 policy/progress pair plus one case for `make_eye_point` (null root → zero point, root → +900 on Z) and `arm_observed` (reset value false, armed interval true). All three pass under g++ 15.1 with `-Wall -Wextra -Werror`.

**Deployed (2026-10-26) and run once, not packaged.** The v18 pair (DLL `72C33A0E…`, PDB `1BACEB55…`) and its `off` INI were backed up to `dist/deploy-backup-20261026-v18/`; the MO2 mod `CharacterPanel/SKSE/Plugins/` holds this build's DLL (`344d9abb…`) and PDB (`9848cd14…`). The 23:46 session loaded exactly the identity above and produced the full 30 stage rows plus one summary with `arm-observed=no`, no `[E]` and no crash; the raw log is archived verbatim as [CharacterPanel-g2v19-eye-arm-20261026-2346.log](diagnostics/CharacterPanel-g2v19-eye-arm-20261026-2346.log) (41,470 bytes, SHA-256 `45AAEE09…`). Adjudication: pre-registered branch 6 — the arm block's outer gates passed but `63864()` caps the step below `1.25*dt`, so no interpolation timer was rewritten. After adjudication the deployed INI was returned to `IndependentGraph=off`; the v19 DLL/PDB stay deployed and the v18 backups remain the documented revert. See the [v19 run record](independent-behavior-graph.md#g2-v19-run).

Reproduction commands:

```powershell
C:/env/mingw64/bin/g++.exe -std=c++23 -Wall -Wextra -Werror -Isrc tests/behavior_graph_frame_trace_test.cpp -o build/v19-frame-trace-test.exe
build/v19-frame-trace-test.exe
cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=behavior-graph-v19-eye-arm-20261026
cmake --build --preset Release
```

<a id="v20-generation-entry-build"></a>
## V20 native generation-entry test (2026-10-27)

[Audit22](behavior-graph-construction-audit.md#audit22) supplies the native63589 ABI and mode0 synchronous branch. The [pre-registered test](independent-behavior-graph.md#g2-v20-generation-entry) uses the [production value guard](../src/animation/behavior_graph/generation_entry_policy.h) and [one parameterized engine-free case](../tests/behavior_graph_generation_entry_test.cpp); the22value rows passed with assertions enabled, without native calls. Earlier trace/progress/eye algorithms are unchanged and their old evidence is reused, not rerun as new acceptance.

The intended local verification is Release configure/build with label `behavior-graph-v20-generation-entry-20261027`, matching DLL/PDB inspection, protected input/source hashes, links and isolated ZIP CRC. The initial Release configure/build passed; a review-only const-byte/comment repair was followed by an incremental compile/link of independent_graph.cpp and an up-to-date completion check (exit0), without rerunning the unchanged guard case. Configure reported the existing install-rule warning and compilation the existing /Ob2→/Ob3 warning. The SDK metadata directory was read through authorized build permissions. No dependencies, CMake targets, runtime configuration defaults, original asset executable or vendor declarations change. Game execution/deployment are not performed. Latest actualrunv19, v20 pending and G2 not passed.

Final identity: `CharacterPanel-scenegraph-behavior-graph-v20-generation-entry-20261027-242d0a50c5+dirty-cl94faaed0c6-20261027T070457Z`. DLL SHA-256 `6c76c2a7a5cbbe32437bef3634404ecde9928d5cc6eff73d367ca146f54d84b7` (1,251,328 bytes), PDB SHA-256 `9d2a09e98f9ae9161f9398fb4ee94e2fcd50addb93f3e8692e4898f4f442f43e` (35,196,928 bytes); matched CodeView/PDB GUID `{748DB13E-5AAA-4883-8283-751805A36ED4}`, age79. The new isolated folder is `build/behavior-graph-v20-generation-entry-20261027/test-package/`, ZIP `CharacterPanel-behavior-graph-v20-generation-entry-20261027.zip` in its parent. Manifest records source hashes (including unchanged preexisting util.* compiled by the existing glob), input hashes and restrictions; no game image/tool/SDK is inside the ZIP. Native runtime evidence remains pending.

ZIP SHA-256 `3f9f9182c0590d9285fa2fd77895cc35496da3ee75a3f70adf6ac4f50b0b8a49` (9,469,280 bytes), five entries; CRC and each file hash match. This identity/manifest describe the build-time `242d0a5+dirty` workspace; a later Git commit will not rewrite the existing package. Return the complete log plus actual loaded identity/manifest and first-open/close/abnormal times; guard-skip has only ENTRY by design. No new result is pre-judged.

The [v20 handoff](independent-behavior-graph.md#v20-handoff) is the current stop. The frozen package recorded above is absent from this checkout, so the same committed source was rebuilt, repackaged and redeployed on 2026-10-27 (see [rebuild and deployment](#v20-rebuild-2026-10-27)); that deployed attempt then crashed before its entry, so 63589 has still never run and G2 has not passed ([run record](independent-behavior-graph.md#g2-v20-run)). Any further attempt returns the complete log plus the actually loaded identity/manifest and first-open/close/abnormal times; guard-skip has only ENTRY by design. Later commits do not change the recorded artifact hashes of either build.

The command below uses the local `g++` 15.1 (`C:/env/mingw64/bin/g++.exe`); the earlier record's `C:/env/llvm/bin/clang++.exe` does not exist in this environment.

```powershell
C:/env/mingw64/bin/g++.exe -std=c++23 -Wall -Wextra -Werror -Isrc tests/behavior_graph_generation_entry_test.cpp -o build/behavior-graph-v20-generation-entry-20261027/generation_entry_test.exe
build/behavior-graph-v20-generation-entry-20261027/generation_entry_test.exe
cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=behavior-graph-v20-generation-entry-20261027
cmake --build --preset Release
```

<a id="v20-rebuild-2026-10-27"></a>
### Rebuild and deployment (2026-10-27)

Rebuild reason: the frozen v20 package above (identity `…-242d0a50c5+dirty-cl94faaed0c6-20261027T070457Z`, ZIP `3f9f9182…`, DLL `6c76c2a7…`) is not present in this checkout — `build/behavior-graph-v20-generation-entry-20261027/` did not exist, `build/Release` held the v19 pair, and no `*v20-generation-entry*` artifact existed on this machine. The committed source at `a83e522` (the commit that added the guarded native generation experiment on the same parent `242d0a5`) was rebuilt and repackaged; the earlier package was built from an uncommitted tree whose bytes are unrecorded, so byte identity is not claimed and its hashes remain history only.

New identity: `CharacterPanel-scenegraph-behavior-graph-v20-generation-entry-20261027-a83e5229e7-cl94faaed0c6-20261027T134152Z` (clean HEAD `a83e5229e7e25f84a1e210d290bf2dc57e0fd02b`, submodule `94faaed0`; the embedded identity carries no `+dirty` suffix because the tree and submodule were clean at configure time). DLL SHA-256 `13688a9d243873f25ae153e8776cbee3d70b8760a10311042234da3ae0cc1535` (1,253,888 bytes), PDB SHA-256 `07a509da9b0a9b91e76cf222f5002c57dd99bb832caf56b9ebcfed78724b9668` (35,467,264 bytes); CodeView/PDB GUID `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}`, age 320 (same GUID family as v18 age 317 and v19 age 319). Configure and build exited 0 with only the existing install-rule warning and the existing `cl` D9025 `/Ob2`→`/Ob3` warnings; no dependency install or update. The engine-free guard case was compiled and run with the local `g++` 15.1 under `-Wall -Wextra -Werror`: `1 parameterized generation-entry ownership case passed (22 value rows, engine-free)`.

Package: `build/behavior-graph-v20-generation-entry-20261027/test-package/` holds `SKSE/Plugins/{CharacterPanel.dll|.pdb|.ini}`, `README-测试步骤.md` and `manifest.json` (`a9ae936d…`, 6,999 bytes); the sibling ZIP `CharacterPanel-behavior-graph-v20-generation-entry-20261027.zip` is 9,750,395 bytes, SHA-256 `076cf6f793a8a8bc5939bda85dc6eb5c24416ad363324cb19c1958af2e164e3e`, five entries with forward-slash names. Extracted and re-hashed against the manifest: DLL/PDB/INI hashes match. The package INI (1,207 bytes, `7128173d…`) is the repository sample plus `[Experiment] IndependentGraph=inject` and keeps both diagnostics flags false; the repository sample stays `off`.

Deployment (2026-10-27 21:42): the on-disk v19 trio was backed up first to `dist/deploy-backup-20261026-v19/` (DLL `344d9abb…` 1,249,792 bytes, PDB `9848cd14…` 35,418,112 bytes, INI 1,034 bytes `875bb216…`, all matching the v19 record), and the MO2 mod `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\` now holds this build's DLL (`13688a9d…`) and PDB (`07a509da…`) with the deployed INI at 1,055 bytes (`1db104fa…`) carrying `IndependentGraph=inject`; every other deployed key is unchanged. The documented revert is now this v19 backup; the earlier `dist/deploy-backup-20261026-v18/` pair remains as the second step back.

First deployed run (2026-10-27 21:48): the game loaded this identity (the log's `SCENEGRAPH BUILD` line matches) on exact AE 1.6.1170 with `IndependentGraph=inject`, the private-state guard passed, and the process then crashed in the pre-existing read-only g3-gates diagnostic before the drive loop — `CharacterPanel.dll+0x28067`, `independent_graph.cpp:955` — so 63589 never ran and no `GRAPH FRAME`, `completed` or pose sample exists. The log and matching crash report are archived; the deployed INI was returned to `IndependentGraph=off` and the v20 DLL/PDB stay in place dormant. Details and the static cause (`[ctx+0x50]` read past a 0x50-byte `hkbContext`) are in the [v20 run record](independent-behavior-graph.md#g2-v20-run) and [audit24](behavior-graph-construction-audit.md#audit24).

<a id="v20a-chain-fix-2026-10-27"></a>
## V20a observation-chain fix build (2026-10-27)

[Audit24](behavior-graph-construction-audit.md#audit24) pinned the v20 crash to an out-of-bounds read: the v16-era `g3-gates` row started its chain at `[ctx+0x50]` while `sizeof(RE::hkbContext)` is 0x50. The fix keeps the v20 experiment unchanged and replaces that diagnostic with [audit23](behavior-graph-construction-audit.md#audit23)'s real chain — `[context]` → `hkbCharacter::character`, `setup` (`+0x50`) → `hkbCharacterSetup::data` (`+0x40`) → `hkbCharacterData::footIkDriverInfo` (`+0x88`) — expressed entirely through declared members, with `[graph+0x100]` typed as `hkbFootIkDriver` (`disableFootIk`, `+0x4A`). Every intermediate passes the new engine-free [`observation_chain_policy.h`](../src/animation/behavior_graph/observation_chain_policy.h) before it is dereferenced, so an implausible value is reported as `null` instead of faulting. The row's fields become `character/setup/data/footik-info`; no native call, budget or acceptance criterion changes.

Build identity: `CharacterPanel-scenegraph-behavior-graph-v20a-chain-fix-20261027-7d18a90787-cl94faaed0c6-20261027T135614Z` (clean HEAD `7d18a907872bf417ba6b3d9d0883c420a4f918cb`, submodule `94faaed0`; no `+dirty`). DLL SHA-256 `691f7592e2fa22c1de5c636c6e0f089a8731dd9aa79aa7f386a24581ba727f54` (1,254,400 bytes), PDB SHA-256 `5b3d8cc8daf5a9b27da298f360e95067144d463d1eeb92c1e1cd2f60c48e7c1c` (35,483,648 bytes); CodeView/PDB GUID `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}`, age 321. Configure/build exited 0 with only the existing install-rule and `cl` D9025 warnings. Three engine-free cases were compiled with the local `g++` 15.1 under `-Wall -Wextra -Werror` and pass: the new `observation_chain_policy` case (11 value rows), the v20 guard case (22 rows) and the frame-trace case set.

Package: `build/behavior-graph-v20a-chain-fix-20261027/test-package/` (`SKSE/Plugins/{CharacterPanel.dll|.pdb|.ini}`, `README-测试步骤.md`, `manifest.json` `0f2398cb…` 8,255 bytes); ZIP `CharacterPanel-behavior-graph-v20a-chain-fix-20261027.zip` is 9,747,510 bytes, SHA-256 `f4586e163acd2bd012b749d5d454f07fdb9eebedec40e3965fa0265354c1abf6`, five forward-slash entries re-extracted and re-hashed against the manifest. Package INI 1,332 bytes `c8d7c75e…`; repository sample stays `off`.

Deployment (2026-10-27 21:57): the v20 trio was backed up to `dist/deploy-backup-20261027-v20/` (DLL `13688a9d…`, PDB `07a509da…`, INI 1,078 bytes `95528858…` with the crash note), the MO2 mod now holds this DLL/PDB, and the deployed INI was 1,073 bytes `6e9d2005…` with `IndependentGraph=inject`; all other keys unchanged. The revert chain is now this v20 backup, then `dist/deploy-backup-20261026-v19/`, then the v18 pair.

First deployed run (2026-10-27 22:02): the loaded `SCENEGRAPH BUILD` matched this identity, the guard passed, the corrected g3-gates row reported `character/setup/data/footik-info` all non-null, and the drive completed 120 steps with `arm-observed=yes`, filled output headers and a moving candidate pose (`bc160a8c…`→`63f638a6…`→`8fb4cd33…`) while the source stayed byte-stable — see the [v20a run record](independent-behavior-graph.md#g2-v20a-run). No crash and no `[E]`. After adjudication the deployed INI was returned to `IndependentGraph=off`; the v20a DLL/PDB stay in place dormant, and G2 remains NOT PASSED because no bone-level or finite-value evidence exists yet.

<a id="v21-pose-content-2026-10-27"></a>
## V21 pose-content decode build (2026-10-27)

The [v21 contract](independent-behavior-graph.md#g2-v21-contract) adds a read-only decode of `character.poseLocal` at steps 0/60/120: every entry is read through the declared `hkQsTransform` (0x30 stride, capped at 256 entries), checked for finiteness over translation xyz / rotation xyzw / scale xyz, compared component-wise with the previous checkpoint (1e-6 threshold) and with the source's own `poseLocal`, and the candidate/source identical-entry count is reported for aliasing. Four index-spread bones (`0 / ⅓ / ⅔ / last`, i.e. 0/38/76/115 for the observed 116-bone skeleton) are named in dedicated rows using a bounded, plausibility-checked name read. The pure arithmetic is in [`pose_content_policy.h`](../src/animation/behavior_graph/pose_content_policy.h) with an engine-free case. No native call, write, REL id or previous budget changes; the new rows are `pose-content` (≤3) plus `pose-bone` (≤12), accounted separately from `GRAPH FRAME` 30+1, `INDEPENDENT GRAPH` 40 and `BEHAVIOR GRAPH` 36.

Build identity: `CharacterPanel-scenegraph-behavior-graph-v21-pose-content-20261027-fe7c4d15e1-cl94faaed0c6-20261027T141004Z` (clean HEAD `fe7c4d15e19aae851bdb444d6d501000a9bf7261`, submodule `94faaed0`; no `+dirty`). DLL SHA-256 `e088065152768a1abd3f207e5937cd04a9eb3b6bb7937e1b3ed38527ddb6d2b5` (1,267,200 bytes), PDB SHA-256 `787b30055bef0bd73ffd8f0fb2e029b564f3cdea37516e7445a985f9dc58910f` (35,614,720 bytes); CodeView/PDB GUID `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}`, age 322. The first compile failed at `independent_graph.cpp:1080` because `hkArray::operator[]` takes `size_type` (cl C4267 under `/WX`); indexing the declared `data()` array fixed it and the rebuild exited 0 with only the existing install-rule and D9025 warnings. Four engine-free cases pass with the local `g++` 15.1 under `-Wall -Wextra -Werror`: pose content (20 assertions), observation chain (11 rows), generation entry (22 rows) and frame trace (3 cases).

Package: `build/behavior-graph-v21-pose-content-20261027/test-package/` (`SKSE/Plugins/{CharacterPanel.dll|.pdb|.ini}`, `README-测试步骤.md`, `manifest.json` `e2873121…` 6,958 bytes); ZIP `CharacterPanel-behavior-graph-v21-pose-content-20261027.zip` is 9,928,507 bytes, SHA-256 `4cfa5ac83318ef877e7d915bba3a71ecdb17fbc1e8c010025eb73a9baebf93ed`, five forward-slash entries re-extracted and re-hashed against the manifest. Package INI 1,278 bytes `efff49a5…`; repository sample stays `off`.

Deployment (2026-10-27 22:11): the v20a trio was backed up to `dist/deploy-backup-20261027-v20a/` (DLL `691f7592…`, PDB `5b3d8cc8…`, INI 1,059 bytes `6e6f668f…` with the run note), the MO2 mod now holds this DLL/PDB, and the deployed INI is `inject` (1,075 bytes `11798909…`); all other keys unchanged. **One run happened at 22:18**: it hit pre-registered branch 3 (`source-equal` 8/21/15) and stopped, which the [v21 run record](independent-behavior-graph.md#g2-v21-run) audits as a criterion false positive (distinct `poseLocal` addresses, candidate hashes bit-identical across two runs while the source hash differed, and `pose_sample_identical` being exact ten-component equality). The deployed INI returned to `off` at 22:20 and both files stayed; G2 remains NOT PASSED.

<a id="v22-alias-watch-2026-10-27"></a>
## V22 alias-watch build (2026-10-27)

The [v22 contract](independent-behavior-graph.md#g2-v22-contract) replaces the v21 aliasing watch after that watch fired on a criterion the [v21 run record](independent-behavior-graph.md#g2-v21-run) audits as a false positive. `pose_sample_identical` is exact ten-component equality, so counting candidate/source equal entries can never separate constant bones from a shared buffer. The build adds two decidable observations and no native behaviour: `pose_buffer_alias` compares the two `character.poseLocal` pointers, and `watch_aliasing` reports `equal_moving` (identical to the source **and** changed since the step-0 baseline by more than 1e-6) alongside `equal_static`. The raw `source-equal` count is still printed for round-to-round comparability but no longer gates. The `pose-content` row gains three fields and keeps its three-row budget; `pose-bone` rows, the `63589(mode0)` entry, the guard, the eye point, 120 x 1/60 drive, world/ragdoll/slot/event/retention recipes and every other budget are untouched.

Commands (same preset as every previous round; the proxy variables are cleared because this shell exports both cases and MSBuild rejects the duplicate switch):

```powershell
cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=behavior-graph-v22-alias-watch-20261027
cmake --build --preset Release
```

Build identity: `CharacterPanel-scenegraph-behavior-graph-v22-alias-watch-20261027-22ef58464f-cl94faaed0c6-20261027T145636Z` (clean HEAD `22ef58464fae657af3f82ae60df2eaffe9b6400b`, submodule `94faaed0`; no `+dirty`). DLL SHA-256 `5756e0e647056cbaf1a8664007328c8289b5c66d441e254975ecd348daa15aa2` (1,268,736 bytes), PDB SHA-256 `b763d05fe0528e74b02413d2f2027cb1697187f706e0bc390c24a12b38bb04d0` (35,631,104 bytes); CodeView/PDB GUID `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}`, age 323. Configure and build exited 0 with only the existing install-rule and `cl` D9025 `/Ob2`→`/Ob3` warnings; no dependency install or update. Four engine-free cases pass with the local `g++` 15.1 under `-Wall -Wextra -Werror`: pose content (36 assertions, up from 20), observation chain (11 rows), generation entry (22 rows) and frame trace (3 cases).

Package: `build/behavior-graph-v22-alias-watch-20261027/test-package/` (`SKSE/Plugins/{CharacterPanel.dll|.pdb|.ini}`, `README-测试步骤.md`, `manifest.json` `c9878cc7…` 7,468 bytes); ZIP `CharacterPanel-behavior-graph-v22-alias-watch-20261027.zip` is 9,921,485 bytes, SHA-256 `be5bd284d6c927157828cb22c7ec242533d74af368bd2f420aa48723083d2928`, five forward-slash entries re-extracted and re-hashed against the manifest. The package INI is the unchanged v21 test fragment (`inject`, 1,278 bytes `efff49a5…`); the repository sample stays `off`.

Deployment (2026-10-27 22:59): the v21 trio was backed up to `dist/deploy-backup-20261027-v21/` (DLL `e0880651…`, PDB `787b3005…`, `off` INI 1,058 bytes `98a2d082…` with the run note), the MO2 mod now holds this DLL/PDB (`5756e0e6…` / `b763d05f…`, byte-identical to the package), and the deployed INI is `inject` (1,056 bytes `e7ba0854…`) with the v21 run note replaced by a v22 deployment note. **One run happened at 23:03**: identity matched, no crash, no `[E]`, and the revised gate passed — `alias=no` at all three checkpoints, `source-equal-moving=0` at 60/120, `moved=94`, and two of the four sampled bones moving, with `source-equal-static` equal to the raw `source-equal` count (21/15). That closes the v21 false-positive audit and establishes pose content evidence; G2 remains NOT PASSED for continuity, semantic correspondence and scene application. The deployed INI returned to `off` after the run (1,061 bytes `cc0572ca…`) and both files stayed. See the [v22 run record](independent-behavior-graph.md#g2-v22-run).

<a id="v23-clip-ref-2026-10-27"></a>
## V23 clip-reference build (2026-10-27)

The [v23 contract](independent-behavior-graph.md#g2-v23-contract) turns "meaningfully ahead" into a decidable observation: are the finite, changing, un-aliased `poseLocal` values the sample of an active clip at that clip's own time? Each checkpoint walks the candidate's `activeNodes` (first 256 entries), accepts a `nodeClone` as a clip generator only when its vtable equals `RE::VTABLE_hkbClipGenerator[0].address()`, reads `animationName`/`localTime`/`mode`/`playbackSpeed`/`binding`, samples the bound animation at `localTime` through `SamplePartialTracks`, maps tracks to bones with `transformTrackToBoneIndices` and compares every mapped entry against `poseLocal`. Rotations are compared by `1-|dot|` of the unit quaternions so q and -q agree; epsilons are pre-registered at 1e-4 / 1e-5 / 1e-4. **This is the first round that adds a native call**: `SamplePartialTracks` is a const virtual on `hkaAnimation`, the same path the display player uses every frame, and it writes only the logging lambda's temporary buffer. Entry, guard, eye point, 120 x 1/60 drive, world/ragdoll/slot/event/retention recipes and every earlier row budget are unchanged; the new rows are `clip-ref` (≤3 per checkpoint, ≤9 total).

Commands (proxy variables cleared for the reason recorded above):

```powershell
cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=behavior-graph-v23-clip-ref-20261027
cmake --build --preset Release
```

Build identity: `CharacterPanel-scenegraph-behavior-graph-v23-clip-ref-20261027-ddb58bc269-cl94faaed0c6-20261027T151451Z` (clean HEAD `ddb58bc`, submodule `94faaed0`; no `+dirty`). DLL SHA-256 `efa90c218e97cedb07bf65014fc00965f748f5c251a454e2f1dc77c2ddbda686` (1,277,440 bytes), PDB SHA-256 `f7e3e2c69cc58169ae99af5082504d12f8a56683e974134c52e3f7147b426581` (35,696,640 bytes); CodeView/PDB GUID `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}`, age 327. Two compiles were needed. The first failed at `independent_graph.cpp:1193` with cl C4834 under `/WX` because `clip_reference_agrees` is `[[nodiscard]]` while the caller only accumulates; that attribute was removed (the function's purpose is the accumulator, the bool is for tests). The second build added the pointer filter the v20 crash demanded: `clip->binding` was previously dereferenced after a null check only, and is now filtered with `plausible_object_pointer` before `animation` is read; that changed the binary, so the identity was re-stamped from the hardening commit instead of shipping a binary whose identity described the earlier source. The recorded build exited 0 with only the existing install-rule and D9025 warnings. Five engine-free cases pass with the local `g++` 15.1 under `-Wall -Wextra -Werror`: pose content (36 assertions), clip reference (19 assertions, new), observation chain (11 rows), generation entry (22 rows) and frame trace (3 cases).

Package: `build/behavior-graph-v23-clip-ref-20261027/test-package/` (`SKSE/Plugins/{CharacterPanel.dll|.pdb|.ini}`, `README-测试步骤.md`, `manifest.json` `2f143a77…` 7,373 bytes); ZIP `CharacterPanel-behavior-graph-v23-clip-ref-20261027.zip` is 9,928,402 bytes, SHA-256 `05ac4a3ef1bc2f7cb25985b74c4850b3010ccc14644ea3197259ff0e836006e9`, five forward-slash entries re-extracted and re-hashed against the manifest. The package INI is the unchanged v21 fragment (`inject`, 1,278 bytes `efff49a5…`); the repository sample stays `off`.

Deployment (2026-10-27 23:16): the v22 trio was backed up to `dist/deploy-backup-20261027-v22/` (DLL `5756e0e6…`, PDB `b763d05f…`, `off` INI 1,061 bytes `cc0572ca…` with the run note), the MO2 mod now holds this DLL/PDB (byte-identical to the package), and the deployed INI is `inject` (1,072 bytes `655a9c89…`). **One run happened at 23:19**: identity matched, no crash, no `[E]`, and the round produced 8 `clip-ref` rows. Branch 5 fired: the only real comparison (step 0, `male\MT_Idle.HKX`) agreed on 22 of 99 tracks with `max-dpos` 3.98, and that checkpoint still holds the bind pose. At steps 60/120 every reported binding has an empty `transformTrackToBoneIndices`, so `mapped=0` and no comparison happened — a state the contract did not pre-register. Structurally the round is the most informative so far: the candidate runs `H2H_Idle` + `1HM_Idle` + `SCAR_1hmReadyDummy` as a synchronised stack, with clip time advancing 0.0167 → 0.1833 → 1.2000 over 120 steps (2.0 s simulated). The deployed INI returned to `off` (1,077 bytes `02f37ace…`). G2 remains NOT PASSED. See the [v23 run record](independent-behavior-graph.md#g2-v23-run).

<a id="v24-layer-census-2026-10-27"></a>
## V24 layer census build (2026-10-27)

The [v24 contract](independent-behavior-graph.md#g2-v24-contract) closes the gap the v23 run exposed: at steps 60/120 every active clip reported `mapped=0` because its `hkaAnimationBinding::transformTrackToBoneIndices` is empty. [Audit25](behavior-graph-construction-audit.md#audit25) settled that state at instruction level on the AE 1.6.1170 image — `ConvertTrackPoseToBonePose` (REL 60005, `0xB03380`) does `0xB033C0 cmp [rdx+8],0` / `0xB033C4 sete`, then `0xB03405 movzx esi, bx` on the empty branch (`bone = track`) and `0xB03411 movzx esi, word [rax+rcx*2]` on the table branch — so this build compares with the engine's own identity semantics instead of skipping. Two further observations ride along: the census rises from 3 to 8 slots and reports `animationBindingIndex` and map length, and a `clip-clock` row at steps 0/20/40/60/80/100/120 turns the clip clock into a curve. `collect_active_clips` is shared by both rows; the only native call is still the const `SamplePartialTracks`. No policy header changed.

Commands (proxy variables cleared for the reason recorded above):

```powershell
cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=behavior-graph-v24-layer-census-20261027
cmake --build --preset Release
```

Build identity: `CharacterPanel-scenegraph-behavior-graph-v24-layer-census-20261027-50c2396d66-cl94faaed0c6-20261027T153521Z` (clean HEAD `50c2396d66`, submodule `94faaed0`; no `+dirty`). DLL SHA-256 `13bc2b126b1cf2a30eb32d7a44128bb4561788d73b787f7a9e218e23036f41d6` (1,282,560 bytes), PDB SHA-256 `c4a72f086c5ac12186870d7b35e3859dc348ed68eb8cb8bf8f7f15a5162a42e0` (35,770,368 bytes); CodeView/PDB GUID `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}`, age 329. Configure and build exited 0 with only the existing install-rule and D9025 warnings. Five engine-free cases pass with the local `g++` 15.1 under `-Wall -Wextra -Werror`: pose content (36 assertions), clip reference (19), observation chain (11 rows), generation entry (22 rows) and frame trace (3 cases).

Package: `build/behavior-graph-v24-layer-census-20261027/test-package/` (`SKSE/Plugins/{CharacterPanel.dll|.pdb|.ini}`, `README-测试步骤.md`, `manifest.json` `7e47d6fc…` 6,268 bytes); ZIP `CharacterPanel-behavior-graph-v24-layer-census-20261027.zip` is 10,015,469 bytes, SHA-256 `68991ca70d5d8e81da0c47eccfee7880c5151634672a547a6f4685b4e8cbaa32`, five forward-slash entries re-extracted and re-hashed against the manifest. The package INI is the unchanged v21 fragment (`inject`, 1,278 bytes `efff49a5…`); the repository sample stays `off`.

Deployment (2026-10-27 23:38): the v23 trio was backed up to `dist/deploy-backup-20261027-v23/` (DLL `efa90c21…`, PDB `f7e3e2c6…`, `off` INI 1,077 bytes `02f37ace…` with the run note), the MO2 mod now holds this DLL/PDB (byte-identical to the package), and the deployed INI is `inject` (1,062 bytes `ac255097…`). **One run happened at 23:48**: identity matched, no crash, no `[E]`, 9 `clip-ref` and 7 `clip-clock` rows. Every identity-mapped binding reported `mapped=99/97` with a full `compared` count, so audit25's semantics held at runtime; `H2H_Idle` (binding-index 681) owned 90 of 99 tracks at step 120 with rotation error ≤6.1e-5 across all 99, which is the first layer attribution and satisfies the v24 gate. The clock row showed the stack switching mid-drive (`H2H_Equip` alone at steps 20/40, the idle stack from step 60) and the idle clock advancing 0.75x-1.55x per drive step rather than 1x, leaving continuity as the only open G2 item. The deployed INI returned to `off` (1,046 bytes `1424473c…`). See the [v24 run record](independent-behavior-graph.md#g2-v24-run).

<a id="v25-step-clock-2026-10-27"></a>
## V25 step-clock build (2026-10-27)

[Audit26](behavior-graph-construction-audit.md#audit26) established that the clip clock consumes dt and nothing else: `hkbClipGenerator::Update` (`0xACDE40`) hands the advance to `0xACFDE0`, which computes `new = old + dt x speed`, `speed = (effDuration/enforcedDuration or 1) x playbackSpeed`, clamped to `[cropStart, cropStart+effDuration]`. The v24 lag of 0.75x-1.55x therefore cannot come from the clock's own arithmetic. The [v25 contract](independent-behavior-graph.md#g2-v25-contract) makes both remaining explanations readable: `clip-ref` now reports `enforced` (`hkbClipGenerator::enforcedDuration`), `crop-sum` (`hkaDefaultAnimationControl::cropStartAmountLocalTime + cropEndAmountLocalTime`) and `eff-duration` (`duration - crop-sum`, the same expression as `0xACF340`), which rules out a constant multiplier; and a new `clip-steps` row holds one character per drive step with that step's `localTime` delta in 1/60 frames (`.`=0, `1`-`9`, `A`-`Z`=10-35, `N`=backwards, `-`=absent), so a periodic gap versus a fractional speed become distinguishable without 121 log rows. Entry, guard, eye point, the drive and every earlier row are unchanged; the only native call is still the const `SamplePartialTracks`.

Commands (proxy variables cleared for the reason recorded above):

```powershell
cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=behavior-graph-v25-step-clock-20261027
cmake --build --preset Release
```

Build identity: `CharacterPanel-scenegraph-behavior-graph-v25-step-clock-20261027-862cebdf1b-cl94faaed0c6-20261027T155811Z` (clean HEAD `862cebdf1b`, submodule `94faaed0`; no `+dirty`). DLL SHA-256 `d8ca80bbf76693b23a3faafa46c33158c853972abb54dd157717874971405463` (1,290,752 bytes), PDB SHA-256 `a468bead87e32664fe283c0f9c85d2b4b9e8a7516371e789b3c56e2ae69ddbe6` (35,860,480 bytes); CodeView/PDB GUID `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}`, age 331. Configure and build exited 0 with only the existing install-rule and D9025 warnings. Five engine-free cases pass with the local `g++` 15.1 under `-Wall -Wextra -Werror`: pose content (36 assertions), clip reference (19), observation chain (11 rows), generation entry (22 rows) and frame trace (3 cases).

Package: `build/behavior-graph-v25-step-clock-20261027/test-package/` (`SKSE/Plugins/{CharacterPanel.dll|.pdb|.ini}`, `README-测试步骤.md`, `manifest.json` `ba4bc726…` 5,571 bytes); ZIP `CharacterPanel-behavior-graph-v25-step-clock-20261027.zip` is 10,029,342 bytes, SHA-256 `15820120451f95a55c799fbd40f8c584bbe020aa880448e05e8a8abe4b2732d9`, five forward-slash entries re-extracted and re-hashed against the manifest. The package INI is the unchanged v21 fragment (`inject`, 1,278 bytes `efff49a5…`); the repository sample stays `off`.

Deployment (2026-10-27 23:59): the v24 trio was backed up to `dist/deploy-backup-20261027-v24/` (DLL `13bc2b12…`, PDB `c4a72f08…`, `off` INI 1,046 bytes `1424473c…` with the run note), the MO2 mod now holds this DLL/PDB (byte-identical to the package), and the deployed INI is `inject` (1,057 bytes `4af7e8ee…`). **One run happened at 2026-10-28 00:03**: identity matched, no crash, no `[E]`, five `clip-steps` rows. The bitstrings settle the clock question: the three idle clips advanced 72 frames over 72 drive steps (exactly 1.000x), and `H2H_Equip` advanced 50 frames, its own `duration`, before stopping. Delivery is batched though - twelve single-frame steps, then 15 frames every 15 steps with 14 zero steps between - so the v24 "0.75x lag" is a sampling artefact of a 20-step window against a 15-step period and that reading is withdrawn. The deployed INI returned to `off` (1,063 bytes `e910d4e8…`). See the [v25 run record](independent-behavior-graph.md#g2-v25-run).

<a id="v26-pose-step-2026-10-28"></a>
## V26 per-step pose build (2026-10-28)

The [v26 contract](independent-behavior-graph.md#g2-v26-contract) answers the one item v25 left open. v25 showed the idle clip clock advances exactly 1.000x but in batches - 15 frames every 15 drive steps, 14 zero steps between - so the remaining question is whether `poseLocal` follows that batching (a 4 Hz slideshow) or changes every step. This build reads `poseLocal` at the end of every drive step, compares the ten meaningful components against the previous step with `pose_sample_max_delta`, and writes one bucketed character per step (`.` = 0, `1` <= 1e-5, `2` <= 1e-4, `3` <= 1e-3, `4` <= 1e-2, `5` > 1e-2) into a single `pose-steps` row. No native call was added; entry, guard, drive and every earlier row are unchanged.

Commands (proxy variables cleared for the reason recorded above):

```
cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=behavior-graph-v26-pose-step-20261028
cmake --build --preset Release
```

Build identity: `CharacterPanel-scenegraph-behavior-graph-v26-pose-step-20261028-aed15ad6c0-cl94faaed0c6-20261027T160910Z` (clean HEAD `aed15ad6c0`, submodule `94faaed0`; no `+dirty`). DLL SHA-256 `6c117d47ced99f149df1024a35c9cc4919ad6b7fdef9606f57f93d21f56066c7` (1,294,848 bytes), PDB SHA-256 `9203291b9fd0175602d7389ebc479b9e16e76abea02e18475d3253895e641a13` (35,909,632 bytes); CodeView/PDB GUID `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}`, age 333. Configure and build exited 0 with only the existing install-rule and D9025 warnings. Five engine-free cases pass with the local `g++` 15.1 under `-Wall -Wextra -Werror`.

Package: `build/behavior-graph-v26-pose-step-20261028/test-package/` (`SKSE/Plugins/{CharacterPanel.dll|.pdb|.ini}`, `README-测试步骤.md`, `manifest.json` `a02e25c1…` 4,824 bytes); ZIP `CharacterPanel-behavior-graph-v26-pose-step-20261028.zip` is 10,029,787 bytes, SHA-256 `d3d7f1b71048000ca26df5845d585f8662e3f99907da2cf28ac2df2f572e5f17`, five forward-slash entries re-extracted and re-hashed against the manifest. The package INI is the unchanged v21 fragment (`inject`, 1,278 bytes `efff49a5…`); the repository sample stays `off`.

Deployment (2026-10-28 00:10): the v25 trio was backed up to `dist/deploy-backup-20261027-v25/` (DLL `d8ca80bb…`, PDB `a468bead…`, `off` INI 1,063 bytes `e910d4e8…` with the run note), the MO2 mod now holds this DLL/PDB (byte-identical to the package), and the deployed INI is `inject` (1,042 bytes `29692657…`). **One run happened at 00:12**: identity matched, no crash, no `[E]`, and the single `pose-steps` row read `changed=119` of 120 comparisons with every non-baseline character in the >1e-2 bucket. The pose therefore changes on every drive step, which retires the 4 Hz worry the v25 clock batching suggested (the sampled time is not the batched `localTime` field) and closes the last open G2 item. The deployed INI returned to `off` (1,041 bytes `04c2af00…`). See the [v26 run record](independent-behavior-graph.md#g2-v26-run).

<a id="v27-display-pose-2026-10-28"></a>
## V27 display handoff build (2026-10-28)

The [v27 contract](independent-behavior-graph.md#g2-v27-contract) puts the candidate's pose on screen for the first time. G2's evidence up to v26 came entirely from buffers, so this build converts the retained candidate's `poseLocal` into `(bone name, NiTransform)` pairs and lets `AnimationController::advance()` apply them through the existing name→node map, instead of the OAR clip sampler. Four files change: `independent_graph.{h,cpp}` remember the retained candidate's `hkbCharacter*` and expose the read-only `held_display_pose`, `settings.{h,cpp}` add the `DisplayPose` key, and `controller.cpp` branches at the top of `advance()`. **No native call is added** - the branch only reads `poseLocal` and the skeleton names - and the pose stays frozen at the last driven step, so this round establishes the wiring, not playback. `DisplayPose=false` or a missing candidate leaves the original path untouched.

The first compile failed with C2065 because the retained-character assignment referenced `candidate` outside its block scope; capturing the pointer at the point where the graph is deliberately leaked (`retained_character`) and storing it at function end fixed it.

Commands (proxy variables cleared for the reason recorded above):

```
cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=behavior-graph-v27-display-pose-20261028
cmake --build --preset Release
```

Build identity: `CharacterPanel-scenegraph-behavior-graph-v27-display-pose-20261028-c894c956f8-cl94faaed0c6-20261027T162057Z` (clean HEAD `c894c956f8`, submodule `94faaed0`; no `+dirty`). DLL SHA-256 `b973aa5bc72d86e1ddff3db8d5c868731b49075f19c329a2539edd936ab450b5` (1,298,944 bytes), PDB SHA-256 `75a228f51d814055f304bd6fd43f9d1e9b747131ad8c8af4704fcffd45c8e4b0` (35,926,016 bytes); CodeView/PDB GUID `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}`, age 335. Configure and build exited 0 with only the existing install-rule and D9025 warnings. Five engine-free cases pass with the local `g++` 15.1 under `-Wall -Wextra -Werror`.

Package: `build/behavior-graph-v27-display-pose-20261028/test-package/` (`SKSE/Plugins/{CharacterPanel.dll|.pdb|.ini}`, `README-测试步骤.md`, `manifest.json` `d3545033…` 5,020 bytes); ZIP `CharacterPanel-behavior-graph-v27-display-pose-20261028.zip` is 10,018,217 bytes, SHA-256 `6a195266c2b33af3185f03a586291fb43753d8e84f422fa15842b85e60394255`, five forward-slash entries re-extracted and re-hashed against the manifest. The package INI is the v21 fragment plus `DisplayPose=true` (1,295 bytes `618b1081…`); the repository sample keeps `DisplayPose=false`.

Deployment (2026-10-28 00:21): the v26 trio was backed up to `dist/deploy-backup-20261028-v26/`, the MO2 mod now holds this DLL/PDB (byte-identical to the package), and the deployed INI is `inject` + `DisplayPose=true` (1,063 bytes `2834670d…`). **No run has happened yet.**

<a id="v28-display-step-2026-10-28"></a>
## V28 per-frame display step build (2026-10-28)

v27 established the display handoff and the user confirmed it visually: `ANIMATION DISPLAY … bones=116`, the panel showing the candidate's `H2H_Idle` stance, frozen by design. The [v28 contract](independent-behavior-graph.md#g2-v28-contract) makes it move by advancing the retained graph once per rendered frame through the same `63589(candidate, &mode0)` entry the bounded drive used, then applying the resulting `poseLocal`. A failed step falls back to the v27 frozen pose, and `DisplayStep=false` returns to v27. Steps 1/60/120 log a pose hash, which separates "did the graph advance" from "did the screen follow".

This is the first round that calls the native generation entry from the render path, once per frame. The per-frame path has no world borrow and no ragdoll slot work; the entry's gates (setup / animationSkeleton / behaviorGraph non-null, `+0x12C` active) do not depend on them, but if the three hashes repeat the entry does not self-advance in isolation and the update chain becomes the next question.

Commands (proxy variables cleared for the reason recorded above):

```
cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=behavior-graph-v28-display-step-20261028
cmake --build --preset Release
```

Build identity: `CharacterPanel-scenegraph-behavior-graph-v28-display-step-20261028-44dcdf4663-cl94faaed0c6-20261027T162729Z` (clean HEAD `44dcdf4663`, submodule `94faaed0`; no `+dirty`). DLL SHA-256 `e3f9ade882fb33eb7112026ca057df0176f06f91385597de99ec857bbf6b60e8` (1,302,016 bytes), PDB SHA-256 `3acff4afa5b5c1c8dd5748bd12ee4770e313b1b1b4c19056dcbf769777e207d9` (35,958,784 bytes); CodeView/PDB GUID `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}`, age 337. Configure and build exited 0 with only the existing install-rule and D9025 warnings. Five engine-free cases pass with the local `g++` 15.1.

Package: `build/behavior-graph-v28-display-step-20261028/test-package/` (`SKSE/Plugins/{CharacterPanel.dll|.pdb|.ini}`, `README-测试步骤.md`, `manifest.json` `46ae35ee…` 4,357 bytes); ZIP `CharacterPanel-behavior-graph-v28-display-step-20261028.zip` is 10,015,286 bytes, SHA-256 `d2965ca80f24c5f4415b9f3e0f1a066f6840e86660cbaca4342ea25e28b1551a`, five entries re-extracted and re-hashed against the manifest. The package INI carries all three experiment keys (`inject`, `DisplayPose=true`, `DisplayStep=true`); the repository sample keeps every switch off.

Deployment (2026-10-28 00:29): the v27 trio was backed up to `dist/deploy-backup-20261028-v27/`, the MO2 mod now holds this DLL/PDB (byte-identical to the package), and the deployed INI carries the three keys (1,070 bytes `0866cec7…`). **No run has happened yet.**

<a id="v29-display-pipeline-2026-10-28"></a>
## V29 per-frame pipeline step build (2026-10-28)

The v28 run was a clean negative result: three identical pose hashes (`7d568c4d…`) across 120 per-frame calls spread over 3.35 s, with the figure visibly frozen. Comparing it against the batch showed why — the bounded drive does not just call `63589` per step, it runs the engine's own frame pipeline first:

```
63555 construct(shell, nullptr, false)      // scratch shell on the stack
63602 frame_pipeline(shell, candidate)      // hkbBehaviorGraph update -> clip advance
63556 shell_destroy(shell)
63589 (candidate, &mode0)                   // sampling entry only
```

The [v29 contract](independent-behavior-graph.md#g2-v29-contract) reproduces that core once per rendered frame inside `step_display_pose`. **This is the first round to put 63602 into the render path**; the batch ran the same three calls 120 times without a crash, and the shell uses stack storage destroyed immediately.

Commands (proxy variables cleared for the reason recorded above):

```
cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=behavior-graph-v29-display-pipeline-20261028
cmake --build --preset Release
```

Build identity: `CharacterPanel-scenegraph-behavior-graph-v29-display-pipeline-20261028-04903ed263-cl94faaed0c6-20261027T165004Z` (clean HEAD `04903ed263`, submodule `94faaed0`; no `+dirty`). DLL SHA-256 `ce712e2058522d90e2cda9ca6fdafa1e6725868113eff5feda1ffb07282db79f` (1,302,016 bytes), PDB SHA-256 `6157150ea25d19c06c502c8c79ef015d078160294c8b4b04cc900269141b7156` (35,958,784 bytes); CodeView/PDB GUID `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}`, age 339. Configure and build exited 0 with only the existing install-rule and D9025 warnings. Five engine-free cases pass.

Package: `build/behavior-graph-v29-display-pipeline-20261028/test-package/` (`SKSE/Plugins/{CharacterPanel.dll|.pdb|.ini}`, `README-测试步骤.md`, `manifest.json` `12970d32…` 4,110 bytes); ZIP `CharacterPanel-behavior-graph-v29-display-pipeline-20261028.zip` is 9,996,292 bytes, SHA-256 `42f92e948c47af21eaada48c64665a70a4d1b44f1abc0b559f0f1daed5de6405`, five entries re-extracted and re-hashed against the manifest. The package INI carries the three experiment keys; the repository sample keeps every switch off.

Deployment (2026-10-28 00:51): the v28 trio was backed up to `dist/deploy-backup-20261028-v28/`, the MO2 mod now holds this DLL/PDB (byte-identical to the package), and the deployed INI carries the three keys (1,095 bytes `468fb691…`). **No run has happened yet.**

<a id="v30-display-gates-2026-10-28"></a>
## V30 display gate diagnostics build (2026-10-28)

v28 called only `63589`; v29 added the batch's pipeline (`63555 → 63602 → 63556`). Both produced **the identical pose hash** `7d568c4dee1ac065`, which rules out "the advance is too small" and points at the calls changing nothing on the display path. This round adds no recipe: `step_display_pose` logs the gates that `63587`/`63589` read — `+0x12C` (active), `+0x12E` (children), `+0x245`, `+0x246`, `+0x240` (word), `+0x110`, `+0x208` — plus both output slots' `numData` (`+0x32`), on calls 1 and 60. Slot pointers pass `plausible_object_pointer` first and report `-1` when unreadable.

Commands (proxy variables cleared for the reason recorded above):

```
cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=behavior-graph-v30-display-gates-20261028
cmake --build --preset Release
```

Build identity: `CharacterPanel-scenegraph-behavior-graph-v30-display-gates-20261028-0829b1d26d-cl94faaed0c6-20261027T165604Z` (clean HEAD `0829b1d26d`, submodule `94faaed0`). DLL SHA-256 `e5b0e57c657751cbec317bc3e53350ce1b509ec55ae8b44a318faf6effa73381` (1,304,064 bytes), PDB SHA-256 `e450627abc459dfee9559e793d722f8cfbb3dc5b0201f7cc9b5744c1e5fa4cc6` (35,975,168 bytes); CodeView age 341. Five engine-free cases pass.

Package: `build/behavior-graph-v30-display-gates-20261028/test-package/` (`manifest.json` `cdebfff0…` 3,919 bytes); ZIP 9,986,675 bytes, SHA-256 `1ce2b765…`, five entries re-hashed against the manifest. Deployment: the v29 trio was backed up to `dist/deploy-backup-20261028-v29/` and the deployed INI keeps the three experiment keys (1,068 bytes `50adad10…`). **No run has happened yet.**

<a id="v31-display-step-2026-10-28"></a>
## V31 shared display step and corrected observations (2026-10-28)

[V31](independent-behavior-graph.md#g2-v31-correction) makes the batch and eligible display use the same existing native step, including the explicit 63587 timestep update, eye record, behavior update flag, bone-count mirror and generation entry. The display borrows the source world only during that step and restores the candidate's previous field. Activity comes from the internal behavior graph; output numData comes through its element. Default experiment switches stay off. No new ABI, dependencies, package, deployment or game run.

Two engine-free cases in [behavior_graph_display_step_test.cpp](../tests/behavior_graph_display_step_test.cpp) passed with assertions and MSVC 14.44.35207. To reproduce, use an x64 VS developer PowerShell with that toolset initialized, from the repository root:

```powershell
New-Item -ItemType Directory -Force build/behavior-graph-v31-display-step-20261028 | Out-Null
cl /nologo /std:c++latest /EHsc /W4 /WX /utf-8 /I src tests/behavior_graph_display_step_test.cpp /Fobuild/behavior-graph-v31-display-step-20261028/display_step_test.obj /Febuild/behavior-graph-v31-display-step-20261028/display_step_test.exe
./build/behavior-graph-v31-display-step-20261028/display_step_test.exe
cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=behavior-graph-v31-display-step-20261028
cmake --build --preset Release
```

The ready local vcpkg root is `D:/Microsoft Visual Studio/2022/Community/VC/vcpkg`; configure passes using the existing installed packages. Proxy variables are cleared only in the build child process. The first restricted build stopped at MSB4184 because it could not read the Windows SDK registration directory; the retry with SDK access reached compilation. A batch-local pose-reader visibility error was corrected by sharing that same reader; the affected rebuild then passes. Remaining warnings are the existing install-rules warning and D9025 `/Ob2` overridden by `/Ob3`.

Build identity: `CharacterPanel-scenegraph-behavior-graph-v31-display-step-20261028-f5ec13f2c2+dirty-cl94faaed0c6-20261028T033354Z`. DLL `build/Release/CharacterPanel.dll`: **1,306,624 bytes**, SHA-256 `a15e75baf36925bc463cb9d6619f8b8f06f71d5c6f38d57afa45952627419b3c`; PDB `build/Release/CharacterPanel.pdb`: **35,753,984 bytes**, SHA-256 `0280e4f8bf9b17de9f6afadfa265a93cf98130b63bd698731f5114737b3eb223`. These are a new local build from the uncommitted correction, not the old v20 DLL or a v30 package. Logs are under `build/behavior-graph-v31-display-step-20261028/`.

**Game playback remains unverified.** Compare meaningful finite bone changes and display motion within v31 over 120 actual display calls, with source before/after controls. V31 display hashes now use the batch hash function; their values must not be compared with v28–v30's different FNV initial value to infer motion. Loaded teardown/global convergence and G3–G6 remain open.

<a id="v32-display-session-2026-10-28"></a>
## V32 display ownership and motion/coverage evidence (2026-10-28)

[V32](independent-behavior-graph.md#g2-v32-display-session) corrects source/controller validity, request/view measurement windows, sign-invariant candidate motion and actual node-write counts. The v31 native-step helper and frame readers are unchanged; all defaults stay off. Exactly two new coherent engine-free cases passed with assertions and MSVC14.44 `/W4 /WX`; the old suite was not rerun. They are `source_sessions_do_not_reuse_stale_views_or_partial_measurements` and `candidate_motion_and_applied_coverage_do_not_overstate_visible_motion` in [behavior_graph_display_session_test.cpp](../tests/behavior_graph_display_session_test.cpp). These are prior verified results; documentation completion reruns neither tests nor build. To reproduce from the repository root in an x64 VS developer PowerShell with MSVC 14.44.35207 initialized:

```powershell
New-Item -ItemType Directory -Force build/behavior-graph-v32-display-session-20261028 | Out-Null
cl /nologo /std:c++latest /EHsc /W4 /WX /utf-8 /I src tests/behavior_graph_display_session_test.cpp /Fobuild/behavior-graph-v32-display-session-20261028/display_session_test.obj /Febuild/behavior-graph-v32-display-session-20261028/display_session_test.exe
./build/behavior-graph-v32-display-session-20261028/display_session_test.exe
cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=behavior-graph-v32-display-session-20261028
cmake --build --preset Release
```

The recorded compile/test/configure/build commands exited 0. The directory-creation line above makes the reproduction snippet self-contained; it is not a newly run check. The build uses the same installed vcpkg packages and ordinary SDK read access as v31; proxy variables are cleared only in its child process. Existing install-rule and D9025 `/Ob2`→`/Ob3` warnings remain. Logs are under `build/behavior-graph-v32-display-session-20261028/`.

Identity: `CharacterPanel-scenegraph-behavior-graph-v32-display-session-20261028-f5ec13f2c2+dirty-cl94faaed0c6-20261028T073724Z`. DLL **1,316,864 bytes**, SHA-256 `7605f2277838109cb209cc7d50c87a75bbca8d89acd3515fdb0100589451d338`; PDB **35,958,784 bytes**, SHA-256 `791aef7e2cac855e851c64d038c154c876a872827a0524536b07675736d3a83e`. Outputs are `build/Release/CharacterPanel.dll` and `.pdb` from that pre-commit working tree. This is a historical configure-time identity at `f5ec13f2c2+dirty`; a later local commit does not relabel either artifact. No binary was rebuilt for the documentation completion. A binary for a new HEAD requires fresh configure then build and a new recorded identity/hash pair; it may still carry `+dirty` while unrelated local files remain. CMake recursively gathers first-party sources and Git status includes untracked files, so the preserved local `src/base/util.cpp`/`util.h` must not be silently treated as part of the tracked commit or as proof of byte-for-byte reproduction from that commit alone.

**No game execution, package or deployment.** Candidate semantic continuity must be rechecked with new runtime data; actual node coverage/source controls and visual display remain separate pending verification under the [v32 checklist](independent-behavior-graph.md#v32-manual-checklist). Historical raw119/120 does not establish semantic motion, and bones=116 did not count applied nodes.

<a id="v33-rebuild-2026-10-28"></a>
## V33 rebuild of the committed v32 code (2026-10-28)

The v32 identity above came from an uncommitted tree and no v31/v32 artifact survived in the checkout: `build/Release/CharacterPanel.dll` was the deployed v30 binary (`e5b0e57c…`, 1,304,064 bytes) and no `build/behavior-graph-v31-*`/`v32-*` directory or package existed. A game run therefore needs a fresh artifact from committed HEAD `d323b35` under a new label; the source is unchanged from the v32 tree, so the contract and the two engine-free cases are the same code.

- Configure: `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=behavior-graph-v33-display-session-20261028` with the lowercase proxy variables removed from the child environment; clean tree, so the identity carries no `+dirty`.
- Build: `cmake --build --preset Release`, exit 0 (incremental against the v30 objects). Only the pre-existing install-rule warning and D9025 `/Ob2`→`/Ob3` remain.
- Engine-free cases rerun on this tree, both exit 0: [behavior_graph_display_session_test.cpp](../tests/behavior_graph_display_session_test.cpp) (`2 display-session regression cases passed`) and [behavior_graph_display_step_test.cpp](../tests/behavior_graph_display_step_test.cpp) (`2 display-step regression cases passed`), object/exe under `build/behavior-graph-v33-display-session-20261028/`. The older policy cases were still not rerun.

Identity: `CharacterPanel-scenegraph-behavior-graph-v33-display-session-20261028-d323b357a8-cl94faaed0c6-20261028T142029Z`, embedded and verified in the DLL. DLL **1,319,424 bytes**, SHA-256 `061d5b8af09c14c1c9fffabdfed82cd4ac5889feabec80bb62bf357b1adadd75`; PDB **36,261,888 bytes**, SHA-256 `5924464d94f0c8843fd1a4dc50ff3651dac9321e12c7b9c4460ffc4fb7eefdbe`. The binary is larger than the recorded v32 one because the label and configure stamp differ, not because of a source change.

Toolchain note for reproduction: the `vcvars64.bat`/`Enter-VsDevShell` route fails in this environment because the sandbox blocks `reg.exe`, so the SDK include paths are never resolved and `cl` stops at `crtdbg.h`. Compiling with explicit `INCLUDE`/`LIB`/`PATH` (`<VS>\VC\Tools\MSVC\14.44.35207` plus `Windows Kits\10` `10.0.26100.0`) works and was the route used here. CMake/MSBuild is unaffected because the cache already carries the resolved SDK.

**Deployed 2026-10-28 22:23 and run the same evening.** The v30 trio in `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\` was first copied to `dist/deploy-backup-20261028-v30/` (DLL `e5b0e57c…`, PDB `e450627a…`, INI `2e150d41…`, 1,094 bytes), then replaced by this DLL/PDB; the deployed copies hash to `061d5b8a…` and `5924464d…`. MO2 profile `AE` lists `+CharacterPanel`, so nothing else needs enabling. The deployed `CharacterPanel.ini` briefly set `IndependentGraph=inject`, `DisplayPose=true`, `DisplayStep=true` (1,338 bytes, SHA-256 `0861a221…`); after the 22:28 session all three were restored to off with a run comment, so the deployed file is now 1,384 bytes, SHA-256 `8beb6286ead09d7cc8fcba955fb8a14efc3a896588375471b312221e448da408`. Settings load at DataLoaded, so a full restart is required either way. The repository sample `config/CharacterPanel.ini` stays default-off. Session result: the [v33 run record](independent-behavior-graph.md#g2-v33-run); the later [v34 sessions](independent-behavior-graph.md#g2-v34-boundaries) record four boundary outcomes with the stated limits.

<a id="v35-registry-probe-2026-10-28"></a>
## V35 registry-count probe (2026-10-28)

> **The premise of this build was wrong.** The 23:16 run printed `registry=300474432->300474432`; re-reading the instructions showed the field is a local parity/sequence value that is never written back, and `63529` is a lock-free append rather than a registry insert. The probe is reverted in [v36](#v36-revert-2026-10-28) and the claim is corrected in the [G1 leftover section](independent-behavior-graph.md#g1-teardown-audit). This record is kept as the negative result.

[G1 leftover two](independent-behavior-graph.md#g1-teardown-audit) turned the hardcoded `registry-probe=unavailable` into a measurement: `registered_graph_count()` read `REL::Offset{0x315C950}` + `0x1F8` + `0x30`, and `phase=retained` printed `registry=<before>-><after>`. Plain data read with a null guard and an exact-AE1170 gate; no native call, no engine write, no Deactivate.

Configure and build used the same commands as v33; the tree was committed first (`1ca2ad6979`) so the identity is clean. The two engine-free suites were **not** rerun for this build — the delta touches only native glue and logging, and neither suite links that code.

Identity: `CharacterPanel-scenegraph-behavior-graph-v35-registry-probe-20261028-1ca2ad6979-cl94faaed0c6-20261028T150959Z`. DLL **1,319,936 bytes**, SHA-256 `9d5cce9ffbfc925155f0f09305c8a14363dbb4c6802e9dd74ccef7db34cc1753`; PDB **36,261,888 bytes**, SHA-256 `c9fdd1d92431098dcfda6ff680af2dc647871321b7e1c3c159d143fc25b6553f`.

**Deployed 2026-10-28 23:11.** The v33 trio was backed up to `dist/deploy-backup-20261028-v33/` (DLL `061d5b8a…`, PDB `5924464d…`, INI `a7140437…`), then replaced. The deployed INI sets `IndependentGraph=inject` only — `DisplayPose`/`DisplayStep` stay false, because the probe runs at load and needs no display stepping. Pre-registered reading, stop conditions and the non-goals are in the [contract](independent-behavior-graph.md#g1-teardown-audit).

<a id="v36-revert-2026-10-28"></a>
## V36 registry-probe revert (2026-10-28)

`1ca2ad6` is reverted by `cee948d` because the field it read is not a registry count. Configure and build used the same commands; the tree was clean at the revert commit, so the identity carries no `+dirty`. The two engine-free suites were not rerun — the revert restores the exact v33 source for that file.

Identity: `CharacterPanel-scenegraph-behavior-graph-v36-registry-probe-revert-20261028-cee948dcf8-cl94faaed0c6-20261028T151759Z`. DLL **1,319,424 bytes**, SHA-256 `ac01ac953dc923b62cfecec17d83bfa8371d0a622ba13c72370f11a233c278c3`; PDB **36,261,888 bytes**, SHA-256 `584e3e4f527e8e929d74dfa40c24116721b2f968c629a966fad848c04b8b0b68`.

**Deployed 2026-10-28 23:18**: the v35 trio went to `dist/deploy-backup-20261028-v35/` (DLL `9d5cce9f…`), the deployed DLL now hashes to `ac01ac95…`, and all three experiment keys are back to `off/false/false`, so the shipped behaviour is the plain OAR product path.

<a id="v37-source-timeline-2026-10-28"></a>
## V37 source timeline recorder (2026-10-28)

First half of G3: a read-only recorder for the player's own graph, sampled once per post-UI frame and called from the existing render hook, so no new hook and no new native call are introduced. It logs only word-variable transitions, the active-node count and a 64-entry node hash, with a 200-line process budget. Contract, read points and pre-registered readings are in the [G3-A contract](independent-behavior-graph.md#g3-a-contract).

New files: [source_timeline.h](../src/animation/behavior_graph/source_timeline.h) / [source_timeline.cpp](../src/animation/behavior_graph/source_timeline.cpp); `settings.cpp/h` gains `SourceTimeline`; [renderer.cpp](../src/render/renderer.cpp) calls it from `post_ui_draw`. The tree was committed first (`81578f5c63`) so the identity is clean.

**No engine-free test was added for this build.** The recorder is native glue over engine offsets; the only pure logic is the diff loop and the FNV mix, and neither has a policy header to host a test. This is a deliberate gap for this probe, not a rerun of the existing suites (which were not executed either).

Identity: `CharacterPanel-scenegraph-behavior-graph-v37-source-timeline-20261028-81578f5c63-cl94faaed0c6-20261028T153941Z`. DLL **1,327,616 bytes**, SHA-256 `7f3bd92eb5e341db50314168fe2a18eaaaad86a84813d5ea13d0130c76fd8103`; PDB **36,327,424 bytes**, SHA-256 `c85cb1926e23c18fa9326ba5d241522c179c9401855bb84ac70ae3ce4ec69208`.

**Deployed 2026-10-28 23:41**: the v36 trio went to `dist/deploy-backup-20261028-v36/` (DLL `ac01ac95…`); the deployed INI sets `SourceTimeline=true` with `IndependentGraph=off` and both display keys false, so the product animation path is untouched.

<a id="v38-settle-2026-10-29"></a>
## V38 settled source timeline (2026-10-29)

The v37 run booked 200 lines in 8.5 seconds — 76 from `TimeDelta`, 91 from a per-frame node hash — and never reached the equip sequence, so the [contract](independent-behavior-graph.md#g3-a-contract) marks that run uncollected. V38 changes the recording rule instead of the threshold: a variable is written only after its new value has survived three consecutive samples, and the node line keeps the count alone (the hash was per-frame noise). Budget, read points and the read-only guarantees are unchanged.

Identity: `CharacterPanel-scenegraph-behavior-graph-v38-source-timeline-settle-20261029-ad15b58ae8-cl94faaed0c6-20261028T160832Z`. DLL **1,327,616 bytes**, SHA-256 `17567d57e8deddadcc14949f9449cb1ba51c87a55992bf73d35aa9b49a94f18f`; PDB **36,343,808 bytes**, SHA-256 `32261d2439d4d472e1cc3e0801b326c63e019a42b8d905adfbfaa6e9931b9b9a`.

**Deployed 2026-10-29 00:09**: the v37 trio went to `dist/deploy-backup-20261029-v37/`, and the INI keeps `SourceTimeline=true` with everything else off. No engine-free test was added for this build either; the change is the same native glue with a different write rule.

<a id="v39-window-2026-10-29"></a>
## V39 bounded timeline window (2026-10-29)

The v38 run lasted 18 seconds and still lost the equip sequence: the source graph runs a roughly 1.2-second cycle (`bVoiceReady`, `BlendJump`, `bIsInMT`, `iLeftHandEquipped`, node count 22↔27↔44↔54) that consumes any always-on budget. V39 stops sampling outside an explicit window: **F9 opens 20 seconds**, the window closes by itself, and the line budget rises to 800. Settle rule, read points and read-only guarantees are unchanged; the hotkey is handled before the scene-graph gate so it works during normal play.

Identity: `CharacterPanel-scenegraph-behavior-graph-v39-timeline-window-20261029-5f2cf53de6-cl94faaed0c6-20261028T161546Z`. DLL **1,328,640 bytes**, SHA-256 `5f2f660a1caba06d954244a0ee019c715684f554281a793db2d3a31494a46191`; PDB **36,352,000 bytes**, SHA-256 `a6a418df4a5155996260e61857d2f4af6aff31420672358785c479b31eeddaf0`.

**Deployed 2026-10-29 00:17**: the v38 trio went to `dist/deploy-backup-20261029-v38/`, the deployed DLL hashes to `5f2f660a…`, and the INI keeps `SourceTimeline=true` with everything else off. The build string now advertises `F9-timeline`.

<a id="v40-f7-2026-10-29"></a>
## V40 timeline hotkey moved to F7 (2026-10-29)

F9 is the game's own quick-load key, so v39's binding was unusable. V40 binds the timeline window to **F7 when no panel is open**; inside the panel F7 keeps its recapture meaning. The window length, settle rule, read points and budget are unchanged; only the input branch moved.

Identity: `CharacterPanel-scenegraph-behavior-graph-v40-timeline-f7-20261029-58d25af47b-cl94faaed0c6-20261028T161853Z`. DLL **1,328,640 bytes**, SHA-256 `5f791d2cedcad54ff97b6c18cc294966617972c0e4ed03ff57c353924dc1bc49`; PDB **36,352,000 bytes**, SHA-256 `139a491a6b3210495d98fe42ab17ad457a653edadafaa8815e54e35cf779055c`.

**Deployed 2026-10-29 00:20**: the v39 trio went to `dist/deploy-backup-20261029-v39/`, the deployed DLL hashes to `5f791d2c…`, and the build string now reads `F7-recapture-or-timeline`.

<a id="v41-panel-gate-2026-10-29"></a>
## V41 F7 gated on the panel state (2026-10-29)

The v40 run loaded `SourceTimeline=true` but F7 only produced `SceneGraph ... command=1 ignored outside paused inventory`: a scene graph object exists outside the pause menu, so "no graph" was the wrong discriminator and the key fell into the recapture branch. V41 gates on `PanelMonitor::is_menu_open()` instead — F7 opens the timeline window outside the panel and keeps recapture inside it. Nothing else changed.

Identity: `CharacterPanel-scenegraph-behavior-graph-v41-timeline-panel-gate-20261029-9bc1a4b03a-cl94faaed0c6-20261028T162406Z`. DLL **1,328,640 bytes**, SHA-256 `3b8f8efe72d388f4870088804e6bf52f27a0d344f9e07c2e8dd933ea3ed099c6`; PDB **36,352,000 bytes**, SHA-256 `e99d04cd65c4c4e6a29a1c91bcac5ec43fd947ffec3aa706a1eb85dadb3812ff`.

**Deployed 2026-10-29 00:25**: the v40 trio went to `dist/deploy-backup-20261029-v40/`, the deployed DLL hashes to `3b8f8efe…`.

<a id="v42-residual-corrections-2026-10-29"></a>
## V42 residual corrections and bounded diagnostics (2026-10-29, local only)

[Canonical scope and pending observations](independent-behavior-graph.md#v42-residual-corrections): missing names increase from the historical cap4 to cap8; a rejected request/view emits at most one typed reason using the existing 18-row budget. Original source-identity acceptance, valid-source frozen fallback, native guards, timeline/input and motion algorithms are unchanged. The two existing session scenarios alone are extended: lifecycle/identity/window rejection classification and seven missing names with application/root arithmetic. No old v31 suite or full suite rerun.

From an x64 developer shell initialized by `D:/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat -vcvars_ver=14.44`, with assertions enabled:

```powershell
New-Item -ItemType Directory -Force build/behavior-graph-v42-residual-corrections-20261029 | Out-Null
cl /nologo /std:c++latest /EHsc /W4 /WX /utf-8 /I src tests/behavior_graph_display_session_test.cpp /Fobuild/behavior-graph-v42-residual-corrections-20261029/display_session_test.obj /Febuild/behavior-graph-v42-residual-corrections-20261029/display_session_test.exe
./build/behavior-graph-v42-residual-corrections-20261029/display_session_test.exe
cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=behavior-graph-v42-residual-corrections-20261029
cmake --build --preset Release
```

Direct MSVC compile/run and configure exited **0**; output: `2 display-session regression cases passed (engine-free)`. The first sandbox build exited **1**, MSB4184 while reading `C:/Users/lhq49/AppData/Local/Microsoft SDKs`; the same build with ordinary installed-SDK read permission exited **0**. Proxy variables were removed only in the child build environment. Existing install-rule/cache-toolchain and D9025 `/Ob2`→`/Ob3` warnings remain. Logs, protected-file snapshot, test artifacts and copied DLL/PDB are under `build/behavior-graph-v42-residual-corrections-20261029/`.

Identity: `CharacterPanel-scenegraph-behavior-graph-v42-residual-corrections-20261029-38fb82c54f+dirty-cl94faaed0c6-20261029T055837Z` (also verified embedded in the DLL). DLL **1,327,104 bytes**, SHA-256 `0da91fd8df6cf9740ba3c60cba0cfe018a79eb438c83defb015ce7d5fae2fd84`; PDB **36,065,280 bytes**, SHA-256 `9973c4c4b6e4a31ddaff229ac584378e2417df5045023de145b39190fabfbb92`. The dirty identity includes this uncommitted correction and preserved unrelated `src/base/util.cpp`/`util.h`; the existing source glob still includes them, so this is not a byte-for-byte clean-commit reproduction claim.

**Local build only; no commit, push, package, deployment or game launch.** The latest recorded install remains v41 with its distinct identity/hash and SourceTimeline=true, other three experiment keys off; repository defaults remain all off. Real seven missing names/application semantics and precise same-controller source/generation or frozen-only rejection still need new authorized game data. Offline instrumentation does not establish those runtime results. G3-A remains successful settled phase observation; G3-B external role/type/event-timing prerequisites and full observable G6 limits are in the canonical handoff.

<a id="v43-source-sessions-2026-10-29"></a>
## V43 independent source-timeline sessions (2026-10-29, local only)

[Canonical invariants and limitations](independent-behavior-graph.md#v43-source-sessions) cover fresh per-arm 20-second/800-line budgets, sampler-owned array/settle reset, address-value source binding and queued world cancellation. Production uses [SourceTimelineWindow/SourceTimelineRequests](../src/animation/behavior_graph/source_timeline_policy.h); [source_timeline.cpp](../src/animation/behavior_graph/source_timeline.cpp) consumes intents and deadlines before optional graph reads. `main.cpp::message_handler` publishes PreLoadGame/NewGame invalidation before the existing DAC/preview reset actions. F7 routing, settle3/raw reporting and defaults are unchanged.

Exactly [two new engine-free scenarios](../tests/source_timeline_session_test.cpp) ran: exhaustion then two independent re-arms/new baselines; and a source/world lifecycle with same-count replacement, storage change, source loss, deadline before first source and pending/active cancellation. Production array/settle initialization is also reviewed at `Recorder{}`/`baseline`. Existing v42 cases and full suites were not rerun.

From an x64 developer shell initialized by `D:/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat -vcvars_ver=14.44`, with assertions enabled:

```powershell
New-Item -ItemType Directory -Force build/behavior-graph-v43-source-sessions-20261029 | Out-Null
cl /nologo /std:c++latest /EHsc /W4 /WX /utf-8 /I src tests/source_timeline_session_test.cpp /Fobuild/behavior-graph-v43-source-sessions-20261029/source_timeline_session_test.obj /Febuild/behavior-graph-v43-source-sessions-20261029/source_timeline_session_test.exe
./build/behavior-graph-v43-source-sessions-20261029/source_timeline_session_test.exe
cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=behavior-graph-v43-source-sessions-20261029
cmake --build --preset Release
```

MSVC compile/run and configure exited **0**; output: `2 source-timeline session regression cases passed (engine-free)`. An initial wrapper invocation with a forward-slash CMD path failed before compilation (`build` not recognized); using the resolved Windows script path succeeded. The first sandbox build exited **1**, MSB4184 while reading `C:/Users/lhq49/AppData/Local/Microsoft SDKs`; the same build with installed-SDK read permission exited **0**. Proxy variables were removed only in the child configure/build environment. Existing install-rule and D9025 `/Ob2`→`/Ob3` warnings remain. Logs, source snapshots, preservation/navigation evidence, tests and copied DLL/PDB are under `build/behavior-graph-v43-source-sessions-20261029/`.

Identity: `CharacterPanel-scenegraph-behavior-graph-v43-source-sessions-20261029-38fb82c54f+dirty-cl94faaed0c6-20261029T090649Z` (also verified embedded in the DLL). DLL **1,328,128 bytes**, SHA-256 `99313a18b14cf5275b0ed329df385ef4183d76e0ac51e07d69e33a291f670400`; PDB **36,089,856 bytes**, SHA-256 `9345bfecb7ec8874e500c5bc6f81e48b772e2ab6095270688a9f6716bbafc2e9`. The configure-time dirty identity includes the preserved untracked `src/base/util.cpp`/`util.h`, still included by the existing source glob, alongside v42 and this change. This is not a clean-commit reproduction claim.

**Local only; no commit, push, package, deployment or game launch.** Latest recorded install remains [v41](#v41-panel-gate-2026-10-29); v42 artifacts/history are preserved. Source identity snapshots do not establish writer roles, exact setter/event timing, atomic native arrays or unobserved same-address lifetime changes. No new native calls/hooks, configuration/dependencies or teardown authority. Historical G2 and G3-A evidence is unchanged.

<a id="v44-display-clock-2026-10-29"></a>
## V44 elapsed candidate display clock (2026-10-29, local only)

[Current timing/reset contract](independent-behavior-graph.md#v44-display-clock): eligible elapsed steady-clock time schedules fixed native 1/60 steps, first call establishes an origin, each delta caps at 100 ms/six steps and excess stall time is discarded while fractional carry remains. Zero-due calls retain stepped-mode candidate output without native/motion increments. Request/retarget/rejection and ineligible/frozen fallback reset pacing. Original native recipe, batch steps, v42 diagnostics and v43 source sessions are preserved.

The production [DisplayStepClock](../src/animation/behavior_graph/display_step_clock.h) has exactly [two engine-free scenarios](../tests/behavior_graph_display_clock_test.cpp): 30 FPS two-second elapsed progression produces 120 steps; 120 FPS produces the same 120 with zero-due calls and checks reset gaps, six-step stall cap, fractional carry and discarded backlog. Source inspection checks per-native guards/motion/checkpoints and zero-due mode; no prior behavioral suites rerun.

From an x64 developer shell initialized by `D:/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat -vcvars_ver=14.44`, with assertions enabled:

```powershell
New-Item -ItemType Directory -Force build/behavior-graph-v44-display-clock-20261029 | Out-Null
cl /nologo /std:c++latest /EHsc /W4 /WX /utf-8 /I src tests/behavior_graph_display_clock_test.cpp /Fobuild/behavior-graph-v44-display-clock-20261029/display_clock_test.obj /Febuild/behavior-graph-v44-display-clock-20261029/display_clock_test.exe
./build/behavior-graph-v44-display-clock-20261029/display_clock_test.exe
cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=behavior-graph-v44-display-clock-20261029
cmake --build --preset Release
```

Compile/run/configure exited **0**; `2 display-clock regression cases passed (engine-free)`. The first sandbox build exited **1** on the known MSB4184 installed-SDK metadata denial at `C:/Users/lhq49/AppData/Local/Microsoft SDKs`; the authorized SDK-read retry exited **0**. Only child configure/build proxy variables were cleared. Existing install-rule and `/Ob2`→`/Ob3` warnings remain. Logs, source snapshots, tests, verification evidence and copied DLL/PDB are under `build/behavior-graph-v44-display-clock-20261029/`.

Identity: `CharacterPanel-scenegraph-behavior-graph-v44-display-clock-20261029-38fb82c54f+dirty-cl94faaed0c6-20261029T091938Z` (verified embedded in the DLL). DLL **1,332,224 bytes**, SHA-256 `129dee119d1bc07129aba788d0e98b537b68ef5f5dd5c0ea5319ac3b995ac66b`; PDB **36,122,624 bytes**, SHA-256 `62bb1c0db1da25e46e02b2aeb0de7cca9dc6075e5dcd688fc8e21641cda1ee10`. Configure-time dirty identity includes preserved untracked `src/base/util.cpp`/`util.h` under the unchanged source glob and prior v42/v43 work; no clean-commit reproduction claim.

**Local only; no commit, push, package, deployment or game launch.** Latest recorded install stays [v41](#v41-panel-gate-2026-10-29), SourceTimeline=true and other experiment keys off; repository defaults remain all off. Historical v33/v34 per-call results and v41 G3-A evidence are unchanged. Two deterministic clock scenarios establish scheduling arithmetic, while game speed/visual validation remains pending.

<a id="v45-source-list-2026-10-29"></a>
## V45 explicit plugin translation units (2026-10-29, local only)

The recursive `.cpp` glob previously compiled unrelated untracked `src/base/util.cpp`. `PLUGIN_SOURCES` now lists exactly the 30 reviewed intended plugin units, sorted by path. Both util.cpp and util.h remain byte-for-byte preserved and untracked; util.cpp is absent from generated ClCompile inputs. The header glob, target, generated shader/version/resource files, dependencies, toolchain, native APIs and product/test sources are unchanged. All v42–v44 features remain present. Historical v42–v44 artifacts actually used the old glob and included util.cpp; their identities/hashes and evidence remain unchanged.

Future intended `.cpp` additions/removals must update `PLUGIN_SOURCES` in [CMakeLists.txt](../CMakeLists.txt), followed by configure and compile-inventory review. CMake resolves the list directly; Git is used only for this local validation comparison, with no new build-time Git requirement. Existing build identity metadata/fallback behavior is unchanged. Explicit first-party units do not by themselves establish external-dependency or byte-for-byte reproducibility.

```powershell
cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=behavior-graph-v45-source-list-20261029
python build/behavior-graph-v45-source-list-20261029/verify_inventory.py
cmake --build --preset Release
```

Configure and the inventory check exited **0**. The XML inventory in `build/CharacterPanel.vcxproj`, excluding only generated `cmake_pch.cxx`, matches all 30 tracked intended units from the reviewed `git ls-files -- src/*.cpp` inventory; every path exists, with no util.cpp or test units. The script and exact inventory are local evidence under `build/behavior-graph-v45-source-list-20261029/`, not a new build entry point. No behavioral tests were needed or rerun for this mechanical selection change.

The first sandbox build exited **1** on the known MSB4184 denial reading `C:/Users/lhq49/AppData/Local/Microsoft SDKs`; the authorized installed-SDK-read retry exited **0**. Only child configure/build proxy variables were cleared. Existing install-rule and `/Ob2`→`/Ob3` warnings remain. Logs, inventory, snapshots, preservation/link evidence and copied DLL/PDB are in the same v45 artifact directory.

Identity: `CharacterPanel-scenegraph-behavior-graph-v45-source-list-20261029-38fb82c54f+dirty-cl94faaed0c6-20261029T092710Z` (also verified embedded in the DLL). DLL **1,330,176 bytes**, SHA-256 `7cee6442b310cb9caaf943ea2294891bafaf92f5acb9e2ffd3dc72b35907bcc6`; PDB **36,122,624 bytes**, SHA-256 `bb083876bf9b30851093783cdd6fde91a52d065b6105a1f158a47f06551d4ff5`. The configure-time identity remains dirty because prior v42–v44 work and this build change are uncommitted and util files remain untracked; their presence in status no longer makes util.cpp a compile input. No clean-commit or HEAD-only byte-reproduction claim is made.

**Local only; no commit, push, package, deployment or game launch.** Latest recorded install remains [v41](#v41-panel-gate-2026-10-29), SourceTimeline=true with the other experiment keys off; repository defaults remain all off. Product/test hashes, earlier artifacts and bounded historical game conclusions are preserved.

<a id="v46-retained-copy-ledger-2026-10-29"></a>
## V46 complete retained-copy ledger (2026-10-29, local only)

[Canonical lifetime/accounting contract](scene-graph.md#retired-copy-accounting-v46): `SceneGraph::retire_graph` keeps all NiPointer values in one intentionally surviving heap vector, removes per-copy heap wrappers/erased raw pointers, and logs the true process-total handle count. Twelve is a diagnostic threshold; only total 13 warns. Native allocation remains intentionally unbounded and unfreed, separately from the experimental one-per-process candidate. Both caller order and all other native behavior are unchanged.

Read-only inspection confirms pinned CommonLib `NiPointer(NiPointer&&) noexcept` steals `_ptr` and nulls its source; `TryDetach` decrements only a non-null pointer. Thus vector reallocation can move handles without releasing their native objects. Existing replacement retargets before retirement; destruction closes the session before retirement. This is not native destructor safety evidence. No synthetic container tests or old behavioral suites were needed or run.

```powershell
cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=behavior-graph-v46-retained-copy-ledger-20261029
cmake --build --preset Release
```

Configure exited **0**. The first sandbox build exited **1** on the known MSB4184 installed-SDK metadata denial at `C:/Users/lhq49/AppData/Local/Microsoft SDKs`; the authorized SDK-read retry exited **0**. Proxy variables were cleared only in child configure/build environments. Existing install-rule and `/Ob2`→`/Ob3` warnings remain. Logs, source snapshots, SDK/caller inspection and protected-file/navigation evidence plus copied DLL/PDB are under `build/behavior-graph-v46-retained-copy-ledger-20261029/`.

Identity: `CharacterPanel-scenegraph-behavior-graph-v46-retained-copy-ledger-20261029-38fb82c54f+dirty-cl94faaed0c6-20261029T093244Z` (verified embedded in the DLL). DLL **1,331,200 bytes**, SHA-256 `1b86665563be9e4534855ec8d629cf84a673326f5ad8c54ce74cfffeb95d4a57`; PDB **36,122,624 bytes**, SHA-256 `f1b106052ec87d8ff0ef7e4f8e4f8e4fbde1fb0e0fb828b080459311bde1fab3`. Configure-time dirty metadata reflects uncommitted v42–v46 work and preserved untracked util files; the unchanged v45 source list excludes util.cpp from compile inputs. No clean-commit reproduction claim is made.

**Local only; no commit, push, package, deployment or game launch.** The latest recorded install remains [v41](#v41-panel-gate-2026-10-29). Eight prior v42–v45 DLL/PDB files and historical records/logs are preserved. Native memory usage, safe destruction and repeated-session convergence remain unverified; this change fixes bookkeeping/diagnostic accuracy, not native memory reclamation.

## Scope and non-goals

This guide covers the existing C++23/x64 toolchain, dependencies, generated files and local build evidence. It does not add test, package, install or compatibility routes, upgrade the toolchain, deploy files or establish game-time correctness. Plugin metadata declares Skyrim 1.6.1170 compatibility and minimum SKSE 2.2.6 through `CompatibleVersions` and `MinimumRequiredXSEVersion`; see [main.cpp](../src/main.cpp), `SKSEPlugin_Version`.

## Dependencies and checkout

Use CMake **3.22 or newer**, Visual Studio **2022** with the C++ desktop tools, MSVC **14.44.35207**, and an installed Windows SDK. Make `cmake` and the existing vcpkg installation available in your build environment.

Initialize the repository's recorded submodule before configuring:

```powershell
git submodule update --init --recursive
```

[.gitmodules](../.gitmodules) declares `extern/CommonLibSSE` from CommonLibSSE-NG. This checkout pins it to `94faaed0c60eddd8347767f2d4d29a97c93bde8c`; use the recorded revision rather than updating to a moving branch.

Set `VCPKG_ROOT` to your existing, ready-to-use vcpkg directory containing `scripts/buildsystems/vcpkg.cmake`:

```powershell
$env:VCPKG_ROOT = '<your-vcpkg-root>'
```

Replace the placeholder with your local path. [CMakePresets.json](../CMakePresets.json) reads that environment variable and requests Windows x64, the `v143,version=14.44.35207` toolset, `MultiThreadedDLL`, and `x64-windows-static-md`. [vcpkg.json](../vcpkg.json) owns package dependencies and their baseline. The unused tomlplusplus item is removed; no DAC build or runtime TOML parser is required. [Original DAC compatibility](dac.md#original-binary-compatibility-and-provenance) is checked against the untouched supplied binary. A normal configure uses that manifest; this guide does not supply a separate bootstrap or dependency-upgrade procedure.

## Build interface

Run from the repository root:

```powershell
cmake --preset Release
cmake --build --preset Release
```

The configure preset uses `build`; the build preset selects the `CharacterPanel` target and Release configuration. `cmake --list-presets=all` lists only those two Release entries. CommonLibSSE is a required static dependency. `ALL_BUILD` and `ZERO_CHECK` are normal CMake build/regeneration utilities, not alternate plugin projects. Dependency tests and unused installation generation are disabled.

### Reuse already-installed dependencies

Use this only when the installed-package directory is already populated with the manifest's required `x64-windows-static-md` packages. For the existing directory under this checkout:

```powershell
$characterPanelInstalled = (Resolve-Path .\build\vcpkg_installed).Path
cmake --preset Release -DVCPKG_MANIFEST_INSTALL=OFF "-DVCPKG_INSTALLED_DIR=$characterPanelInstalled"
cmake --build --preset Release
```

`Resolve-Path` requires the directory to exist. Disabling manifest installation does not provide missing headers/libraries. A different populated directory may be selected with the same CMake variable; it must match the required packages/triplet. Keep the toolchain consistent with the existing build cache.

## Architecture and generated outputs

[CMakeLists.txt](../CMakeLists.txt) lists 32 intended first-party `.cpp` translation units explicitly in sorted `PLUGIN_SOURCES`; headers retain their existing `CONFIGURE_DEPENDS` glob. It links CommonLibSSE and the existing installed libraries, embeds HLSL, and generates plugin/version metadata. No additional first-party executable or test target is configured.

OAR and DAC sources are nested under `src/animation/oar` and `src/animation/dac`. The explicit translation-unit list, existing header glob and `src` include root cover both. When adding/removing an intended plugin `.cpp`, update the sorted `PLUGIN_SOURCES` list and reconfigure; placing an unlisted file under `src` does not compile it. The list is declared directly in CMake and adds no Git runtime requirement for archived source builds. No separate target or namespace change is needed.

Production callers use root-relative headers such as `#include "animation/oar/hooks.h"` and `#include "animation/dac/session.h"` through `target_include_directories` in [CMakeLists.txt](../CMakeLists.txt). Direct-compiled offline tests use the same convention with `/I src`, as in the [shared cache cases](../tests/base_animation_cache_cases.h), and retain their [existing verification command](#fixed-base-index-verification). Both integrations use this shared include root; no additional module include directory or test target is required.

| Output | Role |
| --- | --- |
| `build/Release/CharacterPanel.dll` | current SKSE plugin |
| `build/Release/CharacterPanel.pdb` | symbols for that exact DLL; keep the pair together |
| `build/src/plugin.h` | configured name/version/author and `Plugin_Build_Identity` |
| `build/version.rc` | configured Windows version resource |
| `build/src/render/shader_sources.h` | shader text embedded during the build |

Normal Windows linker `.lib`/`.exp` files may accompany the DLL. They are not additional plugins. Nothing is automatically installed into a game directory.

## Code map

| Source | Entry point |
| --- | --- |
| [CMakeLists.txt](../CMakeLists.txt) | `CharacterPanel`, `CHARACTER_PANEL_BUILD_IDENTITY`, CommonLib linkage and source regeneration |
| [CMakePresets.json](../CMakePresets.json) | Release configure/build settings |
| [plugin.h.in](../cmake/plugin.h.in) | `Plugin_Build_Identity` and plugin metadata |
| [version.rc.in](../cmake/version.rc.in) | Windows resource input |
| [embed_shaders.cmake](../cmake/embed_shaders.cmake) | embedded shader header generation |
| [pch.h](../src/pch.h) | consumes generated plugin metadata |

## Invariants and build identity

Preserve the existing project/output/namespace and Release `/Zi` plus `/DEBUG:FULL` symbols. Keep CommonLibSSE and shader/automatic-generation plumbing when changing the main target.

`Plugin_Build_Identity` is generated **at configure time** from the configured label, Git revision/dirty state, CommonLib revision/dirty state and configure timestamp. A commit alone does not refresh an existing header or DLL. When preparing a binary for a new commit, run **configure, then build** again and retain its matching PDB. The log's `SCENEGRAPH BUILD` identity identifies that configured binary, not whatever HEAD happens to be later. Local untracked source files also affect the working-tree provenance: a clean tracked commit alone does not capture them or guarantee a clean/byte-identical build.

## Failure modes

Generator/toolset discovery errors require the stated VS2022/MSVC installation. Missing CommonLib source requires the recorded submodule; missing package headers/libraries requires a working vcpkg root and the requested installed triplet. Installed-dependency reuse is valid only when those packages exist.

A warning that installation rules were specified while `CMAKE_SKIP_INSTALL_RULES` is enabled can come from retained dependency declarations; it does not add an install target to this project. Follow actual configure/build exit results.

## Animation configuration

Copy [config/CharacterPanel.ini](../config/CharacterPanel.ini) to `Data/SKSE/Plugins/CharacterPanel.ini` alongside CharacterPanel.dll. Under `[Animation]`, `UnarmedIdle=non_combat_loop` is the default; `mt_idle` chooses direct vanilla MT_Idle only when hands contain no displayable equipped item. Missing files retain the default; invalid values warn/default. Restart the game after changes. Existing SimpleIni handles loading at DataLoaded; no new dependency, MCM or reload control is required. Calibration always stays vanilla MT_Idle. See the [exact option table](animation.md#configuration); the visible direct-base option does not change the independent zero-time calibration.

## Behavior graph baseline checks (2026-10-23)

Historical build ledger: this and the dated G1/G2 sections below describe each original build's scope, identity and then-pending work. Statements such as “not run”, “G1 not passed” and deployed INI values apply to that timestamp; [current status](#current-research-status-2026-10-26) supersedes them. Original commands/hashes remain for reproduction, not a request to rerun old experiments.

The [independent behavior graph experiment](independent-behavior-graph.md) adds a default-off, restart-required `[Diagnostics] BehaviorGraphProbe=false`, independent of `DetailedAnimationTrace`. This build only collects source ownership baselines in the existing retained-graph request bracket. It cannot create/link/drive/destroy an independent graph, evaluate OAR on a new instance or prove source isolation. G1 remains NOT PASSED and G2–G6 remain NOT STARTED/LOCKED. That round did not run or deploy the game; the current environment is recorded in the [G1 binary audit](#g1-binary-audit-2026-10-23) below.

Use the existing x64 MSVC 14.44 environment and ready installed dependencies, then configure/build as above. No new target, dependency or behavioral test is introduced for the read-only logger. Verification comprises the declared-member/API/ownership audit, default/call-site/side-effect review, document links/navigation, `git diff --check`, unchanged excluded-file hashes/index, Release compilation, DLL/PDB CodeView identity and ZIP/file integrity. The two planned native behavioral experiments remain UNEXECUTED; previous animation-repair scenario results are historical for this change.

Independent output is `build/independent-behavior-graph-20261023/test-package` and `CharacterPanel-independent-behavior-graph-20261023.zip` alongside it. The package contains matched DLL/PDB, Chinese steps, a minimal opt-in INI snippet and a manifest; merge the snippet into an existing config instead of replacing it. Preserve the earlier `build/animation-repair-20261023` package. Detailed command exits, source hashes, member inventory, build identity and pair/hash verification are retained in the new build folder and task record. To use the package later, enable the one flag, restart and collect `BEHAVIOR GRAPH` rows from ordinary panel-open/equipment requests; each starts with `role=source-baseline candidate=none construction=unverified gate1=not-passed`, at most sixteen grouped rows. Logging is not a passed gate.

Offline result: final Release configure/build passed with the existing ready packages, sixteen bounded source/document checks and twenty-three new relative links passed, and the final DLL/PDB matched CodeView GUID `{748DB13E-5AAA-4883-8283-751805A36ED4}`, age 76. The configured identity is `CharacterPanel-scenegraph-independent-behavior-graph-20261023-a9a0a20883+dirty-cl94faaed0c6-20261023T093448Z`; it is present in the final DLL. ZIP CRC and every packaged file hash passed. The first sandbox build hit MSB4184 on installed SDK metadata; the same authorized build with SDK read access passed. Existing install-rule and /Ob2→/Ob3 warnings remain. No native behavioral test ran.

## G1 experiment implementation (2026-10-24)

The [G1 runtime experiment contract](independent-behavior-graph.md#g1-实验契约2026-10-23-设计未实现) is implemented behind a new default-off `[Experiment] IndependentGraph=off|construct|load` (restart required, independent of the diagnostics flags). New sources are [independent_graph.h](../src/animation/behavior_graph/independent_graph.h) / [independent_graph.cpp](../src/animation/behavior_graph/independent_graph.cpp); the controller calls it once per process from the first paused `panel-open` request, after the retained-graph bracket. `construct` allocates `0x250` through `MemoryManager::Allocate(0x250, 0x10, true)`, runs the audited native constructor `63555` with `holder = nullptr` and holds the graph in `BSTSmartPointer`; `load` additionally calls the audited loader `63585` with a copy of the source `projectName`. Observation is bounded to 24 `INDEPENDENT GRAPH` rows (identity snapshots, 12-field comparisons, drift, verdict line), the source baseline is reused twice, and `registry-probe=unavailable` is explicit. The module never activates, advances, writes or drives any graph, and only releases by reference count. AE-only, version ≥ 1.6.1170; the run itself has not happened.

Verification: Release configure/build with the existing preset and installed packages passed with no warnings-as-errors; the new object is `build/CharacterPanel.dir/Release/independent_graph.obj`. The clean deployed identity is `CharacterPanel-scenegraph-scenegraph-5d4bee1d54-cl94faaed0c6-20261023T155405Z` (HEAD `5d4bee1`) and is present in the DLL; DLL SHA-256 `3BCC9FC14B6FD2492D2627CC0CBB4D9B12B6A9069ACB7B7D5C99E4BE58A4A658` (1,202,176 bytes) and PDB SHA-256 `127347733E9B8D565A3819E69582193848C6A4A091C41719EB5F76DA52A3411B` (34,779,136 bytes) come from the same link. Deployment on 2026-10-23 23:54 replaced the `5ef6f05` build under `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\` after backing it up to `dist/deploy-backup-20261023-5ef6f05/`; the deployed INI sets `IndependentGraph=construct` with both diagnostics flags off, so the next launch collects G1a only. The G1a run happened on 2026-10-24 00:00 with this exact build identity and passed its observable criteria (null-holder shell construction, reference-count release, byte-identical source baselines, no crash; `registry-probe=unavailable` stays UNVERIFIED); the raw log is archived as [CharacterPanel-g1a-construct-20261024-0000.log](diagnostics/CharacterPanel-g1a-construct-20261024-0000.log) and the verdict is recorded in the [G1a run record](independent-behavior-graph.md#g1a-运行记录2026-10-24-会话). The `load` stage (G1b) then ran in the same identity on 2026-10-24 00:11 and failed its pre-registered criteria: loader 63585 rejected the `BSFixedString*` second argument within 0.166 ms and left every assembly field null, while construction, destruction and both source baselines stayed clean ([raw log](diagnostics/CharacterPanel-g1b-load-20261024-0011.log), verdict in the [G1b run record](independent-behavior-graph.md#g1b-运行记录2026-10-24-会话)). Per the contract's stop-and-fallback clause the deployed INI is set back to `IndependentGraph=off`, and the second-argument form and rejection cause return to design review (static audit of 69488/63585) before any retry. The same-day follow-up audit ([second loader audit](independent-behavior-graph.md#g1b-运行记录2026-10-24-会话), recorded in the [binary audit](behavior-graph-construction-audit.md#第二实参形态与拒绝路径2026-10-24-续审计二)) then identified the root cause offline with no new build: 63585's second argument is a `const char*` full project path, so the `BSFixedString*` form was rejected exactly as observed. G1 remains NOT PASSED.

## G1b contract revision and reimplementation (2026-10-24)

The [second loader audit](behavior-graph-construction-audit.md#第二实参形态与拒绝路径2026-10-24-续审计二) identified 63585's second argument as a NUL-terminated full project path (`const char*`). The `load` branch of [independent_graph.cpp](../src/animation/behavior_graph/independent_graph.cpp) now rebuilds that path from the source character's own project string data (`stringData->behaviorPath` plus `projectName`, combined with the audited 69487 separator rules) and logs its content in a new bounded `phase=load-args` row before the call; the third argument stays `false`, which the audit measured as the Actor/PlayerCharacter holder's Unk_06 answer on the engine's own path. Construction, observation budget, once-per-process gating and reference-count release are unchanged.

Verification: Release reconfigure/build passed with only the existing /Ob2→/Ob3 override warning. The new DLL embeds the configured identity `CharacterPanel-scenegraph-scenegraph-646a0f2064+dirty-cl94faaed0c6-20261024T051200Z` (HEAD `646a0f2` plus the uncommitted revision), and DLL SHA-256 `1B3DA312DE53BD1169760BB40542829C1DF6007FC3F9AAF132DABD545D7BBB33` (1,202,320 bytes) and PDB SHA-256 `2478547CEB5ADE9F6537DE21221FC9A82EB9113F0A16BA84069A45B1BE1C34C9` (34,795,520 bytes) come from the same link. Deployment on 2026-10-24 13:12 replaced the `5d4bee1` build under `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\` after backing it up to `dist/deploy-backup-20261024-5d4bee1/`; the deployed INI sets `IndependentGraph=load`. The G1b v2 run has not happened.

<a id="g1b-v3-顺序取值实验-2026-10-24"></a>
## G1b v2 run and v3 sequential-value experiment (2026-10-24)

The v2 build ran on 2026-10-24 13:30 and was rejected again in 0.289 ms, this time with the new `load-args` row showing `behavior-path='' project-name='DefaultFemale' path='DefaultFemale'` ([raw log](diagnostics/CharacterPanel-g1bv2-load-20261024-1330.log); verdict in the [v2 run record](independent-behavior-graph.md#g1b-v2-运行记录2026-10-24-会话)). The follow-up static audit ([third loader audit](behavior-graph-construction-audit.md#加载取值与前置链的续审计三2026-10-24g1b-v2-复盘)) established that registry keys carry the directory and extension (helper 69489 strips the extension only when writing `projectName`) and that 63949 creates the character setup itself, so the rejection was a pure registry miss.

The `load` branch was then reimplemented (v3): one read-only `race-fields` row dumps the holder's race candidates (`behaviorGraphs[sex].model`, `rootBehaviorGraphNames[sex]`, `behaviorGraphProjectNames[sex]`, `stringData->behaviorPath`, source `projectName`), and the loader is called in a pre-registered priority order (bg-model → project-name → root-name → stringData rebuild), at most four tries, stopping at the first accepted load — failed loads are the audited no-op path on a bare shell. Construction, budget (16 rows worst case), once-per-process gating and reference-count release are unchanged.

Verification: Release reconfigure/build passed with only the existing /Ob2→/Ob3 override warning. The new DLL embeds `CharacterPanel-scenegraph-scenegraph-646a0f2064+dirty-cl94faaed0c6-20261024T054649Z`, DLL SHA-256 `A3C2213F5B31A39652B79742FE49F512B91F745A55973EBA9AC5F3C9BD822C0D` (1,209,856 bytes), PDB SHA-256 `9753128A494A1F801118AFE4B7FF53B08098FA76BE5D9B3559400EDAF4B35046` (34,861,056 bytes). Deployment on 2026-10-24 13:55 replaced the v2 build after backing it up to `dist/deploy-backup-20261024-g1bv2/`; the deployed INI keeps `IndependentGraph=load`. The G1b v3 run happened the same day at 14:25: the first candidate (`race-bg-model` = `Actors\Character\DefaultFemale.hkx`) loaded successfully in 8.729 ms with every assembly field non-null and the shared resources same-addressed as the source, and the process then crashed in the destruction chain — `hkbBehaviorGraph::Deactivate` (vtable slot 7, reached from the `BShkbAnimationGraph` destructor) dereferences the null `activeNodes` of a never-activated graph (`SkyrimSE.exe+0AB1FC3`; attribution in the [fourth audit](behavior-graph-construction-audit.md#已装载图析构的崩溃定位2026-10-24-续审计四), verdict in the [v3 run record](independent-behavior-graph.md#g1b-v3-运行记录2026-10-24-会话)). Per the contract's stop-and-fallback clause the deployed INI is back to `IndependentGraph=off` (the deployed DLL is unchanged, so the experiment stays dormant); raw logs are archived as [CharacterPanel-g1bv3-load-crash-20261024-1425.log](diagnostics/CharacterPanel-g1bv3-load-crash-20261024-1425.log) plus the Crash Logger report. The destruction criterion returned to design review and was resolved the same day: the contract was revised (destruction evidence = shell release plus the loaded graph's teardown inside the G2 lifecycle) and the `load` branch now retains the assembled candidate in a deliberately never-released owning smart pointer (leaked on purpose — even static destruction must not run the engine's destructor chain; at most one loaded graph per process while the experiment is enabled), with the tail rows renamed to `phase=retained`/`phase=destroyed` accordingly. The v4 build embeds `CharacterPanel-scenegraph-scenegraph-646a0f2064+dirty-cl94faaed0c6-20261024T065321Z`, DLL SHA-256 `37C255DA5985DCF3F7ECA3CA6F56F0D570A0AA008A0177A1391E9440D3B4C3ED` (1,209,856 bytes), PDB SHA-256 `F5D290D2575D158F41D4804E9CDEF2F09B636D919DC779DAA66BD3CA22AA94F4`; deployed on 2026-10-24 15:10 after backing v3 up to `dist/deploy-backup-20261024-g1bv3/`, with the INI set back to `IndependentGraph=load`. The v4 run happened the same day at 14:57 and completed the G1 verdict: the load reproduced (`accepted ms=8.797`, identical race-fields), the post-load source baseline (captured while the candidate was alive) is byte-identical to the pre-construct baseline under an independent diff, and the session ended with `phase=end … retained=true`, no crash, and several further normal panel open/close cycles with the retained graph inert ([raw log](diagnostics/CharacterPanel-g1bv4-retain-20261024-1457.log), verdict in the [v4 run record](independent-behavior-graph.md#g1b-v4-运行记录与-g1-判定2026-10-24-会话)). **G1 is PASSED under the revised (Option A) criteria**; the deployed INI is back to `IndependentGraph=off` (the deployed DLL is unchanged) so future sessions do not re-run the experiment, and the loaded graph's destruction evidence moves to the G2 lifecycle. G1 remains the only gate passed; G2's prerequisite (the Activate/Update entry audit) has not started.

## G2 drive experiment implementation (2026-10-24)

The [G2 contract](independent-behavior-graph.md#2026-10-24-g2-契约drive-模式实验设计) adds a `drive` value to the existing experiment setting: after the unchanged G1 construct/load/retain flow the same paused bracket captures a full source baseline (pre-activation), calls the engine's own activator 63586 once on the candidate, then drives `hkbBehaviorGraph::Update` (58329, vtable slot 5) 120 times at a fixed 1/60 s step through a bare 58315-built context, and records three structural snapshots plus a pose-motion hash tier (source control pair and candidate steps 0/60/120). The context lives in raw zero-initialized storage because `hkbContext`'s `hkRefPtr<hkbGeneratorOutputListener>` member has no complete type on this side and can be neither constructed nor destructed here; 58315 writes every field as raw stores. Failed loads keep the proven shell path; the retention policy is unchanged.

Verification: Release reconfigure/build passed with only the existing /Ob2→/Ob3 override warning. The DLL embeds `CharacterPanel-scenegraph-scenegraph-646a0f2064+dirty-cl94faaed0c6-20261024T072214Z`, DLL SHA-256 `A3DEDE5FDD4635EEC928D54F73FCF00C6F9862F0A9F30C531264FD42B36B4F68` (1,216,000 bytes), PDB SHA-256 `452DE1802FDB15042587534638691068D0A87F77C6B85D0CB6DC5A83BD2F1FF2` (34,942,976 bytes). Deployment on 2026-10-24 15:35 replaced the v4 build after backing it up to `dist/deploy-backup-20261024-g1bv4/`; the deployed INI sets `IndependentGraph=drive`. The G2 run happened the same day at 15:31: activation fully succeeded (`activeNodes` 0→97 nodes, variable set allocated, flag set), the source stayed untouched (both baselines and the source pose-hash control identical), and all 120 update steps returned without a crash — but the candidate produced no observable motion: its `poseLocal` was never allocated (all three pose hashes `unavailable`) and the structural snapshot is unchanged across the drive. G2 is NOT PASSED on the motion criterion (insufficient evidence, per the pre-registered rule); the deployed INI is back to `off`. Raw log: [CharacterPanel-g2-drive-20261024-1531.log](diagnostics/CharacterPanel-g2-drive-20261024-1531.log); verdict in the [G2 run record](independent-behavior-graph.md#g2-drive-运行记录2026-10-24-会话). The pose-write chain audit ([sixth audit](behavior-graph-construction-audit.md#姿态写入链与字符级激活2026-10-24-续审计六)) then found the root cause: `hkbBehaviorGraph::Update` never writes `poseLocal`; the pose buffer is allocated by 58466 (`hkbCharacter::AllocatePose`, from `setup.animationSkeleton`) inside the ENGINE's character-level activator 58453, which runs AllocatePose BEFORE Activate and is gated on the graph's +0x12C flag — the graph-level 63586 wrapper used in the first run bypassed it entirely. The drive flow was revised (v2): one 58453 call replaces 63586, with a pre-registered clean skip (`skip=setup-skeleton-missing`) when the fresh setup's `animationSkeleton` is still null (the allocator would dereference it unchecked), and the structural snapshot now also records the setup fields and the +0x12E children-activation gate. The v2 build embeds `CharacterPanel-scenegraph-scenegraph-646a0f2064+dirty-cl94faaed0c6-20261024T075048Z`, DLL SHA-256 `99E0B38E44B1B743E4518BCEB5FDE64CCAB8469711E8B6E20F8E44E4A5E0DD26` (1,216,512 bytes), PDB SHA-256 `8CA2AAE664CDB9425599BA7763A5DFC02DA4F4C2A584BE7E958978E49D88DDA3`; deployed on 2026-10-24 16:05 after backing the first drive build up to `dist/deploy-backup-20261024-g2v1/`, with the INI set back to `IndependentGraph=drive`. The G2 v2 run happened the same day at 15:57 and validated the fix: the character-level activator allocated the pose buffer (`pose-local=…/116`, and `setup.animationSkeleton` confirmed non-null — the load chain does fill it), activation reached 97 active nodes, the source stayed untouched and nothing crashed — but the candidate's three pose hashes are identical (`bc160a8c…`): the buffer keeps the skeleton bind pose written by AllocatePose, so the update's output never reaches it. A tail audit of 58329 confirmed it contains no `poseLocal` write at all. The decisive discriminator is now implemented and pre-registered: `phase=gen-hash` rows hash the candidate's `generatorOutputs[0/1]` (self-describing window via the track master header's byte count) at activation, step 60 and step 120 — changed hashes mean generation works and only the sampling step is missing; unchanged hashes point upstream (+0x12E gate / 60079 semantics / rootGenerator state). Build `…20261024T080506Z`, DLL SHA-256 `A03705169F725DB117997DEA81079FAEA4CDAD26A46F43E5FC096C4448DB4650` (1,219,072 bytes), deployed 2026-10-24 16:20 with the INI set to `IndependentGraph=drive` ([v2 run record](independent-behavior-graph.md#g2v2-drive-运行记录2026-10-24-会话); raw log [CharacterPanel-g2v2-drive-20261024-1557.log](diagnostics/CharacterPanel-g2v2-drive-20261024-1557.log), INI reverted to off after the run and re-set for the discriminator run). The discriminator run happened at 16:09: the generator-output hash read garbage (`numBytes=-898388560` — the objects do not carry the CommonLib TrackMasterHeader layout, which is an unverified activeragdoll port), so the window assumption failed; the pose hashes stayed identical again. A context-read enumeration of 58329 then established the update consumes ONLY the activeNodes list, ctx.eventQueue and the timestep, and that vtable slot 6 is an event-dispatch-to-active-nodes helper — neither is a missing output request. The probe was revised (v3): `phase=probe` rows hash the activeNodes entry array (0x90-byte per-node runtime states, self-describing count) and the variable set word array at activation/step 60/step 120, plus a raw 16-byte dump of each generator output. Changed hashes mean the update advances node state (and only the pose sampling is missing); a fully frozen array means the per-node gates skip everything. Build `…20261024T081858Z`, DLL SHA-256 `A8A4BF3D4C8938B0A5D811CF60F18B3E0A0E7FC7D2628280F937AC7420360CBE` (1,220,096 bytes), deployed 2026-10-24 16:40 with the INI set to `IndependentGraph=drive`. The probe run at 16:22 was decisive for the generation chain: the activeNodes entry-array hash changes every step (three distinct values) — the update does advance all 97 nodes — while the pose buffer stays at the bind pose and the generator-output dumps revealed one-element array headers rather than pose tracks. The sampler was then located: 63581 (0xbafda0) copies the generated pose track from the generator-output element into poseLocal via the same 57148 fill helper AllocatePose uses, entered through 63589 (0xbb2a40) whose gates the candidate passes EXCEPT the current-animation word at graph+0x240 (written per frame by the manager-driven 63587; the candidate has no manager). G2 v4 mirrors `[source+0x240]` into the candidate after each update step (an engine-meaningful field for the same graph over the same shared binding set) and calls 63589 to sample. Build `…20261024T083143Z`, DLL SHA-256 `AA0A36AF621CE04447546BD521FC526EDC10EC4984B21148F751D6A4202A0CB4` (1,221,120 bytes), deployed 2026-10-24 16:50 with the INI set to `IndependentGraph=drive`. The v4 run happened at 16:35 and corrected the field semantics: `[graph+0x240]` is NOT an animation index but the SAMPLE-TRANSFORM COUNT (0x74 = 116 = the skeleton bone count; 63587 clamps it against exactly that count), the mirror landed correctly (`cand-anim=0074`) and 63589 was called every step without a crash — but the generator-output ELEMENT content hash stayed constant across all 120 steps: the generation stage writes nothing into the output. G2 remains NOT PASSED on the motion criterion; INI back to `off` ([raw log](diagnostics/CharacterPanel-g2v4-drive-20261024-1635.log)). The remaining gap is the manager per-frame pipeline the drive flow skips: the event-processing stage (63602 at 0xbb4c50, which sets the +0x12E children-activation-request flag; called from 0xba4800 in the manager cluster) and 63587's pre-update calls (63761 with the global singleton, 77924 with physicsWorld — possibly where the output buffers get bound for the frame). The pipeline audit then found the capstone: a notification-hub singleton (0x2022570, vtable 0x1986740) subscribes graphs (63761) and its slot-5 handler runs the per-frame graph pipeline — 63602's tail sets **`behaviorGraph+0x12E = 1` (the per-frame children-activation request) before calling 63587** for each subscribed graph. Our drive never set that byte, so Update's internal gate skipped its 60079 activation walk every frame — the root cause of the silent generation. G2 v5 adds exactly that one-byte request before each update step (everything else unchanged). Build `…20261024T085731Z`, DLL SHA-256 `9A51725C635B3A7D7A98E7916DB012FAE108D4AE0D7E2277FA9F6B37B4A71194` (1,221,120 bytes), deployed 2026-10-24 17:05 with the INI set to `IndependentGraph=drive` ([v4 log](diagnostics/CharacterPanel-g2v4-drive-20261024-1635.log), INI reverted to off after the v4 run and re-set for v5). The v5 run at 17:02 honored the request (children-flag consumed, node states churning) but the generator-output element and the pose buffer STAYED constant — the children-activation request alone does not unlock generation. Strategy pivot (v6): instead of hand-assembling the drive from parts (raw 58329 + field mirror + 63589), each step now calls the ENGINE's own per-frame update wrapper 63587 with the instruction-audited 63602 record bytes (all-zero except the transform-count word @+0x28 = the candidate's numPoseLocal 116, a flag byte @+0x2A = 1 and the dword 0x1000101 @+0x2B) — the wrapper internally subscribes the graph into the notification hub, writes graph+0x240, runs the ragdoll/physics pre-calls and the raw update; the 63589 sampling entry still follows. Build `…20261024T090815Z`, DLL SHA-256 `8FC00E4EFD43B7D901D8F49BD2394262C5765AD58355DDA1AE512E52CA8E5A4D` (1,221,120 bytes), deployed 2026-10-24 17:20 with the INI set to `IndependentGraph=drive` ([v5 log](diagnostics/CharacterPanel-g2v4-drive-20261024-1635.log) era reverted to off between runs). The v6 run crashed immediately on opening the panel: 63587's post-update stage 63583 registers the animation NAME into a global table derived from `projectDBData->+0xD0` and indexed by the animation selection — context only the manager-driven flow provides; on the candidate `BSFixedString::Set` wrote through a null holder (`SkyrimSE.exe+0CEC6B1`, full attribution in the [crash report](diagnostics/CharacterPanel-g2v6-crash-report-20261024-1711.log)). The wrapper route is therefore closed: the drive was reverted to the crash-free v5 form (raw 58329 + transform-count mirror + 63589) and redeployed — build `…20261024T091522Z`, DLL SHA-256 `3733ACFEC1F841671111D0DFEDA85D56075FA3831EC2B08681E0A2BC0F3473BA`, INI back to `IndependentGraph=off` ([v6 crash log](diagnostics/CharacterPanel-g2v6-crash-20261024-1711.log)). Strategic conclusion after six drive iterations: every stage of the drive chain is now instruction-level mapped, and the remaining gap — animation SELECTION during generation — is manager-driven and belongs to feature design (the panel preview will choose animations itself), not to feasibility. G2's motion criterion needs redefinition at design review.

## G2 v7 engine-pipeline drive (2026-10-24)

The [per-frame pipeline audit (seventh)](behavior-graph-construction-audit.md#管理器每帧管线与记录全解2026-10-24-续审计七) revised the six-iteration strategic conclusion: the 63587 record carries NO animation identity (63575 is the LOD sample-count resolver, 63583 the event-drain/name bookkeeping whose registration block is statically skipped with the engine's own null third argument), and the real gap is that the drive never ran the GENERATION traversal (65149→65232→65237) — it only exists inside the engine's per-graph frame pipeline 63602. The [G2 v7 contract](independent-behavior-graph.md#2026-10-24-g2-v7-契约引擎管线驱动经续审计七设计) replaces the v5 bare-update loop: each of the 120 steps now replicates the notification-center slot-5 recipe exactly — a stack shell graph constructed by 63555, one `63602(shell, candidate)` pass (event collection, the generation traversal into `generatorOutputs`, a zero-dt update, the event drain, 63584), shell destruction by 63556 — followed by the proven real-dt 58329 update, the `+0x240` transform-count mirror and the 63589 sampling entry. The shell pair runs on stack storage with the engine's own ctor/dtor, both valid only on empty graphs, which the shell always is. One bounded `phase=pipeline` summary row is added; every other observation row is unchanged.

Verification: Release reconfigure/build passed with only the existing /Ob2→/Ob3 override warning. The DLL embeds `CharacterPanel-scenegraph-scenegraph-440e7cf784+dirty-cl94faaed0c6-20261024T130326Z` (HEAD `440e7cf` plus the uncommitted v7 revision), DLL SHA-256 `12663FFE3FCBD011B53CB6DCB8C05C742DF56C871309DFDD00C43B00A435AB9A` (1,222,144 bytes), PDB SHA-256 `B740657426538CA276B75CD92B326EDCC79109892DDF9B5D82C1C36E0F31327F` (35,033,088 bytes). Deployment on 2026-10-24 replaced the `3733ACFE` build under `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\`; the deployed INI sets `IndependentGraph=drive`. The v7 run happened the same day at 21:08 and stayed clean: the load reproduced, the character-level activation allocated the pose buffer (97 active nodes, 116 transforms), all 120 engine-pipeline steps (120 shell construct/destroy pairs plus the real-dt update, mirror and sampling) returned without a crash or assertion, and the source stayed untouched (pose-hash control identical, drift none ×3) across further normal panel cycles — but the candidate's three pose hashes are still identical AND the generator-output element hashes stayed constant, so the pre-registered "frozen elements" attribution applies: without event injection the default state produces no pose, and the remaining gap is the event/initialization sequence that walks the state machine into idle (merged into G3's design). G2 v7 is NOT PASSED on the motion criterion per the contract's own attribution table; the deployed INI is back to `IndependentGraph=off`. Raw log: [CharacterPanel-g2v7-pipeline-20261024-2108.log](diagnostics/CharacterPanel-g2v7-pipeline-20261024-2108.log); verdict in the [v7 run record](independent-behavior-graph.md#g2-v7-运行记录2026-10-24-会话).

## G2 v8 inject experiment (2026-10-24)

The [dispatch-chain audit (eighth)](behavior-graph-construction-audit.md#事件派发链与槽-2-输出门2026-10-24-续审计八) located the event-injection primitive: 58377 is the engine's event-triggered-transition dispatch (hkbBehaviorGraph vtable slot 6's callee; Update's own tail and the batch dispatcher route queued events through it), event names are resolved at runtime from the projectDBData name→id maps, and the per-frame output reset (graph vtable slot 2 / 63621) is double-gated on physicsWorld and the ragdoll driver — both empty on the candidate, the pre-registered next attribution if injection changes nothing. The [G2 v8 contract](independent-behavior-graph.md#2026-10-24-g2-v8-契约inject-模式事件注入判别经续审计八设计) adds a new `inject` setting value: the full v7 drive flow preceded by a read-only BSTHashMap name→id lookup over the shared projectDBData maps (unkA0 then unk70, inline entry walk, no engine state touched) for the pre-registered candidates `MT_Idle`/`MoveStart`/`WeaponDraw`/`SyncForward`, then ONE dispatch of the first resolved name through 58377 with a stack hkbEvent before the first pipeline step; all names missing is a clean `skip=no-known-event`. The observation budget is pre-registered at 30 rows; everything else is unchanged.

Verification: Release reconfigure/build passed with only the existing /Ob2→/Ob3 override warning. The DLL embeds `CharacterPanel-scenegraph-scenegraph-440e7cf784+dirty-cl94faaed0c6-20261024T133638Z` (HEAD `440e7cf` plus the uncommitted v7/v8 revision), DLL SHA-256 `69B8683D2173E6C6FD17B412A2A570CAC956BCD2B3F25E4AE2148CE858051BF0` (1,225,216 bytes), PDB SHA-256 `AF4B36EC172ABC0C605BA86F6241FD93C43F7CC3B3C998B8315BC7BB19117541` (35,074,048 bytes). Deployment on 2026-10-24 replaced the `12663FFE` build under `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\`; the deployed INI set `IndependentGraph=inject`. The first v8 run crashed at 21:45 on opening the panel: the crash is in the PLUGIN's read-only map walk (`lookup_event_id`), whose bucket-chain loop stopped on null instead of the BSTHashMap sentinel at `map+0x18` (the engine's own walks in 63639/63773 stop there), so an empty bucket's sentinel was dereferenced as an entry and its contents handed to strcmp (`rcx` = the ASCII bytes of a name string); the 58377 dispatch never ran and the contract criteria are unaffected ([run record](independent-behavior-graph.md#g2-v8-运行记录2026-10-24-会话崩溃与修复), [crash report](diagnostics/CharacterPanel-g2v8-crash-report-20261024-2145.log)). The fix stops the chain walk at the sentinel (with a null guard and a chain-length cap); the rebuilt DLL embeds `CharacterPanel-scenegraph-scenegraph-440e7cf784+dirty-cl94faaed0c6-20261024T134847Z`, DLL SHA-256 `109D1C7DFE8427DFBF56FD206002D214EB0791C0D9BEA701D8B029018BBBF96E` (1,225,216 bytes), PDB SHA-256 `428CA9B4F98E076149239A3E3CA23E466F24C78EE75891EAF860BDE6D7C4ECE0` (35,074,048 bytes), redeployed with the INI back to `inject`. The rerun crashed AGAIN at the same strcmp with different string bytes as the bogus pointer (`0x6F47646542434C4D` = `MLCBedoG`) — the sentinel stop was right, but the +0xA0 map cannot be walked with the unk70-derived bucket layout at all; the assumed array holds name pointers ([v8b log](diagnostics/CharacterPanel-g2v8b-inject-crash-20261024-2154.log), [crash report](diagnostics/CharacterPanel-g2v8b-crash-report-20261024-2154.log)). The map-walk route is retired: the lookup now linearly scans the engine-verified animation-name array (unkD0 at db+0xD0, id = array index, bounds at db+0xD8/0xE0 — the exact array 63583 reads), preceded by one raw `phase=dbdump` row of db+0x60..0xE8 so the real structure lands in evidence. Build `…20261024T135805Z`, DLL SHA-256 `5764BCB546300E52DE0708915DADC92E997AF5B771DF46E09B97308F605EFB63` (1,225,728 bytes), PDB SHA-256 `A7450A3524FCE73188DDD2D8EA0E011B25781E4F41829FD0A25B1B83CFC91BB6` (35,082,240 bytes); deployed with the INI set to `inject`. That rerun (22:04) completed cleanly with no crash and the source untouched, but all four pre-registered names missed (`id=-1` → pre-registered clean `skip=no-known-event`; the 58377 dispatch still has not executed) — and the dbdump row settled the structure: BOTH hash maps match the declared layout (module-static sentinels at +0x18 both, counts 1024/16384 power-of-two, heap bucket arrays), so the two crashes' real root cause is TOMBSTONE entries in the bucket chains whose key bytes are garbage — the engine only ever pointer-compares keys, making any by-content walk unsafe — and the 9379-entry db+0xD0 array is the animation/clip-name table, not the event table ([v8c log](diagnostics/CharacterPanel-g2v8c-inject-skip-20261024-2204.log), decode in the [run record](independent-behavior-graph.md#g2-v8-运行记录2026-10-24-会话崩溃与修复)). The lookup's authoritative source is now the behavior graph's OWN string data (`hkbBehaviorGraphData::stringData->eventNames`: a plain Havok hkArray of hkStringPtr, managed-bit masked, event id = array index — the very id space the state-machine transition maps key on), with a new bounded `phase=events` evidence row listing the first sixteen real event names; the pre-registered name list, injection and criteria are unchanged. Build `…20261024T141115Z`, DLL SHA-256 `D86BAA8706B20AD0DF73D04AE7F5A9476BD58A81B7B6A0E8A5A199C9DF8E7C9A` (1,228,288 bytes), PDB SHA-256 `37485FC9A4ED18C04D45EA30BBEEDE0A135566A112A0D55DBEDC642DF57006A6` (35,098,624 bytes); deployed with the INI set to `inject`. That run (22:18) was clean and put the graph's event table on record for the first time — `count=8223` with `FootLeft`/`FootRight`/`WeapEquip`/`SprintStart`/`SprintStop`/`1HM_Unequip` and the MRh/MLh cast family among the first sixteen names — proving the pre-registered `MT_Idle`/`MoveStart`/`WeaponDraw`/`SyncForward` are Skyrim-level anim-event names, not behavior-graph events (all four missed → pre-registered clean skip; the 58377 dispatch has still not executed; [v8d log](diagnostics/CharacterPanel-g2v8d-inject-skip-20261024-2218.log)). The candidate list is re-registered from that evidence for v8e — `WeapEquip` (equip-chain entry, matching the G3 first batch) → `SprintStart` → `FootLeft` → `FootRight`; injection and criteria unchanged. Build `…20261024T141951Z`, DLL SHA-256 `173647478DA17435E8B1E1D866DFED7D6270D8EE07566A7F82C90C884A9A7186` (1,228,288 bytes), PDB SHA-256 `3CA2C20608CD35A123396D8717D73D4B07E6296F093B328607F2A039FBFCC009` (35,098,624 bytes); deployed with the INI set to `inject`. That run (22:28) is the injection milestone: all four evidence-derived names resolved (`FootLeft=0`, `FootRight=1`, `WeapEquip=2`, `SprintStart=12`), the 58377 dispatch executed for the first time without a crash, and the state machine genuinely transitioned — 97→92 active nodes, the variable set rewritten, the graph settling into a stable state — while the generator outputs and pose hashes still did not move, landing in the pre-registered slot-2 attribution branch ([v8e log](diagnostics/CharacterPanel-g2v8e-inject-fired-20261024-2228.log)). v9 adds one read-only `phase=gates` row (source/candidate physicsWorld and ragdoll driver plus both generator-output element heads with their +0x32/+0x38 fields) whose pre-registered decision rule kills or confirms the slot-2 hypothesis: a living source actor with a null ragdoll driver still producing poses falsifies it. Build `…20261024T143116Z`, DLL SHA-256 `898C46F0217C5B0FC16828E8A137F115` (1,229,824 bytes); deployed with the INI set to `inject`. Its run (22:35) settled the attribution with one row: the living source passes BOTH slot-2 gates (physics world and ragdoll driver both non-null — the death-only assumption was wrong), the candidate already owns a ragdoll driver from the load chain and lacks exactly the physics world, and the generator-output elements are byte-identical in their heads while the source's carries the bound track fields (`+32=0x0074` transform count, `+38=1.000`) against the candidate's zeros — the slot-2 hypothesis is confirmed ([v9 log](diagnostics/CharacterPanel-g2v9-gates-20261024-2235.log)). The pre-borrow audit then closed the shared-world risk: slot 2's only touches on the borrowed world are the vtable-40 getter (a pure `mov rax,[rcx+0x10]` read) and a release-disabled assertion stub; the rest of the unlocked body is candidate-local. v10 borrows the source's physicsWorld for the drive duration only (raw pointer, refcount untouched, restored to null immediately after the loop, one `phase=borrow` row), with criterion ① narrowed to the pose hashes — an element-hash change alone now only proves the binding gate opened. Build `…20261024T144235Z`, DLL SHA-256 `789C5026EC5DE08993D3C9C8D2F4357A19E655A5` (1,229,824 bytes). Its run (22:45) executed and restored the borrow cleanly (no crash, source untouched, injection/transition reproduced) but the binding fields were STILL not written — the element hash never moved, so by the pre-registered attribution the borrow was ineffective: the slot-2 call inside 63602 sits in a loop whose count is filled through ARG2's vtable slot 0x58 out-parameter, and the candidate's side of that count is zero ([v10 log](diagnostics/CharacterPanel-g2v10-borrow-20261024-2245.log)). The gap converges back — precisely this time — to manager-side state: the binding loop walks a current-animations/channels list the manager maintains each frame; a manager-less candidate is empty by construction. The INI is back to `off`; the next work package is the static audit of the slot-0x58 provider and what populates its list, plus resolving the primary-vtable slot-label ambiguity recorded in the run record.

## G1 binary audit (2026-10-23)

Historical initial-audit record only: later loader, activation and v17 results are in [the canonical current record](independent-behavior-graph.md#current-status); the original offline claims below are dated to 10-23.

The [independent behavior graph audit](behavior-graph-construction-audit.md) adds no runtime code. It reads a copy of the retail `SkyrimSE.exe` 1.6.1170 (SHA-256 `C434208894F07F604B852F29B8EDC3A58C4DE63DE783373733E72B2B73F33BE9`), which is SteamStub 3.1 packed (`.bind` entry point, whole `.text` entropy about 7.997). The copy is unpacked with Steamless 3.1.0.5 from the official release (zip SHA-256 `E3E2D22E098FF3FB359B2876AA2BED9596F0501E6FF588CBFFAE90A76D2DC4F5`); the unpacked image (SHA-256 `843823C115DBC56B5E9740350DB49170CC4EEA013A79513B7FD066DEEC719A2B`) restores the `.text` entry point, keeps `.rdata` byte-identical and its RVAs align with the pinned `versionlib-1-6-1170-0.bin` (format 2, 428,973 records; SHA-256 `C4093C569A3C83B26587F4B9EA4C55DE9AE6E73B84A2AF9FB3FBD30E2FE0D452`).

Verification covers vtable/RTTI identity and subobject offsets for the holder, graph and manager classes; every slot-5 target checked against a `.pdata` function start; and disassembly of the five `ConstructAnimationGraph` implementations, the `BShkbAnimationGraph` constructor, both destructors and the allocator/deallocator pair. Reproduce with the scripts and commands recorded in `build/g1-audit-20261023/`; they only parse the PE and versionlib and never load a module, call the engine or touch the game directory. The original executable was not modified.

The audited facts are limited to construction/ownership/destruction: allocation size `0x250`, holder and flag arguments, no project loading, no manager or global registration, and paired aligned deallocation. Project loading, linking, activation and `hkbCharacter` setup remain unidentified; G1 is still NOT PASSED and G2–G6 remain locked. The machine does have an AE 1.6.1170 installation and an MO2 instance; this round did not deploy or launch the game, so no behavioral or visual claim is made.

## Animation repair checks (2026-10-23)

Exactly two current engine-free scenarios in [animation_repair_test.cpp](../tests/animation_repair_test.cpp) use production `transition_hands`, `left_shield_transition`, `ied_condition_rejection`/`evaluate_ied_condition`, `standing_movement_direction`, route/cache helpers and `compose_contributor`:

- `equipment_removal_preserves_query_hands_and_native_ied_boundary`: shield then weapon removal contexts, native false for an unchanged requested hand, rejection before native read for a changed hand, direction-0 standing/negation.
- `one_handed_torch_composes_complete_left_arm_and_removes_cleanly`: one-handed body plus cached Tor_1HMPose route, complete left arm mask while body/right arm/legs remain, and body restoration after removal.

Run from the repository root in the existing x64 VS2022 developer environment (`vcvarsall.bat x64 -vcvars_ver=14.44`, installed toolset 14.44.35207). Keep assertions enabled; do not define NDEBUG:

```powershell
New-Item -ItemType Directory -Force build/animation-repair-20261023 | Out-Null
cl /nologo /std:c++latest /EHsc /W4 /WX /I src tests/animation_repair_test.cpp /Fobuild/animation-repair-20261023/animation_repair_test.obj /Febuild/animation-repair-20261023/animation_repair_test.exe
./build/animation-repair-20261023/animation_repair_test.exe
cmake --preset Release
cmake --build --preset Release
```

The two scenarios passed. The same torch-routing regression compiled against baseline action.h exits 1 as expected (whole-body torch selected), using an explicit exit rather than an assertion dialog. Release configure/build passed using the existing installed packages and cache (`VCPKG_MANIFEST_INSTALL=OFF`), without dependency changes. The first sandboxed build was denied access to installed Windows SDK metadata by MSBuild (MSB4184); the same authorized local build succeeded with SDK read access. Existing /Ob2→/Ob3 override warnings remain. `git diff --check`, bounded relative-link/symbol/source checks and preserved unrelated-file hashes are separate checks. No older driver or full suite is rerun; retained obsolete assertions are updated for current policy only.

The 10-23 source review covers typed transition effect-refresh, pending reuse/cancel, arm readiness/retarget/same-asset/outgoing composition, raw XYZ sampling and trace caps. Later [r4](diagnostics/display-issues-2026-10-22.md#r4-session) observes accepted shield selection, composed torch rows and five matched restorations; scale-x as a visual contributor still needs native semantics and aligned A/B. The scenarios do not execute `AnimationController`, the game loader, OAR/IED hooks, DAC, camera or rendering. Native condition answers, asynchronous timing, complete-left-arm coverage against installed HKX assets, source isolation at runtime, Smooth Start/Loop, axe flash and bow/crossbow scale causes remain UNVERIFIED. No clamp or guessed mapping was added. The final DLL/PDB pair matches CodeView/PDB GUID `{748DB13E-5AAA-4883-8283-751805A36ED4}`, age 74; hashes and configure-time identity are in the package manifest and dated handover. At the original 2026-10-23 pre-run package-verification stage, the DLL/PDB was copied only to the ignored `build/animation-repair-20261023/test-package`; that step performed no game deployment. The later actual deployment and r4 session are recorded in the [dated handover](diagnostics/display-issues-2026-10-22.md#r4-session); they do not retroactively make the earlier offline checks runtime tests. Follow the [current handover](diagnostics/display-issues-2026-10-22.md#10-2026-10-23-装备上下文与火把分层修复待上机).

## Verification and limits

### Current animation checks (2026-10-22)

Historical check selection for that dated change; current repair scope is the two scenarios above.

The completed animation changes have four narrowly scoped engine-free drivers. Each ran for its own implementation change; documentation/commit finalization reuses those passing results and does not run a new suite or add cases. The normal Release build separately compiles the real SDK integrations.

| Driver | Recorded cases and observable boundary | Not covered |
| --- | --- | --- |
| [dac_event_match_test.cpp](../tests/dac_event_match_test.cpp) | **2**: mixed-case Smooth loop tag matches; loop-off remains distinct using the production comparator. | Engine Actor preflight/native DAC execution; whole-event checks and original spelling are source-reviewed. |
| [torch_shield_policy_test.cpp](../tests/torch_shield_policy_test.cpp) | **2**: weather goes through source forwarding without a projected constant; left-shield equip/remove retains the right weapon and correct former-hand query context. | Native weather/provider answers, pending-load timing or visual equivalence. |
| [animation_mapping_test.cpp](../tests/animation_mapping_test.cpp) | **2**: accepted alias/variant changes and new requests publish while identical loops coalesce; one selected read at index 40,000 in a 50,000-name table. | Actual current-world OAR API, loader fallback timing or game performance. |
| [diagnostic_trace_test.cpp](../tests/diagnostic_trace_test.cpp) | **1** coherent request-budget case: window/sample caps, rearming, denial stopping stale windows, same/new request behavior, skipped slots and expiry. | Native conditions, UI tasks, capture/mount/calibration/projection or visuals. |

The 2026-10-22 standing-predicate fix ([`IsMovementDirection`](../src/animation/oar/policy.h)) ran one direct-compiled engine-free check: the predicate answers false for a standing and a drawn preview, the negated `NOT` arm is true (Smooth's non-combat gate), and unrelated predicates are unchanged. Its assertion also exists in [snapshot_transform_test.cpp](../tests/snapshot_transform_test.cpp), but that retained graph/math driver was not executed for this change — it needs the generated CommonLib headers. Release compilation and source review do not execute OAR conditions, selection or visuals.

To reproduce only the relevant driver, use the repository root in an x64 VS2022 developer shell initialized with MSVC 14.44.35207, and keep assertions enabled (no `NDEBUG`). Set the driver name to one table entry without `.cpp`:

```powershell
$characterPanelDriver = 'dac_event_match_test' # Or one of the other three table entries.
$characterPanelCheckDir = 'build/investigation-20261022'
New-Item -ItemType Directory -Force $characterPanelCheckDir | Out-Null
cl /nologo /std:c++latest /EHsc /W4 /WX /I src "tests/$characterPanelDriver.cpp" "/Fo$characterPanelCheckDir/$characterPanelDriver.obj" "/Fe$characterPanelCheckDir/$characterPanelDriver.exe"
& "./$characterPanelCheckDir/$characterPanelDriver.exe"
```

There is no CMake test target or automatic game execution. For current torch/shield/Smooth/axe diagnosis, follow the [section-9 symptom procedure](diagnostics/display-issues-2026-10-22.md#10-2026-10-23-装备上下文与火把分层修复待上机), [accepted mapping semantics](animation.md#accepted-mappings-and-world-snapshots) and [debugging navigation](code-maintenance.md#debugging-navigation). Detailed tracing defaults false, requires a restart when enabled, and has request-wide four-window/twenty-four-snapshot pose caps plus one fixed fifteen-bone source snapshot. Native runtime, visual equivalence and performance remain unverified.

After committing, configure and build again to embed that commit's identity; this does not rerun behavioral coverage. Preserved unrelated untracked local sources can truthfully leave the identity `+dirty` even when tracked changes are committed. Do not stage or remove unrelated files just to change that marker.

### Earlier attachment and idle-policy evidence

The earlier stock-binary adaptation verified matching and mismatched offline inspector cases described in [DAC verification](dac.md#verification-and-limits). The dated 2026-10-21 attachment change used the following two focused cases; these and the older idle-policy/IED/cache checks below remain separate historical verification entries, not the current four-driver list.

From the repository root in an x64 VS2022 developer shell initialized with MSVC 14.44.35207:

```powershell
New-Item -ItemType Directory -Force build/dac-script-attachments | Out-Null
cl /nologo /std:c++latest /EHsc /W4 /WX /I src tests/dac_script_attachment_test.cpp /Fobuild/dac-script-attachments/dac_script_attachment_test.obj /Febuild/dac-script-attachments/dac_script_attachment_test.exe
./build/dac-script-attachments/dac_script_attachment_test.exe
```

Keep assertions enabled; do not add `NDEBUG`. The [attachment cases](../tests/dac_script_attachment_test.cpp) compile the production [scanner/cache/decision](../src/animation/dac/script_attachment.cpp) in the test translation unit without Skyrim or another CMake target. Fixture files stay under the ignored output directory. A script-free two-effect marker with absent/empty VMAD is admitted despite a simulated VM handle; a scripted overriding MGEF is rejected before simulated dispatch without a running script, even after the base file was cached. These were the two cases selected for that attachment change. The normal Release configure/build above separately compiles the SDK adapter into the DLL.

Runtime inspection supports standard uncompressed MGEF records and VMAD version 5/object formats 1 or 2. Compressed target records, unsupported or malformed metadata and unavailable files reject affected events. Actual `GetFile()` provenance, SDK master/full/light remapping and virtual filesystem visibility require game verification. Offline tests do not execute the native DAC handler, paused effect activation or restoration; see [attachment semantics](dac.md#marker-script-attachment-preflight) and the [historical follow-up summary](history-animation.md#dac-ied). Original test sheets are recoverable through [the source index](history-sources.md).

The earlier equipment idle policy has two direct-compiled behavior cases, without adding any CMake test/project target. Its separate reproduction command is:

```powershell
New-Item -ItemType Directory -Force build | Out-Null
cl /nologo /std:c++latest /EHsc /W4 /WX /I src tests/animation_controller_test.cpp /Fo:build/animation_controller_test.obj /Fe:build/animation_controller_test.exe
./build/animation_controller_test.exe
```

These exercise production INI value parsing/idle targets, current preparation progress, marker-loss invalidation, immutable entry restoration and stale request/close rejection. They do not execute native DAC/OAR or Skyrim effect creation. The separate [offline original-binary inspector](dac.md#dependencies-and-offline-inspection) checks paired symbols without building, modifying or executing DAC. Run `cmake --preset Release` and `cmake --build --preset Release` for the DLL separately. If a reused cache has `VCPKG_MANIFEST_INSTALL=OFF`, install the manifest's packages with the existing vcpkg root first (for example `vcpkg install --triplet x64-windows-static-md --x-install-root=build/vcpkg_installed`), or reenable normal manifest installation. Preserve the baseline and installed triplet.

Prior local native evidence on 2026-10-19:

- Before test-target removal, production, standalone animation and math targets built, and the two selected animation behavior cases passed.
- After consolidation, the Release preset configured/built the DLL. Its SKSE load/query/version exports, matching PDB, embedded identity, Release-only graph and required CommonLib/CMake utility projects were checked.
- Documentation/source checks cover links, history parity and unchanged inputs; they are separate from native execution and runtime validation.

The [animation cases](../tests/animation_controller_test.cpp) use the direct command above; retained [graph/math](../tests/snapshot_transform_test.cpp) checks remain outside CMake. Earlier test results do not imply that current CMake builds either source. Those checks were offline-only; later AE 1.6.1170/MO2 evidence is recorded in [r4](diagnostics/display-issues-2026-10-22.md#r4-session) and [G1/G2](independent-behavior-graph.md#current-status). Native loading, hooks, visuals, framing and graph lifetime still have unverified boundaries. See [debugging navigation](code-maintenance.md#debugging-navigation) and [SceneGraph](scene-graph.md).

### IED condition verification

The native IED adapter has a separate two-case verification command in the same x64 MSVC 14.44.35207 developer shell, with assertions enabled:

```powershell
New-Item -ItemType Directory -Force build/ied-condition-adapter | Out-Null
cl /nologo /std:c++latest /EHsc /W4 /WX /I src tests/ied_condition_adapter_test.cpp /Fobuild/ied-condition-adapter/ied_condition_adapter_test.obj /Febuild/ied-condition-adapter/ied_condition_adapter_test.exe
./build/ied-condition-adapter/ied_condition_adapter_test.exe
```

The [cases](../tests/ied_condition_adapter_test.cpp) exercise the production [admission/guarded native dispatch](../src/animation/oar/ied_conditions.h): the representative native-preservation scenario covers equipped-placement false, left/right comparison, negation and disabled behavior, plus the zero-component SDS shield-setting false and negation; a changed requested hand without a snapshot rejects before any native read. The third case verifies that a saved placement, including zero, applies only to the matching hand and weapon and becomes unavailable after clearing the snapshot. They use narrow provider fakes and do not execute Skyrim, IED, SDS or the supplied DLL. The normal Release configure/build separately compiles the real OAR/SDK integration; no CMake test target or dependency is added. The [three-condition reference](oar-hooks.md#native-ied-placement-conditions-2026-10-21) records exact provider/schema versions, provider-side SDS prerequisites and archive/DLL provenance. Real OAR/SDS registration, paused IED hint freshness, native evaluation, missing-provider fallback and visuals remain game-only follow-up.

### Fixed base index verification

In the same x64 MSVC 14.44.35207 developer shell, with assertions enabled:

```powershell
New-Item -ItemType Directory -Force build/fixed-base-index-cache | Out-Null
cl /nologo /std:c++latest /EHsc /W4 /WX /I src tests/base_animation_cache_test.cpp /Fobuild/fixed-base-index-cache/base_animation_cache_test.obj /Febuild/fixed-base-index-cache/base_animation_cache_test.exe
./build/fixed-base-index-cache/base_animation_cache_test.exe
```

Exactly two [shared cases](../tests/base_animation_cache_cases.h) compile the production sparse resolver/cache: finite originals amid 15,000 replacements with alias/exact/left-primary precedence and reuse across menu sessions; project/table/count/load invalidation with missing originals, standing fallback availability and actual selected-index names. The fixture supplies author metadata for the existing hash helper. No new CMake target/dependency is added. The [retained graph/math driver](../tests/snapshot_transform_test.cpp) now shares these definitions instead of obsolete whole-catalogue APIs; its unrelated cases were not run. Normal Release configure/build checks real SDK/OAR integration separately. [Preparation timing/readiness](animation.md#fixed-base-indices-and-project-readiness), native loader/hook behavior, game lifetime and actual hitch reduction remain unverified without Skyrim; DAC preflight, Clone and first asset/GPU use are unchanged.

## Safe modification

Keep target/preset changes synchronized, preserve required dependencies/generation and inspect the actual generated solution after removing entry points. Old generated project files are not supported routes. Do not delete archives or unrelated build-directory contents as a substitute for checking the current target graph.

<a id="session-20261030-builds"></a>
## 2026-10-30/31 session builds (local artifacts)

Seven Release builds were produced in one session. Every configure used `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=<label>` and every build used `cmake --build --preset Release` with the proxy variables removed from the child environment — `http_proxy` and `HTTP_PROXY` together make MSBuild abort with `MSB6001` (duplicate `http_proxy` key). Each pair is archived under `build/<label>/` with its own `BUILD.txt`; each deployment backed the previous DLL/PDB/INI up under `dist/`.

| Label | Identity suffix | DLL bytes / SHA-256 | PDB bytes / SHA-256 | Run |
| --- | --- | --- | --- | --- |
| v46-retained-copy-ledger-20261030 | `-c0f2d81953-cl94faaed0c6-20261030T150024Z` | 1,334,784 / `70b3560a8d5f7cd3b534b5f784be4729765cfc7cd5b0c10a741ff9c626028c38` | 36,442,112 / `9eddefaffb676be8ee1a8ef46a7c7ab9456368507a28a35c002de224ec826683` | v46 first pass |
| v47-candidate-census-20261030 | `…-20261030T154738Z` | 1,367,040 / `aca4046f6247e5cd7f32769bcca8218a8462ec1440c57d7b56e057759c1a5c7e` | 36,950,016 / `89581d204d053b785350caa4809fcf356b717c339ae5a234749400c65c907004` | C-VC1 load |
| v48-census-post-activate-20261030 | `…-20261030T155732Z` | 1,367,552 / `06fabbe7ae9123bdd9af79dac66058971f7d5e29afa12499f99cd9477bcf3f2f` | 37,064,704 / `c1739368d369b31e16db293fd78b717ed538176c6aa10fcf1888112eb1ab6284` | C-VC1 post-activate |
| v49-candidate-input-20261031 | `…-20261030T160940Z` | 1,374,720 / `8f516a9397b7ea152f2317f65dda500b539b38d45054f703bf954765991a7cbb` | 37,122,048 / `f07cb9725f98e093adf7473dbc96516fcbc54569edd282ffec53a1d5459101ab` | S1 (invalid run) |
| v50-generation-entry-20261031 | `…-20261030T161647Z` | 1,375,232 / `f8a9a4c67cdd291483db2c2056884f724d55bb0def52713ce40e9a1a4a8c0dcb` | 37,122,048 / `3690c3d99a474ad66065360429b6bc34edb91c3f81d2354183e16dfdcc0930b4` | S1 re-run |
| v51-input-slice2-20261031 | `…-20261030T162411Z` | 1,379,328 / `5090a48470a3db1ad8900966c0a691624ed26a8bceb4fe22c3d272205715a73b` | 37,163,008 / `b456ca714d1e56e1b871f99b40420ece3da991f7138167ed2ae78d0914cb14a0` | S2 |
| v52-event-path-20261031 | `…-20261030T162931Z` | 1,380,864 / `2ee8db3d5ed0eed0f55b37347cab74733da9cfe4c22f8e3387680db49776c466` | 37,179,392 / `315eb10fb2fb98bf98432fdaacf59f6eeacd5f8dc9b7ade34e1eec3584026a53` | event path |

All identities carry `CharacterPanel-scenegraph-behavior-graph-` and `+dirty` (uncommitted session work). `PLUGIN_SOURCES` stayed at 30 units throughout — C-VC1 and the input slice added headers, call sites and settings keys only. v50–v52 and the INI-only combination round reused the binaries above with only the deployed INI changing. The recorded installation at the end of the session is v52 with `IndependentGraph=inject`, `CandidateInputProbe=true`, `CandidateInputVariable=iRightHandEquipped`, `DisplayPose/DisplayStep=false`. Session results: [summary](independent-behavior-graph.md#session-20261030).

<a id="v53-unequip-event-2026-10-31"></a>
## V53 unequip-event slice build (2026-10-31)

The [C-G3B-S3 implementation](independent-behavior-graph.md#c-g3b-s3-unequip-event) was built from committed HEAD `ecb5869` (clean identity, no `+dirty`). Offline first: the new [unequip settle policy](../src/animation/behavior_graph/unequip_settle_policy.h) passed three engine-free cases in [behavior_graph_unequip_settle_test.cpp](../tests/behavior_graph_unequip_settle_test.cpp) (settled tail opens the injection; disturbance restarts the stability run and the baseline follows the newest triple; no-settle when the target never holds or the tail drifts off it), compiled with `cl /nologo /std:c++latest /EHsc /W4 /WX /I src` and exiting 0 (artifacts under `build/unequip-settle-20261031/`). One header comment was rewritten from an em-dash to ASCII after MSVC C4819 rejected it under code page 936. Configure/build used the session recipe above with the proxy variables removed; the only build warnings were the pre-existing D9025 `/Ob2`→`/Ob3` overrides (one per unit), and configure printed the existing `CMAKE_SKIP_INSTALL_RULES` note. `PLUGIN_SOURCES` stayed at 30 units.

Build identity `CharacterPanel-scenegraph-behavior-graph-v53-unequip-event-20261031-ecb5869efd-cl94faaed0c6-20261031T074124Z`; DLL SHA-256 `5f4559e18ffa85b7dfc531e86e3525b86dd432efe2c248e7bf64fc54a6a8dfb8` (1,403,392 bytes), PDB SHA-256 `01276fbd08c6078c9a3ee30470e84ccfc9112d94cc6a3b8fe966fba2599ddea7` (37,564,416 bytes). Deployment (2026-10-31) backed the on-disk v52 trio up to `dist/deploy-backup-20261031-v52/` (DLL `2ee8db3d…`, PDB `315eb10f…`, INI 2,182 bytes `a26731ef…`, all matching the session record) and installed this DLL/PDB under `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\` (deployed hashes equal the build). The deployed INI (1,778 bytes, SHA-256 `0d0fea7a…`) sets `IndependentGraph=inject`, `CandidateUnequipProbe=true`, `CandidateInputProbe=true` with `CandidateInputVariable=` **empty** (observation only — the v52 event-only shape, so no variable is written), `CandidateGenerationEntry=true`, and every other experiment key off. The repository sample stays default-off. Settings load at DataLoaded, so a full restart is required; no game run has happened yet.

<a id="v54-event-capture-2026-10-31"></a>
## V54 event-capture build (2026-10-31)

The C-G3B-E1 implementation was built from committed HEAD `995d323` (clean identity). Two verification steps preceded it. First, the [unpacked 1.6.1170 image](behavior-graph-construction-audit.md#方法与校验) — hash-checked `843823c1…` against the audit record; the shipped exe's `.text` reads as encrypted garbage, consistent with the audit's Steamless methodology — yields the 58377 head bytes `48 8b c4 48 89 48 08` (`mov rax,rsp; mov [rax+8],rcx`), both RIP-independent with an instruction boundary at +7, so a 5-byte jmp plus two pads fits without splitting anything; the stub head `48 83 ec 48 48 83 7a 08 00` also matches the audit's `0xab1f30` reading. Second, the new [event-capture policy](https://github.com/AmazingBuff/PlayerPanel/blob/b4c8c39b0ebffe2bfdd9e8f04721b14b636ed34b/src/animation/behavior_graph/source_event_capture_policy.h) passed three engine-free cases in [source_event_capture_test.cpp](https://github.com/AmazingBuff/PlayerPanel/blob/b4c8c39b0ebffe2bfdd9e8f04721b14b636ed34b/tests/source_event_capture_test.cpp) under `cl /W4 /WX` (ring order/overflow/drain-discard; independent 600/200 budgets closing the window; cancel and expiry beating open budgets). The overflow case pinned a real design point: the ring drops the **newest** records when full, because a producer must never write the consumer's tail index — per-frame draining makes that path unreachable at game event rates, and the dropped counter is the loud failure signal. `PLUGIN_SOURCES` went 30→31 (`source_event_capture.cpp`); the only build warnings were the pre-existing D9025 overrides.

Build identity `CharacterPanel-scenegraph-behavior-graph-v54-event-capture-20261031-995d32347d-cl94faaed0c6-20261031T081640Z`; DLL SHA-256 `c7e31b78db03465372115d792eebf0f745959620268ba21ba37f91a2b0850ae9` (1,423,360 bytes), PDB SHA-256 `8b4d0e232950361c66ec6ca562813477d873f008b45392c58edde461dd6a7c29` (37,736,448 bytes). Deployment (2026-10-31) backed the deployed v53 trio up to `dist/deploy-backup-20261031-v53/` (DLL `5f4559e1…`, PDB `01276fbd…`, INI 1,585 bytes `1bcd95bc…`, all matching the S3 record) and installed this DLL/PDB. The deployed INI (1,711 bytes, SHA-256 `c75e0c88…`) sets `SourceEventCapture=true` with `IndependentGraph=off` and `SourceTimeline=false` and every other experiment key off, so the detour installs at startup and F7 opens the capture window. The install self-verifies at runtime: a head mismatch logs the observed 16 bytes and leaves the process unpatched. Repository sample stays default-off; full restart required. Run sheet: F7 outside any menu → equip one 1H weapon → ~2 s → unequip → ~2 s → the window closes itself; no game run yet.

<a id="v55-unequip-variable-2026-10-31"></a>
## V55 unequip-variable build (2026-10-31)

The [C-G3B-S4 ladder](independent-behavior-graph.md#c-g3b-s4-unequip-variable) reuses the S3 machinery unchanged — the only code change is a branch in the settled second stage: a non-empty `CandidateUnequipVariable` swaps the `1HM_Unequip` dispatch for one typed by-name variable write (`SetGraphVariableBool(true)` for BOOL, `SetGraphVariableInt(1)` for INT8/16/32, other types logged and skipped), with the setter result and read-back logged. No new policy logic, so no new offline cases; one C4456 shadowing rename during the build. `PLUGIN_SOURCES` stays at 31.

Build identity `CharacterPanel-scenegraph-behavior-graph-v55-unequip-variable-20261031-9f1bbb9e59-cl94faaed0c6-20261031T083907Z` (committed HEAD `9f1bbb9`); DLL SHA-256 `119171e29d8a5ad167b32429f26179359a3fb3225588c4386d71b5f1ad98ed66` (1,427,456 bytes), PDB SHA-256 `d542db853bff4a379583530dd98e9c9804f5582fb0b406fd2d9dc58d539aa5e6` (37,842,944 bytes); only the pre-existing D9025 warnings. Deployment (2026-10-31) backed the v54 trio up to `dist/deploy-backup-20261031-v54/` (DLL `c7e31b78…`, PDB `8b4d0e23…`, INI 1,633 bytes `aa49d0f7…`) and installed this pair. The deployed INI (1,676 bytes, SHA-256 `9c8e464a…`) is S4 round 1: `IndependentGraph=inject`, `CandidateUnequipProbe=true`, `CandidateUnequipVariable=bEquipUnequip`, everything else off. Repository sample keeps the new key empty (event path). Round 2 (`IsUnequipping`) and round 3 (`PitchManualOverride`) are INI-only re-runs of this same binary. No game run yet.

<a id="v56-write-capture-2026-10-31"></a>
## V56 write-capture build (2026-10-31, local only)

The [C-G3B-E2 setter-write observer](independent-behavior-graph.md#c-g3b-e2-write-capture) was built from committed HEAD `a185603` (clean identity) but is **not deployed** — the S4 ladder owns the deployment slot until its rounds conclude. Two verification steps preceded it. The address library `versionlib-1-6-1170-0.bin` (format 2, 428,461 entries, parse cross-checked against E1's 58377→`0xab58a0`) resolves `SetGraphVariableBool` to `0x140bb6600` (REL 63607) and `SetGraphVariableInt` to `0x140bb6790` (REL 63609); both entries in the unpacked image begin with `48 89 5c 24 10` (`mov [rsp+10h],rbx`, five bytes, RIP-independent, boundary exactly at +5), so each detour relocations exactly one instruction with no padding. The new [write-capture policy](https://github.com/AmazingBuff/PlayerPanel/blob/b4c8c39b0ebffe2bfdd9e8f04721b14b636ed34b/src/animation/behavior_graph/source_write_capture_policy.h) passed three engine-free cases in [source_write_capture_test.cpp](https://github.com/AmazingBuff/PlayerPanel/blob/b4c8c39b0ebffe2bfdd9e8f04721b14b636ed34b/tests/source_write_capture_test.cpp) under `cl /W4 /WX` (name copy at push time with 63-byte truncation and null degradation; gate array matching with clamped counts; the 300/200 budgets closing the window). `PLUGIN_SOURCES` went 31→32 (`source_write_capture.cpp`); only the pre-existing D9025 warnings.

Build identity `CharacterPanel-scenegraph-behavior-graph-v56-write-capture-20261031-a185603f5a-cl94faaed0c6-20261031T085732Z`; DLL SHA-256 `868e6c35bdfd57224a56227ae48f94794d864194de78a40d906e1caa938b8781` (1,444,352 bytes), PDB SHA-256 `68bebe2e109f4ddb12c1cf237fd14ba4c4869a72e76395d61895b5e8384538e9` (37,990,400 bytes). Repository sample keeps the new key off. **No deployment and no game result** — deployment happens after the S4 ladder concludes, with the deployed INI at `SourceWriteCapture=true` + everything else off.

<a id="v57-two-write-2026-10-31"></a>
## V57 two-write build (2026-10-31)

The [C-G3B-S5 two-write replay](independent-behavior-graph.md#c-g3b-s5-two-write) was built from committed HEAD `227d510` (clean identity). The only code change: the S4 typed-write block was refactored into a shared `typed_write` lambda (name-missing/unsupported-type rows now carry a `stage=` marker), and the settled second stage gained an optional prime write before the command write — `CandidateUnequipPrime` non-empty writes that variable first, either write failing ends the slice without a sampling window, and an empty prime keeps the S4 single-write behaviour while an empty `CandidateUnequipVariable` keeps the S3 event path. No new policy logic, so no new offline cases. `PLUGIN_SOURCES` stays at 32; only the pre-existing D9025 warnings.

Build identity `CharacterPanel-scenegraph-behavior-graph-v57-two-write-20261031-227d5104a3-cl94faaed0c6-20261031T094750Z`; DLL SHA-256 `250abfb18d6c2c565144091c0c66a4659ecbe5b996b596b00d2c88921485f9c0` (1,445,888 bytes), PDB SHA-256 `3c15abb0e9602f7eb9a901c29e3b4e6ce01b8199c5aaab5fb9ce92cfbcca5325` (37,990,400 bytes). Deployment (2026-10-31) backed the v56 trio up to `dist/deploy-backup-20261031-v56/` (DLL `868e6c35…`, PDB `68bebe2e…`, INI 1,683 bytes `609f74fc…`) and installed this pair. The deployed INI (1,817 bytes, SHA-256 `4ee969a2…`) is the S5 configuration: `IndependentGraph=inject`, `CandidateUnequipProbe=true`, `CandidateUnequipPrime=iRightHandEquipped`, `CandidateUnequipVariable=bEquipUnequip`, everything else off. Repository sample keeps the new key empty. No game run yet.

<a id="v58-transient-watch-2026-10-31"></a>
## V58 transient-watch build (2026-10-31)

The [C-G3B-E3 transient-write watcher](independent-behavior-graph.md#c-g3b-e3-transient-watch) was built from committed HEAD `65c069e` (clean identity) after the S5 ladder closed. The change is contained in the source timeline: a `SourceTransientWatch` mode key resolves each index's `m_type` at baseline and, for BOOL/INT8/16/32, logs every observed word change immediately (`mode=transient` rows, including reverts) while REAL/quad keep settle-3; the window-open row carries `mode=transient|settled`. No new policy logic, so no new offline cases. `PLUGIN_SOURCES` stays at 32; only the pre-existing D9025 warnings.

Build identity `CharacterPanel-scenegraph-behavior-graph-v58-transient-watch-20261031-65c069e1ba-cl94faaed0c6-20261031T095536Z`; DLL SHA-256 `75b1390237caaab1aed2519c3cea2007ecdbdc8fcd1d46cf83c715a6962c2f5c` (1,448,960 bytes), PDB SHA-256 `5ce2f421244005537f0f2bc6ea9250c85d1e57cececfde3bb04ca6d522087d7c`. Deployment (2026-10-31) backed the v57 trio up to `dist/deploy-backup-20261031-v57/` and installed this pair with the deployed INI (1,788 bytes, SHA-256 `cc92052e…`) at `SourceTimeline=true` + `SourceTransientWatch=true` + everything else off. Repository sample keeps the new key off. No game run yet.

<a id="v59-unequip-event-name-2026-10-31"></a>
## V59 unequip-event-name build (2026-10-31)

The [C-G3B-S6 unequip-event retry](independent-behavior-graph.md#c-g3b-s6-unequip-event-retry) was built from committed HEAD `dcf05ca` (clean identity) after the [C-G3B-A1 structural audit](independent-behavior-graph.md#c-g3b-a1-structural-audit) resolved the equipped-idle 1→12 edge to the event `Unequip` (id 144, condition flag disabled). The only code change: a new `[Experiment] CandidateUnequipEvent` string key (settings parse/log/accessor, same shape as the existing experiment keys) selects the settle-gated second-stage event name in the S3 event branch — non-empty dispatches that name, empty keeps the `1HM_Unequip` literal so historical INI files reproduce their rounds verbatim. No new policy logic, so no new offline cases. `PLUGIN_SOURCES` stays at 32; only the pre-existing D9025 warnings.

Build identity `CharacterPanel-scenegraph-behavior-graph-v59-unequip-event-name-20261031-dcf05cab1e-cl94faaed0c6-20261031T131725Z`; DLL SHA-256 `013e1bdcfb156b25c6d25bd58d8b15f442c7499329e0eaae39399d34eaa983bf` (1,448,960 bytes), PDB SHA-256 `8b8fd16f1c29202017a9ac9eb47d49cec437b17fd024c280a8e07ee09b1cbec7` (38,031,360 bytes). Deployment (2026-10-31) backed the v58 trio up to `dist/deploy-backup-20261031-v58/` (DLL `75b13902…`, PDB `5ce2f421…`, INI 1,795 bytes `86f8bed1…`) and installed this pair. The deployed INI (1,932 bytes, SHA-256 `88763dd68cba8c831cd0ca2e8e7bbad5929b695e41f437aa02412420a7e6b0a6`) is the S6 configuration: `IndependentGraph=inject`, `CandidateUnequipProbe=true`, `CandidateUnequipEvent=Unequip`, `CandidateUnequipVariable`/`CandidateUnequipPrime` empty, everything else off. Repository sample keeps the new key empty. First game run (2026-10-31 21:23, identity confirmed in the live log): **the S6 slice hit — see the [S6 run record](independent-behavior-graph.md#c-g3b-s6-unequip-event-retry)**. After adjudication the deployed INI returned to dormant off (1,834 bytes, SHA-256 `1d40a0eb84e04c2df98bc5ea2989ec721c34b15efff3894e5cc680ffc0361db7`) with the v59 DLL/PDB left installed.

<a id="v109-g5state-child-20261117"></a>
## v109-g5state-child（2026-11-17，child/internal-state 指针扫描）

[C-G5-STATE v4](diagnostics/g5-state-child-20261117/README.md) 的实现：新增默认 off 的 `[Experiment] StateChildProbe`；对 `blender` 活动节点读取对象前 0x200 字节，使用 `ReadProcessMemory(GetCurrentProcess(), …)` 安全扫描指针，命中 `hkbBlenderGeneratorChild` / `hkbBlenderGeneratorInternalState` vtable 后缓存并逐代读取 0x100 字节窗口。只读；不写节点/姿态/变量、不加 hook。

**构建**：提交 `8ceb48a` 后 `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v109-g5state-child-20261117` + `cmake --build --preset Release`，exit 0（仅既有 D9025 警告；`/W4 /WX` 通过）。身份 `CharacterPanel-scenegraph-v109-g5state-child-20261117-8ceb48af57-cl94faaed0c6-20261117T153907Z`（无 `+dirty`）。DLL 2,045,952 B SHA-256 `EA02EDAB3EB15D87F48D4BDD4C27D1C7692AAFCD1DF163A96B91BC93AF3AE92E`；PDB 51,810,304 B SHA-256 `0BDF7C1EE0D65EFB4FB5B84F1D90BFA6811727F7AC7A7A9BB5337187F8ACAF56`。

**部署/运行（2026-11-17）**：备份 v104 到 `dist/deploy-backup-20261117-childpre/`，安装 v109 + `dist/g5-state-child-20261117/CharacterPanel.ini`（`StateChildProbe=true`，K5 三键 on）；一次 Save116 panel，K5 249/249、零非豁免 `[E]`。12 个 `STATE CHILD DISCOVER` 全部 `children=0 internal=0x0`，CP-2 FAIL；日志见 [C-G5-STATE v4 §五](diagnostics/g5-state-child-20261117/README.md#五v109-运行结果2026-11-17-23412344cp-2-fail)。

<a id="v108-g5state-probe-object-20261117"></a>
## v108-g5state-probe-object（2026-11-17，blender 对象窗口）

[C-G5-STATE v3](diagnostics/g5-state-probe-20261117/README.md) 的第二次实现：在 v107 nodeInfo 探针上增加 `STATE OBJECT`——仅对已识别 `blender`/`blender-child` 节点读取对象前 0x100 字节，按变化记录；`STATE PROBE` 上限提高到 128，典型 84–96 个变化节点全部保留（suppressed=0）。仍是只读探针，不写节点/姿态/变量。

**构建**：提交 `6444a21` 后 `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v108-g5state-probe-object-20261117` + `cmake --build --preset Release`，exit 0（仅既有 D9025 警告；`/W4 /WX` 通过）。身份 `CharacterPanel-scenegraph-v108-g5state-probe-object-20261117-6444a21271-cl94faaed0c6-20261117T152624Z`（无 `+dirty`）。DLL 2,040,832 B SHA-256 `FCEAC4D75F16265568CF08BF5BAF41D5F8CE414EA412C5335DA0CD6163FE87F6`；PDB 51,769,344 B SHA-256 `782BCB204530B0734BDB32EA3ECDF5BBE6951E93659F46A8731A092AFF77FD57`。

**部署/运行（2026-11-17）**：安装位 v108 + `dist/g5-state-probe-20261117/CharacterPanel.ini`（`StateProbe=true`），一次 Save116 panel；K5 249/249，零非豁免 `[E]`。日志 `STATE PROBE` 2,729 行、`STATE OBJECT` 12 行；同 localTime 组中间步骤无 nodeInfo 变化，blender 对象仅在少数栈切换点变化。**SP-5 未找到**；该负结果见 [C-G5-STATE v3 §七](diagnostics/g5-state-probe-20261117/README.md#七v108-运行结果2026-11-17-23312331sp-5-未找到)。

<a id="v107-g5state-probe-20261117"></a>
## v107-g5state-probe（2026-11-17，active-node 状态指纹）

[C-G5-STATE v3](diagnostics/g5-state-probe-20261117/README.md) 的实现：新增默认 off 的 `[Experiment] StateProbe`；每个 K5 generation 读取候选 `hkbBehaviorGraph::activeNodes` 的已知 `hkbNodeInfo` 0x90 布局 18 个 qword，只记录变化的条目（跳过 clip/state-machine），每代最多 32 条明细 + 汇总。只读：不写节点/姿态/变量、不加 hook。

**构建**：提交 `705a3b1` 后 `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v107-g5state-probe-20261117` + `cmake --build --preset Release`，exit 0（仅既有 D9025 警告；`/W4 /WX` 通过）。身份 `CharacterPanel-scenegraph-v107-g5state-probe-20261117-705a3b1d18-cl94faaed0c6-20261117T151122Z`（无 `+dirty`）。DLL 2,039,808 B SHA-256 `810DC008271EC01A9C53D571D11D2F61805C52CD34C11E4F70160019C781524C`；PDB 51,752,960 B SHA-256 `1AFBE7502C8D0B5ED004A928CD866B31A1EEB5276F2D62743996F87859506DE6`。

**部署（2026-11-17，已完成；尚未上机）**：备份 v104 三件套到 `dist/deploy-backup-20261117-stateprobepre/`，安装 v107 DLL/PDB + `dist/g5-state-probe-20261117/CharacterPanel.ini`（SHA-256 `333AECB251221E318E1EF7C4B0829F081E55771C012B0E0D9575ECFE59191351`；inject + K5 三键 on + `StateProbe=true`），安装位哈希逐位一致。

<a id="v106-g5state-bootstrap-20261117"></a>
## v106-g5state-bootstrap（2026-11-17，源姿态一次性 bootstrap）

[C-G5-STATE v2](diagnostics/g5-state-bootstrap-20261117/README.md) 的实现：新增默认 off 的 `[Experiment] BootstrapSourcePose`；候选 58453 激活、poseLocal 分配后，在注入/驱动前一次性把源 `hkbCharacter::poseLocal` 的 116 个 `hkQsTransform` 复制到候选。两侧计数必须相等（116）且源分量有限；不写图变量、不写 activeNodes、不加 hook、不逐帧复制。日志 `BOOTSTRAP POSE outcome=copied bones=116 equal=1`，skip 记原因。

**构建**：提交 `ee50e97` 后 `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v106-g5state-bootstrap-20261117` + `cmake --build --preset Release`，exit 0（仅既有 D9025 警告；`/W4 /WX` 通过）。身份 `CharacterPanel-scenegraph-v106-g5state-bootstrap-20261117-ee50e97bf4-cl94faaed0c6-20261117T142733Z`（无 `+dirty`）。DLL 2,035,712 B SHA-256 `B4BB754B78F5E69B7879CF3FFB1380C14BDC1F7EC8E39D32F204FEB9DC72528E`；PDB 51,712,000 B SHA-256 `00BE2671D6376CCB04E2BE2C108D7C5E3D7BF6F0A1AB277A75095C35EE3A3CD0`。

**部署（2026-11-17，已完成；尚未上机）**：备份 v104 三件套到 `dist/deploy-backup-20261117-bootstrappre/`，安装 v106 DLL/PDB + `dist/g5-state-bootstrap-20261117/CharacterPanel.ini`（SHA-256 `DD7A5E1A52CB4A4A19EA4760CC1DB7179C0E1F2DFA6AAFCB1E9F83C9741347E9`；inject + `BootstrapSourcePose=true` + K5 三键 on），安装位哈希逐位一致。

<a id="v105-g5setup-audit-20261117"></a>
## v105-g5setup-audit（2026-11-17，只读 setup/静态附件审计）

[C-G5-SETUP v1](diagnostics/g5-setup-audit-20261117/README.md) 的实现落地：新增默认 off 的 `[Experiment] SetupAudit`，在候选 63585 装载完成后、任何激活/注入/驱动之前一次性记录源/候选 `hkbCharacterSetup`、`animationSkeleton`、`unscaledAnimationSkeleton`、`data`、`mirroredSkeleton` 指针、骨架骨数与 12 个固定骨的 `hkaSkeleton::referencePose` 10 分量。只读：不写 poseLocal/图变量、不新增 hook、不调用 update/event 入口；键 off 时无新输出。

**构建**：提交 `96d60fc` 后 `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v105-g5setup-audit-20261117` + `cmake --build --preset Release`，exit 0（仅既有 `/Ob2`→`/Ob3` D9025 警告；`/W4 /WX` 通过）。身份 `CharacterPanel-scenegraph-v105-g5setup-audit-20261117-96d60fc63e-cl94faaed0c6-20261117T134821Z`（无 `+dirty`）。DLL 2,032,128 B SHA-256 `1C9E62843E2E73CEDF1AC4E57BDA6A825C10B74AD1545F96FB92F8225D780085`；PDB 51,630,080 B SHA-256 `04C428B9A8D0B89059E393A04DAE8EBFF384B1B0B7C8E43952B9742597E0739D`。

**部署（2026-11-17，已完成）**：先备份 v104 三件套到 `dist/deploy-backup-20261117-setupauditpre/`（DLL `7D270E7D…` / PDB `B2232180…` / INI `BBFE2B8B…`），安装 v105 DLL/PDB + `dist/g5-setup-audit-20261117/CharacterPanel.ini`（SHA-256 `2EF34BEAB695CDFD9907882B5D61F9F8F0928A6D5B9D01EA14589A7157CF5CD3`；`IndependentGraph=load`、`SetupAudit=true`、K5 三键 off、其余实验键 off），安装位哈希逐位一致。

**首次上机（2026-11-17 21:58:26，一次 panel）**：v105 身份匹配，24 条 `SETUP AUDIT` 骨行全部有限；源/候选 `animationSkeleton`、`data`、`mirroredSkeleton` 同址，12 骨 `referencePose` 逐字相同——**H1（setup/bind 不同）证伪**；5 个静态附件骨的源运行态相对 referencePose 偏移 2.77–4.20，而候选运行态 ≤1.62e-4——**H2（源真实附件状态）得到支持**。日志 [g5-setup-audit run1](diagnostics/g5-setup-audit-20261117/run1/CharacterPanel.log)，25,835 B，SHA-256 `B06697AB8FADD02A1FC969AE4C287C9E7B7771496E1C088003E6F9923E04838A`；唯一 `[E]` 为装载期 OAR 豁免行。该轮只采 setup，不产生门 5 姿态/时间/配对数据。

## Synchronized files

Maintain this guide with [README](../README.md), [SceneGraph](scene-graph.md), [animation](animation.md), [maintenance](code-maintenance.md), CMake/preset/template inputs and [runtime notes](../tools/scene_copy/README.txt). Keep current build commands out of [historical evidence](history.md), whose commands describe earlier revisions.

## Related history

The [historical index](history.md) preserves older probe, test and package records. The current single-DLL setup supersedes their build entry points without changing their recorded outcomes.

The same v59 binary also carries the [C-G3B-F full-replay acceptance](independent-behavior-graph.md#c-g3b-f-full-replay) run (2026-10-31): the dormant INI was backed up to `dist/deploy-backup-20261031-v59/` (1,834 bytes, `1d40a0eb…`) and the deployed INI switched to the F configuration (1,921 bytes, SHA-256 `6dfb54ec28e4086747d18017a6970eb3a4f85778fc33d34b15bac131e0ace9ba`) — `inject`, `CandidateInputProbe=true` with an **empty** `CandidateInputVariable` (observe-only six-point sampling), plus the S6 keys. DLL/PDB unchanged; no rebuild. First game run (2026-10-31 21:38): **the F acceptance hit — G3-B PASSED, see the [F run record](independent-behavior-graph.md#c-g3b-f-full-replay)**. After adjudication the deployed INI returned to dormant off (2,013 bytes, SHA-256 `65e574012f808d7582c0c8327fbcf4e53d7db8f1cd13793c4f3a449733c4543d`) with the v59 DLL/PDB left installed.

<a id="v60-g4-oar-context-2026-10-31"></a>
## v60: C-G4-A instrument (2026-10-31)

> **2026-11-02 计数更正**：下方 `PLUGIN_SOURCES 33` 为旧记录误差；当前同基线 CMake 实数 32，不改工件身份，也不据此宣称重建。

Build identity `CharacterPanel-scenegraph-behavior-graph-v60-g4-oar-context-20261031-fdbd414f45-cl94faaed0c6-20261031T143920Z` (clean tree at `fdbd414f45`; two earlier same-label builds were superseded in-session before any run — one from the uncommitted tree carried `+dirty`, one at `d2fbc4bb56` predated the tally arm/take hardening in [candidate_window.h](../src/animation/behavior_graph/candidate_window.h) — and neither was deployed); DLL SHA-256 `b519b21d62ea90045606cd5790226b15f0c9380e25cff50ea3260fa9a83b4800` (1,456,128 bytes), PDB SHA-256 `d4aa2f6e9904aed592d984460671a9443f664b8b49534370149e4b15340aee8d` (38,187,008 bytes). Source set unchanged (`PLUGIN_SOURCES` 33; the new `candidate_window.h` is header-only and picked up by the existing header glob). The engine-free `behavior_graph_display_step_test` (compiles the touched `drive_step_policy.h`) passed under g++ C++23 `-Wall -Wextra -Werror` ("2 display-step regression cases passed").

Deployment (2026-10-31) backed the v59 trio up to `dist/deploy-backup-20261031-v60/` (DLL `013e1bdc…`, PDB `8b8fd16f…`, dormant INI 2,013 bytes `65e57401…`) and installed the v60 pair. The deployed dormant INI was rebuilt (2,147 bytes, SHA-256 `27f481f5…`): it fixes the duplicated `CandidateUnequipEvent` key the S6+F deployments had stacked (same value, no behavioral effect) and adds `OarContextWatch=false`; all 20 keys were printed back and asserted after writing. Repository sample keeps the new key false. No game run yet — the [C-G4 contract](independent-behavior-graph.md#c-g4-context-isolation) awaits the user's authorized session.

Run-1 switch (2026-10-31, user-requested): the dormant INI was backed up to `dist/deploy-backup-20261031-v60/deployed-dormant-27f481f5.ini` and the deployed INI switched to the C-G4-A run configuration (2,189 bytes, SHA-256 `add1caf9…`) — `inject`, `DisplayPose=true`, `DisplayStep=true`, S1 observe-only two keys, S6 unequip two keys (`CandidateUnequipEvent=Unequip`), `OarContextWatch=true`, `DetailedAnimationTrace=true`, everything else dormant; all 20 keys asserted after writing. DLL/PDB unchanged. The next game session runs experiment A per the [C-G4 contract](independent-behavior-graph.md#c-g4-context-isolation).

First game run (2026-10-31 22:58, identity confirmed in the live log): **G4-A unresolved — see the [run record](independent-behavior-graph.md#c-g4-context-isolation)**. The replay determinism criteria reproduced S6/F bit-for-bit, but the experiment window recorded 2,037 OAR evaluations with null REFR (overlaps=0, display-window evaluations=0) — the C-G4-A2 slice preregistered there localizes the entry point with clip-generator→graph identity. After adjudication the deployed INI returned to dormant off (2,147 bytes, SHA-256 `27f481f5…`, restored from the backup and re-asserted) with the v60 DLL/PDB left installed.

<a id="v61-g4a2-clip-identity-2026-10-31"></a>
## v61: C-G4-A2 clip-identity instrument (2026-10-31)

> **2026-11-02 仪器语义更正**：下方保留当时记录；numeric site 命中只表示 numeric 访问器被调用，只有 type3 才属这里的图变量访问，site 总数不能推出每次读值类型。详见[全窗类型待办](independent-behavior-graph.md#g4-followup-numeric)。

Build identity `CharacterPanel-scenegraph-behavior-graph-v61-g4a2-clip-identity-20261031-57fa4affab-cl94faaed0c6-20261031T152526Z` (clean tree at `57fa4affab`); DLL SHA-256 `d1583a7e3d3e4e587ec6874fd12b6698197ee7047a8269a57f3603221cb82a26` (1,460,736 bytes), PDB SHA-256 `f41d5e7469ec8c00a763e64529f69006b8c2e84d6ec4dc3edb65b7d2fe3d707b` (38,277,120 bytes). A2 adds per-detour-site tallies (a numeric hit means a graph variable was fetched), clip-owner classification of every hit against the candidate's and the source's `hkbBehaviorGraph::activeNodes` (audited NodeList layout: entries@+0, count@+8, 0x90-byte entries, node@+0x58), clip `animationName` in hit rows, and four cumulative segment snapshots (post-activate / post-weapequip / at-settle / post-unequip). Hit-row cap raised 8→32. All gated on the existing `OarContextWatch` key. The engine-free `behavior_graph_display_step_test` passed (`-Wall -Wextra -Werror`).

Deployment (2026-10-31) backed the v60 trio up to `dist/deploy-backup-20261031-v61/` (DLL `b519b21d…`, PDB `d4aa2f6e…`, dormant INI `27f481f5…`) and installed the v61 pair. The deployed INI switched to the A2 run configuration (2,151 bytes, SHA-256 `60ff8f27…` — identical key set to the C-G4-A run 1 config; the key-by-key assert caught a dormant-default residue `CandidateInputVariable=IsEquipping` that the derivation missed, fixed to empty before finalizing). No game run yet — the A2 session repeats the run-1 procedure verbatim.

<a id="v62-g4a3-scan-anchor-2026-10-31"></a>
## v62: C-G4-A3 scan-anchor micro-instrument (2026-10-31)

> **2026-11-02 前向更正**：下方 G4-A/G4 PASSED 保留为历史裁定。“every numeric hit/type0/zero graph-variable reads”实际只有 7 条 numeric 类型明细（全窗总数 72），A 全窗覆盖 PENDING；B+C 源事件观察器关闭且安装门不兼容 inject，C 源事件泄漏证据 PENDING。B 仅支持装备族稳定。当前状态/两项后续见[证据交接](independent-behavior-graph.md#handoff-20261102-evidence)，本次不实现/构建/部署。

Build identity `CharacterPanel-scenegraph-behavior-graph-v62-g4a3-scan-anchor-20261031-2dbe98c785-cl94faaed0c6-20261031T154250Z` (clean tree at `2dbe98c785`; two earlier same-label builds carried `+dirty` from uncommitted run-record docs and were discarded); DLL SHA-256 `cdb8a5ed72f7132d93f4cef8f41bdddf4664814f508a9e9ff4aeac88a0bc2060` (1,461,760 bytes), PDB SHA-256 `a70200453b42ee5a4b450655d8012ed32150896fb749cc011ffb7e9cd6d058d9` (38,383,616 bytes). A3 adds: the raw numeric type value in hit rows (type 3 = graph-variable accessor — the A2 run's 72 nameless numeric hits were ambiguous), an `OAR CONTEXT scan` row at candidate-list arm time (entries/count of both NodeLists, anchored against the DriveState `active-nodes=…/N` readings), and the live candidate active count in every hit row (interpreting the neither bucket). Engine-free `behavior_graph_display_step_test` passed.

Deployment (2026-10-31) backed the v61 pair up to `dist/deploy-backup-20261031-v62/` and installed the v62 pair. The deployed INI stays the A2/A3 run configuration (`60ff8f27…`) — A3 uses the identical key set and procedure.

First v62 game run (2026-10-31 23:46, identity confirmed in the live log): **G4-A closed — see the [A3 run record](independent-behavior-graph.md#c-g4-context-isolation)**. The scan anchor read live NodeLists (cand 97 / src 106, matching the DriveState counts), every numeric hit reported `type=0` (not the graph-variable type 3 — zero graph-variable reads), and all 2,043 evaluations classified neither (template-level clip data, consistent across the three runs). G4-A criterion 1 closes under the revised interpretation; B/C are unblocked. After adjudication the deployed INI returned to dormant off (`27f481f5…`, restored from the v61 backup and re-asserted) with the v62 DLL/PDB left installed.

Run B + C-segment game run (2026-11-01 00:28, config ② on the v62 binary, identity confirmed in the live log): **G4 PASSED — see the [run record](independent-behavior-graph.md#c-g4-context-isolation)**. The replay reproduced deterministically a fourth time, the A-segment isolation profile reproduced under replay+display coexistence (experiment window 2,037 evaluations / overlaps 0 / owner neither:2037; all display windows zero), the world-selection round matched the A/A baseline per family, and the C-segment evidence (5 accepted captures, retained-total 2→4 within the intentional-retention rule, equipment revisions 10→14, DAC restore matched ×3) closed the cleanup criteria. After adjudication the deployed INI returned to dormant off (`27f481f5…`) with the v62 DLL/PDB left installed.

<a id="v63-g4a4-numeric-types-2026-11-02"></a>
## v63: C-G4-A4 numeric-type histogram (2026-11-02)

Build identity `CharacterPanel-scenegraph-v63-g4a4-numeric-types-e97eb65e68-cl94faaed0c6-20261102T142727Z` (clean tree at `e97eb65e68`, no `+dirty` suffix — the instrument commit landed before the build, so no superseded same-label artifact exists); DLL SHA-256 `2c81435c8d979a2af44de54132794a63dd000c3271ab37eccda01365d8cd84f2` (1,466,368 bytes), PDB SHA-256 `c8e361ec721ef83e1d3060d26e568c1e95040fc74b6a8527ec2f7e4d36ca3277` (38,432,768 bytes). `PLUGIN_SOURCES` stayed at 32 units — the change is header-only plus three emit sites, and the new regression test is not a plugin unit. A4 adds: the raw numeric-accessor type histogram counted for every armed hit before the `Oar_Context_Hit_Row_Cap = 32` detail budget (`numeric_types[0..3]`, `other`, `un`, `t3-rows`), the reconciliation figure `numeric=…/sum:N` on every `window=`/`segment=` row, bounded (8 per window) `OAR CONTEXT numeric-type3` attribution rows for type-3 hits past the budget, and one shared `clear_candidate_window_counts` for arm/take/foreign-take.

Build (2026-11-02 22:27 local): `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v63-g4a4-numeric-types` then `cmake --build --preset Release`, both exited 0 with the proxy variables cleared from the child environment. Warnings: only the pre-existing D9025 `/Ob2`→`/Ob3` override notice per unit and the existing `CMAKE_SKIP_INSTALL_RULES` configure note; no new diagnostic. Offline first: [behavior_graph_candidate_window_test.cpp](../tests/behavior_graph_candidate_window_test.cpp) compiled with `cl /nologo /std:c++latest /EHsc /W4 /WX /utf-8 /I src` (artifacts under `build/behavior-graph-v63-g4a4-numeric-types/`), zero warnings, and ran "6 candidate-window numeric-type cases passed (engine-free)" with exit 0.

Deployment (2026-11-02): the dormant v62 trio was backed up to `dist/deploy-backup-20261102-v62/` (DLL `cdb8a5ed…`, PDB `a7020045…`, dormant INI `27f481f5…` 2,147 bytes — hashes re-asserted against the [v62 record](#v62-g4a3-scan-anchor-2026-10-31) before overwriting), then the v63 pair was installed and the deployed INI moved from dormant to the A4 run configuration (2,612 bytes, SHA-256 `7cb2562f…`). The key set is the A3 run's verbatim — `IndependentGraph=inject`, `DisplayPose=true`, `DisplayStep=true`, `CandidateInputProbe=true` with an empty variable, `CandidateUnequipProbe=true` with empty variable/prime and `CandidateUnequipEvent=Unequip`, `OarContextWatch=true`, `DetailedAnimationTrace=true`, every other instrument off — so the only delta inside the window is the type histogram. Post-deploy readback asserted all 20 keys (including the dormant-default residue `CandidateInputVariable=IsEquipping` fixed to empty before finalizing, anti-pattern 11/14). No game run yet.

First v63 game run (2026-11-02 22:32–22:37, identity confirmed in the live log, actor 00000014 request=1): **G4-A numeric coverage closed — see the [A4 run record](independent-behavior-graph.md#c-g4-a4-numeric-types)**. The full 2,037-evaluation experiment window reported `sites=e:1379/n:72/s:339/r:247` against `numeric=t0:72/t1:0/t2:0/t3:0/other:0/un:0/sum:72`, i.e. every one of the 72 numeric hits in the complete window is the non-graph type 0 — 65 of them counted beyond the 32-row detail budget (the rows still stop at exactly 32, 7 of them numeric). All 31 window/segment rows reconciled `sum == sites n:`, the 21 following display windows all read zero (no cross-window residue), the replay reproduced pose hashes a fifth time (`bc160a8c…/63f638a6…/c407cb4e…` and `8fb4cd33…/4f2aebde…/c407cb4e…`), and `source-drift=none` held with zero `[E]`. Log archived ([567,481 bytes](diagnostics/CharacterPanel-g4a4-numeric-types-20261102-2232.log), SHA-256 `59fa75ca…`). Deviation filed, not adjudicated: the display phase was 21 retarget/request-interrupted windows totalling 364 steps (~6 s) rather than A3's continuous single window, and `DISPLAY advance` still did not fire — no A4 criterion depends on either. After adjudication the deployed INI returned to dormant off (`27f481f5…`, 2,147 bytes, restored from the backup and re-asserted) with the v63 DLL/PDB left installed.

<a id="v64-g4c1-concurrent-events-2026-11-02"></a>
## v64: C-G4-C1 concurrent source-event observer (2026-11-02)

Build identity `CharacterPanel-scenegraph-v64-g4c1-concurrent-events-02c16e5b65-cl94faaed0c6-20261102T145517Z` (clean tree at `02c16e5b65`); DLL SHA-256 `ff00daad5bebed2b8a4497ce26b2af74d94db09255fdb19d9db4f6d50de3ef0d` (1,470,464 bytes), PDB SHA-256 `3364ea18eb931594f0482fa02ba4c2e1c7a555d38ab013d825debcfdc280a6f3` (38,481,920 bytes). `PLUGIN_SOURCES` stayed at 32 — no new unit. C1 turns `SourceEventCapture` into `off|on|concurrent`, keeps every E1 guard for `on`, and adds a second lifecycle that only replaces *who owns the window*: the experiment arms it synchronously (identity + baseline + gate) before its own dispatches, the first stepped display close / the 20-second expiry / a world reset closes it, and F7 no longer arms it. The detour gains two pre-ring counters: `calls` (every entry, before the gate) and `other-graph` (armed-window dispatches to a different graph). The close row now prints `calls/other-graph/ring-dropped` beside the source event lines, so one row carries both the liveness control and the leak signature.

Build (2026-11-02 22:55 local): `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v64-g4c1-concurrent-events` then `cmake --build --preset Release`, both exit 0 with the proxy variables cleared; only the pre-existing D9025 `/Ob2`→`/Ob3` notices and the `CMAKE_SKIP_INSTALL_RULES` configure note. Offline: [source_event_capture_test.cpp](https://github.com/AmazingBuff/PlayerPanel/blob/b4c8c39b0ebffe2bfdd9e8f04721b14b636ed34b/tests/source_event_capture_test.cpp) extended with `mode_text_maps_to_three_states` (off/false/0/empty → off; on/TRUE/1 → on; concurrent/Concurrent → concurrent; `concurrentt`/`yes` → nullopt so a typo cannot arm the hook) alongside the existing ring/budget/cancel cases — `cl /nologo /std:c++latest /EHsc /W4 /WX /utf-8 /I src` compiles clean and the binary exits 0 (artifacts under `build/behavior-graph-v64-g4c1-concurrent-events/`).

Deployment (2026-11-02): the dormant v63 trio was backed up to `dist/deploy-backup-20261102-v63/` (DLL `2c81435c…`, PDB `c8e361ec…`, dormant INI `27f481f5…` 2,147 bytes), the v64 pair installed, and the deployed INI switched to the C1 run configuration (2,530 bytes, SHA-256 `f714e05f…`): the A4 key set verbatim plus `SourceEventCapture=concurrent`, all 20 keys read back. Post-install DLL string check confirms the v64 identity and the new `concurrent-armed` / `other-graph=` markers.

C1 run sheet (user-executed, one session): open the inventory panel once → the replay runs by itself (~3–4 s) → keep the panel open 2–3 s so display stepping happens → close the panel within ~15 s. Expect `SOURCE EVENTCAPTURE installed … mode=concurrent`, `concurrent-armed` + `window-open`, exactly two `result=dispatched` rows after `window-open`, and `window-closed reason=display-close calls=… other-graph=… events=… ring-dropped=0` with `calls ≥ 2`, `other-graph ≥ 2` and `events=0`. A `reason=expired` close only carries the injection-phase reading (see the contract's criterion 4 branch).

<a id="v65-g4c1-resolver-fix-2026-11-02"></a>
## v65: C-G4-C1 arm-resolver fix and mismatch diagnostics (2026-11-02)

The first v64 attempt was invalid: the concurrent window was armed with the experiment's graph, while the sampler re-resolves the source every frame with its own resolver. With more than one non-1stperson graph the two resolvers return different objects, so the identity rule aborted the window on the first sampler pass (`source-lost-or-replaced`) — the rule working as designed over a wrong resolver on the arm side. Evidence: [attempt 1](diagnostics/README.md#retired-g4-v64) (137,183 bytes, SHA-256 `f296c348…`), whose replay still reproduced deterministically.

Build identity `CharacterPanel-scenegraph-v65-g4c1-resolver-fix-adc2acb18a-cl94faaed0c6-20261102T152612Z` (clean tree at `adc2acb18a`); DLL SHA-256 `1b3d60ad3c92701d4b9c7ee116bd951af86ca31211901bc3c8ebc951903e0716` (1,474,048 bytes), PDB SHA-256 `22ef7059bdcfe089e63cd338fe25378a96bd8ae37f36752a139c29b27a75c9ff` (38,522,880 bytes). Changes: arm resolves through `player_graph(*holder)` (the sampler's function) and prints `graph-match=yes|no`; `window-open` adds the graph/behavior/data/set/words pointers; a new `identity-mismatch` row compares prev and now field by field; `window-aborted` now carries `calls/other-graph` so an aborted window still yields the positive-control reading. Criteria unchanged.

Build (2026-11-02 23:26 local): `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v65-g4c1-resolver-fix` + `cmake --build --preset Release`, exit 0, only the pre-existing D9025 notices. Deployment: the v64 trio (DLL `ff00daad…`, PDB `3364ea18…`, the 2,530-byte C1 run INI `f714e05f…`) was backed up to `dist/deploy-backup-20261102-v64/`, then only the DLL/PDB were swapped — the INI stays the C1 run configuration, so the retry differs from attempt 1 by the binary alone. DLL string check confirms the v65 identity, `graph-match=` and `identity-mismatch`.

<a id="v66-g4c1-pinned-graph-2026-11-02"></a>
## v66: pin the concurrent window to the candidate's source graph (2026-11-02)

Attempt 2 (v65) validated the instrument mechanics but watched the wrong graph: `window-open` armed `words=463 nodes=36 data=0x1fec5517960`, while the candidate's source is `words=652 nodes=106 data=0x1feb4eb7510` (the `load-bindings` 15,203-binding set and `pre-activate` `behavior-data` both belong to the latter). Both resolvers walk the same manager list but prefer different objects — `player_graph()` takes the last non-1stperson graph, the controller's `source_graph()` prefers the graph whose `rootNode` is the actor's 3D. A zero on the non-source graph cannot answer the leak criterion, so attempt 2 is filed as inconclusive ([attempt 2](diagnostics/README.md#retired-g4-v65), 137,435 bytes, SHA-256 `8a478311…`).

Build identity `CharacterPanel-scenegraph-v66-g4c1-pinned-graph-0ab9571833-cl94faaed0c6-20261102T154311Z` (clean tree at `0ab9571833`); DLL SHA-256 `190c7236b7de5299923fb32a3f5727dce0325dcbb68bb9ba41acf33a1962e7ad` (1,474,048 bytes), PDB SHA-256 `b4f2596d6e61ec7aa2ff61b25d75d65f2f737605967110a37a83871a4e2e4c7b` (38,522,880 bytes). Change: concurrent windows pin the experiment's graph — the arm validates it with `managed_graph(*holder, &a_source_graph)` and the sampler re-validates membership every frame (pointer comparison only, so a freed graph is never dereferenced); legacy F7 windows keep `player_graph()`. `window-open` therefore prints the pinned graph's words/nodes/data, checkable against the `OAR CONTEXT scan` and `load-bindings` rows of the same log.

Build (2026-11-02 23:43 local): configure + build exit 0, only the pre-existing D9025 notices. Deployment: the v65 trio was backed up to `dist/deploy-backup-20261102-v65/`, only DLL/PDB swapped; the INI stays the C1 run configuration (`f714e05f…`), so attempt 3 differs from attempt 2 by the binary alone. DLL string check confirms the v66 identity, `source-not-in-manager` and `pinned=yes`.

Attempt-3 acceptance (unchanged criteria): `installed mode=concurrent`, `window-open` before both `result=dispatched` rows with `words=652 nodes=106` (same source as the scan row), `window-closed reason=display-close` with `calls ≥ 2`, `other-graph ≥ 2`, `events=0`, `ring-dropped=0`.

Attempt-3 run (2026-11-03 00:10:44–00:10:54, identity confirmed in the live log): **hit — the C-segment source-event gap is closed (PENDING 2 retired)**. `window-open` reported `words=652 nodes=106 data=0x1c4b4cb7510`, bit-identical to the `pre-activate` `behavior-data` and consistent with the scan row's `src-count=106`, so the pinned target really was the candidate's source graph; it was armed at 00:10:44.638, before `WeapEquip` (44.890) and `Unequip` (45.025). The window stayed open 10.1 s through the replay and the display phase and closed as `reason=display-close events=0 phases=0 calls=62 other-graph=55 ring-dropped=0`: the positive control (62 calls, 55 classified as other graphs, including our two candidate dispatches) proves the detour was live and discriminating, while zero source events is the isolation reading. No `identity-mismatch`, no `window-aborted`, no `source-not-in-manager`, zero `[E]`; the replay reproduced its pose hashes an eighth time and `source-drift=none` held. Log archived ([137,368 bytes](diagnostics/CharacterPanel-g4c1-attempt3-pinned-graph-20261103-0010.log), SHA-256 `d2fa2b03…`). After adjudication the deployed INI returned to dormant off (`27f481f5…`, 2,147 bytes) with the v66 pair installed. G4's two evidence gaps are now both closed; the next work package is the [G5 v2 oracle/comparability and sampling audit](independent-behavior-graph.md#g5-draft).

> **前向更正（2026-11-03，[audit30](behavior-graph-construction-audit.md#audit30)）**：上段的 `events=0` 与 `other-graph=55` 已被判为**仪器无效**——58377 detour 的 thunk 把入口实参读低一格，门拿到的是调用者 `rax` 残值。`calls=62`（门之前计数）仍有效；G4-C 回到"待重跑"。历史日志与本节读数保留不改。

<a id="v67-g5e1-liveness-2026-11-03"></a>
## v67 G5-E1 liveness probe (2026-11-03): engine-free cases pass, Release build succeeds

**状态：源码、离线用例与 Release 构建完成；未部署、未运行。** 首轮构建在链接阶段失败，根因是**本机依赖状态**，不是代码；下面按"失败 → 根因 → 修复 → 结果"记录，避免下一次重复踩坑。

**改动**：`PLUGIN_SOURCES` 32→33（[probe_liveness.cpp](../src/animation/behavior_graph/probe_liveness.cpp)）；新策略头 [probe_liveness_policy.h](../src/animation/behavior_graph/probe_liveness_policy.h)（三态解析、计数器、SPSC 环、线程配对账本、单窗口状态机、`encode_detour_thunk`）；新键 `[Experiment] SamplingLiveness=off|on|concurrent`；接驳 `kDataLoaded` 安装、`PreLoadGame/NewGame` 失效、`renderer.cpp` 每帧 drain、实验 arm、显示关闭 close。同一轮修正了 `source_event_capture.cpp` / `source_write_capture.cpp` 的 thunk 实参槽位与 `source_write_capture` 的越界分配（[audit30](behavior-graph-construction-audit.md#audit30)）。

**离线用例（通过）**：`cl /nologo /std:c++latest /EHsc /W4 /WX /utf-8 /I src tests\probe_liveness_test.cpp`，exit 0，输出 `7 probe-liveness cases passed (engine-free)`；产物在 `build/behavior-graph-v67-g5e1-liveness-20261103/`。其中 `thunk_passes_entry_arguments_and_returns` 在 `VirtualAlloc` 内存里执行**生产字节**，锁定入口实参槽位与返回地址；它同时是发现旧 thunk 缺陷的用例（旧布局实测收到 `[rax, this, arg2]`）。

**失败与根因（全部已解决）**：

1. **`detours.lib` 选到 debug 库**：清缓存后 `find_library(DETOURS_LIBRARY detours REQUIRED)` 解析到 `build/vcpkg_installed/x64-windows-static-md/**debug**/lib/detours.lib`，于是 `__imp__CrtDbgReport` 未定义。修复：显式 `-DDETOURS_LIBRARY=<…>/lib/detours.lib`（release）。
2. **`spdlog.lib` 的三个 STL 内部实例不可解析**：vcpkg 的 1.17.0 `spdlog.lib` 引用 `??$_Find_first_of_pos_vectorized@DD@std@@…`、`??$_Find_last_of_pos_vectorized@DD@std@@…`、`??$_Find_last_vectorized@$$CBDD@std@@…`，而两个已装 toolset（14.44.35207 / 14.51.36231）的 `msvcprt.lib`/`libcpmt.lib` 都不导出对应修饰名。已排除的做法：用 `/std:c++17` 与 `/std:c++latest` 从 buildtrees 各重建一次 `spdlog.lib`（`/MD /O2`、`SPDLOG_COMPILED_LIB`+`SPDLOG_FMT_EXTERNAL`）、加 `_USE_STD_VECTOR_ALGORITHMS=0`——重建产物仍引用这三个符号。**修复：改用 `spdlog::spdlog_header_only`**（[CMakeLists.txt](../CMakeLists.txt) 注释记录了原因）。同样三个用例在普通 TU 里能正常 emit（独立探针 `build/std-helper-probe/` 验证过），header-only 把 spdlog 代码编进我们自己的 TU，因此不再需要那个外来二进制。
3. **FetchContent 需要 GitHub**：清缓存后 `_deps/hde64` 重新 populate 会 `git clone https://github.com/TsudaKageyu/minhook.git`，本机 TLS 不通。修复：已存在 `build/_deps/hde64-src` 的前提下加 `-DFETCHCONTENT_FULLY_DISCONNECTED=ON`。
4. **vcpkg 全量 from-source 重建不可行**：`--binarysource=clear` 会在 `simpleini` 上需要下载 MSYS2/mingw `pkgconf`，`mirror.msys2.org` 不可达；因此保留二进制缓存（`vcpkg install` 180 ms 恢复全部包），只对 spdlog 用 header-only 绕过。

**构建命令（本机实际使用）**：`vcvars64.bat`（VS18，默认 toolset 14.51.36231）→ `cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_CONFIGURATION_TYPES=Release -DCMAKE_CXX_FLAGS="/EHsc /MP /W4 /WX" -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL -DVCPKG_TARGET_TRIPLET=x64-windows-static-md -DCMAKE_TOOLCHAIN_FILE=C:/env/vcpkg/scripts/buildsystems/vcpkg.cmake -DVCPKG_MANIFEST_INSTALL=OFF -DVCPKG_INSTALLED_DIR=…/build/vcpkg_installed -DDETOURS_LIBRARY=…/lib/detours.lib -DFETCHCONTENT_FULLY_DISCONNECTED=ON` → `cmake --build build --config Release --target CharacterPanel`。

**结果**：构建 exit 0，只出现既有 `D9025`／CommonLibSSE 的 `hde64.c` C4701/C4706 与安装规则警告。**clean-tree 重建**（提交 `7dd5ea7458`，子模块 `94faaed0`，无 `+dirty`）的身份与工件：

- 身份：`CharacterPanel-scenegraph-v67-g5e1-liveness-7dd5ea7458-cl94faaed0c6-20261103T155041Z`
- DLL：1,501,696 字节，SHA-256 `e725066c0428f4642bb4529b80c0419490ef4aa1be7b0ec9cd24fd49e4e3457e`
- PDB：48,902,144 字节，SHA-256 `1a4da885394785146ad2dcf5cf7f7e030d87ccec0657ff4cb0fbf6cafcd47bc4`
- CodeView：`{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}` age 395（与 v18–v66 同一 GUID 家族）
- 导出：`SKSEPlugin_Load` / `SKSEPlugin_Query` / `SKSEPlugin_Version` 三项齐全

本轮**未部署、未运行**；`SamplingLiveness` 仍为 dormant `off`，v66 的 DLL/PDB 继续留在部署目录与 `dist/deploy-backup-20261102-*`。上机前须按 [C-G5-E1 契约](independent-behavior-graph.md#c-g5-e1-probe)第四节准备 INI 并重启。

### Deployment (2026-11-04 00:0x local)

- **备份** v66 三件套到 `dist/deploy-backup-20261104-v66/`：DLL 1,474,048 字节 `190c7236…`、PDB 38,522,880 字节 `b4f2596d…`、部署 INI（dormant）2,147 字节 `27f481f5…`（另存 `deployed-dormant-27f481f5.ini`）。
- **部署** v67：DLL 1,501,696 字节 `e725066c0428f4642bb4529b80c0419490ef4aa1be7b0ec9cd24fd49e4e3457e`、PDB 48,902,144 字节 `1a4da885…`（与 clean-tree 构建逐字节相同；DLL 内嵌身份字符串 `…-7dd5ea7458-…` 与 `PROBE LIVENESS` 目标串均已核对）。
- **运行 INI**：9,465 字节 `ff3c6f34a29bd67d4134b6a5a4e9de43e47c000d5bf6a445393a2b6d45ba2809`，由仓库样例派生并逐键读回断言：`IndependentGraph=inject`、`DisplayPose=true`、`DisplayStep=true`、`SamplingLiveness=concurrent`，`SourceTimeline/SourceEventCapture/SourceWriteCapture/OarContextWatch` 与全部 candidate 探针保持 off/空（契约禁止叠加 detour 仪器）。
- **运行（2026-11-04 00:10，已测）**：面板打开于 00:12:00.314（源快照 `paused-source`），实验 00:12:00.333 武装窗口，00:12:20.345 到期（995 帧）；日志归档 [221,958 字节 `b5318dcb…`](diagnostics/CharacterPanel-g5e1-liveness-first-20261104-0010.log)。判读见 [C-G5-E1 首轮运行](independent-behavior-graph.md#c-g5-e1-run1)：P1/P5 通过、Q2 因窗口只覆盖暂停期而未被检验。
- **部署已回到 dormant**：`CharacterPanel.ini` 已从备份恢复为 `27f481f5…`（2,147 字节）；v67 DLL/PDB 留在原位，等待 v2 窗口的第二次运行。
- **补充运行（2026-11-04 00:22，`on` 模式，零代码改动）**：INI 9,456 字节 `11d94ec2…`（`SamplingLiveness=on`、`IndependentGraph=off`），游玩态 F7 窗口 19.99 s / 748 帧，`e:engine=161006`、`flag=0`；日志归档 [5,669 字节 `c0a07a85…`](diagnostics/CharacterPanel-g5e1-liveness-on-mode-20261104-0021.log)。判读见 [补充运行 A](independent-behavior-graph.md#c-g5-e1-run2)。运行结束后 INI 再次恢复为 dormant `27f481f5…`。

<a id="v68-g5e1-resumed-2026-11-04"></a>
## v68 G5-E1 v2 resumed window (2026-11-04)

**改动**：只改探针的窗口语义与记录器门（[v2 预注册](independent-behavior-graph.md#c-g5-e1-v2)）——`ProbeWindow` 增加 `display`/`resumed` 两段（首次 `display-close` 转段并重计时 10 秒）、`close_probe_liveness_window("display-close")` 在 concurrent 下转段而不是关闭、`expired` 标签补齐、记录器门改 `std::atomic<bool>`、插件发起的 `63856` 入明细。Engine-free 用例 8 例通过（`8 probe-liveness cases passed`，产物 `build/behavior-graph-v68-g5e1-resumed-20261104/`）。

**构建**：同一套命令（toolset 14.51.36231、header-only spdlog、release detours、`FETCHCONTENT_FULLY_DISCONNECTED=ON`），configure/build 均 exit 0，仅既有警告。

- 身份：`CharacterPanel-scenegraph-v68-g5e1-resumed-73bff1d32d-cl94faaed0c6-20261103T162754Z`（clean tree，无 `+dirty`）
- DLL：1,503,232 字节，SHA-256 `63f2c1696a087718d338bf4f16cf59a424af81c0088ad4bdea81c69a7a64cec8`
- PDB：48,918,528 字节，SHA-256 `9ef8305de63d6b05dfcf879de4b31a13491c237f91675908820790dd3f8a78ed`

**部署（2026-11-04 00:2x）**：v67 三件套备份到 `dist/deploy-backup-20261104-v67/`（DLL `e725066c…`、PDB `1a4da885…`、dormant INI `27f481f5…`）；v68 DLL/PDB 就位；运行 INI 回到 concurrent 配置 9,465 字节 `ff3c6f34…`（`IndependentGraph=inject`、`DisplayPose=true`、`DisplayStep=true`、`SamplingLiveness=concurrent`）。**尚未运行**；运行结束后恢复 dormant `27f481f5…`。



<a id="g5-e1-evidence-repair-20261104"></a>
## G5 E1 evidence repair verification (2026-11-04, not deployed)

The current repair changes two instruments' hook storage to shared 256-byte blocks / two-hook 512-byte pools, serializes concurrent push with a try-once counted contention gate, closes recorder admission before asynchronously waiting for accepted callbacks and draining the tail, and reports 63856 as `apply-entry` with a pre-clamp `requested-count`. See [current semantics and pending E1 evidence](independent-behavior-graph.md#g5-e1-evidence-repair) and [audit31](behavior-graph-construction-audit.md#audit31). It adds no native completion hook and establishes no game pass.

Focused verification: MSVC VS 2022 `/std:c++latest /EHsc /W4 /WX /utf-8 /I src` compiles [probe_liveness_repair_test.cpp](../tests/probe_liveness_repair_test.cpp), and both cases pass (`2 probe-liveness repair cases passed (engine-free)`). [The prior driver](../tests/probe_liveness_test.cpp) compiles after the entry-name update; its eight cases were not rerun. A generated-only mutation that restores the old relocated-head offset fails the first case at its owned-block bounds assertion (exit 1); the repaired production policy passes. Artifacts are under ignored `build/g5-e1-evidence-repair-20261104/`; no package or installed file is changed.

The first production build exposed a stale generated `CMAKE_ROOT` pointing to an absent CLion CMake 4.3 module directory. Reconfiguring only that cache path to the installed CMake 4.1 modules succeeded offline, preserving VS 2022/v143 14.44.35207 and local dependencies (`VCPKG_MANIFEST_INSTALL=OFF`, disconnected FetchContent). The next default-permission build stopped before compilation because MSBuild SDK discovery could not read `C:/Users/lhq49/AppData/Local/Microsoft SDKs` (`MSB4184`). The same smallest production target subsequently **passed (exit 0)** with tool-managed elevation for the demonstrated SDK read restriction; only the existing D9025 `/Ob2` to `/Ob3` notice remained. This distinction preserves the failed default-permission attempt without describing it as a compiler failure.

Latest recorded deployed DLL remains [v68](#v68-g5e1-resumed-2026-11-04); the last recorded INI restore is dormant `27f481f5…`. This turn does not inspect the installation or deploy a repaired DLL. Before further game testing, archive matching DLL/PDB/build identity and actual INI, register the revised entry/transport acceptance criteria, then return full install/arm/segment/final-close rows, raw log and settings/resource identity. Old v67/v68 logs do not validate these repairs or the original E1 completion boundary.

The resulting **local, uncommitted repair build** contains DLL 1,590,784 bytes SHA-256 `5220a8c7cf8da815859ac353ddf87c238f9fe68e2464d2534d7e7c2d3b569d66` and PDB 37,965,824 bytes SHA-256 `8b5c9d06c4abff0ca9b53a64d07b1f6da034bbd9c37b463c46cd6229e3afd05d`. Its cached label remains `CharacterPanel-scenegraph-behavior-graph-v46-retained-copy-ledger-20261029-ff5f411e10+dirty-cl94faaed0c6-20261104T065341Z`: this is a newly built repair artifact with an old cached label and an honest dirty revision, **not** the historical v46 artifact, a clean-tree build, v69, a deployment or game evidence. Root's build record is ignored `.codex/task-runs/g5-e1-evidence-repair-20261104/planner-production-build.json`.

<a id="v69-g5e1-clean-rebuild-2026-11-04"></a>
## v69 G5-E1 evidence-repair clean-tree rebuild (2026-11-04)

**Scope**: production Release rebuild of the committed repair (`a89fa5cba039306ebfe2244ad1b0af417af31529`, clean tree at configure time, submodule `94faaed0c6` clean), replacing the uncommitted dirty repair build above whose artifacts are no longer present on disk. No source changes; same repair semantics as [this section](#g5-e1-evidence-repair-20261104). **Not deployed, not run**; the deployed plugin remains [v68](#v68-g5e1-resumed-2026-11-04) with dormant INI `27f481f5…` (verified by hash on 2026-11-04).

**Build**: existing `build/` cache reused (CMake 3.31.4 at `C:/env/CMake`, VS 2022 generator, toolset `v143,version=14.44.35207`, `VCPKG_MANIFEST_INSTALL=OFF`, `FETCHCONTENT_FULLY_DISCONNECTED=ON`, release `DETOURS_LIBRARY`, `x64-windows-static-md`). Reconfigured in place only to set the identity label, then `cmake --build build --config Release --target CharacterPanel` → exit 0, only the pre-existing `D9025 /Ob2 → /Ob3` notices; no MSB4184 this round (session runs with unrestricted file access).

- Identity (embedded, verified by byte search in the DLL): `CharacterPanel-scenegraph-v69-g5e1-evidence-repair-a89fa5cba0-cl94faaed0c6-20261104T143255Z`
- DLL: 1,590,272 bytes, SHA-256 `2490c38df17107297a3fa1b9debfc1586700484793b1f421feb75def4dfda11e`
- PDB: 48,918,528 bytes, SHA-256 `f69c97906e6f2543eb6134e85352ce832c8709b4f222f48ff97cf8a4a95fe23a`
- CodeView (read from the DLL debug directory): `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}` age 397, PDB path `E:\SkyrimTools\Proj\CharacterPanel\build\Release\CharacterPanel.pdb` — same GUID family as v18–v67; ages increment by one per build (v67 recorded 395; v68 measured 396 from the deployed DLL this round, previously unrecorded; v69 is 397)
- Exports: `SKSEPlugin_Load` / `SKSEPlugin_Query` / `SKSEPlugin_Version` all present
- Relation to the retired dirty build: size 1,590,272 vs 1,590,784 and different hashes — expected from the different source revision (clean `a89fa5cba0` vs dirty `ff5f411e10+dirty`), identity label and configure stamp; both implement the same committed repair. The dirty build's files are not retained anywhere on disk; this clean v69 build supersedes it.

**Next** (unchanged from the [handoff](independent-behavior-graph.md#handoff-20261102-evidence)): before any game session, derive the run INI from the repo sample with per-key read-back assertions (concurrent configuration: `IndependentGraph=inject`, `DisplayPose=true`, `DisplayStep=true`, `SamplingLiveness=concurrent`, all other instruments off), back up the deployed v68 trio, deploy v69 with matching identities, run the concurrent→resumed window, and return the new close-row reconciliation (`eligible/recorded/drained/missing`, `contention-dropped/full-dropped`, pairing diagnostics). Then the G4-C fixed-instrument positive-control re-run in a separate session.

### Deployment (2026-11-04 22:5x local, v69 + concurrent run INI)

- **Backup** of the deployed v68 trio to `dist/deploy-backup-20261104-v68-v69pre/` (hash-verified copies): DLL `63f2c169…` 1,503,232 bytes, PDB `9ef8305d…`, dormant INI `27f481f5…` 2,147 bytes.
- **Run INI derivation** (anti-pattern 14, per-key asserted): regex-flipped four keys in the committed sample (`IndependentGraph=off→inject`, `DisplayPose/DisplayStep=false→true`, `SamplingLiveness=off→concurrent`), all other instrument keys asserted unchanged (`SourceTimeline/SourceTransientWatch/SourceWriteCapture/CandidateVariableCensus/CandidateInputProbe/CandidateGenerationEntry/CandidateUnequipProbe/OarContextWatch=false`, `SourceEventCapture=off`, probe keys `IsEquipping/1`, three unequip name keys empty). First write gained a UTF-8 BOM (`Set-Content -Encoding UTF8`); rejected and rewritten BOM-less to match the sample's literal format. Post-write read-back asserted all 20 keys from disk. Final run INI: 9,640 bytes SHA-256 `c3703b74b0328dc22e2efb7b3581c5c4783c13119f0d9b4e3c3dc2f867fcf7b0` (source candidate kept at ignored `build/v69-run-ini-candidate.ini`).
- **Deployed** to `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\` (no Skyrim process running at the time; `CompiledPluginsPath` unset): v69 DLL 1,590,272 bytes `2490c38d…` + PDB `f69c9790…` + run INI `c3703b74…`, each destination copy hash-compared to its source. Deployed INI gate keys re-read from the destination: `inject/true/true/concurrent` with all conflict instruments off — 7/7 correct.
- **Awaiting run**: the game session (open panel → experiment arms concurrent → first display close → 10 s resumed → final close) is performed by the user; judgement follows the [E1 repair boundary](independent-behavior-graph.md#g5-e1-evidence-repair) close-row reconciliation. After the run, restore the dormant INI from the backup.

### Game runs (2026-11-04 23:0x/23:1x local, v69, two runs)

- **Run 1** (23:05:37.167 arm → 23:05:57.167 expiry, 1040 frames, no transition): panel stayed open for the whole window, so no `display-close` occurred and the window expired inside the display segment — **Q2 untested per the v2 pre-registered invalid branch, not a negative result**. The repaired instrument itself validated: install rows match the new 256-byte thunk layout (thunk `+0/+0x100`, original blocks `+0x80/+0x180`), the close-row reconciliation held with zero gaps (`eligible=recorded=drained=2628`, `missing/orphan/unpaired/mismatch/no-slot=0`, `contention/full-dropped=0`, `transport-complete=yes`), and the v68 1,100/1,099 pairing gap is gone (1314/1314). Log [323,130 bytes `f00960a7…`](diagnostics/CharacterPanel-g5e1-v69-repair-run1-20261104-2307.log); judgement in [v69 run 1](independent-behavior-graph.md#c-g5-e1-v69-run1).
- **Run 2** (same binary/INI, game restart; 23:15:23.983 arm → 23:15:28.432 transition at display-segment frame 225 → 23:15:38.437 expiry): **full two-segment window**. Close row: `e:engine=88645/plugin=380`, `pinned-engine=408` (resumed delta from 0, all `caller=0xba3f6e`, `num240=116`), `tracked=paired=788` with zero mismatch/orphan/no-slot, six rotating worker tids (P4 refutation reproduced), `flag=0` both segments, reconciliation identities with zero gaps, `suppressed-rows=0` (1,576 rows all printed: 380 plugin pairs + 408 pinned pairs). **The repaired instrument's E1 evidence gap (entry liveness / pairing / transport-close reconciliation) is closed**; per audit31 this is not output completion and gate 1 stays NOT_READY. Log [261,457 bytes `ddede89b…`](diagnostics/CharacterPanel-g5e1-v69-repair-run2-resumed-20261104-2315.log); judgement in [v69 run 2](independent-behavior-graph.md#c-g5-e1-v69-run2).
- **Post-run state**: deployed INI restored from the backup to dormant `27f481f5…` (hash-verified against `deploy-backup-20261104-v68-v69pre`); v69 DLL/PDB remain installed. Next: G4-C fixed-instrument positive-control re-run in a fresh session (SourceEventCapture concurrent, requires its own INI derivation).

### G4-C1 re-run INI deployment (2026-11-04 23:2x local, v69 unchanged)

- **Derivation** (anti-pattern 14, per-key asserted): same clean-tree sample, four keys flipped — `IndependentGraph=inject`, `DisplayPose=true`, `DisplayStep=true`, `SourceEventCapture=concurrent` — with `SamplingLiveness` asserted **off** (probe install-skip discipline; the two detour probes must not stack, [C-G5-E1 contract §4](independent-behavior-graph.md#c-g5-e1-probe)) and all other instrument keys asserted unchanged. Pre-write and post-write read-backs verified all 20 keys; no BOM. Run INI: 9,640 bytes SHA-256 `12fbcb41acecf99e0fe7adb01e2e76c832f3809f75986b0ac34c44e35b793c4b` (candidate kept at ignored `build/v69-c1-run-ini.ini`).
- **Deployed** the INI to `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\` (destination hash-compared, five gate keys re-read correct; no game process running). v69 DLL `2490c38d…` / PDB `f69c9790…` confirmed still in place — **no rebuild or redeploy needed**: the committed repair `a89fa5cba0` already contains the fixed 58377 thunk slot layout (audit30's fix), so the [C-G4-C1 contract](independent-behavior-graph.md#c-g4-c1-concurrent-events) re-runs on v69 as-is.
- **Session protocol** (user, per the v66-validated procedure): start game → load save → open the panel once → the replay runs by itself (two `result=dispatched`) → keep the panel open 2–3 s so the display segment produces steps → **close the panel within 15 s**. Judgement follows the pre-registered criteria 1–6 (`installed mode=concurrent`; `window-open` with `words=652 nodes=106` pinned identity before both dispatches; close `reason=display-close` with `calls≥2`, `other-graph≥2`, `events=0`, `ring-dropped=0`; `expired` closes accept only injection-segment readings and do not close G4-C). INI returns to dormant after the run.

### G4-C1 attempt 1 on v69 (2026-11-04 23:36, instrument valid, replay shape wrong — INI derivation defect, fixed)

- **Result**: every instrument criterion held — install head bytes matched, `window-open` pinned the correct source graph (`words=652 nodes=106`, `data` bit-identical to `load-try behavior-data`), armed before the dispatch, close was `reason=display-close` with `calls=42 / other-graph=42 / events=0 / ring-dropped=0`, no identity abort, zero `[E]`. **But the replay had only one `result=dispatched` (`WeapEquip`)**: the INI derivation for the C1 run flipped the C1 keys but not the unequip slice keys from the F/G3-B contract (`CandidateUnequipProbe` stayed `false`, `CandidateUnequipEvent` stayed empty), so the drive ended at the readied pose (`candidate-pose-120=8fb4cd33…`) with no `unequip-done` phase. `drive-done` reproduced the equip-segment hashes (`bc160a8c…`/`63f638a6…`) and `source-drift=none`; the visible panel showed the 1h idle loop with no unequip half. This is anti-pattern 15 in derivation form: the pre-registered two-dispatch replay shape is a contract requirement, so **this run does not close G4-C** even though the instrument (the thing being re-validated after audit30) performed exactly as designed.
- **Record**: log archived [58897 bytes `0bfa8712…`](diagnostics/README.md#retired-g4-v69-single). The single-dispatch window still validates the repaired 58377 observer on a live replay (42 classified dispatches, zero source events, display-close boundary covered).
- **Fix**: INI v2 derived from the same clean-tree sample with **six** experiment keys asserted (`inject`/`true`/`true`/`concurrent` + `CandidateUnequipProbe=true` + `CandidateUnequipEvent=Unequip`, `SamplingLiveness=off`, empty unequip variable/prime keys), 9,646 bytes SHA-256 `e94611e077d059096e20d41e55a91edf73b2ac03deabceaad05fd648bc3e4a52`, pre/post-write read-backs passed, deployed hash-verified. Same session protocol as before; the replay should now show the full equip→unequip sequence (two `result=dispatched`, `unequip-done` with `8fb4cd33…/4f2aebde…/c407cb4e…`).

### G4-C1 attempt 2 on v69 (2026-11-05 00:01–00:01, two-dispatch replay complete — all criteria pass, G4-C closed on the repaired instrument)

- **Run**: 00:00:30.680 observer installed (head bytes match); 00:01:10.510 `window-open words=652 nodes=106 data=0x15734cf7510` (bit-identical to the candidate's `behavior-data` in `load-try`), `concurrent-armed pinned=yes`; 00:01:10.521 `WeapEquip`(2) dispatched; unequip slice armed (`default=113 istate=94 uneq=111 bequip=125`), settled at step 63 (target 49, `baseline-default=1 baseline-nodes=111`); 00:01:10.524 `Unequip`(144) dispatched; unequip phase ran `12→0` self-returning at step 21 with the pulse variables following (uneq/bequip/pitch 1→0 at step 33); 00:01:26.746 close `reason=display-close events=0 phases=0 calls=64 other-graph=64 ring-dropped=0` — a 16.2 s window covering both injections, both drive segments, the stepped display (120 native steps, `pose-summary semantic-changed=116/116`, `source-drift=none`), panel close and `DAC restore matched`. Zero `[E]`.
- **Verdict**: [C-G4-C1 criteria 1–6](independent-behavior-graph.md#c-g4-c1-concurrent-events) all pass on the repaired 58377 observer — **G4-C's instrument-invalid zero is replaced by a valid one**; the source graph receives zero events through the 58377 route while the candidate replays and displays, with the observer proven alive and discriminating. Hash lineage: `drive-done bc160a8c…/63f638a6…/c407cb4e…` + `unequip-done 8fb4cd33…/4f2aebde…/c407cb4e…` — ninth bit-exact reproduction of the two-injection sequence, first on the repaired instrument. Scope unchanged: 58377 route only, no extrapolation to other manager-level event paths (per criterion 5).
- **User-visible note**: the panel never shows the equip/unequip replay as visible animation — the drive runs 240 simulated steps in ~5 ms at panel open, and the panel displays the post-unequip stationary pose (`c407cb4e`); "panel shows only idle" is the expected visual outcome, the evidence lives in the log rows.
- **Record**: log archived [75,607 bytes `06a743c8…`](diagnostics/CharacterPanel-g4c1-v69-attempt2-two-dispatch-20261105-0001.log); INI restored to dormant `27f481f5…` (hash-verified); v69 DLL/PDB remain installed. Next per the [handoff](independent-behavior-graph.md#handoff-20261102-evidence): E1 remaining native audit (completion point / lifetime / coherent snapshot), then E2/E3.

<a id="v70-g5e1-v3-2026-11-05"></a>
## v70 G5-E1 v3 instruments (2026-11-05, built and **deployed, awaiting the run**)

**Changes** (committed `757b01481b`, clean tree, submodule `94faaed0c6`): the probe now owns three detour blocks — 63589 sampling entry (5-byte head), 63856 apply entry (7-byte `sub rsp,0x88`), and **63856 apply return** (`+0x24f`, the 7-byte `add rsp,0x88`, single `ret` at `0xbc3236`). The apply-entry thunk gained a fourth argument so each of 63856's five image-wide callers lands in its own path bucket (`63589-tail` / `63568-tail` / `p63563` / `p63572` / `p_bae731`; unclassified is a hard stop). A per-thread in-flight ledger consumed at the return pairs completion structurally by thread, counts overwrites and orphans instead of smoothing them, and feeds the in-flight high-water mark. The clamped count is recomputed at the entry from the audit31 formula, the node capacity and slot numData are read behind the existing plausibility rule, the pose pointer is tracked for the single-lazy-allocation claim, and skeleton capacity/fill are read once per window (`fill > capacity` stops the run). The close row gains `apply-paths`, `apply-returns`, `completions-pinned`, `paired-completions`, `drained-returns`, `in-flight-now/max`, `orphan-returns`, `overwritten-entries`, `count-over-capacity`, `clamped-zero`, `pose-stable`, `fill-le-cap` and `skeleton=[cap fill]`.

**Offline validation**: six new v3 cases pass (`6 probe-liveness v3 cases passed (engine-free)`), including both new thunks executed as production bytes — the apply-entry variant asserts the fourth register is the caller's return address, and the return variant asserts recorder invocation plus a stack-paired `sub rsp,0x88`/`add rsp,0x88` round trip. The existing repair (2) and legacy (8) cases still pass unchanged. Release build exits 0 with only the pre-existing `D9025` notices.

- Identity: `CharacterPanel-scenegraph-v70-g5e1-v3-completion-757b01481b-cl94faaed0c6-20261105T133841Z`
- DLL: 1,632,768 bytes, SHA-256 `cd57895da6a6e504b4efd0703388ffff8669446a5f29978288433c79daf9f97d`
- PDB: 48,918,528 bytes, SHA-256 `b03080cad8109f3cdc5f78ad683afe8821d2e067b11c8e7709c5ad50c86d3c78`
- CodeView (DLL debug directory): `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}` age 399 (v68 396, v69 397, an intermediate verification link 398, this build 399 — one per link)
- Exports: `SKSEPlugin_Load` / `SKSEPlugin_Query` / `SKSEPlugin_Version`

**Deployed 2026-11-05 21:4x local** (no game process running): the v69 trio was backed up hash-verified to `dist/deploy-backup-20261105-v69-v70pre/` (DLL `2490c38d…`, PDB `f69c9790…`, dormant INI `27f481f5…`); v70 DLL `cd57895d…`, PDB `b03080ca…` and the concurrent run INI `c3703b74…` (9,640 bytes — the same four-key sample derivation the v69 E1 runs used; v3 adds no INI key) were copied to `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\` with destination-hash comparison, and nine gate keys were re-read at the destination (`IndependentGraph=inject`, `DisplayPose/DisplayStep=true`, `SamplingLiveness=concurrent`, with `SourceTimeline/SourceEventCapture/SourceWriteCapture/CandidateUnequipProbe/OarContextWatch` off). **One game session is next**: open the panel → the experiment arms the concurrent window → first display close transitions into the 10 s resumed phase → final close. Judgement follows [C-G5-E1 v3 R1–R7](independent-behavior-graph.md#c-g5-e1-v3) on the new close-row fields; INI returns to dormant after the run and no gate changes until the rows are returned.

<a id="v71-g5e1-v3-fix1-2026-11-06"></a>
## v71 G5-E1 v3 fix 1 (2026-11-06, built and **deployed, awaiting the run**)

**Why**: the first v70 run (2026-11-05 21:52, [log](diagnostics/CharacterPanel-g5e1-v70-v3-run1-20261105-2152.log)) hit the R2 hard stop — `apply-paths=…/un:81034` — and exposed three more instrument defects; see [§十一](independent-behavior-graph.md#c-g5-e1-v3) for the per-criterion reading. All four are code-side, not engine facts.

**Changes** (committed `0327e15fa3`, clean tree, submodule `94faaed0c6`):

1. `classify_apply_path` now matches the **return address** the callee sees (call+5: `0xbb2b06 / 0xbaebe7 / 0xbae39a / 0xbaf514 / 0xbae736`) instead of audit32's call-instruction addresses; the regression keeps the call addresses as explicit negatives.
2. Capacity/slot/pose facts are collected only for the pinned source graph — the clone and other graphs carry an uninitialized table (`[g+0x170]=0`, `[g+0x220]` garbage), which produced 436 false `count-over-capacity`/`clamped-zero` hits.
3. `ever_tracked(tid)` splits returns without a pending entry into `orphan-returns` (a thread that held a tracked entry) versus `untracked-returns` (other graphs; the run miscounted 80,651 of these as orphans).
4. The in-flight high-water mark is sampled right after `on_entry`, not after the return.
5. Diagnostics: every `apply-entry` row prints `path=` and `caller={:#x}`; the close row gains `apply-completions` per path and `untracked-returns`.

**Offline validation**: six v3 cases pass (call-address negatives and never-tracked included), plus repair (2) and legacy (8) unchanged. Release build exits 0 with only the pre-existing `D9025` notices.

- Identity: `CharacterPanel-scenegraph-v71-g5e1-v3-fix1-0327e15fa3-cl94faaed0c6-20261106T141309Z`
- DLL: 1,633,792 bytes, SHA-256 `cbeba8a2bd75773cffd19780546f63bef910f798624e3eef96ea43851fc722f4`
- PDB: 48,918,528 bytes, SHA-256 `16a29f593d342fa4389b9b0301ab2f4fba6a2e0f982be86e1ecda0d2198a7577`
- CodeView: `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}` age 400 (v70 was 399)
- Exports: `SKSEPlugin_Load` / `SKSEPlugin_Query` / `SKSEPlugin_Version`

**Deployed 2026-11-06 22:1x local** (no game process): the v70 trio was backed up hash-verified to `dist/deploy-backup-20261106-v70-v71pre/`; v71 DLL `cbeba8a2…` / PDB `16a29f59…` and the concurrent run INI `c3703b74…` (9,640 bytes) were copied with destination-hash comparison and seven gate keys re-read correct.

**Run 2026-11-06 22:23 (v71, two segments)**: all three hooks installed (return site `0x7ff7825f322f`), armed 22:23:07.995, transition at 22:23:15.151 (display 273 frames / 543 plugin entries), close 22:23:25.155 after 696 frames and 10.004 s resumed; display `semantic-changed=120/120`, `source-drift=none`, `DAC restore matched`, zero `[E]`. Close row: `apply-paths=63589:1356/63568:77481/p63563:10600/p63572:0/p_bae731:0/un:0` (Σ 89,437 = `apply-entries`), `apply-completions=63568:424` = `completions-pinned` = `pinned-apply-entries`, `in-flight-max=1`, `count-over-capacity=0`, `clamped-zero=0`, `pose-stable=yes`, `fill-le-cap=ok`, `skeleton=[cap:116 fill:116]`, `orphan-returns=65,195` (non-pinned returns on tracked threads, not lost pairs), `untracked-returns=23,818`, `transport-complete=yes`. **R1–R7 all satisfied** (see [§十二](independent-behavior-graph.md#c-g5-e1-v3)); INI restored to dormant `27f481f5…`. Log [391,487 bytes `2a64e0a3…`](diagnostics/CharacterPanel-g5e1-v71-v3-run2-20261106-2223.log).

<a id="v72-g5e2-a-2026-11-06"></a>
## v72 G5-E2-A synthesised-pose identity (2026-11-06, built and **deployed, awaiting the run**)

**Changes** (committed `5dd64a60d0`, clean tree, submodule `94faaed0c6`): the 64112 mix is now expressed as pure functions in `probe_liveness_policy.h` — `probe_mix_trans` (`(1-w)·A + w·B`, the engine's association order), `probe_mix_rot` (sign-corrected nlerp: `dot<0` negates B, then `rsqrtss`-equivalent normalisation, zero length yields the zero vector) — with the tolerance shape (`probe_mix_delta`: absolute 2e-6, relative 1e-5 above 100 units), a slot view (`probe_slot_view`: container → slot → track array via the signed `+0x34` offset, count only when `dword[+4] > 2`), a per-window `ProbeMixTally` (frames, tracks, failed, max delta, four diagnostic samples, weight/non-finite/read flags) and `probe_compare_track` (translation xyz as channels 0–2, rotation xyzw as 4–7).

`probe_liveness.cpp` reads the weight (`[g+0x230]`), both slot track arrays and poseLocal inside the existing **63856 entry** recorder for the pinned graph, compares every track (no sampling), accumulates the tally and pushes one `k_mix_frame` record per frame; the render drain prints `e2a` rows and the close row gains `e2a-frames/tracks/failed/max-delta/ok/w-domain/non-finite/read-failed/samples`. **No new detour, no native writes, no new INI key.**

**Offline validation**: seven E2-A cases pass (`7 probe-liveness e2a cases passed (engine-free)`) — mix endpoints, sign correction, the zero-length convention, the tolerance switch at 100 units, the tally and its four-sample cap, an explicit hand-computed identity with two single-channel corruptions (rot w → channel 7, trans y → channel 1), and the slot-view plausibility gates. The existing v3 (6), repair (2) and legacy (8) suites still pass unchanged. Release build exits 0 with only the pre-existing `D9025` notices.

- Identity: `CharacterPanel-scenegraph-v72-g5e2-a-mix-identity-5dd64a60d0-cl94faaed0c6-20261106T160252Z`
- DLL: 1,704,960 bytes, SHA-256 `bb27a87fce260cbf03d53620030d8393be3c08b9b7f0eb2bb803d43b67538577`
- PDB: 48,934,912 bytes, SHA-256 `7d809017b2249a60e93694b4238044f0161bc02957a20802e7de046c9f46fbba`
- CodeView: `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}` age 401 (v71 was 400)
- Exports: `SKSEPlugin_Load` / `SKSEPlugin_Query` / `SKSEPlugin_Version`

**Deployed 2026-11-06 23:5x local** (no game process): v71 trio backed up hash-verified to `dist/deploy-backup-20261106-v71-v72pre/`; v72 DLL/PDB and the concurrent run INI `c3703b74…` (9,640 bytes) copied with destination-hash comparison and seven gate keys re-read correct. One two-segment session supplies the A1–A6 rows from the `e2a` fields.

<a id="v73-g5e2-a-2026-11-07"></a>
## v73 G5-E2-A diagnostics (2026-11-07, built and **deployed, awaiting the run**)

**Why**: the v72 run ([log](diagnostics/CharacterPanel-g5e2-a-v72-run1-20261107-2224.log)) reported `e2a-frames=0` while `is_pinned` (376) and `clamped>0` held, so the block ran but `n = min(clamped, slot0.count, slot1.count)` was zero — and because a mix record was pushed only when a comparison happened, no raw slot count reached the log. E1's R1–R7 reproduced on v72 unchanged (`apply-paths` Σ 79,805 with `un=0`, 376/376 pairs, `fill==cap==116`, `in-flight-max=1`).

**Changes** (committed `5cb55a717e`, clean tree): every pinned apply frame now pushes a mix record carrying `n`, `clamped`, `slot0.count`, `slot1.count`, `w`, `failed` and `max-delta`, and the `e2a` row prints all of them, so an `n==0` outcome is explainable from the log instead of inferred. The stale single-level slot read behind the apply-entry `slot-num-data` column (container + 0x32, which produced 29,513/17,796-style garbage) is replaced by the two-level `probe_slot_view` count.

**Offline**: e2a (7), v3 (6), repair (2) and legacy (8) all pass; Release build exits 0 with only the pre-existing `D9025` notices.

- Identity: `CharacterPanel-scenegraph-v73-g5e2-a-diagnostics-5cb55a717e-cl94faaed0c6-20261107T142719Z`
- DLL: 1,705,472 bytes, SHA-256 `2cc3e36599187530dd9f93a95dece509ae2ddaeb0b00645ab31ec46f9737be3e`
- PDB: 49,025,024 bytes, SHA-256 `226912aa8d9e79f7fb7b87b2e3c4a7cc06c6ab4bd792d5d1abdd33250d72fc30`
- CodeView: `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}` age 403
- Exports: `SKSEPlugin_Load` / `SKSEPlugin_Query` / `SKSEPlugin_Version`

**Deployed 2026-11-07 22:2x local**: v72 trio backed up hash-verified to `dist/deploy-backup-20261107-v72-v73pre/`; v73 DLL/PDB and the concurrent run INI `c3703b74…` copied with destination-hash comparison and seven gate keys re-read correct.

<a id="v74-g5e2-a-2026-11-07"></a>
## v74 G5-E2-A slot-scoped identity (2026-11-07, built and **deployed, awaiting the run**)

**Why**: the v73 diagnostics ([log](diagnostics/CharacterPanel-g5e2-a-v73-run2-20261108.log)) showed all 276 pinned frames as `slot0=116 slot1=0 w=1.000000`, i.e. the source graph ran the **fallback branch** for the whole resumed segment, and the identity count was capped by both slot counts regardless of weight — so the empty inactive slot forced `n=0`. The same log reproduced every E1 v3 criterion (`apply-paths` Σ 75,940 with `un=0`, 362/362 pairs, `p63563=9,102`, `fill==cap==116`).

**Changes** (committed `22e234c2ea`, clean tree): `probe_mix_track_count(clamped, w, slot0, slot1)` caps the count only by slots that participate at that weight (`w>0` for slot0, `w<1` for slot1), so fallback degenerates to `min(clamped, slot0.count)`; `probe_mix_mode(w)` classifies `w∈{0,1}` as fallback and any strict interior weight as main; the tally keeps `main_frames`/`fallback_frames` and the close row gains `e2a-main-frames`/`e2a-fallback-frames`. Slot readability follows the same participation rule, so an inactive invalid slot no longer marks the frame as a read failure.

**Offline**: e2a 8 cases (weight-aware count, branch classifier added) + v3 6 + repair 2 + legacy 8 all pass; Release exits 0.

- Identity: `CharacterPanel-scenegraph-v74-g5e2-a-slot-scope-22e234c2ea-cl94faaed0c6-20261107T143434Z`
- DLL: 1,705,984 bytes, SHA-256 `9a28389f4a4f1d508c957124579b965bce8a0291cb4fbb38e3cd81c93d26cbfb`
- PDB: 49,049,600 bytes, SHA-256 `147a114d862ae19e5c3ada658b10a16f5512673e24455e16a5c4965faf5c5b3c`
- CodeView: `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}` age 404
- Exports: `SKSEPlugin_Load` / `SKSEPlugin_Query` / `SKSEPlugin_Version`

**Deployed 2026-11-07 22:3x local**: v73 trio backed up hash-verified to `dist/deploy-backup-20261108-v73-v74pre/`; v74 DLL/PDB and the concurrent run INI `c3703b74…` copied with destination-hash comparison and gate keys re-read.

**Expectation for the next run**: `e2a-fallback-frames` should cover the pinned frames and `e2a-failed` should stay 0 (fallback is `poseLocal == slot0`); `e2a-main-frames` may legitimately stay 0, in which case the two-slot blend is *uncovered* and needs a transition-triggering sequence rather than being claimed as passing.

<a id="v75-g5e2-a-2026-11-07"></a>
## v75 G5-E2-A failure attribution (2026-11-07, built and **deployed, awaiting the run**)

**Why**: v74 ([log](diagnostics/CharacterPanel-g5e2-a-v74-run3-20261108.log)) produced the first real identity comparison — 352 frames, 40,832 tracks, `e2a-failed=5,838` (2.04% of 285,824 components), `max-delta` up to 2.0, about 130 visible frames exactly matching — and `e2a-main-frames=0` (fallback only). The failing components were stored but never printed, so attribution had to be inferred again.

**Changes** (committed `01001f16a3`, clean tree):

1. The four failing components are emitted as `e2a-sample` rows at close (`track/channel/expected/actual/delta`).
2. Every failing component is classified against both slots: `e2a-near-slot0` / `e2a-near-slot1` / `e2a-near-neither`, distinguishing "the copy source is not slot0" from "a later writer changed poseLocal".
3. Each failing frame records whether the IK/post-process gate was prepared (`[g+0x110]` → `[+0x40]` → `[+0x88]` with `[g+0x100]` present): `e2a-fail-frames`, `e2a-fail-ik`, `e2a-ik-ready` (the last counts prepared frames regardless of outcome).

All three are read-only and add no detour. **Offline**: e2a 9 cases (attribution included) + v3 6 + repair 2 + legacy 8 pass; Release exits 0.

- Identity: `CharacterPanel-scenegraph-v75-g5e2-a-attribution-01001f16a3-cl94faaed0c6-20261107T144305Z`
- DLL: 1,709,056 bytes, SHA-256 `04ea0b978f8b315af9eae44a9742ff83060a34908ba16b92e681d9ddadf78d69`
- PDB: 49,082,368 bytes, SHA-256 `1403b769852d4a45bd96578d7eb9061a23d165fadf1edfba5ea5d036008391d7`
- CodeView: `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}` age 406
- Exports: `SKSEPlugin_Load` / `SKSEPlugin_Query` / `SKSEPlugin_Version`

**Deployed 2026-11-07 22:4x local**: v74 trio backed up hash-verified to `dist/deploy-backup-20261108-v74-v75pre/`; v75 DLL/PDB and the concurrent run INI `c3703b74…` copied with destination-hash comparison and gate keys re-read.

**Reading**: `e2a-near-slot0` dominant ⇒ the copy source is not slot0 (63666's output block); `e2a-near-neither` dominant with `e2a-fail-ik` matching the failing frames ⇒ a later writer (IK/post-process) touched poseLocal; `e2a-sample` rows name the exact tracks and channels either way.

<a id="v76-g5e2-a-2026-11-07"></a>
## v76 G5-E2-A IK-split attribution (2026-11-07, built and **deployed, awaiting the run**)

**Why**: v75 ([log](diagnostics/CharacterPanel-g5e2-a-v75-run4-20261108.log)) showed the residual is deterministic and post-process-shaped: 354 fallback frames, 9,223 of 287,448 components mismatched, `fail-frames = fail-ik = 260`, `ik-ready = 354`, per-frame failures steady at 21–26 with `max-delta` ≈ 0.1795, and all four samples on track 6 (rotation deltas 0.003–0.077). Two defects also surfaced: the per-component attribution was accumulated into the local frame tally only (`e2a-near-*` stayed zero), and failures were not split by the gate.

**Changes** (committed `92db871ea7`, clean tree): attribution now accumulates into the window tally; failures are split into `e2a-ik-frames`, `e2a-failed-ik`, `e2a-failed-no-ik` and `e2a-fail-no-ik` so **only gate-closed frames test the plain fallback copy** while gate-open residuals become E2-B input. The strict criterion is now `failed-no-ik == 0`.

**Offline**: e2a 9 + v3 6 + repair 2 + legacy 8 pass; Release exits 0.

- Identity: `CharacterPanel-scenegraph-v76-g5e2-a-ik-split-92db871ea7-cl94faaed0c6-20261107T145907Z`
- DLL: 1,709,568 bytes, SHA-256 `e183927df6ae6f76a2aa69a2a9915ce8cb4599cc1ebba9f9f9b5ce915c6e6f0d`
- PDB: 49,106,944 bytes, SHA-256 `a807f2c0eeca140717723cdf14c9b11815f5f4ec71e893e53e3dfe1752d7d1f4`
- CodeView: `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}` age 408
- Exports: `SKSEPlugin_Load` / `SKSEPlugin_Query` / `SKSEPlugin_Version`

**Deployed 2026-11-07 22:5x local**: v75 trio backed up hash-verified to `dist/deploy-backup-20261108-v75-v76pre/`; v76 DLL/PDB and the concurrent run INI `c3703b74…` copied with destination-hash comparison.

<a id="v77-g5e2-a-2026-11-07"></a>
## v77 G5-E2-A corrected 58423 gate (2026-11-07, built and **deployed, awaiting the run**)

**Anti-pattern 12 correction**: offline re-reading of the 63581 dump shows the v75/v76 "IK gate" was the **payload-overwrite gate** at 0xbaffc3..0xbaffed (`[g+0x110] -> [+0x40] -> [+0x88]` with `[g+0x100]`), which copies `[g+0x148]` into the out **payload** and is unrelated to 58423. It was open on all 354 v75 frames, so `fail-ik == fail-frames` had no separating power and the §十二 attribution ("residual = IK post-process") is **withdrawn**; only the raw readings (9,223 mismatched components, 21–26 per frame, `max-delta` ≈ 0.1795, samples on track 6) survive.

The real 58423 gate is at 0xbb0040..0xbb0076: `word[g+0x240]>0 && byte[g+0x249]!=0 && byte[0x2022530]!=0 && [g+0x218]!=nullptr`. `byte[g+0x249]` is rewritten per frame by 63587 (from ctx+0x2e at 0xbb23b7 or the frame state at 0xbb28da); `0x2022530` is an engine-wide byte (static image value 1, three refs in 63581/63587).

**Changes** (committed `236775890a`, clean tree): `probe_ik_gate_open(count, mode, global, root)` as an engine-free pure function; all four inputs read per frame and printed as `ik=[mode:… count:… global:… root:…]` on every `e2a` row; the `failed-ik`/`failed-no-ik` split now uses the corrected gate. Criterion unchanged (`failed-no-ik == 0`).

**Offline**: e2a 10 + v3 6 + repair 2 + legacy 8 pass; Release exits 0.

- Identity: `CharacterPanel-scenegraph-v77-g5e2-a-real-ik-gate-236775890a-cl94faaed0c6-20261107T153830Z`
- DLL: 1,742,336 bytes, SHA-256 `ac96f2a4a1ec77062158b18a3c7a248d4192837a18446126ac4b7866f24262ca`
- PDB: 49,115,136 bytes, SHA-256 `c5757848d4cd2935aaabffba38fcb2d56664a8f617aa2643b736e383e03b0841`
- CodeView: `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}` age 411
- Exports: `SKSEPlugin_Load` / `SKSEPlugin_Query` / `SKSEPlugin_Version`

**Deployed 2026-11-07 23:3x local**: v76 trio backed up hash-verified to `dist/deploy-backup-20261108-v76-v77pre/`; v77 DLL/PDB and the concurrent run INI `c3703b74…` copied with destination-hash comparison and gate keys re-read.

**Route-A session**: to obtain gate-closed frames, `byte[g+0x249]` (from ctx+0x2e) must be 0 — try an airborne/no-ground-IK position or a posture where footIK is inactive, then open the panel. Inspect the per-frame `ik=[…]` bytes first; with no `mode:0` frames the session is "undecidable in this configuration" and the IK-frame residuals must not be counted as a pass.

**Route-A run 2026-11-08 00:30 (v77)**: armed 00:30:07.613, transition 00:30:13.519 (display 321 frames), log truncated at 00:30:18 (game exited before expiry, so no close row). All 195 `e2a` rows read `ik=[mode:1 count:116 global:1 root:1]` — `byte[g+0x249]` is 1 on every frame, matching the static finding that both 32898's ctx (`mov byte [rsp+0x56],1`) and 63602's tail record (`mov dword [rsp+0x6b],0x1000101`) hard-code it, and that the global `0x2022530` has no writer in the image. **Route A is closed**: no posture can produce a gate-closed frame, so the `failed-no-ik == 0` criterion is vacuous. 101 of 195 frames still had `mix-failed=0`, which is the useful residue (see [E2 §十四](independent-behavior-graph.md#c-g5-e2)).

<a id="v78-g5e2-ap-2026-11-08"></a>
## v78 G5-E2-A′ bone attribution (2026-11-08, built and **deployed, awaiting the run**)

**Why**: route A closed the gate-based criterion (the 58423 gate is structurally always open: `record+0x2e` is hard-coded to 1 by both 32898 and 63602, and the global `0x2022530` has no writer). The identity therefore has to be judged by *where* a residual lands.

**Changes** (committed `282163ca06`, clean tree): the window arm caches the pinned skeleton's bone names once (256 slots, render thread, object alive) and the comparator classifies every failing component as foot-chain (`foot/toe/ankle/calf/thigh/knee/leg`, case-insensitive substring) or other, keeping the first four other-bone names verbatim. Close row gains `e2a-fail-foot` / `e2a-fail-other`; `e2a-bone` rows print the refuting names.

**Criterion**: `fail-other == 0 && fail-foot > 0` supports "identity holds except foot-IK correction"; any `fail-other` refutes. Foot-chain placement alone does not prove 58423 caused it — that needs E2-B's post-process observation.

**Offline**: e2a 12 + v3 6 + repair 2 + legacy 8 pass; Release exits 0.

- Identity: `CharacterPanel-scenegraph-v78-g5e2-ap-bone-attribution-282163ca06-cl94faaed0c6-20261107T171045Z`
- DLL: 1,745,408 bytes, SHA-256 `237c110e4223263dcbd093788058c85720ca9d2ae67a9e4f47990acab8b636d6`
- PDB: 49,164,288 bytes, SHA-256 `dcc9369597c20d2db5e239c10733e7cd31ac6ce4976a79a96038125bc7654099`
- CodeView: `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}` age 413

**Deployed 2026-11-08 01:2x local**: v77 trio backed up hash-verified to `dist/deploy-backup-20261108-v77-v78pre/`; v78 DLL/PDB and the concurrent run INI `c3703b74…` copied with destination-hash comparison.

<a id="v79-g5e2-ap-2026-11-08"></a>
## v79 G5-E2-A′ per-frame bone attribution (2026-11-08, built and **deployed, awaiting the run**)

**Why**: the v78 session ([log](diagnostics/CharacterPanel-g5e2-ap-v78-run6-20261108.log)) cached the bone names successfully (`bone-names cached=116`) and armed, but the log was truncated five seconds after the transition, so the close row never ran and `e2a-fail-foot`/`e2a-fail-other` were lost — the second session in a row to end early after the transition.

**Change** (committed `c1bf46c5b7`, clean tree): the per-frame `fail_foot`/`fail_other` counts ride on the mix record and print as `foot={} other={}` on every `e2a` row, so a single frame is enough to judge A7a/A7b even if the window is interrupted. The close row keeps the cumulative values.

**Offline**: e2a 12 + v3 6 pass; Release exits 0.

- Identity: `CharacterPanel-scenegraph-v79-g5e2-ap-frame-bones-c1bf46c5b7-cl94faaed0c6-20261107T171924Z`
- DLL: 1,779,200 bytes, SHA-256 `3e1d2eb229f9eaa9c542a95204e2e099125c0572780a5a8290b9d33ca4578a78`
- PDB: 49,172,480 bytes, SHA-256 `329e0d8f4b74e053c6115f2a356ffb167f300bd946b9fc298f32f8714b17db82`
- CodeView: `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}` age 415

**Deployed 2026-11-08 01:2x local**: v78 trio backed up to `dist/deploy-backup-20261108-v78-v79pre/`; v79 DLL/PDB and the concurrent run INI `c3703b74…` copied with destination-hash comparison.

<a id="v80-g5e2-ap-2026-11-08"></a>
## v80 G5-E2-A′ probe-record alignment fix (2026-11-08, built and **deployed**)

**Crash**: two panel-close crashes (01:23:02, 01:25:51) reported by Windows Error Reporting as `SkyrimSE.exe` `0xC0000005` with the faulting module `CharacterPanel.dll` at **identical offset `0x53f9c`**. Disassembly of that RVA shows `movaps xmm0, [rsp]` inside the 4096-entry ring copy (`and eax,0xfff` / `shl rax,6` / `movups [rax+rbx+0x30]`). At 64 bytes per record the compiler vectorises the whole-record store and requires 16-byte alignment, but `ProbeRecord`'s widest member is `uintptr_t`, so its `alignof` was 8 and the static `ProbeState` carried that into the array storage. v79's two extra `uint16` counters made the record exactly 64 bytes, flipping `movups` to `movaps` and turning the latent defect into a hard fault (v78's 60-byte record did not trigger it). CrashLogger installed its handlers but produced only `CrashLogger.log`, no `crash-*.log` — WER was the reliable source.

**Fix** (committed `357f3f1644`, clean tree): `struct alignas(16) ProbeRecord` plus `static_assert(sizeof(ProbeRecord) % 16 == 0)` and `static_assert(alignof(ProbeRecord) >= 16)` so no future field change can silently reintroduce it.

**Offline**: e2a 12 + v3 6 + repair 2 + legacy 8 pass; Release exits 0.

- Identity: `CharacterPanel-scenegraph-v80-g5e2-ap-align-fix-357f3f1644-cl94faaed0c6-20261107T172944Z`
- DLL: 1,779,200 bytes, SHA-256 `8a83003902e9519b7d18150ea305b698cf3c07a21ec44f81ae62ac9c2ed7fb67`
- PDB: 49,172,480 bytes, SHA-256 `9ec7ec57c8386361ff134386a10fd1e5d34f92fb448000eed046897b41d479fb`
- CodeView: `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}` age 417

**Deployed 2026-11-08 01:3x local**: v79 trio backed up to `dist/deploy-backup-20261108-v79-v80pre/`; v80 DLL/PDB and the concurrent run INI `c3703b74…` copied with destination-hash comparison.

<a id="v81-g5e2-ap-2026-11-08"></a>
## v81 G5-E2-A′ byte-wise record copy (2026-11-08, built and **deployed**)

**Why v80 failed**: the `alignas(16)` did not change code generation — the rebuilt DLL still had `movaps [rsp]` at the same `0x53f9c`, and a third crash (01:34, `0xC0000005`, `CharacterPanel.dll`, same offset) confirmed it. The faulting load reads the **source** on the stack (the ring slot stores are `movups`), so declaring alignment only made the compiler *more* confident about using `movaps`.

**Fix** (committed `f7382f59cd`, clean tree): `copy_probe_record` copies volatile byte-wise and `ProbeRing::push`/`pop` use it, so no block vectorisation can occur; the two 16-byte static asserts are removed because they encoded the wrong invariant.

**Offline verification**: scanning `.text` for the ring pattern now finds **zero `movaps`/`movups`** near it (previously 2 `movaps` + 6 `movups`). Suites: e2a 12 + v3 6 + repair 2 + legacy 8 pass.

- Identity: `CharacterPanel-scenegraph-v81-g5e2-ap-bytecopy-f7382f59cd-cl94faaed0c6-20261107T173723Z`
- DLL: 1,779,200 bytes, SHA-256 `2fcb029c4336511daee4c63a01944a0b4e8715724d05a738b68dacb41a23b7b7`
- PDB: 49,172,480 bytes, SHA-256 `68d57d1e2c919e90cae4bca8cf3088bb20cb41c216ea9b63377424b815696090`
- CodeView: `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}` age 420

**Deployed 2026-11-08 01:5x local**: v80 trio backed up to `dist/deploy-backup-20261108-v80-v81pre/`; v81 DLL/PDB and the concurrent run INI `c3703b74…` copied with destination-hash comparison.

**Acceptance rule added**: for any fix aimed at a compiler-generated fault, re-disassemble the rebuilt DLL and prove the instruction changed — a passing `static_assert` is not evidence.

<a id="v82-g5e2-ap-2026-11-08"></a>
## v82 G5-E2-A′ bone buckets (2026-11-08, built and **deployed**)

**Why**: v81's close row showed `e2a-fail-foot=1,086` **and** `e2a-fail-other=2,479`, with all four `e2a-bone` slots taken by **`SkirtRBone01`** — every "other" residual was a cloth bone, not an unexplained one. The foot-IK-only split was too narrow and the sample slots were consumed by a single bone, so the actual failing bone set was invisible.

**Changes** (committed `36cc25bbca`, clean tree): residuals are classified **foot chain / cloth chain (`Skirt*`) / unexplained**, unexplained ones are aggregated **by bone name** into up to eight entries with per-bone counts, and the close row gains `e2a-fail-cloth` / `e2a-fail-unexplained` in place of `e2a-fail-other`. `e2a-bone` rows print `name` plus `count`.

**Criterion**: `fail-unexplained == 0` means every residual landed on a chain a known post-process writes (foot IK or cloth), so the identity holds off those chains; any unexplained bone name refutes it.

**Offline**: e2a 13 + v3 6 + repair 2 + legacy 8 pass; Release exits 0.

- Identity: `CharacterPanel-scenegraph-v82-g5e2-ap-bone-buckets-36cc25bbca-cl94faaed0c6-20261107T175838Z`
- DLL: 1,780,224 bytes, SHA-256 `229547fed7e95abbc437a633c81cf9d589140e432e95581f1408b224a18505dd`
- PDB: 49,205,248 bytes, SHA-256 `45c7be6656a1a674611e23325fe37c7838fc28d7be6c055eb92971612d6bc36e`
- CodeView: `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}` age 422

**Deployed 2026-11-08 02:0x local**: v81 trio backed up to `dist/deploy-backup-20261108-v81-v82pre/`; v82 DLL/PDB and the concurrent run INI `c3703b74…` copied with destination-hash comparison.

<a id="v83-g5e2-b-2026-11-08"></a>
## v83 G5-E2-B foot-IK observation (2026-11-08, built and **deployed, awaiting the run**)

**Changes** (committed `8dcd91b682`, clean tree, submodule `94faaed0c6`): two new detours observe 58423 (foot IK) — entry `0xab7f30` (7-byte chain-addressing head, verified no interior jumps) and return window `0xab9d5d..0xab9d62` (`41 5d 5f 5e 5d`; the body has exactly one `ret`, verified). The entry recorder snapshots the out block via the policy reader `probe_read_footik_out` (`+0x32` count, `+0x34` signed track offset, `dword[+4]>2` gate) and registers a per-tid in-flight entry; the return recorder re-reads the block, compares component-wise with the E2-A thresholds and pushes `b-entry`/`b-return` pairs. The out block is what 63581 memcpy-s into poseLocal, so `entry != return` components are foot-IK rewrites — B3/B4 (memcpy-source and poseLocal consistency) are judged without a new hook on the copy sites. The probe pool grows from three to five blocks. Close row gains `b-calls`, `b-compared`, `b-rewritten`, `b-max-delta`, `b-clean`, `b-overwritten`, `b-entries`, `b-returns`, `b-last-rewritten`.

**Offline**: e2b 3 cases (in-flight pairing, out-block reader incl. gate and slot mapping, single-component rewrite detection) + e2a 13 + v3 6 + repair 2 + legacy 8 = **42 pass**; Release exits 0.

- Identity: `CharacterPanel-scenegraph-v83-g5e2-b-footik-8dcd91b682-cl94faaed0c6-20261108T110415Z`
- DLL: 1,786,880 bytes, SHA-256 `670d52aa18f56a77267981cd0319765ab07f305783277c61c2de34f9e1dbe3bf`
- PDB: 49,278,976 bytes, SHA-256 `c119a7bbf948a117637af71d1325aba1c536fe646f21fdb6b6ea0f4463d5156c`
- CodeView: `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}` age 426

**Deployed 2026-11-08 19:0x local**: v82 trio backed up hash-verified to `dist/deploy-backup-20261108-v82-v83pre/`; v83 DLL/PDB and the concurrent run INI `c3703b74…` copied with destination-hash comparison.

**Expectation**: B1 = `b-calls ≥ 1`; B2 = `b-rewritten > 0` (or `b-clean=yes`, meaning foot IK made no correction this session); the per-frame `b-return` rows carry each frame's rewrite count.

<a id="v85-g5e2-b-2026-11-08"></a>
## v85 G5-E2-B b-row printing (2026-11-08, built and **deployed, awaiting the run**)

**v84 reading** ([log](diagnostics/CharacterPanel-g5e2-b-v84-run1-20261108.log)): B1 and B2 pass — `b-calls=2,698`, `b-compared=2,677`, `b-overwritten=0`, `b-rewritten=390,841`, `b-max-delta=36.04`, `b-clean=no`. foot IK runs ~3.0 calls per frame and rewrites ~146 components per call on average (116 tracks × 7 channels), making it the largest single writer on poseLocal; the E2-A′ residuals are only the subset that exceeds the thresholds. Two defects: `ring-dropped=121` (contention; the combined row rate overflowed the 4,096 ring in the first half-second, so `transport-complete=no` is honest), and `b-entries=b-returns=0` because the print branches were lost in an aborted scripted edit.

**Change** (committed `7816fd240b`, clean tree): restore the two drain cases and the two print branches for `k_footik_entry` / `k_footik_return`.

**Offline**: all five suites pass. Identity `CharacterPanel-scenegraph-v85-g5e2-b-brows-7816fd240b-cl94faaed0c6-20261108T114258Z`, DLL 1,788,928 bytes SHA-256 `e5552e8983b71b1ff4164176b06cd72dc4f7f27acefe3960a0954f0bba638c6c`, PDB `ab1fd6e1…`, CodeView age 429. Deployed after backing up the v84 trio to `dist/deploy-backup-20261108-v84-v85pre/`.

**Next-run reading**: `b-entry`/`b-return` rows should appear (~3 per frame); if `ring-dropped` is still > 0, the ring is the bottleneck and the next version should sample b-rows every N frames or widen the ring.

<a id="v85-g5e2-b-run2-2026-11-08"></a>
## v85 E2-B run 2 (2026-11-08 20:00, **B6 complete — B1/B2/B6 all pass**)

Log [369,541 bytes `6d20f0f2…`](diagnostics/CharacterPanel-g5e2-b-v85-run2-20261108.log): `b-calls=2,736`, `b-compared=2,724`, `b-overwritten=0`, `b-rewritten=501,806` (~184/call), `b-max-delta=10.23`, `b-entries=2,657`, `b-returns=2,659` (217/213 rows visible, the rest budget-truncated), `b-last-rewritten=27`. The rewrite distribution is two-tier (~10–33 for minor foot corrections, 336–533 for full rewrites) and `tracks-entry == tracks-return` on all 213 visible rows. **New fact**: the out block's track count takes two values — `116` (188 rows) and `98` (29) — so 58423's scope has a second trim mechanism, an important input for E3 pairing. E1 v3 reproduced a sixth time (Σ 92,712, `un=0`, 439/439 pairs, `p63563=10,975`). `ring-dropped=164` remains the known bottleneck.

**E2-B closes with B1/B2/B6 passing**; per the contract B3/B4 stay for the next version, but the rewrite magnitude makes "poseLocal ≈ 58423 output" the expected answer. Joint conclusion: the poseLocal-vs-mix difference is fully attributed to the three post-process chains (foot IK dominant, cloth, arm/attachment), and the mix→poseLocal copy is exact off those chains. E1/E2 parts of gate 1 are ready to close; next is the E3 contract.

<a id="v86-g5e3-manifest-2026-11-09"></a>
## v86 G5-E3 manifest (2026-11-09, built and **deployed, awaiting the run**)

**Change** (committed `1e645a6d48`, clean tree): implements the approved M1-M3 and R-1a of [C-G5-E3-R](independent-behavior-graph.md#c-g5-e3-r). `SourceTimeline` gains a `concurrent` state that the experiment arms on the pinned source graph before its dispatches and that closes at the display boundary; the sampler re-validates the pointer by comparison against the manager's list and aborts on replacement. Both sides stamp `__rdtsc()`: the probe keeps a 2048-step timeline, and the close sequence emits one `manifest` row that drains the source settle ring and counts paired/unpaired with the pre-registered rule. The producer gate now spins up to 64 pauses before it drops.

**New rows/fields**: `PROBE LIVENESS manifest actor=... epoch=... request=... steps=... steps-saturated=... step-tsc-first=... step-tsc-last=... arm-tsc=... close-tsc=... arm-ns=... close-ns=... tsc-per-second=... source-settles=... paired=... unpaired=... source-settle-backlog=... pairing=first-step-at-or-after-settle`; `e2a` rows gain `step=`; `SOURCE TIMELINE` settle rows gain `tsc=`; `window-open` gains `request=`.

**Deliberately not implemented**: the R-1b per-tid second-chance slot. The review's own order is "a first, b as the fallback", and the close row keeps `contention-dropped` and `full-dropped` separate so the first run decides whether b is needed. `ProbeRecord` stays 64 bytes, there is no new detour, and there is no new INI key (`SourceTimeline` is a value-domain extension: `off|on|concurrent`).

**Offline**: 4 new engine-free cases (tri-state parse including typo rejection, the pairing rule with the no-reuse and late-settle cases, gate contention counted once, settle-ring order/overflow/reset) plus the existing 34 (8 legacy + 6 v3 + 2 repair + 13 e2a + 3 e2b + 2 timeline session) pass under `cl /W4 /WX`; the Release build exits 0.

**Identity**: `CharacterPanel-scenegraph-v86-g5e3-manifest-1e645a6d48-1e645a6d48-cl94faaed0c6-20261109T145833Z`, DLL 1,812,992 bytes SHA-256 `57a2b11ae4aa11cf8c11b0022122bd68cdd1e38711238b0db60cb1acc1eea645`, PDB 49,377,280 bytes SHA-256 `04f12c175b8fa7bdba5809774cf2617b1d711008cdd1da9d9de401ed375d6805`, CodeView `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}` age 431. **Deployed 2026-11-09**: the v85 trio was backed up to `dist/deploy-backup-20261109-v85-v86pre/`, the v86 DLL/PDB now sit in `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\` (hashes equal to the build outputs above), and the run INI `68be6ee9…` (10,105 bytes, no BOM, CRLF) changes only `SourceTimeline=false → concurrent` plus five comment lines; 13 run keys were read back.

**Next-run reading**: `manifest` must show `steps>0` with `tsc-per-second` in the expected GHz range; `source-settles` must be non-zero once the window covers a transition; `ring-dropped` should fall to 0 with the bounded spin (if it does not, implement R-1b); `transport-complete=yes` is the precondition for judging anything else.
<a id="v86-g5e3-run1-2026-11-10"></a>
## v86 E3 run 1 (2026-11-10 22:30, **stop at the first fork: `source-settles=0`**)

Log [358,712 bytes `eba02d06…`](diagnostics/CharacterPanel-g5e3-run1-20261110-2230.log), zero `[E]`, 15 pre-existing `[W]` (DAC/studio only).

**Lifecycle**: 22:30:12.704 the experiment starts, 22:30:12.721 `PROBE LIVENESS concurrent-armed actor=00000014 epoch=1 request=1 graph=0x17246215300 behavior=0x16d93f49900 pinned=yes` and `SOURCE TIMELINE concurrent-arm-requested actor=00000014 request=1`, 22:30:12.762 `SOURCE TIMELINE window-open actor=00000014 words=652 nodes=106 seconds=20 mode=concurrent request=1` (the same 652/106 identity the v66 pin used, so the timeline watched the pinned graph), 22:30:20.038 `window=segment provisional=yes from=display to=resumed seconds=10 frames=316 entries=553 ... ring-dropped=0`, **22:30:20.057 `SOURCE TIMELINE window-closed reason=display-close lines=0 settles-pending=0 settles-dropped=0`**, 22:30:30.055 final `window=close reason=expired`.

**The stop**: `manifest ... steps=377 steps-saturated=no step-tsc-first=7602302005089 step-tsc-last=7645219946512 tsc-per-second=4291836689 source-settles=0 paired=0 unpaired=0 source-settle-backlog=0`. The manifest itself is healthy — 377 steps over 17.3 s of window, 4.29 GHz TSC ratio, first/last stamps ordered — but the source side contributed **nothing**: not a single settled variable line and not a single node-count line in the 7.3 s / 316 display frames the timeline covered.

**New engine fact (direct)**: while the panel is open the pinned source graph's 652 words and its active-node count do **not change at all**. E1 had only indirect evidence (the engine's 63589 loop does not run while paused); this run measures the consequence directly. The concurrent settle→step pairing axis of M2 is therefore structurally empty, which is exactly the first fork the review pre-registered. **Per the pre-registered order the run stops here**; no C1–C4 ledger is judged and no G5 conclusion is drawn.

**Secondary readings** (recorded, not adjudicated):

| 项 | 读数 | 说明 |
| --- | --- | --- |
| E1 v3 复现 | `apply-paths=63589:1255/63568:68751/p63563:9485/.../un:0` Σ 79,491 = `apply-entries`；`apply-completions=63568:377` = `completions-pinned` = `pinned-apply-entries`；`in-flight-max=1`；`fill==cap==116`；`pose-stable=yes`；`count-over-capacity=0` | 第七次复现 |
| R-1a 效果 | `ring-dropped=13`（`contention-dropped=13`、`full-dropped=0`）对 v85 的 164 | 有界自旋去掉 92%，仍非零；`transport-complete=no`（另有 `suppressed-rows=5085`） |
| 候选侧 | `e2a-frames=377`（`main=0`/`fallback=377`）、`e2a-failed=5,815 / 43,732`（13.3%）、`fail-foot=1,760`/`cloth=745`/`unexplained=3,310`、`near-slot0=4,344`、`max-delta=2.0` | 与本轮判据无关，只记录 |
| footIK | `b-calls=2,265`、`b-compared=2,243`、`b-rewritten=380,340`、`b-max-delta=33.48` | 与 v85 同量级 |
| 线程 | `threads=7`、`orphan-returns=57,859`、`untracked-returns=21,255` | 非钉住图的正常计数 |

**INI restored to dormant** `26625f09…` (10,092 bytes, no BOM, CRLF; `IndependentGraph=off`, `DisplayPose/DisplayStep=false`, `SourceTimeline=false`, `SamplingLiveness=off`). The E3 run INI is kept for provenance at `dist/CharacterPanel-e3-run-20261109.ini`.

**Consequence**: C3 must pair on the recorded **input history**, not on a shared window — see [C-G5-E3-R §八](independent-behavior-graph.md#c-g5-e3-r) for the proposed revision.
<a id="v86-g5e3-r1-2026-11-10"></a>
## v86 E3-R attempt 1 (2026-11-10 22:51, **invalid: the timeline watched the wrong graph**)

Log [24,192 bytes `4cedd700…`](diagnostics/CharacterPanel-g5e3-r-run1-20261110-2251.log), zero `[E]`. F7 opened the window at 22:51:55.072 and it expired at 22:52:15.098 with `lines=174` — comfortably inside the 800-line budget, so the recorder itself is healthy.

**All three required signatures appeared, exactly once each**: `currentDefaultState 0->10` (22:51:57.523), `iRightHandEquipped 0->1` (22:51:58.018) together with `iState 0->9` (22:51:58.827), and `currentDefaultState 1->12` (22:52:03.613) alongside `IsUnequipping 0->1` and `bEquipUnequip 0->1`. So the operator script and the settle rule both work.

**Why the round is invalid**: `window-open … words=463 nodes=36`, while the candidate's source graph reads `words=652 nodes=106` (run 1's pinned `window-open`, 22:30:12.762). Two graphs, same actor. `player_graph()` returns the **last** non-1stperson graph of the actor; the object the experiment is handed is a different one in the same manager — the split v66 already recorded (`463/36` vs `652/106`). The pairing contract's stop condition ("两次运行的源图 `words/nodes` 不同值") therefore ends this round before any ledger.

**Consequence**: the `on` lifecycle needs a deterministic graph selector. Proposed minimal change — an `on`-only graph census line at window-open (index / `projectName` / words / nodes for every managed non-1stperson graph) plus one selector key (`SourceTimelineGraph=<projectName>`, empty keeps today's last-non-1stperson behaviour). Read-only, no detour, no product-path change. **Not implemented yet**: it needs its own review line in the contract.

**Deployment note**: the R INI (`81e03db5…`) is still installed; the dormant file is preserved at `dist/CharacterPanel-dormant-26625f09.ini`.
<a id="v87-g5e3-graph-select-2026-11-10"></a>
## v87 G5-E3 graph selector (2026-11-10, built and **deployed; the next session is a census run**)

**Change** (committed `4324aa19ac`, clean tree): `SourceTimeline=on` now prints a graph census once per window and honours `SourceTimelineGraph=<projectName>` (case-insensitive, exact length). `concurrent` still observes the experiment's pinned graph and prints no census, so the v86 pinning semantics are untouched. A selector that matches nothing falls back to the legacy last-match rule, and the census says so (`origin=selector-miss-fallback`) instead of silently swapping the observed graph.

**Rows**: `SOURCE TIMELINE graph-census actor=... found=N shown=M selector='...' origin=last|selector|selector-miss-fallback chosen=i`, followed by one `graph-census index=i name='...' words=... nodes=... selected=yes|no` per managed non-1stperson graph (up to 8 stored, `found` stays exact). `window-open` also gained `request=`.

**Offline**: the e3 suite is now 5 cases (selector match, case folding, prefix rejection, empty selector, no-pick paths); all 39 engine-free cases pass under `cl /W4 /WX`, and the Release build exits 0.

**Identity**: `CharacterPanel-scenegraph-v87-g5e3-graph-select-4324aa19ac-4324aa19ac-cl94faaed0c6-20261110T145958Z`, DLL 1,817,088 bytes SHA-256 `f1ef74e93652974f13a25b6c31b57b872fe2e28ba104c09af3ff07bff8e90db7`, PDB 49,410,048 bytes SHA-256 `ffb51ddab2aac5ab6ce86ad4e39f0abb41ff8f09ebf02a344403736e6518a247`, CodeView `{7F586C2E-9F62-4CE8-B33B-D19AFE9C6461}` age 433.

**Deployed 2026-11-10**: the v86 trio was backed up to `dist/deploy-backup-20261110-v86-v87pre/` (DLL `57a2b11a…`, PDB `04f12c17…`, R INI `81e03db5…`), then the v87 DLL/PDB and the R run INI `abc42052…` (10,664 bytes; `SourceTimeline=on`, `SourceTimelineGraph=` empty) were installed with destination-hash comparison.

**Next**: one **census run** — F7 outside the panel, read the `graph-census` names, and identify which one carries `words=652 nodes=106`; then set `SourceTimelineGraph=<that name>` and rerun R with the equip/unequip script from [C-G5-E3 v2](independent-behavior-graph.md#c-g5-e3-v2).
<a id="v88-g5e3-firstperson-2026-11-10"></a>
## v88 G5-E3 first-person filter fix (2026-11-10, built and **deployed, R rerun next**)

**Census reading** (v87, log 20,163 bytes `27a9116a…`, zero `[E]`, window 23:05:08 → 23:05:28, `lines=67`):

```
graph-census actor=00000014 found=2 shown=2 selector='' origin=last chosen=1
graph-census index=0 name='DefaultFemale' words=652 nodes=106 selected=no
graph-census index=1 name='FirstPerson'   words=463 nodes=36  selected=yes
```

Two graphs on the player, and the pairing run's `463/36` is the **first-person** graph. The candidate's source is `DefaultFemale` (652/106).

**Root cause** (committed `dae61755fa`): every historical resolver filtered with `std::strstr(name, "1stperson")` — case-sensitive, and the real project name is `FirstPerson`, so the filter never fired. The legacy "last managed non-1stperson graph" rule therefore selected the first-person graph. `concurrent` windows were unaffected because they observe the experiment-pinned pointer (run 1's `652/106` is the proof).

**Fix**: `source_graph_is_first_person()` matches `firstperson` and `1stperson` case-insensitively and is used by the timeline collector, the event capture and the write capture. No product-path change; `controller.cpp`'s fallback still uses its own name test but the primary `rootNode` match governs the panel.

**Offline**: the e3 suite gained a sixth case (both spellings, mixed case, embedded names, non-matches); all nine suites pass under `cl /W4 /WX` and the Release build exits 0.

**Identity**: `CharacterPanel-scenegraph-v88-g5e3-firstperson-dae61755fa-dae61755fa-cl94faaed0c6-20261110T150855Z`, DLL 1,818,112 bytes SHA-256 `1c93ba389b87c39df5bd75410d6c32692993a59ac3fe344bbff0f8e6c8b1c52a`, PDB 49,410,048 bytes SHA-256 `52e17dbdb858191755febc68f5e88b8b0d190b397ef4a31a0f772610f5d1cf77`, CodeView age 435.

**Deployed 2026-11-10**: the v87 trio was backed up to `dist/deploy-backup-20261110-v87-v88pre/`, then the v88 DLL/PDB and the R run INI `a14ba59e…` (10,677 bytes; `SourceTimeline=on`, `SourceTimelineGraph=DefaultFemale`) were installed with destination-hash comparison.

**Next**: rerun R with the equip/unequip script. The census should now read `origin=selector chosen=0 name='DefaultFemale' words=652 nodes=106`, and `window-open` must show `words=652 nodes=106` — the same identity the candidate's source reports.
<a id="v88-g5e3-r2-2026-11-10"></a>
## v88 E3-R attempt 2 (2026-11-10 23:12, **qualified**)

Log [37,503 bytes `0b742663…`](diagnostics/CharacterPanel-g5e3-r-run2-20261110-2312.log), zero `[E]`, window 23:12:17.317 → 23:12:37.319, `lines=282` inside the 800 budget.

**Identity now matches the candidate source**: `graph-census actor=00000014 found=1 shown=1 selector='DefaultFemale' origin=selector chosen=0` with `index=0 name='DefaultFemale' words=652 nodes=106 selected=yes`, and `window-open actor=00000014 words=652 nodes=106 seconds=20 mode=settled request=0`. Only one managed non-1stperson graph existed at census time, so `found=1` rather than the earlier 2 — the selector still resolved it.

**All three signatures appear exactly once**: `currentDefaultState 0->10` (23:12:19.074), `iRightHandEquipped 0->1` (23:12:19.568) together with `iState 0->9` (23:12:20.120), the equip settle `10->1` (20.120), then `currentDefaultState 1->12` (23:12:25.073) alongside `IsUnequipping 0->1` and `bEquipUnequip 0->1`, and the return `12->0` (26.330). Later rows of the same variable carry only `index=113` because the recorder prints the name once per window — that is why the raw grep for `name='currentDefaultState'` sees a single row.

**Verdict**: P1 (R clean, no abort, budget intact), P2 (each signature unique) and the source half of P3 hold. The pair is complete only when the C run contributes its `step=0` rows and the endpoint comparison.
<a id="v88-g5e3-c1-2026-11-10"></a>
## v88 E3-C run 1 (2026-11-10 23:17, **qualified — the pair is complete**)

Log [90,252 bytes `7ce80813…`](diagnostics/CharacterPanel-g5e3-c-run1-20261110-2317.log), zero `[E]`. The experiment armed the observe-only input probe (`CANDIDATE INPUT … outcome=observe-only reason=empty-input-name`) and the unequip slice (`CANDIDATE UNEQUIP … outcome=arm`), then drove the equip window and, after `phase=settle outcome=settled target-step=49 settled-step=63 baseline-default=1`, the unequip window.

**Coverage**: equip `step=0..120` = 121 rows, no duplicates; unequip `step=0..120` = 121 rows, no duplicates.

**Endpoints against the R run**:

| k | source (R run 2) | candidate (this run) |
| --- | --- | --- |
| 1 equip | `currentDefaultState 0->10` (line 62), `iRightHandEquipped 0->1` (69) with `iState 0->9` (80), settle `10->1` (81) | `step=0 default=10 nodes=113` (line 126), `default=1` from step 49, `step=120 default=1 nodes=111` |
| 2 unequip | `currentDefaultState 1->12` (92) with `IsUnequipping 0->1` and `bEquipUnequip 0->1`, return `12->0` (109) | `step=0 default=12 nodes=126` (line 313), last `12` at step 20, first `0` at step 21, `step=120 default=0 nodes=97` |

**C2 (candidate half)**: `clip-ref` rows at steps 0/60/120 carry clip names, binding indices, durations, modes and speeds (`H2H_Equip`, `MT_Idle`, `H2H_Idle`, `1HM_Idle`, `SCAR_1hmReadyDummy`), so the bound-resource identity is recorded on the candidate side. Source-side clip identity stays uncovered, as the contract states.

**Observed but not adjudicated**: the candidate leaves the unequip state at step 21 (0.35 s) while the source needed 1.26 s (`1->12` at 25.073, `12->0` at 26.330) — a timing difference for the later clock ledger (E2-C), not an E3 criterion.
<a id="v89-g5e4-source-capture-2026-11-10"></a>
## v89 G5-E4 source capture (2026-11-10, built and **deployed, capture run next**)

**Change** (committed `aaf7b009fd`, anchor refined in `5a52136d73`, clean tree): [C-G5-E4](independent-behavior-graph.md#c-g5-e4) implemented inside `SourceTimeline`. No detour: the rows come from the existing post-UI sample, so `poseLocal` is read after the frame's apply as a completed output and the instruments-do-not-stack rule is untouched. The pose is read through `hkbCharacter::poseLocal` / `numPoseLocal`; the clip table walks the active-node list and keeps only entries whose vtable is `hkbClipGenerator`; the quad components are copied out with `memcpy` because `hkVector4`/`hkQuaternion` expose no named members (the first build failed on exactly that).

**Anchoring**: only the equipment chain anchors (`currentDefaultState`, `iRightHandEquipped`, `iState`, `IsEquipping`, `IsUnequipping`, `bEquipUnequip`); node-count settles never do. The 2026-11-10 pairing window logged 117 settle lines whose first was `TimeDelta`, so the unfiltered rule would have spent all eight slots on per-frame scalars. One snapshot per settle. Several variables settling on the same frame count as one anchor; a settle arriving while an anchor is still pending is counted as a drop; the snapshot is emitted on the first sample after the settle (`anchor-delta-frames` = 1). Clock samples follow a fixed 10-frame stride.

**Rows**: `pose-snapshot ... frame= anchor-delta-frames= anchor-tsc= pose-local= n= clips=shown/found lines=`, then one `track=` row per bone (`trans/rot/scale`, six decimals) and one `clip name= time= mode= speed= enforced=`, plus `clock-sample ... frame= found= entries='name:time|...'`. The `window-closed` row now carries `snapshots / clocks / capture-lines / snapshot-dropped / clock-dropped / line-dropped`.

**Budgets**: 8 snapshots, 120 clock rows, 1,500 lines - the pre-registered numbers, pinned by an offline case so a later edit cannot drift silently.

**Offline**: 4 new capture cases (stride, snapshot limit, line-budget refusal with both counters, constants) plus the existing 40 pass under `cl /W4 /WX`; the Release build exits 0.

**Identity**: `CharacterPanel-scenegraph-v89-g5e4-source-capture-5a52136d73-5a52136d73-cl94faaed0c6-20261110T153236Z`, DLL 1,830,400 bytes SHA-256 `a39dbdfeb3e36f1d1ac60fb7cea36e73af2cc01a65da95f720c560718af6be46`, PDB 49,549,312 bytes SHA-256 `a6331e175e56fd9d760161685c4fd3c1cb9e5246a1e6be34c13e102bc04fda7a`, CodeView age 439. The first v89 build (`9e35db4c…`) was discarded before deployment because it armed a snapshot on every settle.

**Deployed 2026-11-10**: the v88 trio was backed up to `dist/deploy-backup-20261110-v88-v89pre/` (DLL `1c93ba38…`, PDB `52e17dbd…`, dormant INI `be26ac09…`), then the v89 DLL/PDB and the E4 run INI `8864075e…` (11,183 bytes; `SourceTimeline=on`, `SourceTimelineGraph=DefaultFemale`, `SourcePoseCapture=true`, `SamplingLiveness=off`) were installed with destination-hash comparison. **Next**: one F7 window with the equip/unequip script yields two pose snapshots plus the clock samples; the close row must read `snapshots=2` with zero drops.
<a id="v89-g5e4-run1-20261110"></a>
## v89 E4 capture run 1 (2026-11-10 23:43, **invalid: eight anchors instead of two**)

Log [201,480 bytes `0c4031c2…`](diagnostics/CharacterPanel-g5e4-capture-run1-20261110-2343.log), zero `[E]`. Window 23:43:24.404 to 23:43:44.408, `lines=154`; census `selector='DefaultFemale' origin=selector chosen=0` with `words=652 nodes=106`, so the graph was right.

**What worked**: `snapshots=8`, `clocks=86`, `capture-lines=1048`; every snapshot header shows `n=116`, the same `pose-local=0x2c2973c8010` and `anchor-delta-frames=1`; 928 `track=` rows and 18 `clip=` rows decoded cleanly (e.g. `1HM_Equip.hkx` 0.1070/0.6130/1.0667, `1HM_Unequip.hkx` 0.1228/0.3228/0.9673/1.3770, `MT_Idle` 1.8197 s all `speed=1.000`, `enforced=0`).

**Why it is invalid**: S1 requires exactly one snapshot per input and S5 requires zero drops. The window produced **eight** snapshots and one `status=dropped`. The equipment-chain anchor rule fires on *every* change of those six variables — `currentDefaultState 0->10`, then `10->1`, `iState 0->9`, `iRightHandEquipped 0->1`, `IsUnequipping 0->1`, `bEquipUnequip 0->1`, `1->12`, `12->0` … — so one input spawns several anchors and the ninth was refused by the eight-slot budget.

**Verdict**: evidence insufficient for E4 as pre-registered; **no snapshot is used as a pose reference from this run**.

**Proposed revision (E4 v2, not implemented)**: an anchor must be a *command edge* of `currentDefaultState` only — `0->10` (equip) and `1->12` (unequip) — which is exactly the two inputs of the [E3 ledger](independent-behavior-graph.md#c-g5-e3-v2) §十. Other equipment variables then act as confirmation, never as anchors, so a window yields exactly two snapshots and the slot budget cannot be exhausted.
<a id="v90-g5e4-anchor-v2-2026-11-10"></a>
## v90 G5-E4 anchor v2 (2026-11-10, built and **deployed, capture rerun next**)

**Change** (committed `eb67deeecd`, clean tree): an anchor is now a command edge of `currentDefaultState` only - `0->10` (equip) and `1->12` (unequip), the two inputs the [E3 ledger](independent-behavior-graph.md#c-g5-e3-v2) keys on. v89 accepted any change of the six equipment-chain variables, which is why run 1 took eight snapshots where the contract requires one per input. Other equipment variables confirm and never anchor; per-frame scalars never do.

**Offline**: the capture case now covers both command edges, the case-varied name, the non-anchor edges (`10->1`, `12->0`, `0->1`, `10->12`) and the non-anchoring variables; 5 capture cases and the existing 40 pass under `cl /W4 /WX`; Release exits 0.

**Identity**: `CharacterPanel-scenegraph-v90-g5e4-anchor-v2-eb67deeecd-eb67deeecd-cl94faaed0c6-20261110T154538Z`, DLL 1,830,400 bytes SHA-256 `48bbf4288b39d0b38153a21e49e9fe61313cfddc3452a1a3f833564eae32cd0c`, PDB 49,549,312 bytes SHA-256 `28c892dd2aa7ae54ab1e96c8f4a8d196f05d7c4b4e56aeda491a1ff943fb74a2`, CodeView age 441.

**Deployed 2026-11-10**: the v89 trio was backed up to `dist/deploy-backup-20261110-v89-v90pre/`, then the v90 DLL/PDB were installed with destination-hash comparison and the E4 run INI `8864075e…` was kept as-is. **Next**: rerun the F7 capture; A valid window must read `snapshots=2`, `snapshot-dropped=0`, `clocks` on the 10-frame stride, and both snapshots at `anchor-delta-frames=1`.
<a id="v90-g5e4-run2-20261110"></a>
## v90 E4 capture run 2 (2026-11-10 23:51, **valid: two snapshots, zero drops**)

Log [71,916 bytes `33874d15…`](diagnostics/CharacterPanel-g5e4-capture-run2-20261110-2351.log), zero `[E]`. Window 23:51:20.070 to 23:51:40.076, `lines=93`.

**Criteria**: S1 exactly two snapshots (frames 77 and 322, one per command edge); S2 both at `n=116` with the same `pose-local=0x2b613316010`; S3 232 `track=` rows = 2 x 116 x 10 components, no truncation; S4 both `anchor-delta-frames=1`; S5 `snapshot-dropped=0 clock-dropped=0 line-dropped=0`; S6 `clocks=105`. Close row: `snapshots=2 clocks=105 capture-lines=347`.

**Content**: snapshot 1 carries `1HM_Equip.hkx 0.0927` and `MT_Idle 3.3327`; snapshot 2 carries `1HM_Unequip.hkx 0.0935`, `MLh_Idle 1.3393`, `1HM_Idle 1.3393`, `SCAR_1hmReadyDummy 3.8423`. Every clip row is `speed=1.000 enforced=0.0000`.

**Semantic gap found while reading (v3 proposal, not implemented)**: the two anchors are the *command* edges (`0->10`, `1->12`), so each snapshot shows the **start** of the transition (`1HM_Equip` at 0.09 s), not the settled state. The E3 ledger pairs *two* endpoints per input - the candidate's `step=0` (state 10/12) and its settled step (state 1/0) - so covering both ends of each input needs four anchors: `0->10`, `10->1`, `1->12`, `12->0`. Four fits the eight-slot budget, and the pose comparison (gate 3) needs the settled pose, not only the command-edge pose.
<a id="v91-g5e4-anchor-v3-2026-11-10"></a>
## v91 G5-E4 anchor v3 (2026-11-10, built and **deployed, capture rerun next**)

**Change** (committed `a44b3e932a`, clean tree): anchors now cover the four `currentDefaultState` edges that bracket both inputs - `0->10` (equip starts), `10->1` (equip settled), `1->12` (unequip starts), `12->0` (unequip settled). v2 anchored only on the command edges, so each snapshot froze the transition's first frame (`1HM_Equip` at 0.09 s) and the pose comparison would have had no settled source pose at all; four anchors still fit the eight-slot budget.

**Offline**: the capture case covers the four edges, the case-varied name and four non-edges (`0->1`, `10->12`, `1->0`, `12->10`); 5 capture cases plus the existing 40 pass under `cl /W4 /WX`; Release exits 0.

**Identity**: `CharacterPanel-scenegraph-v91-g5e4-anchor-v3-a44b3e932a-a44b3e932a-cl94faaed0c6-20261110T155336Z`, DLL 1,830,400 bytes SHA-256 `66776f5e99f952c6dc77ceb600902978281fc18d2aeb847cb49df65bbf65c5e9`, PDB 49,549,312 bytes SHA-256 `a410ec385f67a191df7a91e635bbaa1caa91d2110c1a5920390778a9f65b42fc`, CodeView age 443.

**Deployed 2026-11-11 00:0x**: the v90 trio was backed up to `dist/deploy-backup-20261110-v90-v91pre/`, then the v91 DLL/PDB were installed with destination-hash comparison and the E4 run INI `8864075e…` kept as-is. **Next**: rerun the F7 capture; A valid window reads `snapshots=4`, zero drops, and four blocks at `anchor-delta-frames=1`: equip start (`1HM_Equip` ~0.09 s), equip settled (`1HM_Idle` moving), unequip start (`1HM_Unequip` ~0.09 s), unequip settled.
<a id="v91-g5e4-run3-20261111"></a>
## v91 E4 capture run 3 (2026-11-11 00:17, **valid: four snapshots, zero drops**)

Log [113,108 bytes `224b7e0e…`](diagnostics/CharacterPanel-g5e4-capture-run3-20261111-0017.log), zero `[E]`. Window 00:17:43.697 to 00:18:03.711, `lines=101`; `window-closed … snapshots=4 clocks=88 capture-lines=572 snapshot-dropped=0 clock-dropped=0 line-dropped=0`.

**Four snapshots, each at `n=116`, the same `pose-local=0x2ce135fa010` and `anchor-delta-frames=1`** (464 track rows = 4 x 116):

| block | frame | clip table | edge |
| --- | --- | --- | --- |
| 1 | 156 | `1HM_Equip 0.1027`, `MT_Idle 1.5127` | equip start (`0->10`) |
| 2 | 209 | `1HM_Equip 1.0667`, `MLh_Idle/1HM_Idle/SCAR 0.1022` | equip settled (`10->1`) |
| 3 | 504 | `1HM_Unequip 0.1108`, idles `4.6535` | unequip start (`1->12`) |
| 4 | 565 | `1HM_Unequip 1.3517`, `MT_Idle 0.0817` | unequip settled (`12->0`) |

All clip rows read `speed=1.000 enforced=0.0000`. **E4 now has a qualified source pose at both endpoints of both inputs**, which is what the pose comparison needs; the pairing itself stays with the [E3 ledger](independent-behavior-graph.md#c-g5-e3-v2).
<a id="v91-g5e4-e2c-source-20261111"></a>
## E2-C source-side attempt from run 3 (2026-11-11, **not computable: the clock rows lack lifetimes and a step basis**)

The 88 `clock-sample` rows of [run 3](diagnostics/CharacterPanel-g5e4-capture-run3-20261111-0017.log) were decoded per clip (first/last `localTime` against the sample frames). The naive rate is not the pre-registered 1.000: `1HM_Idle`/`MLh_Idle` read 0.918, `1HM_Equip` 1.06, `1HM_Unequip` 1.24, `SCAR_1hmReadyDummy` 0.127, `MT_Idle` 0.131, and `MT_WalkForward`/`MT_TurnRight360` are single-digit-sample blips.

**This is a defect of the row, not a clock finding.** Two independent reasons:

1. **No lifetime identity**: a clip can leave the active list and come back with `localTime` reset (`MT_Idle` appears at frames 10..880 but with resets between), and the row has no `-` gap marker, so first-to-last mixes separate lifetimes.
2. **No step basis**: `frame` is the timeline's post-UI sample counter, not the engine's animation step. Between two samples 10 UI frames apart the clip does not necessarily advance 10/60 s, so dividing by frames assumes a rate the instrument never measured.

**Consequence**: E2-C's source half stays **blocked**, now with a precise reason instead of a generic "no instrument". The candidate half (from `clip-steps`, which *does* carry per-step deltas, `-` gaps and `first`) is unaffected and still stands at 1.000x.

**Minimal fix for a future revision**: make the source clock row carry the same three things the candidate's `clip-steps` already carries - a per-clip lifetime key, a `-` marker for absence, and a delta expressed in engine steps rather than UI frames (or record the step counter alongside `frame`). No pose change is needed; the four pose snapshots are unaffected.
<a id="v92-g5e2c-ms-2026-11-10"></a>
## v92 G5-E2-C clock-row time base (2026-11-10, built and **deployed, clock run next**)

**Change** (committed `0ebe565ed1`, clean tree): `clock-sample` now carries `ms=<elapsed since arm>`. The 2026-11-11 attempt divided `localTime` deltas by UI frames and got 0.918 / 0.131, which is not a clock finding - the UI sample cadence is not the engine's step cadence. With a wall-clock stamp the source-side rate becomes `sum(dt) / (delta_ms/1000)` per clip lifetime, and a lifetime can be segmented offline (a clip that disappears and returns resets `localTime` while `ms` keeps increasing). The first attempt at this patch failed `/WX` on line 371 only because the replacement had mixed CRLF/space indentation and split the format arguments; redone with exact CRLF text it builds clean with no warnings.

**Identity**: `CharacterPanel-scenegraph-v92-g5e2c-ms-0ebe565ed1-0ebe565ed1-cl94faaed0c6-20261110T162207Z`, DLL 1,830,400 bytes SHA-256 `fe697ba91ffdd36c0eccd62c4a458405bbab946702a27327140e8ce72d8bcb38`, PDB 49,557,504 bytes SHA-256 `f57673ce1a618203e4c278d70138793cc0fd03731bbca88c8256cab8a1e11914`.

**Deployed 2026-11-11 00:2x**: the v91 trio was backed up to `dist/deploy-backup-20261111-v91-v92pre/`, the v92 DLL/PDB installed with destination-hash comparison, the E4 run INI `8864075e…` kept as-is. **Next**: rerun one F7 capture; the new `ms=` field plus the existing clip times then give the source-side rate and lifetimes, closing E2-C's source half alongside the four pose snapshots.
<a id="v92-g5e2c-run1-20261111"></a>
## v92 E2-C source clock run 1 (2026-11-11 00:26, **rate computable: 1.001x on continuous clips**)

Log [124,353 bytes `65a6fab9…`](diagnostics/CharacterPanel-g5e2c-clock-run1-20261111-0026.log), zero `[E]`. Window closed with `snapshots=4 clocks=100 capture-lines=584`, zero drops - the four E4 snapshots reproduced (`n=116`, one pointer, `anchor-delta-frames=1`).

**Clock rows now carry `ms`** (182..19,923). Decoding `sum(dt) x 60` against `delta_ms` per clip, counting only non-decreasing consecutive samples:

| clip | samples | resets | span ms | frames | rate |
| --- | --- | --- | --- | --- | --- |
| `1HM_Idle.hkx` | 32 | 1 | 5,703 | 342.5 | **1.001** |
| `MLh_Idle.hkx` | 32 | 1 | 5,703 | 342.5 | **1.001** |
| `SCAR_1hmReadyDummy.hkx` | 32 | 0 | 5,892 | 353.9 | **1.001** |
| `1HM_Unequip.hkx` | 8 | 0 | 1,322 | 79.2 | **0.999** |
| `1HM_Equip.hkx` | 7 | 0 | 1,132 | 56.0 | 0.825 |
| `MT_Idle.HKX` | 42 | 6 | 8,365 | 415.8 | 0.828 |
| `MT_RunForward` / `MT_TurnLeft60` | 14 | 3 / 6 | 3,430 / 2,337 | 82.7 / 65.1 | 0.402 / 0.464 |

**Reading**: the wall-clock basis fixes what the frame-based attempt could not - continuously playing clips land on **1.001x**, and `1HM_Unequip` on 0.999x, matching the candidate side. The sub-1.0 rows are **decode artefacts, not clock findings**: (a) `1HM_Equip` is single-play, so its row includes the hold-after-end tail (the same advance-window rule the candidate ledger uses for T4); (b) `MT_*` locomotion clips reset `localTime` mid-window (6 resets for `MT_Idle`), and the current decoder mixes the segments.

**Consequence**: E2-C's source half is no longer blocked by instrumentation. Two **decode rules** must be pre-registered before any verdict: exclude the post-end hold window for single-play clips, and segment a lifetime at every `localTime` reset (a decrease) rather than summing across it. No code change is needed for either.

<a id="g5-calibration-a-20261111"></a>
## G5 offline calibration A (2026-11-11, completed offline; native compatibility unverified)

The [canonical result](independent-behavior-graph.md#c-g5-cal-a-run1-20261111) covers exactly the two fixed analytic/sign pairs. Shared [capture/formatter](../src/animation/behavior_graph/pose_capture_policy.h), [capture executable](../tests/pose_calibration_capture.cpp) and [Python analyzer](../tools/calibration/calibrate_pose.py) use standard libraries only. This standalone 0x30 aligned carrier proves no native SDK/ABI, generation or lifetime property. K1-K6, native B, time calibration and G5 remain NOT_READY.

From the repository root, in the pinned VS 2022 x64 developer environment:

```powershell
cmd /d /s /c 'call "D:\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.44.35207 && cl /nologo /std:c++latest /EHsc /W4 /WX /utf-8 /I src tests\pose_calibration_capture.cpp /Fo:build\g5-calibration-a-20261111\pose_calibration_capture.obj /Fe:build\g5-calibration-a-20261111\pose_calibration_capture.exe'
python tools/calibration/calibrate_pose.py --capture build/g5-calibration-a-20261111/pose_calibration_capture.exe --output docs/diagnostics/g5-calibration-a-20261111
```

Create `build/g5-calibration-a-20261111` before compilation on a new checkout. The output directory is retained: a subsequent batch requires `--reason '<registered reason>'`; the [execution record](diagnostics/g5-calibration-a-20261111/execution.md#actual-commands-and-exits) preserves the exact reasoned second command. The current [attempt-002 report](diagnostics/g5-calibration-a-20261111/attempt-002/result.md), [plan](diagnostics/g5-calibration-a-20261111/attempt-002/plan.json), [manifest](diagnostics/g5-calibration-a-20261111/attempt-002/manifest.json) and [metrics](diagnostics/g5-calibration-a-20261111/attempt-002/metrics.json) retain all three raw round trips and source hashes; the [first valid batch](diagnostics/g5-calibration-a-20261111/result.md) remains intact. The second batch follows only a runner evidence-finalization review repair, with unchanged fixtures/numerics. Each batch separately records 12/12 rows, 120/120 components and zero missing/dropped/truncated rows.

**Actual exits**: focused compile 0 ([output](diagnostics/g5-calibration-a-20261111/verification/compile.txt)); each analysis 0; all six capture subprocesses 0 with empty stderr. Compiler header `_MSC_FULL_VER=194435229` (19.44.35229), STL 143/update 202503; developer prompt v17.14.42, toolset directory 14.44.35207, Python 3.12.10. Raw bits/text repeat exactly; scoped representation and arithmetic results are in the canonical report. This is two cases repeated by the research contract, not a broader test suite.

The required local compatibility attempt used existing cached dependencies without fetching:

```powershell
cmake -S . -B build -DVCPKG_MANIFEST_INSTALL=OFF
cmake --build --preset Release --parallel 2
cmake --build --preset Release --parallel 2 -- /p:_LatestWindowsTargetPlatformVersion=10.0.26100.0
```

Offline configure exits 0 ([output](diagnostics/g5-calibration-a-20261111/verification/compatibility-configure.txt), existing skip-install warning). The [required build](diagnostics/g5-calibration-a-20261111/verification/compatibility-build.txt) exits 1 at `GetLatestSDKTargetPlatformVersion`; the one [explicit installed-SDK retry](diagnostics/g5-calibration-a-20261111/verification/compatibility-build-sdk-pin.txt) exits 1 at `GetPlatformSDKLocation`. Both deny access to `C:\Users\lhq49\AppData\Local\Microsoft SDKs`, before production compilation. **Production-caller compatibility is UNVERIFIED.** CMake 4.1.0/MSBuild 17.14.60, VS 2022/v143 remain pinned; no permission/toolchain/dependency expansion was attempted.

The old cache label `behavior-graph-v46-retained-copy-ledger-20261029` was not changed. Generated metadata is local only; no new DLL/runtime identity is qualified, and there was no game launch, deployment, staging, commit or push. The recorded v92 install remains unverified by this offline work.

The [bounded final review](diagnostics/g5-calibration-a-20261111/execution.md#final-static-review) checks local links/anchors, named symbols, exact prior track text, retained hashes, scope/whitespace and unchanged user/Git state; `git diff --check` passes. The diagnostic's initial default-codepage decoding failure and its explicit-UTF-8 correction are retained separately from the successful calibration runs.

<a id="g5-cal-d1-run1-20261111"></a>
## G5 CAL D1 run 1 (2026-11-11 22:46, **D1 negative**)

**Artifact**: [log](diagnostics/CharacterPanel-g5cal-d1-run1-20261111-2246.log) 97,027 bytes SHA-256 `4e48cd5c949851e54d03907bccc4af327c896e712340a14fc687c35a58c7be6c`; v92 DLL/PDB unchanged; D1 run profile `98ba7a30…7d52a0`. One window, zero `[E]`, no crash, `post-drive source-drift=none`, `unequip-done steps=120`.

**Readings**: `clip-ref step=0` is still `Animations\H2H_Equip.hkx` (`binding-index=11046`), and `clip-steps` keeps the same `.C...F...` H2H transition; the settled stack from step 49 is `H2H_Idle`+`1HM_Idle`+`SCAR_1hmReadyDummy`, and the unequip returns `12→0` at step 21. `CANDIDATE UNEQUIP` logs `rh=0` on 121/121 steps. The product path records `ANIMATION ... goal=non-combat-idle family=1h ... drawn=true` and OAR resolves `Smooth Moveset - 1hm`, so the actor's real equipment was one-handed. `load-bindings` reports source and candidate sharing one 15,203-binding set.

**Verdict**: **D1 fails** — real equipment context alone did not make the candidate select `1HM_Equip`; it still follows its own empty-hand initial state. The binding indices differ from C run 1 (`H2H_Equip` 11046 vs 11040, `SCAR` 15075 vs 15076), so cross-run resource identity remains open (K1). The next candidate is D2 pre-event priming of `iMagicEquipped`/`iRightHandEquipped`/`iLeftHandEquipped` before `WeapEquip`; it needs a separate instrument scope and review. K1/K2 remain NOT_READY; no tolerance is produced.

<a id="v93-g5cal-d2-equip-prime-20261111"></a>
## v93 G5-CAL D2 equip prime (2026-11-11, built and deployed; **not run**)

**Change** (committed `5ba89b4` + `7e878cc`, clean tree): the experiment gains `[Experiment] CandidateEquipPrime=false` (requires `IndependentGraph=inject`). When on, it writes the source-observed equipment words `iMagicEquipped=1`, `iRightHandEquipped=1`, `iLeftHandEquipped=9` through the candidate graph's typed setters **before** the `WeapEquip` dispatch; a missing/unsupported/failed write logs `phase=equip-prime` and skips the event. The fixed table lives in [candidate_equip_prime_policy.h](../src/animation/behavior_graph/candidate_equip_prime_policy.h); no new detour, no source write, no product-path change. The setting is logged at load.

**Offline**: `behavior_graph_equip_prime_test` checks the three names, values and uniqueness — 3/3 cases pass under `/std:c++latest /EHsc /W4 /WX`; object/executable are retained under `build/g5-cal-d2-20261111/`.

**Build**: `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v93-g5cal-d2-equip-prime`, then `cmake --build --preset Release --parallel 2`; configure/build exit 0, only the pre-existing D9025 `/Ob2`→`/Ob3` warnings. The required build needed the sandbox-escalated MSBuild path because the user-local `Microsoft SDKs` directory is denied inside the sandbox. Identity `CharacterPanel-scenegraph-v93-g5cal-d2-equip-prime-7e878cc04a-cl94faaed0c6-20261111T150314Z`; DLL 1,835,520 bytes SHA-256 `638e562f…ef0ac05`; PDB 49,614,848 bytes SHA-256 `0b75c57f…45d073f`.

**Deployed 2026-11-11**: the installed v92 + D1 trio was backed up hash-verified to `dist/deploy-backup-20261111-v92-v93pre/` (DLL `fe697ba9…8bcb38`, PDB `f57673ce…11914`, INI `98ba7a30…7d52a0`); v93 DLL `638e562f…ef0ac05`, PDB `0b75c57f…45d073f` and the D2 profile `dist/CharacterPanel-g5cal-d2-candidate.ini` (`842ed93c…0bf3df`, `CandidateEquipPrime=true`) were copied with destination-hash comparison. The installed DLL contains the v93 identity string, and the installed INI reads `inject / CandidateEquipPrime=true / CandidateUnequipProbe=true / OarContextWatch=true / SourceTimeline=false / SamplingLiveness=off`. The D2 run followed; see the next section.

<a id="g5-cal-d2-run1-20261111"></a>
## G5 CAL D2 run 1 (2026-11-11 23:07, **D2 negative**)

**Artifact**: [log](diagnostics/CharacterPanel-g5cal-d2-run1-20261111-2307.log) 97,402 bytes SHA-256 `147bba2a9a58dcc088af415821deec15ec7b1bdd9df056c76befc33f341e92fd`; v93 DLL/PDB; D2 profile `842ed93c…0bf3df`. One window, zero `[E]`, no crash, `post-drive source-drift=none`, `unequip-done steps=120`.

**Readings**: the three pre-event writes all succeeded — `iMagicEquipped`(117) `value=1 readback=1`, `iRightHandEquipped`(179) `1/1`, `iLeftHandEquipped`(180) `9/9`, summary `outcome=ready` — and `WeapEquip`(2) was dispatched. The candidate still selected `Animations\H2H_Equip.hkx` at step 0 (`binding-index=11045`), kept the H2H transition, and logged `rh=1` on all 121 unequip steps; `default` still went `10→1` and `12→0`. `load-bindings` again reported source/candidate sharing one 15,203-binding set; the binding indices differ from D1 and C run 1 (`H2H_Equip` 11045/11046/11040, `SCAR` 15072/15075/15076), so cross-run resource identity remains open.

**Verdict**: **D2 fails** — the three equipment words are written and persist, but they are not sufficient to select the 1HM branch. The static dump shows `0_Master`'s `root/Root/mg` manual selector is bound to `iRightHandType`(35) (`0_master_v2.txt` L8687), with `iLeftHandType`(60) on the next level; `weapequip.hkx` contains both `1HM_Equip` and `H2H_Equip` under the right-hand force-equip branch. The next step is D3: capture the source's `iRightHandType`/`iLeftHandType`/`Is1HM`/`i1HMState` on a real 1H equip edge with a read-only source probe, then decide whether `iRightHandType` alone is the missing input. No further blind writes; K1/K2 remain NOT_READY.

**D3 source probe deployed 2026-11-11**: the v93 + D2 trio was backed up hash-verified to `dist/deploy-backup-20261111-v93d2-v93d3pre/` (DLL `638e562f…ef0ac05`, PDB `0b75c57f…45d073f`, INI `842ed93c…0bf3df`); only `CharacterPanel.ini` was replaced with `dist/CharacterPanel-g5cal-d3-source-probe.ini` (11,183 B, SHA-256 `4c7ad794…13b0400`). DLL/PDB are unchanged v93. Installed keys read `IndependentGraph=off`, `SourceTimeline=on`, `SourceTimelineGraph=DefaultFemale`, `SourceTransientWatch=true`, `SourcePoseCapture=false`, `SourceEventCapture=off`, `SourceWriteCapture=false`, `SamplingLiveness=off`. **No run yet**.

<a id="g5-cal-d3-run1-20261111"></a>
## G5 CAL D3 source probe run 1 (2026-11-11 23:19, **initial values not covered**)

**Artifact**: [log](diagnostics/CharacterPanel-g5cal-d3-run1-20261111-2319.log) 21,605 bytes SHA-256 `0cbe40c3945952d6f431154be8e63848f1026907543e180276b54c37052b9b71`; v93 DLL/PDB; D3 source probe `4c7ad794…13b0400`. One window, zero `[E]`, `window-closed reason=expired lines=166`, `snapshots=0 clocks=0`.

**Readings**: the pinned graph was `DefaultFemale` 652 words / 106 nodes with `selector='DefaultFemale' origin=selector` and `mode=transient`. The equip sequence reproduced the R run: `IsEquipping 0→1` + `currentDefaultState 0→10` at 35.389; `iMagicEquipped 0→1`, `iRightHandEquipped 0→1`, `iLeftHandEquipped 0→9` at 35.886; `iState 0→9` + `10→1` at 36.437; the unequip `1→12` at 43.009 and `12→0` at 44.262. **No `iRightHandType`(35), `iLeftHandType`(60), `Is1HM`(76) or `i1HMState`(77) transient row appeared**, so this run cannot say whether they were 0 or 1 at window open — transient mode logs changes only.

**Verdict**: the phase capture is valid but the D3 question is **not covered**. D3 v2 should add one read-only `window-open` probe that reads those four values directly, then decide the next candidate prime. K1/K2 remain NOT_READY; no tolerance.

<a id="v94-g5cal-d3-window-probe-20261111"></a>
## v94 G5-CAL D3 window-open probe (2026-11-11, built and deployed; **not run**)

**Change** (committed `20035ab`, clean tree): `source_timeline.cpp` reads `iRightHandType`(35), `iLeftHandType`(60), `Is1HM`(76) and `i1HMState`(77) once at `window-open` when `SourceTransientWatch=true`, emitting one `SOURCE TIMELINE probe actor=... values='...'` line. The fixed name table is in [source_timeline_probe_policy.h](../src/animation/behavior_graph/source_timeline_probe_policy.h); the probe is read-only, adds no detour, writes nothing, and does not consume the 800-line event budget. The line includes `missing` for any name the graph does not expose.

**Offline**: `source_timeline_probe_test` checks the four names and uniqueness — 2/2 cases pass under `/std:c++latest /EHsc /W4 /WX`; object/executable are under `build/g5-cal-d3v2-20261111/`.

**Build**: `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v94-g5cal-d3-window-probe`, then `cmake --build --preset Release --parallel 2`; configure/build exit 0, only the pre-existing D9025 `/Ob2`→`/Ob3` warnings. Identity `CharacterPanel-scenegraph-v94-g5cal-d3-window-probe-20035abe4a-cl94faaed0c6-20261111T152720Z`; DLL 1,837,056 bytes SHA-256 `1c3b67ab…6018372`; PDB 49,631,232 bytes SHA-256 `0fc936bb…c886033`.

**Deployed 2026-11-11**: the v93 + D3 trio was backed up hash-verified to `dist/deploy-backup-20261111-v93d3-v94pre/` (DLL `638e562f…ef0ac05`, PDB `0b75c57f…45d073f`, INI `4c7ad794…13b0400`); v94 DLL `1c3b67ab…6018372` and PDB `0fc936bb…c886033` were copied with destination-hash comparison. The INI was left unchanged (`SourceTransientWatch=true`), and the installed DLL contains the v94 identity string. The D3 v2 run followed; see the next section.

<a id="g5-cal-d3v2-run1-20261111"></a>
## G5 CAL D3 v2 initial-value run 1 (2026-11-11 23:31, **hit**)

**Artifact**: [log](diagnostics/CharacterPanel-g5cal-d3v2-run1-20261111-2331.log) 16,263 bytes SHA-256 `906e470767b3e9e90a5c284bba7793df28277482a91ba56ff69e409e950697d2`; v94 DLL/PDB; D3 probe `4c7ad794…13b0400`. One window, zero `[E]`, `window-closed reason=expired lines=98`.

**Reading**: the new `window-open` row read `iRightHandType=1 iLeftHandType=9 Is1HM=0 i1HMState=0` on `DefaultFemale` 652/106 (`mode=transient`). The equip/unequip sequence reproduced the R run (`IsEquipping 0→1`, `currentDefaultState 0→10`, `iRightHandEquipped 0→1`, `iLeftHandEquipped 0→9`, `iState 0→9`, `10→1`, then `1→12`, `9→0`, `12→0`).

**Verdict**: the missing branch words are now identified as `iRightHandType=1` and `iLeftHandType=9`; the candidate's authored defaults are 0/0, and D2 only wrote the three `*Equipped` words. The next step is a D3 candidate pre-event prime of these two branch words (values captured, not guessed), then check `clip-ref step=0` for `1HM_Equip`. K1/K2 remain NOT_READY; no tolerance.

<a id="v95-g5cal-d3-candidate-prime-20261111"></a>
## v95 G5-CAL D3 candidate prime (2026-11-11, built and deployed; **not run**)

**Change** (committed `381ba2e`, clean tree): `[Experiment] CandidateEquipPrimeBranch=false` (requires `CandidateEquipPrime=true` and `IndependentGraph=inject`) adds a pre-event write of the source branch words `iRightHandType=1`, `iLeftHandType=9` after the D2 three-word prime. The branch table lives in [candidate_equip_prime_policy.h](../src/animation/behavior_graph/candidate_equip_prime_policy.h); D2's three-word profile is unchanged when the branch key is off. Any missing/unsupported/failed write logs `phase=equip-prime` and skips the event.

**Offline**: `behavior_graph_equip_prime_test` checks the three D2 names, the two D3 branch names, uniqueness across both tables and the captured values — 4/4 cases pass under `/std:c++latest /EHsc /W4 /WX`.

**Build**: `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v95-g5cal-d3-candidate-prime`, then `cmake --build --preset Release --parallel 2`; configure/build exit 0, only the pre-existing D9025 warnings. Identity `CharacterPanel-scenegraph-v95-g5cal-d3-candidate-prime-381ba2ed3a-cl94faaed0c6-20261111T153804Z`; DLL 1,837,568 bytes SHA-256 `f8e2e386…81a8ee0`; PDB 49,639,424 bytes SHA-256 `eaa57847…3efddd5c`.

**Deployed 2026-11-11**: the v94 + D3 source-probe trio was backed up hash-verified to `dist/deploy-backup-20261111-v94d3-v95pre/` (DLL `1c3b67ab…6018372`, PDB `0fc936bb…c886033`, INI `4c7ad794…13b0400`); v95 DLL `f8e2e386…81a8ee0`, PDB `eaa57847…3efddd5c` and the D3 candidate profile `dist/CharacterPanel-g5cal-d3-candidate-prime.ini` (10,721 B, SHA-256 `84e45be3…6852ab`) were copied with destination-hash comparison. Installed keys read `inject / CandidateEquipPrime=true / CandidateEquipPrimeBranch=true / CandidateUnequipProbe=true / OarContextWatch=true / SourceTimeline=false / SamplingLiveness=off`; the DLL contains the v95 identity string. The D3 candidate run followed; see the next section.

<a id="g5-cal-d3-candidate-run1-20261111"></a>
## G5 CAL D3 candidate run 1 (2026-11-11 23:42, **clip-family PASS; unequip completion open**)

**Artifact**: [log](diagnostics/CharacterPanel-g5cal-d3-candidate-run1-20261111-2342.log) 97,512 bytes SHA-256 `26c365d65cd87786de450ea917c94fa3ba7710f033d3130dc2a4c374b00a2eb7`; v95 DLL/PDB; D3 candidate profile `84e45be3…6852ab`. One window, zero `[E]`, `source-drift=none`.

**Readings**: all five pre-event writes succeeded (`iMagicEquipped` 1/1, `iRightHandEquipped` 1/1, `iLeftHandEquipped` 9/9, `iRightHandType` 1/1, `iLeftHandType` 9/9, `outcome=ready`) and `WeapEquip` was dispatched. The candidate selected `1HM_Equip` at step 0 (`binding-index=22`, duration 1.4333), reached `iState=9` at step 86, settled at `target-step=86 settled-step=100 baseline-nodes=122`, and selected `1HM_Unequip` at step 120 (`binding-index=75`, duration 2.0, `localTime=1.9833`). The H2H clips are gone. The unequip did not return to `default=0` inside the 120-step window because the 2.0 s clip is one frame short; that is a coverage/completion gap, not a clip-selection failure.

**Verdict**: **K2-C3 positive** for the frozen 1H + left-hand-9 loadout: the five-word pre-event prime changes the candidate from H2H to the 1HM family on both equip and unequip. K1 and K2-C1/C2/C4, K3–K6 and B3/B4 remain open. The next 1HM unequip run must pre-register at least 121 advance steps (or a completion-event cutoff) before judging `12→0`; no tolerance is produced.


<a id="v96-g5-observation-v2-20261112"></a>
## v96 G5 observation v2 (2026-11-12, offline verified; native pending)

**Result**: [C-G5-OBS v2](independent-behavior-graph.md#c-g5-observation-v2-20261112) replaces the ambiguous clip-step characters with exact binary32 traces, moves checkpoints after Generate, separates equip/unequip histories and uses a fixed 120 equip / at-most-180 unequip budget. Only observed state 12-to-0 completes unequip; timeout and invalid are distinct. This build is local only, not deployed or game-run.

**Focused offline verification**: [behavior_graph_observation_test.cpp](../tests/behavior_graph_observation_test.cpp) uses production `drive_graph_step`, `SegmentObservation` and `ClipClockHistory`. Exactly two coherent scenarios run: A covers Generate gating, separate counters/histories, fractional/+23/negative clocks, absence/reappearance, same-leaf instance distinction, old +23=`N` collision and delayed scripted completion at 123; B holds state 12 through 180 and times out without any completion. The initial strict compile exited 2 on an unsigned optional/literal comparison; the `123u` correction compiled cleanly (exit 0) and both scenarios exited 0. [All outputs](diagnostics/g5-observation-v2-20261112/result.md) are retained. No historical suite, matrix or offline-control-A rerun was performed.

Commands from the repository root (normal host permissions, no elevation/network/dependency install):

```powershell
cmd /d /s /c 'call "D:\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.44.35207 && cl /nologo /std:c++latest /EHsc /W4 /WX /utf-8 /I src tests\behavior_graph_observation_test.cpp /Fo:build\g5-observation-v2-20261112\behavior_graph_observation_test.obj /Fe:build\g5-observation-v2-20261112\behavior_graph_observation_test.exe'
& build/g5-observation-v2-20261112/behavior_graph_observation_test.exe
$env:VCPKG_ROOT='D:\Microsoft Visual Studio\2022\Community\VC\vcpkg'
cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v96-g5cal-observation-v2 -DVCPKG_MANIFEST_INSTALL=OFF
cmake --build --preset Release --parallel 2
```

**Release**: configure/build both exit 0, using existing VS 2022/v143 14.44.35207, Windows SDK 10.0.26100.0, `x64-windows-static-md` and disconnected FetchContent; no dependency changed. Configure retains the existing `CMAKE_SKIP_INSTALL_RULES` note, build the existing D9025 `/Ob2` to `/Ob3` notices. Identity `CharacterPanel-scenegraph-v96-g5cal-observation-v2-dfd37acc16+dirty-cl94faaed0c6-20261112T102128Z`; full baseline HEAD `dfd37acc166f2ca8dbc40ff1ac94fb54ad095626` plus the approved uncommitted changes. The complete source/build/package identities and raw-byte hashes are in [manifest.json](diagnostics/g5-observation-v2-20261112/manifest.json).

**Local absence**: this v96 package is not present in the current checkout (nor are its `build/Release` copies); the [v96a rebuild below](#v96a-g5-observation-v2a-20261112) is the local equivalent and preserves the same source hashes.

| Matching local file | Bytes | SHA-256 |
| --- | ---: | --- |
| [CharacterPanel.dll](../dist/g5-observation-v2-20261112/CharacterPanel.dll) | 1849856 | `c90df26cf8fc1f2ef5ed1f87edf6ba5e7fc989a52301c591a8ddd8b95c6bd745` |
| [CharacterPanel.pdb](../dist/g5-observation-v2-20261112/CharacterPanel.pdb) | 38907904 | `90c8eab2b2c0f85b1c4217143f878c1f18daa513d59a1d0680129f17b6a5203f` |
| [CharacterPanel.ini](../dist/g5-observation-v2-20261112/CharacterPanel.ini) | 11710 | `49dc98558078cfb6c7914e4483b3cff5a1bba889378cd551aab336890b21746c` |

The DLL/PDB copies hash-match `build/Release`. The UTF-8/no-BOM manual INI derives from the repository sample with exactly seven value overrides; sample defaults remain unchanged. [MANUAL.md](../dist/g5-observation-v2-20261112/MANUAL.md) keeps clip family, native completion, clock semantics, independent control B, B3/B4, input/resource identity and pose equivalence separate. All actual game validation remains user-owned and pending; installed files were not touched.

**Historical clarification**: earlier dated “one frame short”/“not run” entries above keep their historical provenance. Current D1/D2 negative and D3 clip-family results are in the [D1-to-D3 record](independent-behavior-graph.md#status-20261111-d3-session); a one-extra-frame native fix and five-word minimality/writer roles remain unproven. v96 does not requalify the dated offline A source hashes or close G5.


<a id="v96a-g5-observation-v2a-20261112"></a>
## v96a G5 observation v2a local rebuild (2026-11-12, offline verified; native pending)

**Why rebuilt**: the v96 package and its `build/Release` copies were not present in this checkout (the installed trio remained v95). v96a rebuilds the same committed observation-v2 source at `f39ffa8b36b691b9968064ee0a2a59a67a87578d` with a clean tree. The four source hashes match the v96 manifest; only the identity stamp and binary hashes differ. [Rebuild result and boundaries](diagnostics/g5-observation-v2a-20261112/result.md), [manifest](diagnostics/g5-observation-v2a-20261112/manifest.json), [manual package](../dist/g5-observation-v2a-20261112/MANUAL.md).

**Commands** (this host uses `C:\Program Files\Microsoft Visual Studio\2022\Community` and `C:\env\vcpkg`):

```powershell
cmd /d /s /c 'call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.44.35207 && cl /nologo /std:c++latest /EHsc /W4 /WX /utf-8 /I src tests\behavior_graph_observation_test.cpp /Fo:build\g5-observation-v2a-20261112\behavior_graph_observation_test.obj /Fe:build\g5-observation-v2a-20261112\behavior_graph_observation_test.exe'
& build/g5-observation-v2a-20261112/behavior_graph_observation_test.exe
cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v96a-g5cal-observation-v2 -DVCPKG_MANIFEST_INSTALL=OFF
cmake --build --preset Release --parallel 2
```

**Verification**: strict compile exit 0; both scenarios exit 0 (A equip=120 / unequip=123, B timeout=180); configure exit 0 with the existing `CMAKE_SKIP_INSTALL_RULES` warning; build exit 0 with only the existing D9025 `/Ob2`→`/Ob3` notices. The first MSBuild attempt was blocked inside the command sandbox while querying the user SDK directory; the identical build outside the sandbox exited 0, with no source change. Identity `CharacterPanel-scenegraph-v96a-g5cal-observation-v2-f39ffa8b36-cl94faaed0c6-20261112T134517Z`; the string is embedded in the DLL and matches `build/src/plugin.h`.

| Matching local file | Bytes | SHA-256 |
| --- | ---: | --- |
| [CharacterPanel.dll](../dist/g5-observation-v2a-20261112/CharacterPanel.dll) | 1850368 | `2c5112ae571b30a84fc089d1122ee9fa6201914974e04b6beca3e0d32eab33f5` |
| [CharacterPanel.pdb](../dist/g5-observation-v2a-20261112/CharacterPanel.pdb) | 50016256 | `e7803453ef7436bf7b702a7237c2c309fca4b8c7256bcf5cfb1a6e8ef1814cf8` |
| [CharacterPanel.ini](../dist/g5-observation-v2a-20261112/CharacterPanel.ini) | 11703 | `f41990d2f82533efb35e8f68e4b40855656f09a08558734120d446bb4b7e90c` |

The DLL/PDB copies hash-match `build/Release`; the UTF-8/no-BOM INI has exactly the seven v96 overrides and no other value changes. At build time this was not deployed; it was deployed later the same day (see below), and no game run was made. Native clip family, state-12-to-0 completion, clock semantics, control B, B3/B4, source pairing, identity and pose equivalence all remain pending.


<a id="deploy-20261112-v96a"></a>
## Deployment 2026-11-12: v95 → v96a

**Deployed, not run.** The installed v95 trio was backed up and hash-verified to `dist/deploy-backup-20261112-v95-v96apre/`:

| Backup file | Bytes | SHA-256 |
| --- | ---: | --- |
| `CharacterPanel.dll` (v95) | 1837568 | `f8e2e386e26f2abf4a47d3b150555d68d30913ba38a6ec16d30ca9e3581a8ee0` |
| `CharacterPanel.pdb` (v95) | 49639424 | `eaa578472f17a68ff00f0c4c15c21aac680d706587d7c52a5348d7c43efddd5c` |
| `CharacterPanel.ini` (D3 candidate) | 10721 | `84e45be30e8fba5d0316f9a195754c26effb72226ba47d5dfa8afe7cbc6852ab` |

The [v96a package](../dist/g5-observation-v2a-20261112/MANUAL.md) was copied to `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\` with source and destination hash checks:

| Installed file | Bytes | SHA-256 |
| --- | ---: | --- |
| `CharacterPanel.dll` | 1850368 | `2c5112ae571b30a84fc089d1122ee9fa6201914974e04b6beca3e0d32eab33f5` |
| `CharacterPanel.pdb` | 50016256 | `e7803453ef7436bf7b702a7237c2c309fca4b8c7256bcf5cfb1a6e8ef1814cf8` |
| `CharacterPanel.ini` | 11703 | `f41990d2f82533efb35e8f68e4b40855656f09a08558734120d446bb4b7e90c` |

The installed DLL contains `CharacterPanel-scenegraph-v96a-g5cal-observation-v2-f39ffa8b36-cl94faaed0c6-20261112T134517Z`. Installed key readback: `IndependentGraph=inject`, `CandidateInputProbe=true`, `CandidateInputVariable=` (empty), `CandidateEquipPrime=true`, `CandidateEquipPrimeBranch=true`, `CandidateUnequipProbe=true`, `CandidateUnequipEvent=Unequip`, `OarContextWatch=false`, `SamplingLiveness=off`; `DisplayPose`, `DisplayStep` and all source instruments remain off. Skyrim was not running during the copy; MO2 was open. No game launch was made at deployment time; the subsequent first run is recorded below.


<a id="g5-cal-v96a-observation-v2-run1-20261112"></a>
## G5 CAL v96a observation v2 run 1 (2026-11-12 21:57, **clip-family + state-12-to-0 PASS**)

**Artifact**: v96a DLL `2c5112ae…eab33f5`, PDB `e7803453…1814cf8`, INI `f41990d2…bb04b7e90c`, identity `CharacterPanel-scenegraph-v96a-g5cal-observation-v2-f39ffa8b36-cl94faaed0c6-20261112T134517Z`. Archived log [CharacterPanel-g5cal-v96a-observation-v2-run1-20261112-2157.log](diagnostics/CharacterPanel-g5cal-v96a-observation-v2-run1-20261112-2157.log), 180,111 B, SHA-256 `d34994f43319e5e83f6f13162fad9d22ce6b47dfd4c64b1850eff705d7d17f6f`. One activation, one `WeapEquip` dispatch (id=2), one `Unequip` dispatch (id=144), one equip segment and one unequip segment; zero `[E]`, 15 unrelated `[W]` (studio lights/DAC preview), five `source-drift=none` lines.

**Readings**: five prime words `written` with readback `1/1/9/1/9` and `outcome=ready`. Equip: baseline `1HM_Equip` binding-index=22 duration 1.4333, 120/120 commanded at dt f32 `3c888889` (elapsed 2.0000001), `istate=9 default=1` from completed 87, segment-end `outcome=completed stop-reason=fixed-equip-budget active-state-seen=false last-state=1 completion-evidence=fixed-budget-only` — a fixed budget, not a completion. No `H2H_Equip`/`H2H_Unequip` anywhere.

Unequip: settle `target-step=87 settled-step=101`, baseline `default=12 istate=9`, `1HM_Unequip` binding-index=75 duration 2.0; completed 128 still `default=12`, completed 129 `default=0`; segment-end `outcome=completed stop-reason=state-12-to-0 active-state-seen=true first-return-zero=129 last-state=0 completion-evidence=state-12-to-0-only`. At the same point the clip reads `local-time=2 f32=40000000`, 99/99 tracks compared/agreed, `max-dpos=0.000009`, `max-drot=0.000006`. Coverage: equip 140 nodes/4 clips/6 traces/121 points; unequip 141/4/5/130; all overflow flags false, `name-invalid=false`.

**Verdict**: v96a reproduces the frozen-loadout clip-family result (`1HM_Equip` then `1HM_Unequip`) and closes the previous 1HM-unequip completion coverage gap: native state 12→0 at completed 129, with the clip at exactly 2.0 s. The completion evidence is the `currentDefaultState` output only; it does not capture `Unequip_Out` or a clip-end event. Clock rate/quantization remains unjudged (the 130-point unequip trace contains holds, e.g. 1.9833 repeated about 14 points), and no tolerance is produced. Control B, B3/B4, same-generation source/output pairing, K1/K2 residuals and pose equivalence/G5/G6 remain open; G5 is neither frozen nor passed.


<a id="v97-g5e2b-b3b4-20261112"></a>
## v97 G5-E2-B B3/B4 implementation and deployment (2026-11-12, not yet run)

**Commits**: `d076c6d feat(g5-e2b): implement the B3/B4 boundary` + `8eef9d3 fix(g5-e2b): pin the source graph in on mode for B3/B4`. Canonical contract: [C-G5-E2-B B3/B4](independent-behavior-graph.md#c-g5-e2-b-b3b4).

**Implementation**: new [b3b4_policy.h](../src/animation/behavior_graph/b3b4_policy.h) holds a per-thread (8-slot) return-snapshot ledger keyed on `out` + `ctx->behavior`, a phase-split tally (B3 = out re-read vs return snapshot, B4 = poseLocal vs same snapshot, E2-A thresholds) and the `hkbContext+0x08` behavior accessor. [probe_liveness.cpp](../src/animation/behavior_graph/probe_liveness.cpp) stores the 58423-return snapshot only when `behavior == pinned graph`, and at the pinned 63856 apply entry re-reads the out block before any scene write (B3) and compares `poseLocal` (B4). Stale/no-out/multi/behavior-mismatch/read-failure/non-finite are counted; the close row gains `b3-*`/`b4-*` counters, a `b3b4-window ... verdict=` line and up to 8 `b3b4-sample` rows. `ProbeFootikInFlight::Entry` gained a `behavior` field so the entry-side context reaches the return-side recorder.

**Blocking fix found before deployment**: the pre-registered run profile (`SamplingLiveness=on`, `IndependentGraph=off`) arms via `arm_probe_liveness()` (F7), which historically set `pinned=no`; `g_pinned` stayed null and every B3/B4 comparison would have been skipped. `8eef9d3` adds `player_source_graph()` (render-thread resolution of `PlayerCharacter`'s third-person graph, reusing `source_graph_is_first_person`) and pins it at arm time; a missing graph now refuses to arm. No new detour, no source-graph write, no candidate experiment.

**Verification**: `probe_liveness_b3b4_test.cpp` 4/4 and existing `probe_liveness_e2b_test.cpp` 3/3 pass under `/W4 /WX`; Release configure/build exit 0 (only existing D9025 notices). Identity `CharacterPanel-scenegraph-v97-g5e2b-b3b4-8eef9d3ad7-cl94faaed0c6-20261112T145215Z` is embedded in the DLL.

| Matching local file | Bytes | SHA-256 |
| --- | ---: | --- |
| [CharacterPanel.dll](../dist/g5-e2b-b3b4-20261112/CharacterPanel.dll) | 1889792 | `aefa19ee65d134bce9b62dd54cdf66216ac24fd5543ab6ff9216941a7325c650` |
| [CharacterPanel.pdb](../dist/g5-e2b-b3b4-20261112/CharacterPanel.pdb) | 50114560 | `28d5a0682a91b98d758257bcfceb4e88401a992c833bf571fb6d1a72d003d519` |
| [CharacterPanel.ini](../dist/g5-e2b-b3b4-20261112/CharacterPanel.ini) | 11712 | `ba93289b9f961ffa69fd42414a5fd9ed5490850c70f10ce3fa2efb458d017bf7` |

**Deployed 2026-11-12** (Skyrim not running; MO2 open): the v96a trio was backed up hash-verified to `dist/deploy-backup-20261112-v96a-v97pre/` (DLL `2c5112ae…eab33f5`, PDB `e7803453…1814cf8`, INI `f41990d2…bb04b7e90c`). The three v97 files were copied with source+destination hash comparison; the installed DLL contains the v97 identity. Installed key readback: `IndependentGraph=off`, `SamplingLiveness=on`, all display/source/candidate/OAR instruments off, UTF-8 no BOM. Run INI derives from the committed sample with exactly those two overrides. [MANUAL.md](../dist/g5-e2b-b3b4-20261112/MANUAL.md) has the one-window procedure and pre-registered judgement. **No game run yet**; B3/B4 native results are pending.


<a id="g5-e2b-b3b4-v97-run1-20261112"></a>
## G5-E2-B B3/B4 v97 run 1 (2026-11-12 23:02, **INVALID — instrument defect, not a verdict**)

**Artifact**: v97 DLL `aefa19ee…a7325c650`, PDB `28d5a068…d003d519`, INI `ba93289b…b458d017bf7`, identity `CharacterPanel-scenegraph-v97-g5e2b-b3b4-8eef9d3ad7-cl94faaed0c6-20261112T145215Z`. Log [CharacterPanel-g5e2b-b3b4-v97-run1-20261112-2302.log](diagnostics/CharacterPanel-g5e2b-b3b4-v97-run1-20261112-2302.log), 263,967 B, SHA-256 `155154c0ecbaab692706005e53650ce0cacbb40d7ab38cdc6ac41e2434c373d8`. One F7 window, zero `[E]`, two unrelated studio-light `[W]`, `window=close reason=expired frames=962`, `transport-complete=no` (90 contention drops).

**Pin fix confirmed**: `PROBE LIVENESS pinned mode=on graph=0x204cbe11580 behavior=0x20013e63900` and `window=open mode=on epoch=1 pinned=yes`. The `8eef9d3` fix worked; the source graph was pinned under `SamplingLiveness=on` + `IndependentGraph=off` as the contract requires.

**Defect**: `b3-checked=0 b4-checked=0 verdict=B3-INVALID`, with `b3-stale=962` and `b3-behavior-mismatch=6670`. Root cause is an identity-level mismatch in my implementation: `g_pinned` holds a `BShkbAnimationGraph*`, while 58423's `hkbContext+0x08` is that graph's `hkbBehaviorGraph*` member (`BShkbAnimationGraph+0x208`). Comparing the two pointers directly can never be true, so no return snapshot was stored and every pinned apply found no slot. This is a pure instrumentation bug; it does **not** judge B3/B4, does not close the boundary and does not produce a G5 result.

**Other readings (context only, not judged)**: `b-calls=6664`, `b-compared=6605`, `b-rewritten=1451891`, `b-max-delta=1.745e+01`, `b-entries=6626`, `b-returns=6628` — E2-B footIK activity reproduces; `pinned-apply-entries=962`, `pinned-engine=962`, `pair-mismatch=0`, `pose-stable=yes`, `e2a-frames=962` (all fallback). `b3-multi=0`, `b3-no-out=0`, `b3-overwritten=0`, `b3b4-read-failed=no`, `b3b4-non-finite=no` — no other invalidation path fired.

**Fix and re-run**: a new commit stores `g_pinned_behavior` (the `behaviorGraph` member) at both arm sites, and both the 58423-return filter and the apply-side ledger lookup now compare against it. Per the contract's "instrument repair needs a new batch" rule, this run keeps its `INVALID` verdict; the repaired build is deployed as a separately numbered package and requires one new window. No criteria, thresholds or boundary rules were changed.


<a id="v97a-g5e2b-b3b4-20261112"></a>
## v97a G5-E2-B B3/B4 repaired build and deployment (2026-11-12, not yet run)

**Commit**: `c49ec71 fix(g5-e2b): compare B3/B4 against the pinned behavior graph pointer` (+ `b12889a` byte-exact log attribute). `g_pinned_behavior` now holds `pinned->behaviorGraph` (`hkbBehaviorGraph*`) and is set at both arm sites, cleared at close; the 58423-return filter (`behavior == pinned`) and the apply-side `b3b4.match(tid, ...)` both use it, while `g_pinned` still identifies the 63856 apply entry. No criteria, thresholds, budgets or boundary rules changed. Release build exit 0.

Identity `CharacterPanel-scenegraph-v97a-g5e2b-b3b4-b12889a623-cl94faaed0c6-20261112T151107Z` (clean tree), embedded in the DLL.

| Matching local file | Bytes | SHA-256 |
| --- | ---: | --- |
| [CharacterPanel.dll](../dist/g5-e2b-b3b4-v97a-20261112/CharacterPanel.dll) | 1889792 | `195df66f0d6976ced7b01cae8460f9a956b37653eefa30c102f8cef50042820e` |
| [CharacterPanel.pdb](../dist/g5-e2b-b3b4-v97a-20261112/CharacterPanel.pdb) | 50114560 | `5ffc6735d3a4f1f557a46b068d9d19b63678bb4ed4bed0d240cff516ce5bae78` |
| [CharacterPanel.ini](../dist/g5-e2b-b3b4-v97a-20261112/CharacterPanel.ini) | 11712 | `ba93289b9f961ffa69fd42414a5fd9ed5490850c70f10ce3fa2efb458d017bf7` |

**Deployed 2026-11-12** (Skyrim not running; MO2 open): the v97 trio was backed up hash-verified to `dist/deploy-backup-20261112-v97-v97apre/`; the three v97a files were copied with source+destination hash comparison and the installed DLL contains the v97a identity. The run INI is byte-identical to v97's (`ba93289b…`), i.e. still exactly `SamplingLiveness=on` + `IndependentGraph=off` with all other instruments dormant. [MANUAL.md](../dist/g5-e2b-b3b4-v97a-20261112/MANUAL.md) records the unchanged one-window procedure and judgement. **No game run yet**; this is a new batch, so v97 run 1 keeps its `INVALID` verdict.


<a id="g5-e2b-b3b4-v97a-run1-20261112"></a>
## G5-E2-B B3/B4 v97a run 1 (2026-11-12 23:18, **INVALID — second instrument defect, not a verdict**)

**Artifact**: v97a DLL `195df66f…50042820e`, PDB `5ffc6735…ce5bae78`, INI `ba93289b…`, identity `CharacterPanel-scenegraph-v97a-g5e2b-b3b4-b12889a623-cl94faaed0c6-20261112T151107Z`. Log [CharacterPanel-g5e2b-b3b4-v97a-run1-20261112-2317.log](diagnostics/CharacterPanel-g5e2b-b3b4-v97a-run1-20261112-2317.log), 263,698 B, SHA-256 `5ebf328528c5a9e7d3317c9ba28ee883d06d59501227cc0bbd76f3bf8f9f54ed`. One F7 window, zero `[E]`, two unrelated studio-light `[W]`, `frames=1080`, `transport-complete=no` (91 contention drops).

**Readings**: pin succeeded (`pinned mode=on`, `pinned=yes`); `b3-checked=0 b4-checked=0 verdict=B3-INVALID`, `b3-stale=1080`, `b3-behavior-mismatch=7515` of `b-calls=7516`. footIK activity otherwise reproduced (`b-compared=7456`, `b-rewritten=1802673`).

**Root cause (two inherited defects, both in my implementation)**:

1. **Wrong identity kind.** The pre-registration said `ctx->behavior == pinned graph`, but audit 220/222 is explicit: 58315 builds the 58423 `hkbContext` with `character = &graph->characterInstance` and **zeroes `ctx->behavior (+0x08)`**. v97 compared against the outer `BShkbAnimationGraph*`; v97a compared against `pinned->behaviorGraph` — neither can equal a zeroed field. The only usable identity is `ctx->character (+0x00) == &pinned->characterInstance` (`pinned + 0xC0`).
2. **Thunk argument loss.** `58423-footik-entry` used `ProbeThunkKind::e_sample_entry`, whose `encode_detour_thunk(..., false)` forwards only `rcx` and the **return address** into `rdx`; `record_footik_entry(void*, a_ctx, a_out, ...)` therefore read the return address as `a_ctx`. The apply thunk truncates `r8` to 32 bits and replaces `r9` with the caller, so it was not a fix either. The old E2-B tally happened to work only because those registers were left untouched by coincidence; the context read was always garbage.

**Repair (third batch)**: a dedicated `encode_detour_footik_thunk` forwards all four original slots (`rcx/rdx/r8` full 64-bit, `r9d`), and `g_pinned_character` (+ `probe_b3b4_context_character`) uses the audited `ctx->character` identity. A new engine-free case executes the production thunk bytes and asserts all four arguments arrive; all 16 focused cases pass (5 B3B4 + 3 E2B + 8 base). No criteria, thresholds, budgets or boundary rules changed. v97a keeps `INVALID`; the repaired build is deployed separately and needs one new window.


<a id="v97b-g5e2b-b3b4-20261112"></a>
## v97b G5-E2-B B3/B4 repaired build and deployment (2026-11-12, not yet run)

**Commit**: `a339674 fix(g5-e2b): forward 58423 ctx and use the audited character identity`. `encode_detour_footik_thunk` forwards all four 58423 entry arguments (verified by an executed engine-free case); `g_pinned_character` holds `pinned + 0xC0` and `probe_b3b4_context_character` reads `hkbContext+0x00`. 16 focused offline cases pass (5 B3B4 + 3 E2B + 8 base), Release build exit 0.

Identity `CharacterPanel-scenegraph-v97b-g5e2b-b3b4-a3396741d5-cl94faaed0c6-20261112T154431Z` (clean tree), embedded in the DLL.

| Matching local file | Bytes | SHA-256 |
| --- | ---: | --- |
| [CharacterPanel.dll](../dist/g5-e2b-b3b4-v97b-20261112/CharacterPanel.dll) | 1890816 | `977b534a399e325289378cfb817e56e8ba6eee2bac3ffdce0239b4d3ca048f07` |
| [CharacterPanel.pdb](../dist/g5-e2b-b3b4-v97b-20261112/CharacterPanel.pdb) | 50114560 | `902b8f91ce14ccae35072f5a5cacbd589f7e9a7bf0dd76e942d369fddd746827` |
| [CharacterPanel.ini](../dist/g5-e2b-b3b4-v97b-20261112/CharacterPanel.ini) | 11712 | `ba93289b9f961ffa69fd42414a5fd9ed5490850c70f10ce3fa2efb458d017bf7` |

**Deployed 2026-11-12** (Skyrim not running; MO2 open): the v97a trio was backed up hash-verified to `dist/deploy-backup-20261112-v97a-v97bpre/`; the three v97b files were copied with source+destination hash comparison and the installed DLL contains the v97b identity. The run INI stays byte-identical (`ba93289b…`). [MANUAL.md](../dist/g5-e2b-b3b4-v97b-20261112/MANUAL.md) records the unchanged one-window procedure and judgement. **No game run yet**; v97 and v97a both keep their `INVALID` verdicts.


<a id="g5-e2b-b3b4-v97b-run1-20261113"></a>
## G5-E2-B B3/B4 v97b run 1 (2026-11-13 00:03, **INVALID — counter defect; B3 stable, B4 pattern unresolved**)

**Artifact**: v97b DLL `977b534a…3ca048f07`, PDB `902b8f91…fddd746827`, INI `ba93289b…`, identity `CharacterPanel-scenegraph-v97b-g5e2b-b3b4-a3396741d5-cl94faaed0c6-20261112T154431Z`. Log [CharacterPanel-g5e2b-b3b4-v97b-run1-20261113-0003.log](diagnostics/CharacterPanel-g5e2b-b3b4-v97b-run1-20261113-0003.log), 263,966 B, SHA-256 `0d4155bd6bb40c87f33659fc6b8bbcafb582774106132505b5048041af2ceb48`. One F7 window, zero `[E]`, two unrelated studio-light `[W]`, `frames=1167`, `transport-complete=no` (109 contention drops).

**First real B3/B4 evaluation**: pin succeeded with the new identity (`graph=0x206cc101a80 character=0x206cc101b40 behavior=0x2021813f900`). `b3-checked=1167`, `b3-equal=1167`, `b3-failed=0`, `b3-max-delta=0` — the 58423-return `out` block is bit-identical at the 63856 apply entry on every pinned pair. `b4-checked=1167`, `b4-equal=0`, `b4-failed=1167`, `b4-max-delta=1.200e+02`.

**Why the window is INVALID**: `b3-multi=1161` and `b3-overwritten=1161` are an artifact, not real multi-return: the ledger slot was never consumed by the apply, so every return after the first saw a pending slot. This also means `multi` did not test the pre-registered stop rule. The verdict line did not gate on multi/stale, so `B3-PASS-B4-OPEN` was printed when the contract requires INVALID. Both are implementation defects.

**B4 evidence is not adjudicated**: all 1,167 pairs fail with a systematic low-track pattern — `track=1` expected trans `(0,0,0)` vs poseLocal `(1,1,1)`; `track=1` rot w expected 1 vs 0; `track=2` channels 3–6 expected 0 vs 1. That is not the footprint of a subtle second writer; it suggests the `out` block's per-track field order/stride differs from `poseLocal`'s (a `(1,1,1)` triple is a scale-like vector, not a plausible translation). E2-A in the same run shows poseLocal ≈ slot mix with ~7 residual components per frame, i.e. poseLocal does contain the footIK corrections relative to the mix, so a wholesale layout mismatch between poseLocal and the slot tracks is ruled out; the open question is the out-block field order.

**Fix (v97c)**: `ProbeB3B4Ledger::consume` clears the pending snapshot at the apply so `multi` now means two returns before one apply; the verdict gates on `multi/stale/no-out/overwritten`; and a one-shot `b3b4-first` row prints the out pointer, block base, header words (+0x32 count, +0x34 offset), and the raw first three vec4 of both the out snapshot and poseLocal, so the next run settles the layout without guessing. Criteria, thresholds and boundary rules unchanged; this run keeps INVALID.


<a id="v97c-g5e2b-b3b4-20261113"></a>
## v97c G5-E2-B B3/B4 build and deployment (2026-11-13, not yet run)

**Commit**: `0253e17 fix(g5-e2b): consume B3/B4 slots and gate the verdict on multi`. Ledger slots are consumed by the apply (`multi` now measures genuine double returns), the verdict requires `multi/stale/no-out/overwritten` to be zero, and one `b3b4-first` row dumps the out pointer, block base, header words and the raw first three vec4 of both the out snapshot and poseLocal. Offline 5/5 B3B4 + 3/3 E2B cases pass; Release build exit 0.

Identity `CharacterPanel-scenegraph-v97c-g5e2b-b3b4-0253e171bb-cl94faaed0c6-20261112T161620Z` (clean tree), embedded in the DLL.

| Matching local file | Bytes | SHA-256 |
| --- | ---: | --- |
| [CharacterPanel.dll](../dist/g5-e2b-b3b4-v97c-20261113/CharacterPanel.dll) | 1893376 | `c36231b07cecfe0ea6f7945a7069a0867dd5726876ec1fad5db519ab5eea707f` |
| [CharacterPanel.pdb](../dist/g5-e2b-b3b4-v97c-20261113/CharacterPanel.pdb) | 50155520 | `0a57daa955c81249a41dd8150bc9586230749b551d3ea02eb0990f9673460efe` |
| [CharacterPanel.ini](../dist/g5-e2b-b3b4-v97c-20261113/CharacterPanel.ini) | 11712 | `ba93289b9f961ffa69fd42414a5fd9ed5490850c70f10ce3fa2efb458d017bf7` |

**Deployed 2026-11-13** (Skyrim not running): the v97b trio was backed up hash-verified to `dist/deploy-backup-20261113-v97b-v97cpre/`; the three v97c files were copied with source+destination hash comparison and the installed DLL contains the v97c identity. The run INI is unchanged (`ba93289b…`). [MANUAL.md](../dist/g5-e2b-b3b4-v97c-20261113/MANUAL.md) records the run and the layout question. **No game run yet**.


<a id="g5-e2b-b3b4-v97c-run1-20261113"></a>
## G5-E2-B B3/B4 v97c run 1 (2026-11-13 00:23, **INVALID — stride defect; B3 stable, layout resolved**)

**Artifact**: v97c DLL `c36231b0…5eea707f`, PDB `0a57daa9…673460efe`, INI `ba93289b…`, identity `CharacterPanel-scenegraph-v97c-g5e2b-b3b4-0253e171bb-cl94faaed0c6-20261112T161620Z`. Log [CharacterPanel-g5e2b-b3b4-v97c-run1-20261113-0023.log](diagnostics/CharacterPanel-g5e2b-b3b4-v97c-run1-20261113-0023.log), 264,726 B, SHA-256 `2d9b8d81185056f2f0a2dfa1141ceca058ea0febafdca0918c9f3fc2fe12bea6`. One F7 window, zero `[E]`, `frames=894`.

**Consumption fix works**: `b3-multi=0`, `b3-stale=0`, `b3-no-out=0`, `b3-overwritten=0` — the counter now measures genuine double returns and none occurred. `b3-checked=894`, `b3-equal=894`, `b3-failed=0`, `b3-max-delta=0`: the out block is bit-identical between the 58423 return and the 63856 apply on every pinned pair.

**Layout resolved by the raw dump**: `b3b4-first out0=(0,0,0,0) out1=(0,0,0,1) out2=(0,0,0,0) pose0=(0,0,0,0) pose1=(0,0,0,1) pose2=(1,1,1,0)`. `pose2=(1,1,1,0)` is track 0's **scale**, so poseLocal is an `hkQsTransform` array with three vec4 per track (translation, rotation, scale), while the out snapshot stores two (translation, rotation). `ProbeB3B4Tally::compare` indexed both at stride 2; B4 therefore read track 1's "translation" from track 0's scale, which is exactly the `(0,0,0)` vs `(1,1,1)` sample pattern of the v97b/v97c runs. `b4-failed=894` is an instrument artifact, not a second writer.

**Fix (v97d)**: `compare` takes explicit per-track strides; B3 uses (2,2), B4 uses snapshot 2 / poseLocal 3. A new engine-free regression constructs a stride-3 pose with a scale vector and asserts stride-3 passes while the old stride-2 read fails; 6/6 B3B4 + 3/3 E2B cases pass. Criteria, thresholds and boundary rules unchanged; this run keeps INVALID.


<a id="v97d-g5e2b-b3b4-20261113"></a>
## v97d G5-E2-B B3/B4 build and deployment (2026-11-13, not yet run)

**Commit**: `2f27b79 fix(g5-e2b): compare poseLocal at its hkQsTransform stride`. `ProbeB3B4Tally::compare` now takes explicit per-track strides (B3 2/2, B4 snapshot 2 / poseLocal 3); the new engine-free regression asserts the stride-3 pose matches while the old stride-2 read fails. 6/6 B3B4 + 3/3 E2B cases pass; Release build exit 0.

Identity `CharacterPanel-scenegraph-v97d-g5e2b-b3b4-e1526f2bdd-cl94faaed0c6-20261112T162725Z` (clean tree), embedded in the DLL.

| Matching local file | Bytes | SHA-256 |
| --- | ---: | --- |
| [CharacterPanel.dll](../dist/g5-e2b-b3b4-v97d-20261113/CharacterPanel.dll) | 1893376 | `f0d2ec7017dfd4a42453d10445037b3014994e05a18cd2da4107df07ef11e7c8` |
| [CharacterPanel.pdb](../dist/g5-e2b-b3b4-v97d-20261113/CharacterPanel.pdb) | 50155520 | `31a89ca24873c24a6c30c83f2f511509037fb5c3c451af20f32a6887a2e302f6` |
| [CharacterPanel.ini](../dist/g5-e2b-b3b4-v97d-20261113/CharacterPanel.ini) | 11712 | `ba93289b9f961ffa69fd42414a5fd9ed5490850c70f10ce3fa2efb458d017bf7` |

**Deployed 2026-11-13** (Skyrim not running): the v97c trio was backed up hash-verified to `dist/deploy-backup-20261113-v97c-v97dpre/`; the three v97d files were copied with source+destination hash comparison and the installed DLL contains the v97d identity. The run INI is unchanged (`ba93289b…`). [MANUAL.md](../dist/g5-e2b-b3b4-v97d-20261113/MANUAL.md). The follow-up run is recorded below.


<a id="v98-g5k3c-20261113"></a>
## v98 G5-CAL K3-C candidate snapshot build (2026-11-13, deployed; run below)

**Commit**: `502bdd5 feat(g5-k3c): write the per-generation full candidate snapshot`. New [k3_snapshot_policy.h](../src/animation/behavior_graph/k3_snapshot_policy.h) defines the fixed little-endian artifact (`CPK3` v1 header 116 B, record 5,280 B = 32 B counters + 8×76 B clip slots + 116×40 B tracks). [independent_graph.cpp](../src/animation/behavior_graph/independent_graph.cpp) captures at `e_post_sample`: two immediate `poseLocal` reads must match bitwise, all `min(numPoseLocal,116)` tracks' trans/rot/scale float32, up to 8 active `hkbClipGenerator` records (name/binding/localTime/mode), and the segment counters. The file is written lazily to the SKSE log directory as `CharacterPanel-g5k3-<identity>-<UTC>.bin`, capped at 512 records; open/write/two-read/clip/record failures invalidate the segment. New key `[Experiment] ObservationSnapshot=false` (sample default off).

**Offline**: `k3_snapshot_test.cpp` 2/2 (header/record round-trip, patched count, two-read flag, name truncation, 512-record overflow) and the existing `behavior_graph_observation_test.cpp` 2/2 pass under `/W4 /WX`; Release build exit 0.

Identity `CharacterPanel-scenegraph-v98-g5k3c-snapshot-bcbe1850d8-cl94faaed0c6-20261112T164251Z` (clean tree), embedded in the DLL.

| Matching local file | Bytes | SHA-256 |
| --- | ---: | --- |
| [CharacterPanel.dll](../dist/g5-k3c-v98-20261113/CharacterPanel.dll) | 1905664 | `66357548325079044bda70a37740fb7007bdd7ccadbb43c02203d64ee8db2c73` |
| [CharacterPanel.pdb](../dist/g5-k3c-v98-20261113/CharacterPanel.pdb) | 50294784 | `660ed38ceca60498d0e497718601328f2870fe9565e2887c36987fb756de50c9` |
| [CharacterPanel.ini](../dist/g5-k3c-v98-20261113/CharacterPanel.ini) | 12057 | `9745d52a18c6ab709cb9e8c88654a216a18a6eb1f6c5d2bdb677d8748f7ae5ba` |

The run INI is derived from the committed sample with exactly eight overrides (`inject`, probe on, empty input variable, both prime switches, unequip probe on, `Unequip`, `ObservationSnapshot=true`); every other instrument stays dormant. [MANUAL.md](../dist/g5-k3c-v98-20261113/MANUAL.md). **Deployed 2026-11-13** (Skyrim not running; MO2 open): the v97d trio was backed up hash-verified to `dist/deploy-backup-20261113-v97d-v98pre/`; the three v98 files were copied with source+destination hash comparison and the installed DLL contains the v98 identity. Installed key readback: `IndependentGraph=inject`, `ObservationSnapshot=true`, five-word prime/unequip probe on, `SamplingLiveness=off`, all display/source instruments off. The follow-up run is recorded below.


<a id="g5-k3c-v98-run1-20261113"></a>
## G5-CAL K3-C v98 run 1 (2026-11-13 00:48, **PASS — candidate side only**)

**Artifact**: v98 DLL `66357548…8db2c73`, PDB `660ed38c…756de50c9`, INI `9745d52a…48f7ae5ba`, identity `CharacterPanel-scenegraph-v98-g5k3c-snapshot-bcbe1850d8-cl94faaed0c6-20261112T164251Z`. Log [CharacterPanel-g5k3c-v98-run1-20261113-0048.log](diagnostics/CharacterPanel-g5k3c-v98-run1-20261113-0048.log), 178,088 B, SHA-256 `3bd0997588cc7732d7b07f0649c1a8ff27b334cebf86629f6442050459a6fd09`; snapshot [CharacterPanel-g5k3c-v98-run1-20261113-0048.bin](diagnostics/CharacterPanel-g5k3c-v98-run1-20261113-0048.bin), 1,314,836 B, SHA-256 `4cba0203f4e5c1c64c9c9927817f2a712877eaf0f502a64d3d29e5e9e1ae8e8d`. Zero `[E]`, 15 known `[W]` (2 studio-light, 13 DAC preview). One `K3 SNAPSHOT open/close`, `records=249 attempted=249 overflow=false write-failed=no`.

| 判据 | 读数 | 裁定 |
| --- | --- | --- |
| K3C-1 完整性 | 249 records = equip 120 + unequip 129; `track_count=116` on every record; file size 1,314,836 = 116 + 249×5,280 | PASS |
| K3C-2 同代双读 | `two_read_equal=1` on all 249 records (`two_read_bad=0`) | PASS |
| K3C-3 覆盖 | equip `completed=1..120` contiguous, unequip `1..129` contiguous, `commanded == completed` | PASS |
| K3C-4 身份 | header magic `CPK3` v1, header size 116, identity matches the DLL, file in the SKSE log directory | PASS |

Additional parse: `clip_count ∈ {1,2,3,4}` (limit 8), `nonfinite=0`, record capacity 512 (no overflow).

**Meaning**: the candidate produced one complete, same-generation snapshot per Generate return across both segments, with bit-identical double reads and all 116 `poseLocal` tracks (translation/rotation/scale raw float32) plus per-generation clip metadata. This satisfies the **K3-C candidate-side** pre-registration.

**Boundaries**: candidate side only. K3 overall remains **NOT_READY** until K3-S (audited source completion boundary, lifetime and generation association) exists; this run does not pair source and candidate generations, does not produce a tolerance and does not close K5/K6 or G5. Single session/loadout; no repetition.


<a id="g5-e2b-b3b4-v97d-run1-20261113"></a>
## G5-E2-B B3/B4 v97d run 1 (2026-11-13 00:31, **B3+B4 PASS — K4 session boundary**)

**Artifact**: v97d DLL `f0d2ec70…ef11e7c8`, PDB `31a89ca2…7a2e302f6`, INI `ba93289b…`, identity `CharacterPanel-scenegraph-v97d-g5e2b-b3b4-e1526f2bdd-cl94faaed0c6-20261112T162725Z`. Log [CharacterPanel-g5e2b-b3b4-v97d-run1-20261113-0031.log](diagnostics/CharacterPanel-g5e2b-b3b4-v97d-run1-20261113-0031.log), 267,805 B, SHA-256 `ac9996ceecc1f8a3c6d65c5a786c674c51fdc771091b1036ba9cc397ff182728`. One F7 window, zero `[E]`, two unrelated studio-light `[W]`, `frames=739`, `reason=expired`.

| 判据 | 读数 | 裁定 |
| --- | --- | --- |
| B3-1 活性 | `b3-checked=739` / `b4-checked=739`，与 `pinned-apply-entries=739` 一致 | PASS |
| B3-2 out 未变 | `b3-equal=739`、`b3-failed=0`、`b3-max-delta=0` | PASS |
| B4-1 poseLocal 一致 | `b4-equal=739`、`b4-failed=0`、`b4-max-delta=0` | PASS |
| B4-2 完整性 | `b3-stale=0`、`b3-multi=0`、`b3-no-out=0`、`b3-overwritten=0`、`b3b4-read-failed=no`、`b3b4-non-finite=no` | PASS |
| 总判定 | `verdict=B3+B4-PASS` | **PASS（本会话）** |

`b3-behavior-mismatch=4111` is expected: other graphs' 58423 calls are filtered out. The one-shot dump confirms identity: `out0=(0,0,0,0)` / `pose0=(0,0,0,0)`, `out1=(0,0,0,1)` / `pose1=(0,0,0,1)`, `pose2=(1,1,1,0)` (track 0 scale).

**Meaning**: for the pinned source graph in this window, the 58423 foot-IK output block is unchanged from its return to the 63856 apply, and poseLocal matches that same block component-wise within the pre-registered E2-A thresholds (739/739 pairs). This closes **K4's component-wise evidence** for this session: no second writer touched the out block before the apply, and the memcpy target equals the copied source. E2-A's residuals are the footIK rewrite itself (`b-rewritten=876,519` over 4,787 comparisons), consistent with E2-B.

**Boundaries**: `transport-complete=no` (5 contention drops in the detail ring) affects only detail rows; the B3/B4 tallies are detour-side counters and are not ring records, so the verdict does not depend on the ring. This is one window on one session/graph/loadout, with no repetition. It does **not** close K1 (resource/instance identity), K2-C4 (native control B), K3 (same-generation source snapshots), K5/K6, pose equivalence or G5. `B3/B4` closing is a K4 session-boundary result only.


<a id="v99-g5k3s-20261113"></a>
## v99 G5-CAL K3-S source completion snapshots (2026-11-13, built; not deployed/run)

**Commit**: `ba4dddf feat(g5-k3s): capture the source apply-return snapshot`. [k3_snapshot_policy.h](../src/animation/behavior_graph/k3_snapshot_policy.h) adds the `CPK3` v2 source format (124 B header: source=1, record size 5,268, capacity 1,024; record = seq/tsc/path/two-read/flags + 8 clip slots + 116 tracks). [probe_liveness.cpp](../src/animation/behavior_graph/probe_liveness.cpp) captures at the pinned graph's **63856 apply return** (the single audited exit): two immediate reads of the apply entry's `poseLocal` must match bitwise, all `min(clamped,116)` tracks' raw trans/rot/scale, up to 8 active `hkbClipGenerator` records, monotonic `seq` and `__rdtsc`. The detour only copies the fixed record into a 1,024-slot lock-free ring (no allocation, no locks, no file I/O); the render-thread drain writes `CharacterPanel-g5k3s-<identity>-<UTC>.bin`. Ring/file overflow, two-read mismatch, clip overflow, missing pose or write failure are counted and reported at `K3S SNAPSHOT close`.

**Offline**: `k3_snapshot_test.cpp` now 4/4 (v1 candidate round-trip/overflow + v2 source round-trip/1,024 cap) and `behavior_graph_observation_test.cpp` 2/2 pass under `/W4 /WX`; Release build exit 0.

Identity `CharacterPanel-scenegraph-v99-g5k3s-source-ba4dddf433-cl94faaed0c6-20261112T165526Z` (clean tree), embedded in the DLL.

| Matching local file | Bytes | SHA-256 |
| --- | ---: | --- |
| [CharacterPanel.dll](../dist/g5-k3s-v99-20261113/CharacterPanel.dll) | 1912832 | `fb0ec54b2d3700a8fd9069bee58da12476e821014f9b929f939975f25e7f7ffc` |
| [CharacterPanel.pdb](../dist/g5-k3s-v99-20261113/CharacterPanel.pdb) | 50352128 | `28dfb5f0a803748c5174e1dc81375eec6ce616657de781a0ddb152e7a6aa732c` |
| [CharacterPanel.ini](../dist/g5-k3s-v99-20261113/CharacterPanel.ini) | 12069 | `ebe0afb733c91ebe1176f0d205529b2b8ae083b8f33305d6a89885fd9773a050` |

Run profile is exactly `SamplingLiveness=on` with `IndependentGraph=off`, `ObservationSnapshot=false` and every other instrument dormant. [MANUAL.md](../dist/g5-k3s-v99-20261113/MANUAL.md). **Deployed 2026-11-13**: the v98 trio was backed up hash-verified to `dist/deploy-backup-20261113-v98-v99pre/`; the three v99 files were copied with source+destination hash comparison and the installed DLL contains the v99 identity. Installed keys: `SamplingLiveness=on`, `IndependentGraph=off`, `ObservationSnapshot=false`, all display/source/candidate instruments off. **No game run yet**; source side only, so K3 stays NOT_READY until source/candidate pairing.


<a id="g5-k3s-v99-crash-20261113"></a>
## G5-CAL K3-S v99 attempt 1 (2026-11-13 01:00, **CRASH — return-thunk stack alignment**)

**Artifact**: v99 DLL `fb0ec54b…5e7f7ffc`, identity `CharacterPanel-scenegraph-v99-g5k3s-source-ba4dddf433-cl94faaed0c6-20261112T165526Z`. Log [CharacterPanel-g5k3s-v99-crash-20261113-0100.log](diagnostics/CharacterPanel-g5k3s-v99-crash-20261113-0100.log), 6,501 B, SHA-256 `c63ebd0940e5dd03183691ee94bf80beac2b21c5b488a4ec51f93aa7d9afa242`. The log ends immediately after `b3b4-first` (01:00:11.267); no `K3S SNAPSHOT open` and no `K3S SNAPSHOT close`, and no `.bin` file was produced.

**Windows event log**: `APPCRASH SkyrimSE.exe` faulting module `CharacterPanel.dll`, exception `c0000005`, **offset `0x6083f`**. Symbolizing that RVA gives `record_k3s_return` (probe_liveness.cpp:822); the instruction is `0f 29 b4 24 b0 2b 00 00` = `movaps %xmm6, 0x2bb0(%rsp)`.

**Root cause**: the return-site thunk assumed the patched epilogue left `rsp ≡ 8 (mod 16)` and used a fixed `sub rsp,28h`. At the 63856 return site the actual alignment differs with the function's frame, so the callee's large stack frame (`sub rsp,0x2bc0` plus aligned locals) ended up 8 bytes off and `movaps` faulted. The existing small return recorders never used aligned SIMD stores, so the latent assumption had never been exercised.

**Fix**: `encode_detour_return_thunk` now aligns dynamically — `push rbp; mov rbp,rsp; and rsp,-16; sub rsp,20h; call; mov rsp,rbp; pop rbp; jmp original` — independent of the site's alignment. The existing `return_thunk_preserves_the_caller_frame` case (6/6 v3) passes with the new bytes. Criteria/thresholds unchanged; this attempt is INVALID and produces no K3-S evidence.

**Next**: rebuild as v99a, redeploy, and run one new F7 window.


<a id="v99a-g5k3s-20261113"></a>
## v99a G5-CAL K3-S repaired build and deployment (2026-11-13, not yet run)

**Commit**: `0b017bc fix(g5-k3s): align the return thunk stack dynamically`. `encode_detour_return_thunk` now saves rbp, snapshots rsp, aligns down to 16, reserves shadow space, calls the recorder, restores rsp/rbp and jumps to the relocated instruction; the v3 return-thunk regression still passes (6/6). Release build exit 0; `k3_snapshot_test` 4/4.

Identity `CharacterPanel-scenegraph-v99a-g5k3s-source-0b017bcbf0-cl94faaed0c6-20261112T170415Z` (clean tree), embedded in the DLL.

| Matching local file | Bytes | SHA-256 |
| --- | ---: | --- |
| [CharacterPanel.dll](../dist/g5-k3s-v99a-20261113/CharacterPanel.dll) | 1912832 | `7f8d158dd48d25e2ffb36a564b8b646c7b3d1cda599bdb706b933dd7000c4bb9` |
| [CharacterPanel.pdb](../dist/g5-k3s-v99a-20261113/CharacterPanel.pdb) | 50352128 | `0df6089ddfe0ab314c945638371c54800512456fb7ab9f0643241599d8115cf3` |
| [CharacterPanel.ini](../dist/g5-k3s-v99a-20261113/CharacterPanel.ini) | 12069 | `ebe0afb733c91ebe1176f0d205529b2b8ae083b8f33305d6a89885fd9773a050` |

**Deployed 2026-11-13**: the v99 trio was backed up hash-verified to `dist/deploy-backup-20261113-v99-v99apre/`; the three v99a files were copied with source+destination hash comparison and the installed DLL contains the v99a identity. Run INI is unchanged (`SamplingLiveness=on` only; `IndependentGraph=off`, `ObservationSnapshot=false`). [MANUAL.md](../dist/g5-k3s-v99a-20261113/MANUAL.md). **No game run yet.**


<a id="g5-k3s-v99a-run1-20261113"></a>
## G5-CAL K3-S v99a run 1 (2026-11-13 01:08, **INVALID — capacity overflow; data otherwise clean**)

**Artifact**: v99a DLL `7f8d158d…000c4bb9`, identity `CharacterPanel-scenegraph-v99a-g5k3s-source-0b017bcbf0-cl94faaed0c6-20261112T170415Z`. Log [CharacterPanel-g5k3s-v99a-run1-20261113-0108.log](diagnostics/CharacterPanel-g5k3s-v99a-run1-20261113-0108.log), 264,901 B, SHA-256 `42d917857f76496939ecd09d787a36b81397fa51a4aacd213ca7cf1e73736e21`. Snapshot `dist/g5-k3s-v99a-run1/CharacterPanel-g5k3s-v99a-run1.bin`, 5,394,556 B, SHA-256 `13f0fbd078ed809aa0a1d4766438e87e9d7b72891c4bcf5e1f4f99c459af8a44` (local artifact, not committed). Zero `[E]`; the F7 window opened and `K3S SNAPSHOT open/close` both appeared — the alignment fix works.

**Close row**: `records=1024 dropped=0 overflow=true two-read-bad=0 clip-overflow=0 no-pose=0 write-failed=26 open-failed=false`.

**Artifact parse**: 1,024 records; `two_read_bad=0`; `track_count=116` on every record; `clip_count∈{1,2,3,4}`; `nonfinite=0`; `paths={1:1024}` (all `63568-tail`, classified); `flags=0`; `seq=1..1024` contiguous; `tsc` strictly increasing; file size exactly `124 + 1024×5,268`; header identity matches. The data quality is clean — the only failure is coverage.

**Verdict**: K3S-5 fails because the 1,024-record cap truncated the ~1,050-apply window; per the pre-registered rule this window is **INVALID**, not a partial pass. No K3-S evidence is claimed.

**Fix (v99b)**: capacity 1,024 → **1,536** (1,536 × 5,268 = 8,091,648 B ≈ 7.72 MiB, still under the 8 MiB budget), and capacity rejection is no longer counted as `write-failed` (only `overflow`). Criteria unchanged.


<a id="v99b-g5k3s-20261113"></a>
## v99b G5-CAL K3-S build and deployment (2026-11-13, deployed; run below)

**Commit**: `be5cdf8 fix(g5-k3s): raise the source ring capacity for a full window`. Capacity 1,536 records (≈7.72 MiB); capacity rejection reports `overflow` only. `k3_snapshot_test` 4/4 (including the 1,536 cap) and `probe_liveness_v3_test` 6/6 pass; Release build exit 0.

Identity `CharacterPanel-scenegraph-v99b-g5k3s-source-be5cdf8ca6-cl94faaed0c6-20261112T171059Z` (clean tree), embedded in the DLL.

| Matching local file | Bytes | SHA-256 |
| --- | ---: | --- |
| [CharacterPanel.dll](../dist/g5-k3s-v99b-20261113/CharacterPanel.dll) | 1912832 | `cffe2eae8c9fdb723188bc462cdec6808539286de2601243c3cd25b29f928aab` |
| [CharacterPanel.pdb](../dist/g5-k3s-v99b-20261113/CharacterPanel.pdb) | 50352128 | `7337af7ba13ada90a7ff2a45fb020e09b022dd2dbc6b0b16da48540e9cef953b` |
| [CharacterPanel.ini](../dist/g5-k3s-v99b-20261113/CharacterPanel.ini) | 12069 | `ebe0afb733c91ebe1176f0d205529b2b8ae083b8f33305d6a89885fd9773a050` |

**Deployed 2026-11-13**: the v99a trio was backed up hash-verified to `dist/deploy-backup-20261113-v99a-v99bpre/`; the three v99b files were copied with source+destination hash comparison and the installed DLL contains the v99b identity. Run INI unchanged (`SamplingLiveness=on` only). [MANUAL.md](../dist/g5-k3s-v99b-20261113/MANUAL.md). **No game run yet.**


<a id="g5-k3s-v99b-run1-20261113"></a>
## G5-CAL K3-S v99b run 1 (2026-11-13 01:15, **PASS — source side**)

**Artifact**: v99b DLL `cffe2eae…9f928aab`, PDB `7337af7b…9cef953b`, INI `ebe0afb7…fd9773a050`, identity `CharacterPanel-scenegraph-v99b-g5k3s-source-be5cdf8ca6-cl94faaed0c6-20261112T171059Z`. Log [CharacterPanel-g5k3s-v99b-run1-20261113-0115.log](diagnostics/CharacterPanel-g5k3s-v99b-run1-20261113-0115.log), 264,168 B, SHA-256 `4cadb1c86d0237d55e2eb733420d2b11846ab8aa6c0bcbedd6894680065c196f`; snapshot [CharacterPanel-g5k3s-v99b-run1-20261113-0115.bin](diagnostics/CharacterPanel-g5k3s-v99b-run1-20261113-0115.bin), 6,063,592 B, SHA-256 `499c950adf5a1184a9dd8389cd86a96273dac53f36171d6a8101923a21ecd773`. Zero `[E]`, 2 studio-light `[W]`, 1,151 frames, `reason=expired`.

| 判据 | 读数 | 裁定 |
| --- | --- | --- |
| K3S-1 活性 | `records=1151`，`pinned-apply-entries=1151`（一比一） | PASS |
| K3S-2 双读 | 1,151/1,151 `two_read_equal=1` | PASS |
| K3S-3 完整性 | 每条 `track_count=116`；`clip_count=1`（≤8）；`nonfinite=0` | PASS |
| K3S-4 边界/身份 | 仅 pinned 图；`paths={1:1151}`（全为 `63568-tail`，已分类）；`seq=1..1151` 连续；`tsc` 严格递增；header `CPK3` v2 source=1、identity 匹配 | PASS |
| K3S-5 无丢失 | `overflow=false`（容量 1,536 未触顶）、`write-failed=0`、`dropped=0`、文件大小 6,063,592 = 124 + 1151×5,268 | PASS |

**Meaning**: the pinned source graph now has a per-apply, same-generation, bit-identical double-read snapshot of all 116 `poseLocal` tracks plus per-frame clip metadata, written to a bounded artifact with monotonic `seq`/`tsc` keys. Together with K3-C (candidate side, v98 PASS) both halves of K3's instrument exist and have each passed on their own side; **K3 itself still stays NOT_READY** because the generation pairing (K3-P) and any tolerance work are separate, and both runs are single sessions.

**Boundaries**: single window/session/loadout; `transport-complete=no` affects detail rows only, not the K3-S tallies. This run does not pair source and candidate generations, does not produce a tolerance and does not close K5/K6 or G5.

<a id="v100-g5cal-control-b-20261114"></a>
## v100 G5-CAL control B plan A build and deployment (2026-11-14, deployed; B1 run below)

**Commit**: `3378889 feat(g5-cal): add control B plan A carrier and register offline truth`. New `[Experiment] ControlSample` (default off) and `src/animation/behavior_graph/control_sample.*`; the candidate's first completed Generate resolves the unique MT_Idle carrier by animation-byte identity and samples the registered 9 times × 99 tracks twice. Offline `control_sample_policy_test` 4/4; Release build exit 0.

Identity `CharacterPanel-scenegraph-v100-g5cal-control-b-3378889e91-cl94faaed0c6-20261114T054321Z` (clean tree), embedded in the DLL.

| Matching file | Bytes | SHA-256 |
| --- | ---: | --- |
| `build/Release/CharacterPanel.dll` (not retained; hash from the B1 log) | 1931264 | `409C2684975886E4C5AA093FB2232289D04FC127423A1423448ADCE85D0E476F` |
| `build/Release/CharacterPanel.pdb` (not retained) | 50589696 | `0EE6284249B1C46EFD5DF815FF6DA2A3CB178607BA42B63371A84EC4D06B801D` |
| [CharacterPanel.ini](../dist/CharacterPanel-g5cal-control-b.ini) | 12596 | `d8b6b7a7ca857bfe06e6ed15e9520158aa3c0e3581ec9614c572e96ee502b752` |

**Deployed 2026-11-14**: v99b trio backed up hash-verified to `dist/deploy-backup-20261114-v99b-v100pre/` (DLL `cffe2eae…9f928aab`, PDB `7337af7b…9cef953b`, INI `ebe0afb7…fd9773a050`); v100 files copied with source+destination hash checks. Run INI: `IndependentGraph=inject`, `CandidateEquipPrime=true`, `CandidateEquipPrimeBranch=true`, `CandidateUnequipProbe=true`, `CandidateUnequipEvent=Unequip`, `ControlSample=true`, `SamplingLiveness=off`, `ObservationSnapshot=false`.

<a id="g5-cal-control-b-v100-b1-run1-20261114"></a>
## G5-CAL control B v100 B1 run 1 (2026-11-14 13:49, **bit-exact FAILED**)

**Artifact**: v100 DLL `409C2684…0E476F`, PDB `0EE62842…6B801D`, INI `D8B6B7A7…02B752`, identity `CharacterPanel-scenegraph-v100-g5cal-control-b-3378889e91-cl94faaed0c6-20261114T054321Z`. Log [CharacterPanel-g5cal-control-b-v100-run1-20261114-1349.log](diagnostics/CharacterPanel-g5cal-control-b-v100-run1-20261114-1349.log), 345,735 B, SHA-256 `DD3008CBA6AFB4DA38A3DDC7A13F6BEF8A1437706B1F9275501C0E643321D901`. Zero `[E]`, 120 equip + 129 unequip, `source-drift=none`.

| 判据 | 读数 | 裁定 |
| --- | --- | --- |
| B-A 资源/载体 | 唯一 `MT_Idle.HKX`，`binding_index=1022`；`data_fnv1a64=F56EE1500EB5A3D0`、`block_offsets_fnv1a64=F17EBD9ADA8CF785`、`map_fnv1a64=077954859409395E`；duration/spline 字段逐位相同 | PASS |
| B-B 读取完整性 | 891 条 track，`two_read_equal=9/9`，`nonfinite=0` | PASS |
| B-C 独立真值（位精确） | `bits_fnv1a64=0FAB995615D7BFB2` vs `8E2E1D12B040807D`；5418/8910 逐位相同（60.81%），max abs `1.76429749e-05` | **FAIL** |
| B-D 运行完整性 | 一次候选实验、零 `[E]`、身份匹配 | PASS |

**Channel totals**: translation 1970/2673 exact, max abs 1.764e-05; rotation 1095/3564 exact, max abs 3.166e-06; scale 2353/2673 exact, max abs 3.578e-07. The differences are float32 arithmetic order: t=0 translation 272/297 exact (rest 1 ULP), runtime/offline quaternion norm errors match (3.9807e-4 vs 3.9814e-4 at t=25), and a derived-60fps mapping would differ by ~1 frame at t=25, far above 1.76e-05. **K2-C4 remains NOT_READY under B1; no tolerance.**

<a id="v100a-g5cal-control-b2-20261114"></a>
## v100a G5-CAL control B B2 build and deployment (2026-11-14, deployed; B2 run below)

**Commit**: `9db4adf feat(g5-cal): record control B B1 failure and register B2 bound`. Single-attempt gating (`control_sample_attempted`) so the probe no longer re-runs in the unequip segment; B2 analytic bound registered in the diagnostics README before the new run. Release build exit 0.

Identity `CharacterPanel-scenegraph-v100a-g5cal-control-b2-9db4adfd5e-cl94faaed0c6-20261114T055621Z` (clean tree).

| Matching local file | Bytes | SHA-256 |
| --- | ---: | --- |
| [CharacterPanel.dll](../dist/g5-cal-control-b-v100a-20261114/CharacterPanel.dll) | 1931264 | `12b394446e88aedfc4e2a07f0b5abfe736a2c31e1172d3d0b8bf58ba30b0ab6d` |
| [CharacterPanel.pdb](../dist/g5-cal-control-b-v100a-20261114/CharacterPanel.pdb) | 50589696 | `aaba572da020e0de6f81152a342b19d9692abbf9c1a46d882829813f9b8afab6` |
| [CharacterPanel.ini](../dist/g5-cal-control-b-v100a-20261114/CharacterPanel.ini) | 12596 | `d8b6b7a7ca857bfe06e6ed15e9520158aa3c0e3581ec9614c572e96ee502b752` |

**Deployed 2026-11-14**: v100a DLL/PDB copied with source+destination hash checks; INI unchanged from B1. [MANUAL.md](../dist/g5-cal-control-b-v100a-20261114/MANUAL.md).

<a id="g5-cal-control-b-v100a-b2-run2-20261114"></a>
## G5-CAL control B v100a B2 run 2 (2026-11-14 13:59, **PASS — bounded**)

**Artifact**: v100a DLL `12B39444…0B0AB6D`, PDB `AABA572D…B8AFAB6`, INI `D8B6B7A7…02B752`, identity `CharacterPanel-scenegraph-v100a-g5cal-control-b2-9db4adfd5e-cl94faaed0c6-20261114T055621Z`. Log [CharacterPanel-g5cal-control-b-v100a-run2-20261114-1359.log](diagnostics/CharacterPanel-g5cal-control-b-v100a-run2-20261114-1359.log), 343,700 B, SHA-256 `655E9C52102EE21EE1C593A05F2DE27A4D871499AE02873EC8DAB137711618B4`. One manifest, zero `[E]`, 120 equip + 129 unequip, `source-drift=none`.

| 判据 | 读数 | 裁定 |
| --- | --- | --- |
| B-A 资源/载体 | `binding_index=1022`，`map_match=true`，`data_fnv1a64=F56EE1500EB5A3D0`，`block_offsets_fnv1a64=F17EBD9ADA8CF785` | PASS |
| B-B 读取完整性 | 891 条 track，`two_read_equal=9/9`，`nonfinite=0` | PASS |
| B-C2 有界真值 | 3492 个非零差分量，0 violation；最大比值 `0.4860`（t=25、track 92、t.x；diff 1.718e-7 / bound 3.536e-7） | **PASS** |
| B-D 运行完整性 | 一次 manifest、零 `[E]`、DLL/PDB/INI 与部署逐字节一致 | PASS |

**Verdict**: K2-C4 control B = **READY (bounded)** for `female\mt_idle.hkx` (113,920 B, `0EF8248C…BCD73C7`), the 9 fixed times, the candidate MT_Idle binding (`binding_index=1022`, map 0..98), single-layer direct `SamplePartialTracks`, and this v100a process. B1's bit-exact FAIL remains on record; B2 is a new batch with an analytic bound (`2·step`/`32·eps` chosen after B1 and disclosed). No `tau_p/tau_r/tau_s/epsilon_t`, no CAL2 three-process/120-generation claim, no K1/K5/K6/G5 closure.

<a id="deploy-state-20261114-session"></a>
## 2026-11-14 会话部署轨迹与当前安装

本次会话（详见 [会话总结](diagnostics/test-results-20261118.md#g5-qualification)）依次构建并部署 5 个版本，每次部署前备份上一版三件套并做源/目标哈希核对：

| 版本 | 身份 | 用途 | DLL SHA-256（前 8） | 备份目录 |
| --- | --- | --- | --- | --- |
| v100 | `…3378889e91…` | 控制 B 方案 A / B1 位精确 FAIL | `409C2684` | `deploy-backup-20261114-v99b-v100pre/` |
| v100a | `…9db4adfd5e…` | B2 有界 PASS → K2-C4 READY（bounded） | `12B39444` | — （见 `deploy-backup-20261114-v100a-v101pre/`） |
| v101 | `…9d0d2219cb…` | 候选侧 K1 census（K1C-1–4 PASS） | `C38C179C` | `deploy-backup-20261114-v101-v101apre/` |
| v101a | `…4f42e9615f…` | 源自然游玩 census（首轮 INVALID，cap 耗尽） | `07EB7633` | `deploy-backup-20261114-v101a-v101bpre/` |
| v101b | `…4d92f4ad8c…` | 触发收敛 + cap 24（源 S1–S4 PASS） | `87D1B417` | — （当前安装） |

**当前 MO2 安装（会话结束状态，`E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\`）**：

| 文件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 1,956,864 | `87d1b4178c4198772af0c60e3937d7e35d41d01af3c0f04a2694f884456e8d72` |
| CharacterPanel.pdb | 50,974,720 | `e3cb4df02fca612819de974b297315da4f47e6f63277a1808af35a19af6f17d1` |
| CharacterPanel.ini | 13,176 | `2964009c49ef55ff3befd1f648059dbc13ba97e3fa0769d8f6ec15d2a91a854e` |

运行档 = v101b 源侧自然游玩档：`IndependentGraph=off`、`SourceTimeline=on`、`SourceTimelineGraph=DefaultFemale`、`SourceTransientWatch=false`、`ClipIdentityCensus=true`、`ControlSample=false`、`SamplingLiveness=off`、`ObservationSnapshot=false`，其余实验键 off。该档**不是默认产品档**；`config/CharacterPanel.ini` 保持全键默认 off。分支 `oar-idle3` 领先 `origin/oar-idle3` 43 提交、未推送。

<a id="v102-g5k2c1-equipdump-20261114"></a>
## v102：K2-C1 EquipmentStateDump 仪器（2026-11-14 构建并部署）

[C-G5-CAL K2-C1/C2 登记](independent-behavior-graph.md) §四 预注册的装备全态仪器：新键 `[Experiment] EquipmentStateDump`（默认 off）在既有 `ANIMATION WORLD` panel-open/equipment 快照行尾追加只读 ` armor=slots=31 worn=N <slot>:<formid>,…`（`Actor::GetWornArmor` 逐掩码槽枚举，31 槽含 kFX01；采集前把预注册的"42 槽"修订为 31，见该节修订说明）。键 off 时行与历史格式逐字节一致；不新增 hook、不写图、不采样姿态。提交 `bd630da`（settings.h/.cpp、controller.cpp、config/CharacterPanel.ini、K2-C1/C2 README 修订）。

**构建**：`cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v102-g5k2c1-equipdump -DVCPKG_MANIFEST_INSTALL=OFF` + `cmake --build --preset Release --parallel 2`，均 exit 0（VS 2022/v143 14.44.35207、Windows SDK 10.0.26100.0、`x64-windows-static-md`、断网 FetchContent）。身份 `CharacterPanel-scenegraph-v102-g5k2c1-equipdump-bd630daacc-cl94faaed0c6-20261114T082611Z`（首次构建带 `+dirty` 的 DLL 未部署，干净重建后部署）。

| 工件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 1,969,152 | `32ff383e4edffd2de43e380eb3ffc75366f02b3944220b961b7ffa13aec4185c` |
| CharacterPanel.pdb | 50,991,104 | `c3a7ed4579bb20ccfa8709e5e182386715471f3f22db71d39774bc92d6ba85b1` |
| 运行档 CharacterPanel.ini | 11,767 | `0e789f8a0673bac822173e2353f90bca1b0ba32905dbfde3fcbf50474457cf35` |

**运行档**：v96a 候选档（`deploy-backup-20261112-v96a-v97pre/` 的 `f41990d2…`，逐键断言打印核对）+ 尾部追加 `EquipmentStateDump=true`，存 `dist/g5-k2c1c2-20261114/CharacterPanel.ini`。键面：`IndependentGraph=inject`、`CandidateInputProbe=true`（空变量 observe-only）、`CandidateEquipPrime=true`、`CandidateEquipPrimeBranch=true`、`CandidateUnequipProbe=true`、`CandidateUnequipEvent=Unequip`、`EquipmentStateDump=true`；`DisplayPose/Step/SourceTimeline/SourceTransientWatch/SourceEventCapture/SourceWriteCapture/OarContextWatch/SamplingLiveness` 全 off，`ControlSample/ClipIdentityCensus/ObservationSnapshot` 缺省（=off）。

**部署（2026-11-14 16:2x）**：先备份当前 v101b 安装 → `dist/deploy-backup-20261114-v101b-v102pre/`（DLL `87d1b417…`、PDB `e3cb4df0…`、INI `2964009c…`，与[会话总结](diagnostics/test-results-20261118.md#g5-qualification)登记一致）；随后安装 v102 三件套，安装后哈希逐位核对一致，DLL 身份串在安装位提取确认。

**运行记录（v102 run 1，2026-11-14 20:11-20:14）**：一次 panel 窗口按协议完成；`EXPERIMENT setting EquipmentStateDump=true`，`ANIMATION WORLD` 行含 `armor=slots=31 worn=9`，零 `[E]`、无崩溃；equip 120/120 + unequip completed=129（state-12-to-0）；clip 族 1HM、零 H2H。护甲 9 件经存档表解析全部落位、存档身份 Save116 登记，K2-C1 关闭（一项 OAR 命中偏差登记）。详见 [K2-C1/C2 登记 §六](diagnostics/g5-k2c1c2-20261114/README.md)。日志归档 [CharacterPanel-g5k2c1c2-equipdump-v102-run1-20261114-2011.log](diagnostics/CharacterPanel-g5k2c1c2-equipdump-v102-run1-20261114-2011.log)（177,630 B，SHA-256 `b33c452c…2e2d4385`）。

**上机协议（已执行，存档）**：与 v96a run 1 相同的冻结场景——同存档（1H+Candlelight 收鞘）、一次 panel 窗口（F7 开 20 秒时间线不可用，本档走 panel-open）、装备/卸下路径与 v96a 相同；唯一变化是 `EquipmentStateDump=true`。运行后判据：`ANIMATION WORLD` 行含 `armor=slots=31`、零 `[E]`、无崩溃、hands/drawn 与 v96a L604 逐字一致；日志归档进 `docs/diagnostics/` 后按 K2C1-2/K2C1-3 裁定 C1 关闭。运行档不是默认产品档；`config/CharacterPanel.ini` 保持全键默认 off。

<a id="v103-g5k5-fullsample-20261114"></a>
## v103：K5 完整采样/层审计/对账仪器（2026-11-14 构建并部署）

[K6 计划](diagnostics/g5-k6-plan-20261114/README.md) §十 实现预注册的 K5 三仪器：新键 `[Experiment] K5FullSample`（CPK5 格式 v1 快照写入器，逐 clip 资源身份列，K3 共享触发点、两读规则与轨道提取；同 on 时 K3 抑制并声明）、`K5LayerAudit`（四个预注册审计点 post-activate/equip-mid/equip-settle/unequip-complete 的活动节点 vtable 分类 + K5 LAYER/K5 AUDIT 行；`hkbBlendingBehavior` 无 CommonLibSSE 布局 → 落 unknown，为 K5-5 的显式缺项）、`K5Reconciliation`（K5 RECON 行 + JSON 账本；候选侧在 K5FullSample on 时自动对账，此键只管源侧 F7 窗口）。三键全 off 时输出与 v102 逐字节一致；复用 `read_animation_resource_identity`（control_sample 零改动）；身份缓存 64 项、命中校验 duration/map_count/spline-data-bytes。提交 `9e83ff8`（k5_snapshot_policy.h、k5_audit.h/.cpp、settings.h/.cpp、independent_graph.cpp、probe_liveness.cpp、config/CharacterPanel.ini、CMakeLists）。

**构建**：`cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v103-g5k5-fullsample -DVCPKG_MANIFEST_INSTALL=OFF` + `cmake --build --preset Release --parallel 4`，均 exit 0。身份 `CharacterPanel-scenegraph-v103-g5k5-fullsample-9e83ff8e8f-cl94faaed0c6-20261114T134329Z`（首建于提交前，`+dirty` 未部署；提交 `9e83ff8` 后重配置干净重建部署）。

| 工件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,007,552 | `8c3857a39479c172f894c73449677adf3bb19dbd6baf6718609d0d85ea58e5ef` |
| CharacterPanel.pdb | 51,367,936 | `49581217b75ff7a93646c8ff106a045584071eaea54f214cfdc4627f83045566` |
| 运行档（inject）CharacterPanel.ini | 12,125 | `76f2bebb03deaed6c9b5e0987dfa8e3bbbd00ac1e54323d2af2c5edb1be0b885` |
| 运行档（source）CharacterPanel.ini | 12,322 | `21bd938b94268c3da7a81ebaa6bdee75ad4d49e9c4c36114c052142fc626ec2b` |

**运行档**：`dist/g5-k5-20261114/`。inject 档 = v98 档派生（`dist/g5-k3c-v98-20261113/`）：`IndependentGraph=inject`、`CandidateInputProbe=true`、`CandidateEquipPrime=true`、`CandidateEquipPrimeBranch=true`、`CandidateUnequipProbe=true`，`ObservationSnapshot` 改 false（K5 写入器接替，`K5 MODE k3-suppressed` 不出现——两键不同时 on），追加 `K5FullSample/K5LayerAudit/K5Reconciliation=true`。source 档 = v99b 档派生（`dist/g5-k3s-v99b-20261113/`）：`IndependentGraph=off`、`SamplingLiveness=on`、`ObservationSnapshot=false`，追加 `K5FullSample=true`、`K5Reconciliation=true`。逐键断言 grep 核对通过。

**部署（2026-11-14 21:4x）**：先备份当前 v102 安装 → `dist/deploy-backup-20261114-v102-v103pre/`（DLL `32ff383e…`、PDB `c3a7ed45…`、INI `0e789f8a…`，与 v102 登记一致）；随后安装 v103 三件套（inject 档为安装位 INI），安装后哈希逐位核对一致，DLL 身份串在安装位提取确认。一次登记偏差：首次安装 cp 多源复制把 inject 档写成 `CharacterPanel-inject.ini` 旁路文件（游戏加载位仍是 v102 INI），当即删除旁路文件并以显式目标名重装，随后核验通过——该偏差只影响本会话安装瞬间，未进入任何游戏会话。

**上机协议（待运行）**：
1. **候选侧 run 1**（inject 档已在安装位）：Save116 加载 → panel 窗口按 v96a/v102 同链（inject → 同帧 5 写 prime + `WeapEquip` → equip 120 步 → settle 87/101 → `Unequip` id=144 → unequip 129 步 completed）→ 关窗。判据：`K5 SNAPSHOT open/close`、`K5 RECON side=candidate`、4 组 `K5 AUDIT`（post-activate/equip-mid/equip-settle/unequip-complete）、JSON 账本写出；零 `[E]`；equip 120/120 + unequip completed=129（state-12-to-0）；clip 族 1HM、零 H2H。
2. **源侧 run 2**：换装 source 档（`cp dist/g5-k5-20261114/CharacterPanel-source.ini` → 安装位 `CharacterPanel.ini`），Save116 加载 → F7 开 probe 窗口（v99b 式自然游玩：装备→稳定→卸下→稳定）→ 20 s 窗口正常关闭。判据：`K5 SOURCE open/close`、`K5 RECON side=source`（K5Reconciliation on）、JSON 账本；零 `[E]`；记录数在 cap 1,400 内且卸下完成覆盖在窗口内。
3. 两个运行档都**不是默认产品档**；`config/CharacterPanel.ini` 保持全键默认 off。运行后日志/工件归档进 `docs/diagnostics/`，按 K5-1…K5-8 裁定 K6 关闭。

## Track 2 运行档派生（2026-11-14，纯 INI，零代码/零构建）

[Track 2 预注册](diagnostics/g5-track2-20261114/README.md)（评审已通过，§九决策 1 批准）§六 的四个运行档派生入 `dist/g5-track2-20261114/`（`/dist/` 为 gitignored 部署区，本节按哈希登记）。v103（DLL `8c3857a3…`）已含全部所需仪器键，本步零构建。

| 运行档 | 用途 | 派生基线 | 字节 | SHA-256 |
| --- | --- | --- | ---: | --- |
| CharacterPanel-track2-census-inject.ini | Run 0a 候选侧 census + T2-C5 装备重验 | `dist/CharacterPanel-g5k1-census.ini`（v101 协议档）+ 唯一新增 `EquipmentStateDump=true`（3 行注释） | 13,313 | `c05b9b91…03a6a` |
| CharacterPanel-track2-census-source.ini | Run 0b 源侧 census（F7 自然游玩窗口） | `dist/CharacterPanel-g5k1-source-census.ini` 逐字节复制 | — | `2964009c…a854e`（与 v101b 运行档登记哈希一致） |
| CharacterPanel-track2-k5-inject.ini | Run 1 候选姿态采集 | `dist/g5-k5-20261114/CharacterPanel-inject.ini` 逐字节复制 | 12,125 | `76f2bebb…be0b885`（与 v103 inject 档一致） |
| CharacterPanel-track2-k5-source.ini | Run 2 源姿态采集 | `dist/g5-k5-20261114/CharacterPanel-source.ini` 逐字节复制 | 12,322 | `21bd938b…fc626ec2b`（与 v103 source 档一致） |

全部 UTF-8 无 BOM、CRLF（census 基线档为 CRLF，插入行以 `\r\n` 保留）；census-inject 与基线逐行 diff 仅为新增 4 行。启用键表与换档/核验流程见 `dist/g5-track2-20261114/README.md`（本地清单）。三个逐字节复制档的哈希与既有登记值一致，构成运行身份连续性锚点。

**换档纪律（v103 run 2"换档未落位"教训）**：覆盖安装位 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\CharacterPanel.ini` 前先备份；换档后以日志身份行与安装位哈希核对确认落位，再启动游戏。

<a id="v104-g5cal2-grid-20261115"></a>
## v104-g5cal2-grid（2026-11-15，CAL2 控制 B 网格仪器）

[C-G5-CAL2 v1](diagnostics/g5-cal2-20261115/README.md) §九 的实现落地：`ControlSampleGrid` 网格仪器（每代载体 FNV 重验 + 两次 `SamplePartialTracks` 逐位比较 + 四点 TSC + 首读原始位值入 CGRD v1 工件；off 路径与 v103 逐字节一致；armed 时抑制九时间采样并出声明行）。离线策略测试 8/8 PASS（G1–G4，含 float64→float32 规则对全部 120 个网格时间的重算逐位一致）。

**构建**：提交 `d61a6e1` 后 `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v104-g5cal2-grid -DVCPKG_MANIFEST_INSTALL=OFF` + `cmake --build build --config Release --parallel 4`，exit 0。身份 `CharacterPanel-scenegraph-v104-g5cal2-grid-d61a6e19b9-cl94faaed0c6-20261115T073547Z`（无 `+dirty`）。

| 工件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,025,984 | `7d270e7dfc35ccadcca0807472356aa81e3dda3efa912d516479605470d6f9df` |
| CharacterPanel.pdb | 51,515,392 | `b2232180b7ec250ac7aebb37fa79536fd0ab7edd8df87321420a88bba31c2ac1` |
| 运行档 CharacterPanel-g5cal2-grid-inject.ini | 12,413 | `bbfe2b8bfad11fa97cfb151bcdcd3e6460184a9487354928067cac59f1eafbb2` |

**运行档派生**：`dist/g5-cal2-20261115/CharacterPanel-g5cal2-grid-inject.ini` = `dist/g5-track2-20261114/CharacterPanel-track2-k5-inject.ini` 派生：`K5FullSample/K5LayerAudit/K5Reconciliation` 三键 false（CAL2 运行不与 K5 并跑），追加 `ControlSample=false` + `ControlSampleGrid=true`（2 键 + 4 行注释）。逐键断言 grep 核对通过：`IndependentGraph=inject`、v96a 链四键（Probe observe-only/Prime/PrimeBranch/Unequip id=144）原状、`DisplayPose/DisplayStep/SourceTimeline/SamplingLiveness/OarContextWatch/ObservationSnapshot` 全 off。网格真值（121 时间 × 99 轨 + BOUNDS 节）已登记于 [CAL2 §十](diagnostics/g5-cal2-20261115/README.md#十v104-构建与网格真值转储登记2026-11-15)。

**部署（2026-11-15，已完成；run 1–3 已上机）**：先核对安装位与登记一致（v103 DLL `8c3857a3…` + PDB `49581217…` + INI `21bd938b…` k5-source 档）→ 备份三件套至 `dist/deploy-backup-20261115-v103-v104pre/`（哈希与登记逐位一致）→ 显式目标名安装 v104 三件套；装后哈希逐位核对（DLL `7d270e7d…`、PDB `b2232180…`、INI `bbfe2b8b…`）、无旁路文件、安装位 INI 键位复验（inject + ControlSampleGrid=true + K5 三键 off + ControlSample=false + v96a 链键原状）与 DLL 身份串提取确认（v104-g5cal2-grid-d61a6e19b9）。**run 1/2/3 已分别于 2026-11-15 20:59 / 21:29 / 21:35 上机**：均 121 代 `close=complete`，C2-A/B/C/E/F 在 [CAL2 §十二](diagnostics/g5-cal2-20261115/README.md#cal2-c2e-oar-addendum) 的 OAR 精确豁免下通过；**三进程两两 119,790/119,790 逐位相同**，**C2-D PASS（3/3），K2-C4 升 grid READY**；日志/工件与三进程裁定已归档于 CAL2 §十一。上机步骤：
1. **备份**当前安装位三件套 → `dist/deploy-backup-20261115-v103-v104pre/`。
2. **安装** v104 三件套（`build/Release/CharacterPanel.dll/.pdb` + `dist/g5-cal2-20261115/CharacterPanel-g5cal2-grid-inject.ini` → 安装位 `CharacterPanel.ini`），安装后哈希逐位核对 + 日志身份行确认落位（换档纪律：先核对再启动）。
3. **3 个独立进程**（每进程：启动游戏 → Save116 → panel 窗口一次走完 v96a 链 → 退出）：判据 = `CONTROL GRID phase=manifest`（times=121 baseline=1）+ `phase=carrier`（唯一、三 FNV 逐位）+ 121 行 `phase=gen`（two_read_equal=1、identity_ok=true）+ `phase=close status=complete generations=121`；零 `[E]`；equip 120/120 + unequip completed=129。工件 = 安装位日志旁 `CharacterPanel-g5cal-grid-<identity>-<UTC>.bin`（484,596 B）。
4. 运行后：日志/工件归档进 `docs/diagnostics/`，`tools/cal2_adjudicate.py` 离线裁定（C2-A..F），三进程全过 = K2-C4 升网格 READY。run 1–3 已归档；正式批次使用 `--track2-oar-exemption`（§十二）并保留 `cal2-adjudication.json`/summary。

<a id="v110-g5trans-probe-20261118"></a>
## v110-g5trans-probe（2026-11-18，C-G5-TRANS v1 只读探针）

[C-G5-TRANS v1](diagnostics/g5-transition-probe-20261118/README.md) 的实现：新键 `TransitionStateProbe`（默认 off）在既有 K5 候选/源采样点记录 state-machine `activeTransitions`（0x28 步长）与 `hkbBlenderGenerator` 的 `blendParameter`/`endIntervalWeight`/child weight。候选直接格式化；源侧使用独立 2,048 条 ring，渲染 drain 输出；CPK5/CPK5S 记录布局不变，无新 detour/hook、无图/姿态/变量写入。

**离线测试**：`transition_probe_test`（容量/记录预算、名称截断、side/segment/class 名称、overflow mask、零记录）5/5，exit 0：

```powershell
cl /nologo /std:c++latest /EHsc /W4 /WX /utf-8 /I src tests\transition_probe_test.cpp /Fo:build\transition_probe_test.obj /Fe:build\transition_probe_test.exe
build\transition_probe_test.exe
```

**构建**：提交 `de954f7` 后干净树 `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v110-g5trans-probe-20261118` + `cmake --build --preset Release`，exit 0；`/W4 /WX` 无新增告警（仅既有 D9025 `/Ob2`→`/Ob3` 提示）。身份 `CharacterPanel-scenegraph-v110-g5trans-probe-20261118-de954f7c39-cl94faaed0c6-20261118T143148Z`（无 `+dirty`）。

| 工件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,059,776 | `393421ead8000ae8560d908a600d2e3d9e05eef86eb2ee409fef0cd24044a2fa` |
| CharacterPanel.pdb | 51,982,336 | `466f4bebb835b55b3259a2e9ca6ee6b890de38dc9500b5664276e820a83a410e` |

**部署（2026-11-18，已完成；候选 run 1 已上机）**：安装位 v104 三件套先备份到 `dist/deploy-backup-20261118-v104-v110pre/`（DLL `7d270e7d…`、PDB `b2232180…`、CAL2 INI `bbfe2b8b…`，逐位核对）。随后安装 v110 DLL/PDB 与候选档 `dist/g5-transition-20261118/CharacterPanel-g5trans-candidate.ini`（12,419 B，`7deb21e5…d06531`）；安装位三件套哈希与源逐位一致（DLL `393421ea…44a2fa`、PDB `466f4beb…a83a410e`、INI `7deb21e5…d06531`），DLL 身份串为 v110 身份。安装位 INI 复核：`inject / K5FullSample=true / K5LayerAudit=false / K5Reconciliation=false / TransitionStateProbe=true / SamplingLiveness=off`。源档 `CharacterPanel-g5trans-source.ini`（12,473 B，`a94a3bb9…d6ad6f`）已派生但未安装。候选 run 1 已完成，K5 链有效但探针批次 INVALID（见下）；v110 原生过渡/Blender 行为仍未获有效读数。

**候选 run 1（2026-11-18 22:46–22:51，探针批次 INVALID）**：K5 链本身 249/249、equip 120、unequip 129、`state-12-to-0`；探针 249 header、996 SM、0 EFFECT、271 BLENDER、548 CHILD、271 INTERNAL；每条 header `flags=0x0002`（4 个状态机上限 overflow），全部 SM `transitions=0`。Track 2 环境正确：OAR 关闭是该档设计（`oar-api=unavailable`、base `1hm_idle.hkx`、唯一 OAR `[E]` 为 §十二 豁免），`identity-failed=1` 为已知 SCAR dummy 记账（completed=87，`data_fnv=0`）；TP-1 PASS（Track 2 豁免内）。equip 1–13 没有 `State3` Blender，TP-2/3/5 INVALID/NOT OBSERVED。需 v2（更高 SM/effect 上限、候选 `e_post_update`/`e_pre_sample` 与源 63589 入口、装备 Blender 父链/运行时类定位；保持 `AE-Track2`，不要恢复 OAR）。日志/K5 工件已归档于 [`docs/diagnostics/g5-transition-probe-20261118/run1-candidate/`](diagnostics/g5-transition-probe-20261118/run1-candidate/README.md)。

<a id="v111-g5trans-probe-v2-20261118"></a>
## v111-g5trans-probe-v2（2026-11-18，C-G5-TRANS v2）

[C-G5-TRANS v2](diagnostics/g5-transition-probe-v2-20261118/README.md) 的实现：record v2 增加 `phase`/`commanded`/`probe_seq`；SM/effect 上限 4→16、Blender 4→8、child/internal 4→8、source ring 2,048→2,560。候选在 `e_post_update`/`e_pre_sample`/`e_post_sample` 三点记录，equip `commanded=1..13` 的 `pre_sample` 输出 `TRANSITION CENSUS`；源在 63589 entry 记录 pre-sample、63856 return 记录 post-sample，按 `probe_seq` 配对。仍只读、无新 detour、CPK5/CPK5S 布局不变；环境保持 `AE-Track2`（OAR 关闭是设计）。

**离线测试**：`transition_probe_test` 5/5，exit 0（同 v1 命令）。**构建**：提交 `15f75ac` 后干净树 `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v111-g5trans-probe-v2-20261118` + `cmake --build --preset Release`，exit 0；身份 `CharacterPanel-scenegraph-v111-g5trans-probe-v2-20261118-15f75ac27b-cl94faaed0c6-20261118T150516Z`（无 `+dirty`）。

| 工件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,065,920 | `dc89538521072489b90d2f1e144cac6f8a644c0e1f488b2a85458753dd7ddb6b` |
| CharacterPanel.pdb | 52,113,408 | `fe269ce44463675f8206b0023787182fd7600c84bda50dbd3463faf06898bb28` |

**部署（2026-11-18；候选 run 2 已上机）**：v110 三件套备份到 `dist/deploy-backup-20261118-v110-v111pre/`（DLL `393421ea…`、PDB `466f4beb…`、候选 INI `7deb21e5…`）。v111 DLL/PDB + 候选档 `dist/g5-transition-v2-20261118/CharacterPanel-g5trans-candidate.ini`（`7deb21e5…`）安装，安装位哈希/身份逐位核对通过（DLL `dc895385…`、PDB `fe269ce4…`、身份 `…-v111-g5trans-probe-v2-…`）。源档 `a94a3bb9…` 未安装。下一步：候选 run 2 已跑（见下）；源侧待跑。

**候选 run 2（2026-11-18 23:09–23:15）**：K5 249/249、equip 120、unequip 129、`state-12-to-0`；747 探针 header（3 phase ×249）、6,672 SM、78 EFFECT（26 个 transition 实例）、813 BLENDER、1,276 census；flags `0x0000`×675、`0x0002`×72（equip 87–98、unequip 1–12；equip 1–13 clean）。`Default_Behavior` `0→10` 在 cmd=1 采到 blending transition（duration 0.2、time-in 0.016667）；`10→1` 在 cmd=87–98 完整推进到 0.183333（=duration−1/60），12 点姿态 PC1 99.83%、Pearson 0.992817；census 无 `State3`，TP-5 未目击。完整记录见 [`run2-candidate`](diagnostics/g5-transition-probe-v2-20261118/run2-candidate/README.md)。

<a id="v112-g5trans-probe-v3-20261118"></a>
## v112-g5trans-probe-v3（2026-11-18，C-G5-TRANS v3）

[C-G5-TRANS v3](diagnostics/g5-transition-probe-v3-20261118/README.md) 的实现：record version 3；SM/effect 16→32；每条 SM/EFFECT/BLENDER/CHILD/INTERNAL 行增加 `segment=`；`Default_Behavior` 的每条 SM 行后输出 `TRANSITION AUX`（`transitionFlags +0xC0`、`wildcardTransitionFlags +0xD0`、`delayedTransitions +0xE0` 的 data/size/capacity + 最多 0x10 bytes raw hex）；census 增加 `hkbBehaviorReferenceGenerator`/`hkbModifierGenerator` 分类。仍只读、无新 detour、CPK5/CPK5S 不变，环境保持 `AE-Track2`。

**离线测试**：`transition_probe_test` 5/5，exit 0。**构建**：提交 `3e273e6` 后干净树 `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v112-g5trans-probe-v3-20261118` + `cmake --build --preset Release`，exit 0；身份 `CharacterPanel-scenegraph-v112-g5trans-probe-v3-20261118-3e273e68e6-cl94faaed0c6-20261118T154505Z`（无 `+dirty`）。

| 工件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,070,016 | `57e02ed6cb9f9f96d0fb8098c32fd2f258ff83985bf3cda63a1fc538d2dd4340` |
| CharacterPanel.pdb | 52,203,520 | `e099237dc51dc4a2fa553e031e5b47db792b7229a330846f5edda8fa0efff7ad` |

**部署（2026-11-18；未上机）**：v111 三件套备份到 `dist/deploy-backup-20261118-v111-v112pre/`；v112 DLL/PDB + 候选档 `dist/g5-transition-v3-20261118/CharacterPanel-g5trans-candidate.ini`（`7deb21e5…`）安装，安装位哈希/身份逐位核对通过（DLL `57e02ed6…`、PDB `e099237d…`）。源档未安装。下一步：候选一次 panel，检查 overflow=0、segment 每行、Default_Behavior AUX；10→1 仍应到 0.183333。

**候选 run 1（2026-11-18 23:49–23:54）**：K5 249/249、equip 120、unequip 129、`state-12-to-0`；747 header、6,780 SM、78 EFFECT、813 BLENDER、2,241 AUX、1,276 census；**全部 header `flags=0x0000`**。`0→10` cmd=1 parent blending transition（duration 0.2、time-in 0.016667）；`10→1` cmd=87–98 到 0.183333，12 点 PC1 99.83%、Pearson 0.992817（与 v2 逐位复现）。AUX `transitionFlags` size 4 head `0000E9D1`、wildcard 7 零、delayed size 0，cmd 1–13 恒定；census 仍无 `State3`。完整记录见 [`run1-candidate`](diagnostics/g5-transition-probe-v3-20261118/run1-candidate/README.md)。

<a id="v113-g5trans-probe-v4-20261119"></a>
## v113-g5trans-probe-v4（2026-11-19，C-G5-TRANS v4）

[C-G5-TRANS v4](diagnostics/g5-transition-probe-v4-20261119/README.md) 的实现：新增 log-only 的 `TRANSITION MODIFIER`/`TRANSITION MODIFIER BIND`。对每个 active `hkbModifierGenerator`（HKX2 布局 `modifier +0x48`/`generator +0x50`）读取 modifier 的 vtable/name/id/enable、子 generator 的 vtable/class、`hkbVariableBindingSet` 的 bindings（`memberOffset/variableIndex/mode/memberType`），并把变量名/类型/当前 word 从 `behavior->data` 与 `variableValueSet` 解出；cap 8 modifier / 8 binding，summary 行带 overflow。仍只读、无新 detour、CPK5/CPK5S 不变、`AE-Track2`/OAR 关闭保持。

**离线测试**：`transition_probe_test` 5/5，exit 0。**构建**：提交 `114f877` 后干净树 `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v113-g5trans-probe-v4-20261119` + `cmake --build --preset Release`，exit 0；身份 `CharacterPanel-scenegraph-v113-g5trans-probe-v4-20261119-114f877e8d-cl94faaed0c6-20261118T161425Z`（无 `+dirty`）。

| 工件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,076,672 | `228614da3cda93d9c65e167e153676140faed46ea7b7e5d0aa7a78c73dbd74c6` |
| CharacterPanel.pdb | 52,252,672 | `69ab68ad1d888664008ccefff9f42a13600b7574f1cb84a70e43208986b172ac` |

**部署（2026-11-19；未上机）**：v112 三件套备份到 `dist/deploy-backup-20261119-v112-v113pre/`；v113 DLL/PDB + 候选档 `dist/g5-transition-v4-20261119/CharacterPanel-g5trans-candidate.ini`（`7deb21e5…`）安装，安装位哈希/身份逐位核对通过（DLL `228614da…`、PDB `69ab68ad…`）。源档未安装。下一步：候选一次 panel，观察 `BodyWeightBlendModifier`/`WeapEquipModifierGenerator`/`MT_Default_MG` 绑定的 word/float 在 equip cmd 1–13 是否变化；`10→1` 12 点相关复算。

**候选 run 1（2026-11-19 00:35–00:37）**：K5 249/249；747 header 全 `flags=0x0000`；`TRANSITION MODIFIER` 2,379、`BIND` 537、summary overflow 全 false。equip cmd=1 有 4 个 active modifier，cmd=2–13 只剩两个 bindings=0 的 modifier；BIND word `TurnDelta`=5.0、`Speed`=1.0 恒定——**modifier 绑定变量判负（H-M1）**。`10→1` 12 点 PC1 99.83%/Pearson 0.992817 复现。剩余假设域：`WeapEquip.hkb` 子图、`allPartitionMemory`、`hkbBlendingBehavior`。完整记录见 [`run1-candidate`](diagnostics/g5-transition-probe-v4-20261119/run1-candidate/README.md)。

<a id="v114-g5trans-subgraph-20261119"></a>
## v114-g5trans-subgraph-20261119（2026-11-19，C-G5-TRANS v5）

[C-G5-TRANS v5](diagnostics/g5-transition-probe-v5-20261119/README.md) 的实现：新增默认关闭的 `[Experiment] TransitionSubgraphProbe`，候选专用、log-only。复用现有三个 K5 相位，在 `log_transition_modifiers` 之后从主图 `activeNodes` 找 `hkbBehaviorReferenceGenerator`，读其 `behavior +0x50`（AE 1.6.1170 离线审计；`behaviorName +0x48`），校验 `hkbBehaviorGraph` vtable 后读取 `activeNodes +0x98`/`isActive +0x12C`，按 `hkbNodeInfo` 0x90 步长枚举子图，输出 `TRANSITION SUBGRAPH`/`NODE`/`SM`/`BLEND`/`CHILD`/`SUMMARY`。窗口限定 equip cmd 1–13、unequip cmd 1–12；cap 8 BFR / 256 node / 8 SM / 8 Blender / 8 child；所有指针经 `plausible_object_pointer`，不调用图函数、不写图/姿态/变量、不新增 detour，`TransitionProbeRecord`/CPK5/CPK5S/源 ring 均不变。

**离线测试**：`transition_probe_test` 8/8，exit 0（v1–v4 的 5 例 + v5 的容量、窗口、状态名 3 例）。**构建**：提交 `9400314` 后干净树 `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v114-g5trans-subgraph-20261119` + `cmake --build --preset Release`，exit 0；身份 `CharacterPanel-scenegraph-v114-g5trans-subgraph-20261119-94003147d5-cl94faaed0c6-20261119T145712Z`（无 `+dirty`）。

| 工件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,091,520 | `523b097dfc65ea10becbf4d506b49038b12d1742ab1cb55fc22e3e105dd6fe6e` |
| CharacterPanel.pdb | 52,383,744 | `d954ee51368ae07624793d3c7201297428ca849ca13edb24e89506ba1a250c8f` |

**部署（2026-11-19 23:10；Skyrim/SKSE 未运行，MO2 打开）**：MO2 实测 `selected_profile=AE-Track2`，`+CharacterPanel` 已启用；安装位 v113 三件套先备份到 `dist/deploy-backup-20261119-v113-v114pre/`（DLL 2,076,672 B `228614da…`、PDB 52,252,672 B `69ab68ad…`、候选 INI 12,419 B `7deb21e5…`，逐位核对）。随后安装 v114 DLL/PDB + 候选档 `dist/g5-transition-v5-20261119/CharacterPanel-g5trans-candidate.ini`（12,449 B `30aa9777…`，`TransitionStateProbe=true`、`TransitionSubgraphProbe=true`、`K5FullSample=true`）。安装位哈希/身份核对：DLL `523b097d…`、PDB `d954ee51…`、INI `30aa9777…`、身份 `…-v114-g5trans-subgraph-20261119-94003147d5-…`；安装 DLL 内 `TRANSITION SUBGRAPH`/`TransitionSubgraphProbe` 与完整身份均在位，无 `+dirty`。**未启动游戏**；候选 run 待上机。

**候选 run 1（2026-11-19 23:22–23:25）**：K5 249/249、equip 120、unequip 129、`state-12-to-0`；747 header 全 `flags=0x0000`。`TRANSITION SUBGRAPH` 114 条 BFR 行（`WeapEquipBFR` 39、`1HM_MagicBFR` 36、`Weap_BehaviorBFR` 36、`MT_BehaviorBFR` 3）、75 条 summary、**0 条 NODE/SM/BLEND/CHILD**；114/114 行 `behavior-active=0`、`active-nodes=0`、`status=no-active-nodes`，零 overflow。`WeapEquipBFR` 的 `behavior-name='behaviors\weapequip.hkx'`、vtable 为 `hkbBehaviorGraph`，但 `activeNodes` 为空；主图 census 仍见 `WeapEquip.hkb`/`WeapEquipRoot`（state=3），无顶层 `State3`。`10→1` 12 点 PC1 99.8297%、Pearson 0.992817 复现。**SP-1/5/6 PASS，SP-2 FAIL，SP-3/4 NOT OBSERVED；H-B1 判负。** 完整记录见 [`run1-candidate`](diagnostics/g5-transition-probe-v5-20261119/run1-candidate/README.md)。


<a id="g5-transition-v6-local-20261120"></a>
## v115-g5trans-parent-chain-20261120（2026-11-20，C-G5-TRANS v6）

[上机协议与判据](diagnostics/g5-transition-probe-v6-20261120/README.md)登记 v115 的候选父链探针：新增默认关闭的 `[Experiment] TransitionParentChainProbe`，候选专用、log-only，复用现有 K5 候选 `pre-sample`/`post-sample` 观测点（装备 1–13 步）。从实见的 `DG_1hmEquip` 反查主图 `activeNodes +0x98` 与 `activeNodesChildrenIndices +0xA8` 的父边，节点按 `+0x70/+0x74` 数量与首项下标、`StateInfo +0x58/+0x60/+0x68`、ManualSelector `+0x58/+0x59` 记录选中项，输出 `TRANSITION PARENT CHAIN` / `NODE` / `EDGE` / `SM` / `SELECTOR` / `BLENDER` / `SUMMARY`。cap 256 节点 / 4,096 子索引 / 64 路径节点 / 128 边；全部指针经 `plausible_object_pointer`，不调用图函数、不写图/姿态/变量、不新增 detour，`TransitionProbeRecord`/CPK5/CPK5S/源 ring 均不变。

**离线测试**：`cl /nologo /std:c++latest /EHsc /W4 /WX /utf-8 /I src tests\transition_probe_test.cpp` 编译并运行，10/10、exit 0（v1–v5 的 8 例 + 共享父边与空槽、无效范围与带有效根的环路 2 例）。

**构建（2026-11-20 22:55）**：干净树（`0876130`）用 `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v115-g5trans-parent-chain-20261120` + `cmake --build --preset Release`，VS 2022 v143（14.44.35207）、vcpkg `x64-windows-static-md`，exit 0；身份 `CharacterPanel-scenegraph-v115-g5trans-parent-chain-20261120-087613006d-cl94faaed0c6-20261120T145507Z`（无 `+dirty`）。

| 工件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,113,024 | `5484030D80A20C77196D4AAF7A949C9E9EB406ED6A185AC3E4F37D4E0361A712` |
| CharacterPanel.pdb | 52,613,120 | `B1071FDDBC63CEAE3115E38BBB145A281C4517DABB3171BBB367604E9FDEC9DB` |
| 候选 INI | 17,121 | `DF18E107CD0CC303C47BB645BB2604DB6A558406F5414C3B459493F363646981` |

**更正**：本页 2026-11-20 早先登记的 v115 构建（身份 `…-v115-…-b9bd29fad6+dirty-…`、DLL 2,107,392 B `e1f2c69c…`、PDB 35,106,816 B `69401e8a…`、INI 17,110 B `a19c8d95…`）与声明的 `dist/g5-transition-v6-20261120/CharacterPanel-v115-AE-Track2.zip` 在仓库、`dist/` 与安装位均无对应工件，无法复核（当时 `build/` 与安装位仍为 v114）。该记录已由上一小节的重建工件取代，早先哈希作废。

**部署（2026-11-20 22:56；Skyrim/SKSE 未运行，MO2 打开）**：安装位 v114 三件套先备份到 `dist/deploy-backup-20261120-v114-v115pre/`（DLL 2,091,520 B `523b097d…`、PDB 52,383,744 B `d954ee51…`、候选 INI 12,449 B `30aa9777…`，与安装位逐位一致）。v115 DLL/PDB + 候选档 `dist/g5-transition-v6-20261120/SKSE/Plugins/CharacterPanel.ini`（`IndependentGraph=inject`、`CandidateEquipPrime/Branch=true`、`CandidateInputProbe=true`、`CandidateUnequipProbe=true`、`CandidateUnequipEvent=Unequip`、`K5FullSample=true`、`TransitionStateProbe=true`、`TransitionParentChainProbe=true`、`TransitionSubgraphProbe=false`、`SamplingLiveness=off`）装入 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\`，安装位哈希 `5484030d…`/`b1071fdd…`/`df18e107…`；DLL 内身份 `…-v115-g5trans-parent-chain-20261120-087613006d-…` 与 `TRANSITION PARENT CHAIN` 模板在位。运行包 `dist/g5-transition-v6-20261120/CharacterPanel-v115-AE-Track2.zip`（14,413,417 B `6e087fe0…`）三件套逐条哈希与安装位一致。

**候选 run 1（2026-11-20 22:59–23:01）**：K5 249/249（equip 120 `fixed-equip-budget`、unequip 129 `state-12-to-0`）、747 header 全 `flags=0x0000`、唯一 `[E]` 为 Track 2 OAR 豁免。`TRANSITION PARENT CHAIN SUMMARY` 26/26 `status=ok`、`NODE` 444 / `EDGE` 418 / `SM` 182 / `SELECTOR` 130 / `CLIP` 26 / `BLENDER` 0；26 个观测点链路相同，`Master_Behavior` →…→ `DG_1hmEquip`（`Weap_Equip_State`=10 → `WeapEquipBFR` → `WeapEquipRoot`=3 → `StateMachine1181/State0` → `ManualSelectorGenerator418` sel 9），`State3` 全日志 0 次。装备 2–12 步 clip `local-time` 恒 `0x3E555556`、`transitions/effects/blenders` 全 0，而 K5 11 帧姿态 11/11 唯一（86/116 轨变化，最大单轨 3.0968）。**V6-1/2/5 PASS、V6-3 NOT OBSERVED、V6-4 N/A；分叉为分支二**；`G4P-7` 仍 FAIL。记录见 [`run1-candidate`](diagnostics/g5-transition-probe-v6-20261120/run1-candidate/README.md)。

<a id="v116-g5trans-clip-clock-20261120"></a>
## v116-g5trans-clip-clock-20261120（2026-11-20，C-G5-TRANS v7）

[上机协议与判据](diagnostics/g5-clip-clock-probe-20261120/README.md)登记 v7 的只读 clip 时钟探针，承接 [H-C1 离线审计](diagnostics/g5-clip-clock-20261120/README.md)（采样时间即 `clip->localTime +0xF0` → `hkaAnimationControl::localTime +0x10`）。新增默认关闭的 `[Experiment] TransitionClipClockProbe`，候选专用、log-only，窗口 equip 1–13 与 unequip 1–12 的 `pre-sample`/`post-sample`（50 点）。按动画族选种（`1HM_Equip.hkx`/`1HM_Unequip.hkx`）后读 clip `+0xF0/+0xF4/+0x58/+0x5C/+0x64/+0x72/+0x104` 与 control `+0x10/+0x14/+0x20(size)/+0x5C/+0x9C/+0xA0`，用 `advance` 分类（`unknown`/`advancing`/`frozen-at-end`/`frozen-no-step`）区分零步长与到端停写，并记录权重与轨道权重表大小。全部经 `ReadProcessMemory` + `plausible_object_pointer`，不调用图函数、不写图/姿态/变量、不新增 detour，`TransitionProbeRecord`/CPK5/CPK5S/源 ring 不变。

**离线测试**：`cl /nologo /std:c++latest /EHsc /W4 /WX /utf-8 /I src tests\transition_probe_test.cpp` 编译并运行，**12/12、exit 0**（新增偏移表与 advance 分类 2 例）。

**构建（2026-11-20 23:22）**：干净树（`c7ec354`）用 `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v116-g5trans-clip-clock-20261120` + `cmake --build --preset Release`，VS 2022 v143、vcpkg `x64-windows-static-md`，exit 0；身份 `CharacterPanel-scenegraph-v116-g5trans-clip-clock-20261120-c7ec35441f-cl94faaed0c6-20261120T152153Z`（无 `+dirty`）。

| 工件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,120,704 | `43654AEDAFF9764D41EE872D451B0B48E24AAAC2C177985CE996ABA3E2BA76AE` |
| CharacterPanel.pdb | 52,695,040 | `5370FDFEDF47C760C63899097BF2E0F8A0B06B8A2C86AB93AB603DF7DA68DB30` |
| 候选 INI | 17,315 | `C9902A42D61EB66806D4C6C396DE853C9571B4160678FDBE2CBF618AC6121EEC` |

**部署（2026-11-20 23:22；Skyrim/SKSE 未运行，MO2 打开）**：安装位 v115 三件套先备份到 `dist/deploy-backup-20261120-v115-v116pre/`（DLL 2,113,024 B `5484030d…`、PDB 52,613,120 B `b1071fdd…`、候选 INI 17,121 B `df18e107…`，逐位核对）。v116 DLL/PDB + 候选档 `dist/g5-clip-clock-v7-20261120/SKSE/Plugins/CharacterPanel.ini`（`TransitionClipClockProbe=true`、`TransitionParentChainProbe=false`、`TransitionSubgraphProbe=false`、`TransitionStateProbe=true`、`K5FullSample=true`）装入 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\`，安装位哈希 `43654aed…`/`5370fdfe…`/`c9902a42…`；DLL 内身份 `…-v116-g5trans-clip-clock-20261120-c7ec35441f-…` 与 `TRANSITION CLIP CLOCK` 模板在位。运行包 `dist/g5-clip-clock-v7-20261120/CharacterPanel-v116-AE-Track2.zip`（14,375,877 B `afdec0a3…`）三件套逐条哈希与安装位一致。

**候选 run 1（2026-11-20 23:25–23:27）**：K5 249/249（equip 120 `fixed-equip-budget`、unequip 129 `state-12-to-0`）、747 header 全 `flags=0x0000`、唯一 `[E]` 为 Track 2 OAR 豁免。`TRANSITION CLIP CLOCK` 50/50 `status=ok`；`advance` 分布 `unknown` 4 / `advancing` 10 / `frozen-no-step` 36 / `frozen-at-end` 0，全程 `mode=0`、`at-end=0`、`ctl-weight=1.0`、`ctl-track-weights=99`，`time`/`localTime`/`ctl-local-time` 三处逐行相同。装备 cmd 3–12 冻结（Δ=0），cmd 2 与 cmd 13 各推进约 11 帧；卸下 cmd 1–9 冻结、cmd 10–12 每步 +0.016667。同一冻结窗口 K5 姿态仍 11/11 唯一（3→4 帧 64 轨平移、79 轨旋转变化，去均值残差 3.0734，非刚性），`clip-ref` 同时间重采样仅一致 16/99（`max-dpos=2.344827`；`time=0.0167` 时 10/99、27.216974）。**CC-1/2/3/4/5 全 PASS；H-D1 + H-W2 成立，H-D2/H-D3/H-W1 否证 → 剩余路线 M2/M3**；`G4P-7` 仍 FAIL。记录见 [`run1-candidate`](diagnostics/g5-clip-clock-probe-20261120/run1-candidate/README.md)。

<a id="v117-g5trans-clip-capture-20261120"></a>
## v117-g5trans-clip-capture-20261120（2026-11-20，C-G5-TRANS v8）

[上机协议与判据](diagnostics/g5-clip-capture-probe-20261120/README.md)登记 v8 的捕获点/映射探针，承接 v7 run 1（时钟冻结、权重恒定，剩余路线 M2/M3）。新增默认关闭的 `[Experiment] TransitionClipCaptureProbe`，候选专用、log-only，窗口与 v7 相同（equip 1–13、unequip 1–12 的 `pre-sample`/`post-sample`，50 点）。按动画族选种后，用 `hkaDefaultAnimationControl::SamplePartialTracks`（`control+0x10` 时间）采样到探针本地缓冲，与 `hkbCharacter::poseLocal` 逐轨比较（沿用 `clip_reference_policy.h` 的 `1e-4/1e-5/1e-4` 判据），并记录 `binding->transformTrackToBoneIndices`（`+0x20`，空表即 identity）、`mean-shift`、去均值 `resid-max`、`moved` 与前 8 个失配轨。控制类转换前先校验 vtable；不写图/姿态/变量、不新增 detour，`TransitionProbeRecord`/CPK5 不变。v7 的选种逻辑抽成共享 `find_family_clip`。

**离线测试**：`cl /nologo /std:c++latest /EHsc /W4 /WX /utf-8 /I src tests\transition_probe_test.cpp` → **14/14、exit 0**（新增轨→骨映射与均值/残差 2 例）。

**构建（2026-11-20 23:34）**：干净树（`282fb3e`）用 `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v117-g5trans-clip-capture-20261120` + `cmake --build --preset Release`，VS 2022 v143、vcpkg `x64-windows-static-md`，exit 0；身份 `CharacterPanel-scenegraph-v117-g5trans-clip-capture-20261120-282fb3eedc-cl94faaed0c6-20261120T153353Z`（无 `+dirty`）。

| 工件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,128,896 | `286AFFEF5A4DAD4EE6ABB010874085CA1E40D6D604A279718529466BADAB4CED` |
| CharacterPanel.pdb | 52,776,960 | `1985E4E07A52E85752559C363D3A840410F2B914B5FDDA4B839EE2348368A8E9` |
| 候选 INI | 17,508 | `2D65A3A12E59DA58EECFD663A52A5410B323BE844A57D36A7E30D75ABBE4BB13` |

**部署（2026-11-20 23:35；Skyrim/SKSE 未运行，MO2 打开）**：安装位 v116 三件套先备份到 `dist/deploy-backup-20261120-v116-v117pre/`（DLL 2,120,704 B `43654aed…`、PDB 52,695,040 B `5370fdfe…`、候选 INI 17,315 B `c9902a42…`，逐位核对）。v117 DLL/PDB + 候选档 `dist/g5-clip-capture-v8-20261120/SKSE/Plugins/CharacterPanel.ini`（`TransitionClipCaptureProbe=true`、`TransitionClipClockProbe=true`、父链/子图 false）装入 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\`，安装位哈希 `286affef…`/`1985e4e0…`/`2d65a3a1…`；DLL 内身份与 `TRANSITION CLIP CAPTURE` 模板在位。运行包 `dist/g5-clip-capture-v8-20261120/CharacterPanel-v117-AE-Track2.zip`（14,375,241 B `72450cdb…`）三件套逐条哈希与安装位一致。**未启动游戏**；候选 run 待上机。
**候选 run 1（2026-11-20 23:37–23:39）**：K5 249/249、747 header、唯一 `[E]` 为 Track 2 OAR 豁免；`TRANSITION CLIP CLOCK` 50 行与 v116 同构（cmd 3–12 `frozen-no-step`）。`TRANSITION CLIP CAPTURE` 50/50 `status=ok`：`tracks=99`、`num-pose=116`、`map-len=0`、`unmapped=0`，装备段 `agreed` 10–24/99、`max-dpos` 32.20 → 1.40 且**相邻观测点恒差 2.8**，cmd 13 时钟跳变后重开到 25.20；卸下段 `agreed` 37–40/99、`max-dpos` 恒 1.617。**CC8-1/2/4 PASS、CC8-3 PASS（单一分支）：H-CAP1/H-CAP2 否证，H-CAP3 成立**——`poseLocal` 不是该时刻的控制采样；等差收敛指向随时间线性变化的权重（`transformTrackWeights +0x18`，本轮只记 size=99），下一步 v9 读权重值并按三点反解每轨权重。`G4P-7` 仍 FAIL。记录见 [`run1-candidate`](diagnostics/g5-clip-capture-probe-20261120/run1-candidate/README.md)。
<a id="v118-g5trans-clip-weight-20261120"></a>
## v118-g5trans-clip-weight-20261120（2026-11-20，C-G5-TRANS v9）

[上机协议与判据](diagnostics/g5-clip-weight-probe-20261120/README.md)登记 v9 的权重反解探针，承接 v8 run 1（捕获 ≠ 采样，装备段 `max-dpos` 按每观测点 2.8 线性收敛）。新增默认关闭的 `[Experiment] TransitionClipWeightProbe`，候选专用、log-only，窗口同 v7/v8（50 点）。每行记录 `hkaAnimationControl::transformTrackWeights`（`+0x18`，每轨 1 字节，size=99）的 count/min/max/前 8 项/FNV-1a 32 哈希、`control->weight`、`binding->blendHint`；把 `poseLocal` 预填进采样缓冲后再调 `SamplePartialTracks` 并与 `poseLocal` 比较（`pfill-*`，用来分离「与缓冲混合」与「覆盖写入」）；再用「上一帧姿态 / 当前姿态 / 当前采样」三点解 `w = (current − previous) / (sample − previous)`（逐轨，取分离最大的平移分量，分母 ≤ 1e-3 跳过），报 `solved` 与中位数/最小/最大。全部写探针本地缓冲与静态快照，不写图/姿态/变量、不新增 detour。

**离线测试**：`cl /nologo /std:c++latest /EHsc /W4 /WX /utf-8 /I src tests\transition_probe_test.cpp` → **16/16、exit 0**（新增权重汇总/哈希顺序敏感、反解与中位数 2 例）。

**构建（2026-11-20 23:44）**：干净树（`abb8c96`）用 `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v118-g5trans-clip-weight-20261120` + `cmake --build --preset Release`，VS 2022 v143、vcpkg `x64-windows-static-md`，exit 0；身份 `CharacterPanel-scenegraph-v118-g5trans-clip-weight-20261120-abb8c969df-cl94faaed0c6-20261120T154338Z`（无 `+dirty`）。

| 工件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,139,648 | `C040533B2DF6C6DB5EA0F6F598C92FE7E2B3C967F833DD46F295FAE40F2C3F8D` |
| CharacterPanel.pdb | 52,858,880 | `6922DD6E681135F1079444064298C85A9C0926EC2BE65432157FFD479983DC60` |
| 候选 INI | 17,756 | `47FB9EE16B4D01DED47805442D132E8B63D88FE9873AB4389EE93B9326F7F259` |

**部署（2026-11-20 23:45；Skyrim/SKSE 未运行，MO2 打开）**：安装位 v117 三件套先备份到 `dist/deploy-backup-20261120-v117-v118pre/`（DLL 2,128,896 B `286affef…`、PDB 52,776,960 B `1985e4e0…`、候选 INI 17,508 B `2d65a3a1…`，逐位核对）。v118 DLL/PDB + 候选档 `dist/g5-clip-weight-v9-20261120/SKSE/Plugins/CharacterPanel.ini`（三个只读探针全开）装入 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\`，安装位哈希 `c040533b…`/`6922dd6e…`/`47fb9ee1…`；DLL 内身份与 `TRANSITION CLIP WEIGHT` 模板在位。运行包 `dist/g5-clip-weight-v9-20261120/CharacterPanel-v118-AE-Track2.zip`（14,433,524 B `30856088…`）三件套逐条哈希与安装位一致。**未启动游戏**；候选 run 待上机。

**候选 run 1（2026-11-20 23:51–23:55）**：K5 249/249、747 header、唯一 `[E]` 为 Track 2 OAR 豁免；`TRANSITION CLIP WEIGHT` 50/50 `status=ok`。权重表 `weights=99`、`w-min = w-max = 255`、`w-hash` 恒 `67508074`、`w-head` 全 255，`ctl-weight=1.0`、`blend-hint=0`（**H-W4 成立**）；预填 `poseLocal` 与零填给出同样 `pfill-agreed` 10–16/99（**H-W5 否证**，覆盖写入）；三点解 `solve-median/min/max` 恒 **0**，即 `pre(N+1)` 与 `post(N)` 姿态逐轨相同，姿态只在每个命令的采样步进一次（与 K5 11/11 唯一姿态一致）。**CC9-1/2/3/4 全 PASS**：v8 的 2.8/命令等差收敛不是权重斜坡，而是姿态朝冻结采样前进固定量；剩余解释为 S1 增量写入或 S2 有效采样时刻推进而字段陈旧，下一步用 `t0 + k·δ` 时间扫描判别。`G4P-7` 仍 FAIL。记录见 [`run1-candidate`](diagnostics/g5-clip-weight-probe-20261120/run1-candidate/README.md)。

<a id="v119-g5trans-clip-sweep-20261120"></a>
## v119-g5trans-clip-sweep-20261120（2026-11-20，C-G5-TRANS v10）

[上机协议与判据](diagnostics/g5-clip-sweep-probe-20261120/README.md)登记 v10 的时间扫描探针，承接 v9 run 1（权重恒 255、三点解恒 0、姿态分段常量）。新增默认关闭的 `[Experiment] TransitionClipSweepProbe`，候选专用、log-only，窗口同 v7–v9（50 点）。在每个观测点用动画层在 `t0 + k/60 s`（k ∈ [−4, +4]，`t0 = control->localTime`，候选时刻夹在 `[0, duration]`）采样 9 次，逐点与 `poseLocal` 逐轨比较（平移分量最大差、旋转 `1−|dot|`），报最优 `k`、`best-dpos/best-drot/best-time`、`clamped` 与整条残差 `curve`。用于分开 S1（增量写入，`best-k` 恒 0）与 S2（有效采样时刻推进，`best-k` 每命令 +1）。采样写探针本地缓冲，不写图/姿态/变量、不新增 detour。

**离线测试**：`cl /nologo /std:c++latest /EHsc /W4 /WX /utf-8 /I src tests\transition_probe_test.cpp` → **18/18、exit 0**（新增夹取与最优索引 2 例）。

**构建（2026-11-20 23:59）**：干净树（`7956ca2`）用 `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v119-g5trans-clip-sweep-20261120` + `cmake --build --preset Release`，VS 2022 v143、vcpkg `x64-windows-static-md`，exit 0；身份 `CharacterPanel-scenegraph-v119-g5trans-clip-sweep-20261120-7956ca2687-cl94faaed0c6-20261120T155935Z`（无 `+dirty`）。

| 工件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,148,864 | `DD599DCF9FD4E554C4D47C89CF161DE47E1D9ABF01DBE24695A9ECB6883198EE` |
| CharacterPanel.pdb | 52,924,416 | `29B6CE401E0F83D4F35F28381500DC80E15223E166714AFC10D0D5F1A33A5440` |
| 候选 INI | 17,980 | `80C4572B6F1CA4AF586661401CFD96BFDD1E77953A37E4640E5230C203CCF948` |

**部署（2026-11-20 23:59；Skyrim/SKSE 未运行，MO2 打开）**：安装位 v118 三件套先备份到 `dist/deploy-backup-20261120-v118-v119pre/`（DLL 2,139,648 B `c040533b…`、PDB 52,858,880 B `6922dd6e…`、候选 INI 17,756 B `47fb9ee1…`，逐位核对）。v119 DLL/PDB + 候选档 `dist/g5-clip-sweep-v10-20261120/SKSE/Plugins/CharacterPanel.ini`（四个只读探针全开）装入 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\`，安装位哈希 `dd599dcf…`/`29b6ce40…`/`80c4572b…`；DLL 内身份与 `TRANSITION CLIP SWEEP` 模板在位。运行包 `dist/g5-clip-sweep-v10-20261120/CharacterPanel-v119-AE-Track2.zip`（14,439,097 B `adea28f7…`）三件套逐条哈希与安装位一致。**未启动游戏**；候选 run 待上机。

**候选 run 1（2026-11-21 00:05–00:06）**：50/50 `TRANSITION CLIP SWEEP` `status=ok`、`clamped=0`；`k=0` 残差与 v8 `max-dpos` 逐点一致（装备 post-sample cmd 2 `29.4015`、cmd 12 `1.4001`）。但 **15/50 行 `best-k` 落在 ±4 边界**（装备 cmd 2–7 全 `+4` 且曲线到边界仍降，cmd 13 在 `−4`）；装备 `best-k` 走 `+4→3→2→2→1→0→−4`、`k=0` 残差 29.4→1.4，卸下时钟冻结期 9 点全 `k=0`（残差恒 1.617）后随时钟推进变 `−1/−2/−3`。**CC10-1/2/4 PASS、CC10-3 FAIL（H-S0）**：S1 强形式（`best-k` 恒 0）不成立，但真实谷底在窗口外；v11 只把 `Clip_Sweep_Radius` 4→16 再读谷底轨迹。`G4P-7` 仍 FAIL。记录见 [`run1-candidate`](diagnostics/g5-clip-sweep-probe-20261120/run1-candidate/README.md)。

<a id="v120-g5trans-clip-sweep-wide-20261120"></a>
## v120-g5trans-clip-sweep-wide-20261120（2026-11-21，C-G5-TRANS v11）

[修订记录](diagnostics/g5-clip-sweep-wide-20261120/README.md)：v10 run 1 的 CC10-3 因 15/50 行 `best-k` 贴 ±4 边界而判 H-S0，本轮只把 `Clip_Sweep_Radius` 4 → 16（9 → 33 个候选、±0.267 s），δ 仍 1/60 s，探针逻辑、口径、窗口与 CPK5 均不变。判读改为读谷底轨迹：递减到 0 → S1（收敛），递增 → S2（有效采样时刻推进），仍贴边 → 转 δ=1/120。离线用例仍 18/18。

**构建（2026-11-21 00:09）**：干净树（`cd9817f`）用 `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v120-g5trans-clip-sweep-wide-20261120` + `cmake --build --preset Release`，exit 0；身份 `CharacterPanel-scenegraph-v120-g5trans-clip-sweep-wide-20261120-cd9817f21a-cl94faaed0c6-20261120T160923Z`（无 `+dirty`）。

| 工件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,148,864 | `D2CD3B79D39C3D34099B676DF01C5B080223EB89166C2957EEA34E7F0C3961C3` |
| CharacterPanel.pdb | 52,924,416 | `01278F4D075EC1D601A7DDC5AAB168B01E9CF375EAD7A2042686A6C2308B6DFB` |
| 候选 INI（与 v119 相同） | 17,980 | `80C4572B6F1CA4AF586661401CFD96BFDD1E77953A37E4640E5230C203CCF948` |

**部署（2026-11-21 00:09；Skyrim/SKSE 未运行，MO2 打开）**：安装位 v119 三件套先备份到 `dist/deploy-backup-20261121-v119-v120pre/`（DLL 2,148,864 B `dd599dcf…`、PDB 52,924,416 B `29b6ce40…`、候选 INI 17,980 B `80c4572b…`，逐位核对）。v120 DLL/PDB + 同一候选档装入 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\`，安装位哈希 `d2cd3b79…`/`01278f4d…`/`80c4572b…`；DLL 内身份 `…-v120-g5trans-clip-sweep-wide-20261120-cd9817f21a-…` 在位。运行包 `dist/g5-clip-sweep-v11-20261120/CharacterPanel-v120-AE-Track2.zip`（14,439,916 B `5a004293…`）三件套逐条哈希与安装位一致。**未启动游戏**；候选 run 待上机。

**候选 run 1（2026-11-21 00:13–00:14）**：50/50 `TRANSITION CLIP SWEEP` `status=ok`；加宽到 ±16 后 `best-k` 不再贴边（装备 cmd 2–4 `−13`、5–6 `+12/+13`、7–8 `+7`、9–12 `+3/+2/+2/+1`、13 `−11`），但残差 4–8，说明姿态不对应任何单一采样时刻。把 CPK5 装备 11 帧投到 `pose(1)→pose(12)` 直线：`w` = 0.0909/0.1818/…/1.0000（步长 1/11）、离直线残差 ≤0.125（直线长度 34.6）——**线性过渡混合，周期 11–12 帧 ≈0.2 s**，与 v6 采到的 `DefaultBlendResetTransition`（`duration=0.2`）一致；卸下段 cmd 1–9 姿态几乎不动（`w`≈0、|d|≈0.42），cmd 10–12 才到 0.10/0.46/1.00。**CC10-1/2/4 PASS、CC10-3 PASS（H-S2 混合形式）**：不是采样在推进，而是输出在混合；门 5 装备窗口前 11 帧本质是过渡混合，同时间配对在该段不成立。下一步优先离线重判：用 `tools/gate4_pair.py` 对 v103 正式批次重跑、把装备窗口从 completed≥13 起，看 `E_p`/`E_r` 是否显著下降（不需要上机）。`G4P-7` 仍 FAIL。记录见 [`run1-candidate`](diagnostics/g5-clip-sweep-wide-20261120/run1-candidate/README.md)。
## v122-g5ver-candidate-20261122（2026-11-22，C-G5-VER v1 §四 stage 0）

**构建（2026-11-22 13:12）**：干净树（提交 `6cc96b6`，工作区无未提交改动）用 `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v122-g5ver-candidate-20261122` + `cmake --build --preset Release`，均 exit 0；身份 `CharacterPanel-scenegraph-v122-g5ver-candidate-20261122-6cc96b6418-cl94faaed0c6-20261122T051227Z`（无 `+dirty`）。C++ 自 v121 构建提交以来零改动（其间仅文档与离线 Python 工具），本构建为冻结期身份重打。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,167,296 | `5F34B7EA25B0CB1E80BF4A95782EF7D08B8E0C4E7E7E630E4B70EBD334FEA4E0` |
| CharacterPanel.pdb | 53,088,256 | `1FA94FD9F0215D2E47FCF7C87087863C01B1FD38A81D95537FB67A16E0DE17A1` |
| 候选运行档 INI | 18,366 | `70A4DA4699964738E71F8F3BA58D91AF26D643A8157333E9A03EC247EDF7F689` |
| 源侧运行档 INI | 18,361 | `CABE92A357ECEC28782CB9BE8558D381AA68CACD9EF4F9844A77FA253D6817CC` |

**运行档派生（2026-11-22）**：两档均由 `dist/run-ini-v121-g5chain-idle-probe-20261121.ini` 行级派生（二进制安全、保留 CRLF/无 BOM、每键恰一次替换）。候选档 6 键：`K5FullSample=true`、`CandidateInputProbe=true`、`CandidateEquipPrime=true`、`CandidateEquipPrimeBranch=true`、`CandidateUnequipProbe=true`、`CandidateUnequipEvent=Unequip`（其余保持：`IndependentGraph=inject`、`DisplayPose/Step=true`、`IdleChainProbe=true`、`SamplingLiveness=off`、全部 transition 探针休眠）。源侧档 7 键：`IndependentGraph=off`、`DisplayPose/Step=false`、`IdleChainProbe=false`、`SamplingLiveness=on`、`K5FullSample=true`、`K5Reconciliation=true`——与 [O-2 决断](diagnostics/g5-o2-modality-20261122/README.md) 的独立源侧会话结构一致。手工清单 `dist/g5-ver-20261122/MANUAL.md`（会话 1/2/3 编排 + 产物回传约定）。

**部署（2026-11-22 13:2x；Skyrim/SKSE 未运行）**：安装位 v121 三件套先备份到 `dist/deploy-backup-20261122-v121-verpre/`（DLL 2,148,864 B `23a785ce…`、PDB 53,088,256 B `c14e4241…`、INI 18,364 B `6071f137…`，逐位核对；注意备份 DLL 哈希与 v121 构建记录的发布哈希不同——以安装位实际字节为准，回退可用）。v122 DLL/PDB + **候选档**（`CharacterPanel.ini`）装入 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\`，安装位哈希 `5f34b7ea…`/`1fa94fd9…`/`70a4da46…` 与源逐位一致；DLL 内身份 `…-v122-g5ver-candidate-20261122-6cc96b6418-…` 在位；安装位 INI 逐键断言 **17 键全过**（含 6 个派生键 + 注入五键 + display/IdleChain/SamplingLiveness/K5 簇），BOM 无、CRLF 保留。**未启动游戏**；会话 1（候选捕获）待用户上机，会话 2 前换装源侧档。

**首跑更正（2026-11-22 13:2x 首次上机，未产生工件）**：F7 是双分支热键（[input.cpp](../src/input/input.cpp) 注释原文"F7 recaptures only in the panel; elsewhere it opens the G3-A timeline window"），面板 = `PanelMonitor` 监视的 InventoryMenu（Tab 物品栏）——**候选会话必须在背包界面开着时按 F7**（重捕获），面板关着按 F7 只会武装源侧记录器（候选档下全 off，等于空按）。首跑日志确认 v122 身份与 17 键面全部在位、但无任何 F7 记录、无 K5 bin——按 错分支空按处理，非缺陷。MANUAL.md 已按此更正三处会话编排。

**会话 1（2026-11-22 13:39，候选捕获）**：背包开着按 F7 一次（重捕获 view 1 + 2），注入 WeapEquip ×1，equip 段 completed（fixed-equip-budget，last-state=1）、unequip 段 completed（**state-12-to-0，first-return-zero=129**）；candidate K5 249/249 recorded，missing/overflow/two_read_bad 全 0，`source-drift=none` 两段；逐记录家族与 gate-5 正式批次同构（1hm_equip → equip+idle 双存 → 1hm_idle+mlh+scar settle → unequip 注入双存 → 1hm_unequip → unequip+mt）；[E] 仅 OAR-not-loaded 一条（Track 2 正常）。工件已收：[raw/candidate](diagnostics/g5-ver-formal-20261122/raw/candidate/)（log `c64ae456…`、bin `500a0b23…`、ledger `75b50502…`）。IDLE CHAIN 快照 view1 call60/120 + view2 call60 在案。安装位已换装**源侧档**（`cabe92a3…`，12 键断言全过），待会话 2。
## v123-g6-ledger-20261122（2026-11-22，C-G6 v1 P1+P2 仪器）

**实现（提交 `8c339cc`）**：P1 = `g6_ledger.{h,cpp}`（`G6 LEDGER phase=…` 行，INI `G6Ledger=true` 门控，默认 off；发射点 = `AnimationController::reset` 的 `panel-close`/`lifetime-replace` 两参数与 `main.cpp` kPreLoadGame/kNewGame 失效链尾部；快照字段 = park 总数/E1 候选态/dac world+sessions/panel revision+open，全部读自有模块）。P2 = census 走查内聚合 `IDLE CHAIN BRANCHES`（b1hm/bmt/bmlh/weapon-adj/other，substring 启发式、census 行仍是权威）+ 检查点 `IDLE CHAIN VARS side=source`（值集字级 diff，基线=值集身份变化，列 32 变更封顶，指针/四字词只记原词）。`attempted` 闸门移为文件级 `g_candidate_attempted`（语义不变，供 ledger 读取）；`retire_graph` 的 park 向量移为文件级（`parked_graph_total()` 访问器）。离线测试 `tests/behavior_graph_g6_branch_test.cpp`（4 例：C-G5-CHAIN 普查家族、非分支/空白、优先序、行标签）经 vcvars64 + cl `/W4 /WX` exit 0。

**构建（2026-11-22 22:20）**：干净树（提交 `8c339cc`，无未提交改动）用 `cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=behavior-graph-v123-g6-ledger-20261122` + `cmake --build --preset Release`，exit 0（既有 D9025 `/Ob2`→`/Ob3` 告警在案）；身份 `CharacterPanel-scenegraph-behavior-graph-v123-g6-ledger-20261122-8c339cc744-cl94faaed0c6-20261122T142120Z`（无 `+dirty`）。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,207,744 | `6C2A04A4AB67697EBAC8751348D73677457EF4D208CFB15AEAC7C3F278D02847` |
| CharacterPanel.pdb | 54,759,424 | `5CB15AC94F77B9C78E6D32B8D053B9D88D58E9AD19ADAE51EC9D50D2D06187D0` |
| 候选档 INI（G6） | 18,876 | `3A6D9E226B5FABBDEFFB26D7118DAA0B384148D22ED191DAAC5112BF46D1E570` |
| 源侧档 INI（G6） | （`dist/g6-ledger-20261122/` 内） | — |

**运行档派生（2026-11-22）**：两档均由 `dist/g5-ver-20261122/CharacterPanel-g5ver-{candidate,source}.ini` 派生：`K5FullSample=true→false`、尾部追加 `G6Ledger=true`（CRLF、无 BOM）。候选档键面 = VER 候选档全部键（`IndependentGraph=inject`、`DisplayPose/Step=true`、`IdleChainProbe=true`、equip prime/unequip 族保持 VER 值）+ `G6Ledger=true`；源侧档 = VER 源侧档 + `G6Ledger=true`。手册 `dist/g6-ledger-20261122/MANUAL.md`（会话 1 覆盖 S1–S7+P2、可选会话 2 源侧基线）。

**部署（2026-11-22 22:23；Skyrim/SKSE 未运行）**：安装位 v122 三件套先备份到 `dist/deploy-backup-20261122-v122-v123pre/`（DLL 2,167,296 B `5f34b7ea…`、PDB 53,088,256 B `1fa94fd9…`、INI 18,361 B `cabe92a3…`，逐位核对）。v123 DLL/PDB + **候选档**（`CharacterPanel.ini`）装入 `E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\`，安装位哈希 `6c2a04a4…`/`5cb15ac9…`/`3a6d9e22…` 与构建/派生档逐位一致；DLL 内身份 `…-behavior-graph-v123-g6-ledger-20261122-8c339cc744-…` 在位。**未启动游戏**；会话 1 待用户按 MANUAL 执行。

**会话 1 判读（2026-11-22 22:30–22:37，v123）**：日志 [CharacterPanel-g6-candidate-20261122-2236.log](diagnostics/CharacterPanel-g6-candidate-20261122-2236.log)（1,695,086 B `2f7bd373…`）；判定见 [C-G6 v1 §九](diagnostics/g6-contract-20261122/README.md)。S1–S5 全 PASS（读档拒绝 = `unbound-retained` 首采落定 v34 遗留）；park 恒等式 16/16；P2 静态缺口固化（源独有 10 项含 WeaponAdjustment）。

**会话 2 判读（2026-11-22 22:45–22:47 补课，v123 同构建）**：日志 [CharacterPanel-g6-candidate-20261122-2nd.log](diagnostics/CharacterPanel-g6-candidate-20261122-2nd.log)（746,140 B `0831cb2f…`）；判定见 [C-G6 v1 §十](diagnostics/g6-contract-20261122/README.md)。拔刀↔收鞘域切换对照成立：P2-V1 复现（候选恒滞留 MT 97 节点，源 114↔106 切换，差集 33+17/10+1）、P2-V2 成立（域切换驱动 8 变量 + 装备 3 变量）。三连全部实证；C-G6-CON 准入达成，待另立契约。
## v124-g6-domain-sync-20261122（2026-11-22，C-G6-CON v1 CON-A 实现）

**实现（提交 `32432c1`）**：`domain_sync_policy.h`（10 词同步集 = run2 的 8 域驱动 + 2 武器类型；FNV-1a 签名；clip 家族归一化剥 `.HKX`/折叠 `Dummy<N>`；预算 32）+ `independent_graph.cpp` 内执行体 `domain_sync_tick`（每次 eligible 显示调用读源 10 词 → 签名变化或新窗口绑定 → 经 `write_named_int` typed setter **只写候选**逐变量记回读；失败变量本进程停用位掩码；`G6 SYNC ARM`/`G6 SYNC trigger=initial|change sig=… writes='…'` 行；源侧全程只读）+ `settings` 键 `CandidateDomainSync`（默认 off，要求 inject）+ 调用点在 `step_display_pose` 步进循环前。离线测试 `tests/behavior_graph_domain_sync_test.cpp`（3 例：集合/签名序敏感/家族归一化）与既有分支测试（4 例）均 exit 0。

**构建（2026-11-22 22:59）**：干净树（提交 `32432c1`）`cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v124-g6-domain-sync-20261122` + build，exit 0；身份 `CharacterPanel-scenegraph-v124-g6-domain-sync-20261122-32432c179e-cl94faaed0c6-20261122T145939Z`（无 `+dirty`）。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,213,888 | `095238D2A47146A44BDA68C780E31EFA2E735822A020A3DA3F8D1D9A76E6D1C1` |
| CharacterPanel.pdb | 54,759,424 | `628B307247C835928F2D8A81DE6F168285383B14D62897BF181E7AD64BCC2605` |
| CON 候选档 INI | （`dist/g6-con-20261122/` 内） | `C062DC0D…48C55B`（安装位） |

**运行档派生**：v123 候选档尾部追加 `CandidateDomainSync=true`（CRLF、无 BOM）。**部署（2026-11-22 23:0x；Skyrim/SKSE 未运行）**：v123 三件套备份 `dist/deploy-backup-20261122-v123-v124pre/`（逐位核对）；v124 DLL/PDB + CON 档装入安装位，哈希 `095238d2…`/`628b3072…`/`c062dc0d…` 逐位一致。**未启动游戏**；CON run 1 待用户按 `dist/g6-con-20261122/MANUAL.md` 执行（T1–T5 + 目视域确认）。

**CON run 1 判读（2026-11-22 23:03–23:07，v124）**：日志 [CharacterPanel-g6con-20261122.log](diagnostics/CharacterPanel-g6con-20261122.log)（`e427897f…`）；判定见 [C-G6-CON v1 §七](diagnostics/g6-con-contract-20261122/README.md)。CON-P3/P4/P5/P6 成立（30/30 写 ok、park 恒等式、G6-A 判据零干扰）；**CON-P1/P2 不成立 → H-STRUCT**：状态机域转换事件驱动，仅变量同步不触发。判停；下一轮 CON-A'（变量+事件）或 CON-B 待用户裁定。

**CON-A' 取证档（2026-11-22 23:1x）**：安装位 INI 换装 `dist/g6-con-20261122/CharacterPanel-g6con-evidence.ini`（`60ecb8aa…`，源侧键面 + `SourceEventCapture=on`，DLL/PDB 不动）；取证会话步骤追加于 [MANUAL](../dist/g6-con-20261122/MANUAL.md)。
## v125-g6-domain-dispatch-20261122（2026-11-22，C-G6-CON v2 CON-A' 实现）

**实现（提交 `740a94b`）**：`domain_sync_policy.h` 扩展方向规则（(候选,源) iState 对 → draw/sheath，engine-free）+ 派发事件名表（`WeapEquip`/`Unequip`，取证落定）；`domain_sync_tick` 增派发块——prime 后按方向经 `lookup_event_id_in_graph`（候选侧表解析，未解析记 `skip-unresolved` 并停用该方向）→ `event_dispatch_t`（58377）+ `InjectedEvent`（null payload/sender）→ 58315 raw-storage context（与 G3-B 同纪律）；`G6 SYNC` 行增 `direction=/dispatch=` 字段；INI 新键 `CandidateDomainDispatch`（默认 off，要求 `CandidateDomainSync=true`）。离线测试 4 例（含方向规则全组合）exit 0。

**构建（2026-11-22 23:21）**：干净树（提交 `740a94b`）`cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=v125-g6-domain-dispatch-20261122` + build，exit 0；身份 `CharacterPanel-scenegraph-v125-g6-domain-dispatch-20261122-740a94b1b9-cl94faaed0c6-20261122T152100Z`（无 `+dirty`）。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,214,912 | `42B5492D7FB4BCA29EB374F83650CF92BF7DC3A1A0637405CF516D8534084A31` |
| CharacterPanel.pdb | 54,759,424 | `69061419F585258CA2D415D51A720DAEB3D4984A713E0CB72ABE9BD957181737` |
| v2 候选档 INI | | `F8C291F1…83A9D61`（安装位，= v1 CON 档 + `CandidateDomainDispatch=true`） |

**部署（2026-11-22 23:2x；Skyrim/SKSE 未运行）**：v124 三件套备份 `dist/deploy-backup-20261122-v124-v125pre/`（逐位核对）；v125 DLL/PDB + v2 档装入安装位，哈希逐位一致（INI 派生时一处注释笔误已修正重装）。**未启动游戏**；CON v2 run 1 待用户按 `dist/g6-con-v2-20261122/MANUAL.md` 执行。

**CON v2 run 1 判读（2026-11-22 23:35–23:38，v125）**：日志 [CharacterPanel-g6conv2-20261122.log](diagnostics/CharacterPanel-g6conv2-20261122.log)（`dda1713e…`）；判定见 [C-G6-CON v2 §八](diagnostics/g6-con-v2-contract-20261122/README.md)。**CON-P1..P6 全成立 → CON-A' 落定、G6-B 收敛达成**：拔刀域 clip 家族归一化相等（bmlh 0→5）、双向旧域零残留、DAC 9/9、park 恒等式、G6-A 零干扰。限定：两域（魔法域 iState 粒度限制记录在案）+ 1stP 超集 + 结构差集保持。

**魔法域取证档（2026-11-22 23:4x）**：安装位 INI 换装取证档 `60ecb8aa…`（DLL/PDB 不动；v2 候选档 `f8c291f1…` 存 `dist/g6-con-v2-20261122/` 可换回）；会话步骤追加于 [v2 MANUAL](../dist/g6-con-v2-20261122/MANUAL.md)。
## v126-g6-domain-v3-20261122（2026-11-22，C-G6-CON v3 方向规则升级）

**实现（提交 `db8da8a`）**：`domain_sync_policy.h` 方向规则替换——iState 对 → `currentDefaultState` 四域对（收鞘 0/拔刀 1/魔法 2/过渡 11 跳过；等域、瞬态源、未取证对仅 prime），派发表扩为 4 事件（取证落定的 `MagicForceEquipRight`/`WeapOutRightReplaceForceEquip` 加入）；`domain_sync_tick` 方向读取换 sync 集位置 1；`G6 SYNC` 行 `direction=` 改域对形式（`1>2`）。离线测试 4 例（v3 方向表全组合）exit 0。

**构建（2026-11-22 23:54）**：干净树（提交 `db8da8a`）构建 exit 0；身份 `CharacterPanel-scenegraph-v126-g6-domain-v3-20261122-db8da8a1e3-cl94faaed0c6-20261122T155429Z`（无 `+dirty`）。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,215,936 | `6BA869C115CB87EC01C3AE05EFE6B56F129FC9D6728474191B0C75F3D3C829BD` |
| CharacterPanel.pdb | 54,759,424 | `1E2D327DBB8BF51DE30B2AE083DD7877E81A608CC29E6A06F8E9444DAB8963FA` |

**部署（2026-11-22 23:5x；Skyrim/SKSE 未运行）**：v125 DLL + 取证档 INI 备份 `dist/deploy-backup-20261122-v125-v126pre/`（逐位核对）；v126 DLL/PDB + **v2 候选档**（键面与 v3 相同，`f8c291f1…`）装入安装位，哈希逐位一致。**未启动游戏**；CON v3 run 1 待用户按 [MANUAL](../dist/g6-con-v2-20261122/MANUAL.md) 追加节执行（T1–T6 三域 + 目视）。

**CON v3 run 1 判读（2026-11-23 22:28–22:32，v126）**：日志 [CharacterPanel-g6conv3-20261123.log](diagnostics/CharacterPanel-g6conv3-20261123.log)（1,755,832 B `a248a4bb…`）；判定见 [C-G6-CON v3 §七](diagnostics/g6-con-v3-contract-20261122/README.md)。**三域 clip 家族全归一化相等 + 双向旧域零残留 + `2>0` 新假设行命中 → 方向规则 v3 成立，G6-B 收敛扩展至三域**；DAC 9/9、park 恒等式、G6-A 零干扰。边界：1stP 超集、结构差集、11 瞬态未触发。

## C-WORLD v1 探针版（2026-11-25；未换版本号，在 v126 上增量构建）

**实现（提交 `e437cc2`，解析修正 `34d099e`）**：新增只读逐帧探针 `[Experiment] WorldPhaseProbe`——`src/animation/world_phase_probe.{h,cpp}`（复用 [effects.cpp](../src/animation/dac/effects.cpp) 的 `smooth_marker_report()`，250 ms 至多一行，面板开/关都采），`settings.{h,cpp}` 一个 bool 键，`renderer.cpp` 的 `post_ui_draw` 一处调用点。不查 OAR、不调 DAC、不写变量、不碰候选图。键 off 时输出与 v126 逐字节一致。

> **解析 bug 与修正**：首轮对 token 用 `value & 0xFFFFFF == 0x801` 比较，而运行时 token 是六位（`243801`），导致 722 行全部报 `start-on=false`。修正为低三位十六进制（`value & 0xFFF`）。因原始行已保留完整 `markers='…'` 字符串，**同一份日志可离线重算，无需重跑**。

**构建（2026-11-25 22:34）**：在 `e437cc2` 源码上构建 exit 0。`CHARACTER_PANEL_BUILD_LABEL` 仍沿用 `v126-g6-domain-v3-20261122`，但生成身份里的**源码修订与配置时刻都已更新**，因此嵌入身份是 `CharacterPanel-scenegraph-v126-g6-domain-v3-20261122-e437cc2160-cl94faaed0c6-20261125T143400Z`——与原 v126（`db8da8a1e3` / `20261122T155429Z`）**靠修订号、时间戳与哈希三者区分，标签前缀相同、不能只看前缀**。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,186,752 | `55DAF91B6B56BD61BDD5DEB5578C2EAA49A8C8EF35D0911DDD53C7EDA04F2BBD` |
| CharacterPanel.pdb | 54,784,000 | `FB6E52E91325F02F1E8F70B9EAA09E4E9297693A461F6C7C2509EF7A9EADB408` |

**部署（2026-11-25 22:35；Skyrim/SKSE 未运行）**：v126 三件套备份 `dist/world-phase-probe-20261125/`（DLL `6BA869C1…`、PDB `1E2D327D…`、INI `823E24EB…`，逐位核对）；探针版 DLL/PDB + 探针档 INI `36E45878…`（= pre + `WorldPhaseProbe=true` + `DisplayPose=false` + `DetailedAnimationTrace=true`）装入安装位。

**C-WORLD v1 run 1 判读（2026-11-25 22:40–22:43）**：日志 [CharacterPanel-worldphase-run1-20261125.log](diagnostics/CharacterPanel-worldphase-run1-20261125.log)（103,124 B `8dcfe5f7…`），722 行采样；判定见 [run 1](diagnostics/world-phase-20261125/README.md)。**CW-P2 命中"`801` 常驻"分支**（`phase=both` 401、`unknown` 297、`start` 24、`loop` 0；两次拔刀时间线同构）。据此否决修复方向 B、不实施方向 A，C-IDLE 契约关闭为已知限制（[§十](diagnostics/idle-loop-contract-20261123/README.md)）。

**收尾（2026-11-25 23:16）**：安装位 INI 清理为 `ecb2f912…`（`DetailedAnimationTrace=false` + `WorldPhaseProbe=false`，保留 `DisplayPose=false`）；DLL/PDB 不动，仍是探针版 `55DAF91B…`（键 off 时输出与 v126 一致）。同一档另存为 `dist/world-phase-probe-20261125/CharacterPanel-clean.ini`。**注意 `/dist/` 被 `.gitignore` 排除，这些回退档是本地独有、不能从 git 恢复。**

<a id="v128-dac-dispel-20261126"></a>
## v128 DAC 驱散修正 + VS 2026 工具链迁移（2026-11-26；已部署，待上机）

**背景**：`b65db3e`（2026-11-26）让面板的 OAR 预览查询读取 DAC 会话的驱散修正，排除源角色上已被驱散、但世界暂停时仍留在效果表里的托管条目；同类未驱散且符合条件的实例照常计入。修正只作用于核心 `HasMagicEffect` 条件、且只在 `DisplayPose=false` 的控制器合成路径上生效。离线两例（[dac_effect_presence_test.cpp](../tests/dac_effect_presence_test.cpp)）通过：`2 DAC effect presence cases passed`。

**工具链迁移**：`17b432f` 把生成器换成 `Visual Studio 18 2026` 并删掉了 `VS_GLOBAL_VCToolsVersion` 的 14.44 pin，但同一提交把 `buildPresets` 整段删掉，导致 README 与以往记录里的 `cmake --build --preset Release` 全部失效。`3e61d42` 补回 `buildPresets`（`configuration=Release`、`configurePreset=Release`、`targets=CharacterPanel`）。原 `v143 + 14.44.35207` pin 不再需要：新工具集 14.52.37025 链接 vcpkg 的 `spdlog.lib` 不再触发历史上那个 `__std_find_trivial_pos_1` LNK2019。

**构建环境**（与 v126/v127 不同，身份里无法体现）：

| 项 | v126/v127 | v128 |
| --- | --- | --- |
| CMake | 3.31.4（`C:/env/CMake`） | 4.3.1-msvc1（VS 自带，`…/18/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe`） |
| 生成器 | Visual Studio 17 2022 | Visual Studio 18 2026 |
| 平台工具集 | v143 / 14.44.35207 | v145 / 14.52.37025 |

> **`C:/env/CMake`（3.31.4）不支持 `Visual Studio 18 2026` 生成器**，这是本机新增的硬性前提；用系统 PATH 上的 cmake 会直接报 `Could not create named generator`。旧 `build/` 缓存（VS 2022）与新生成器不兼容，已把 27 个 CMake 生成文件移入 `build/_vs2022-config-stash/` 保留可回退，并清掉 `build/_deps/hde64-subbuild`（FetchContent 子构建缓存，同样带旧生成器）。

**构建（2026-11-26 22:23）**：干净树（HEAD `3e61d42`，submodule `94faaed0`）configure exit 0，只余既有的 `CMAKE_SKIP_INSTALL_RULES` 警告和 `CMAKE_TOOLCHAIN_FILE` 未使用提示（vcpkg 实际经 `VCPKG_ROOT` 生效，`DETOURS_LIBRARY`/`RAPIDCSV_INCLUDE_DIRS` 均指向 `build/vcpkg_installed/x64-windows-static-md`）。build exit 0，只有既有的 `cl` D9025 `/Ob2`→`/Ob3` 警告。构建身份 `CharacterPanel-scenegraph-v128-dac-dispel-20261126-3e61d42b61-cl94faaed0c6-20261126T142302Z`（无 `+dirty`）。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,193,408 | `164EACEAED2CD383FAECC8374BE02476BA574917E2DC6B3C27690F6A39622219` |
| CharacterPanel.pdb | 56,930,304 | `8ADC52349E4624466209866DFE414152100072DF6D8FF4E039AC0464854DE299` |

> 首次尝试（22:20，未提交的 preset 改动）产出的是 `…-scenegraph-17b432fee2+dirty-…-20261126T142003Z`，DLL `64ef6b68…` / PDB `d620a07a…`，因带 `+dirty` 与重复 label 而废弃，**从未部署**。同目录此前还有一份 `3707a712…`（v126 标签 + `34d099e` 解析修正的增量构建，PDB `353fd3b0…`），同样未部署、未归档，已备份到 `dist/pre-vs2026-20261126/`。

**部署（2026-11-26 22:24；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v128-dac-dispel-20261126/CharacterPanel-pre.{dll,pdb,ini}`——DLL `55DAF91B…`（v126+C-WORLD 探针版）、PDB `FB6E52E9…`、INI `ECB2F912…`，逐位核对。安装位换为 v128 DLL/PDB + 验证档 INI `91ACF06F…`（20,242 B，CRLF，无 BOM）。

**验证档相对部署前的唯一差异**：`DetailedAnimationTrace=false → true`。其余保持——`IndependentGraph=inject`、`DisplayPose=false`、`DisplayStep=true`、`WorldPhaseProbe=false`、`G6Ledger=true`、`CandidateDomainSync=true`、`CandidateDomainDispatch=true`。保留 `DisplayPose=false` 是必需条件：修正只在控制器合成（OAR 查询）路径生效。

**清单计数**：`PLUGIN_SOURCES` 现为 **39** 项（本文开头 2026-11-03 段落记的 32 是该日的实数，按历史不改写）；`src/` 下 39 个 `.cpp` 全部在清单内，无遗漏。

**上机判读（2026-11-26 22:32–22:34）**：日志归档为 [CharacterPanel-v128-dispel-20261126.log](diagnostics/CharacterPanel-v128-dispel-20261126.log)（3,027,659 B `5B3AAC23…`），首行 `SCENEGRAPH BUILD` 与本轮身份逐字符一致。**8/8 可判定武器族全部完成 Start → Loop**，含 v127 记录为「卡 Start」的 `2hm`、`2hw Axe`、换装后 `1hm`；法杖族因 idle 走空 `logical`（直连原版 `staffright_idle.hkx`）不可判定。完整判定见 [v128 判读](diagnostics/v128-dac-dispel-20261126/README.md)。

> **判据修订**：原 MANUAL 要求必须出现 `DAC OBSERVED ... cause=effect-correction-change`，本轮 0 次。经代码复核该字段对「修正是否生效」**无鉴别力**——一个 managed 效果被驱散时同时退出 signature（只哈希 `managed && !dispelled`）并进入 corrections，故那一步必报 `effect-signature-change`。判据改为 `ANIMATION PANEL` 的选择序列。**未证**：修正本身无日志点，改善属相关性；`both` 状态下的 OAR 上下文分歧仍未解释。

**部署物与回退**：上机后安装位逐位复核仍为本轮 v128（`164EACEA…` / `8ADC5234…` / `91ACF06F…`）。**部署前的 v126 三件套备份随整个 `dist/` 目录在本轮之后丢失**（`$Recycle.Bin` 无记录；`/dist/` 被 `.gitignore` 排除，git 无法恢复）；v128 的 DLL/INI 已从安装位重新归档到 `dist/v128-dac-dispel-20261126/`，PDB 未复制。影响评估见 [判读 §六](diagnostics/v128-dac-dispel-20261126/README.md#六部署与回退)。**`build/Release/CharacterPanel.dll` 现为 `9736D324…`（22:37、label `scenegraph`、身份 `…-scenegraph-b8cd985b7a-…-20261126T143100Z`），不是本轮产物、也未被部署。**

`docs/oar-hooks.md` 的「Game verification is pending」在此更新为已取证。

<a id="v129-dispel-log-20261126"></a>
### v129 排除分支日志点（2026-11-26；已构建，**未部署**）

**动机**：v128 判读（[§4.3](diagnostics/v128-dac-dispel-20261126/README.md)）指出修正的排除分支没有日志点，Start → Loop 的改善只能算相关性。`cause` 字段补不上这个缺口（驱散发生时 signature 与 corrections 同时变化，必报 `effect-signature-change`）。

**实现（提交 `56893a1`）**：在 [hooks.cpp](../src/animation/oar/hooks.cpp) 把条件强制为 `false` 的同一分支内，于 `!projected && scope.matches(...)` 守卫之下加一行受 `DetailedAnimationTrace` 门控的记录——与修正应用点共用完全相同的条件，不会在修正未生效时误报。每条查询上限 12 行（`QueryFrame::corrections_logged`），与相邻 trace 的 `native_false_logged` 一致，因为同一叶子会对每个候选重复求值。**无行为变更**：同一谓词下 `value` 仍为 `false`。

**构建（2026-11-26 22:45）**：干净树（HEAD `56893a1`，submodule `94faaed0`）configure exit 0、build exit 0，只有既有 D9025 警告。身份 `CharacterPanel-scenegraph-v129-dispel-log-20261126-56893a1bf3-cl94faaed0c6-20261126T144517Z`（无 `+dirty`）。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,193,408 | `D0F30D6D0DB1BC6A969B42A137E9338D155A3B1A3CF4C373BB66782187C30001` |
| CharacterPanel.pdb | 57,192,448 | `FD92B077703009C600F3F569D68831AF83C5A10D0355A8CA5D230E4E92CAF2AA` |

归档 `dist/v129-dispel-log-20261126/CharacterPanel-v129.{dll,pdb}`。

<a id="v130-track-diag-20261126"></a>
### v130 轨道数诊断（2026-11-26；已构建、**已部署**，待上机）

**动机**：弓 / Axe 的 equip 姿态错位（[离线取证](diagnostics/equip-track-overflow-20261126/README.md)）指向 `tracks > 116` 的 identity 回退截断，但 `asset ready` 行打印的 `tracks=` 是 `bindings.size()`（经 `min(track_count, bone_count)` 截断），无法证明引擎实际读到的原始值。

**实现（提交 `d1278da`）**：[clip.cpp](../src/animation/clip.cpp) 的 `out_coverage` 在原有字段后增加 `hkx-tracks`（原始 `numberOfTransformTracks`）与 `skeleton-bones`。**`tracks` 字段含义不变**，不改分支、选择或姿态。

**构建（2026-11-26 22:37）**：先在工作树含未提交文档时构建出 `+dirty` 身份（`…-d1278da4d9+dirty-…-20261126T153612Z`，DLL `67F71756…`），作废不用；stash 文档后重新 configure，得干净身份 `CharacterPanel-scenegraph-v130-track-diag-20261126-d1278da4d9-cl94faaed0c6-20261126T153724Z`。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,193,408 | `BD1246E531138B455169C3C6F8FF189F207DD92E6E53FE0FDF9FE864866FEDDD` |
| CharacterPanel.pdb | 57,192,448 | `80B56B00915AC33FFC5440683242A6354C0ABC93118ACC2C533A4CD036284C76` |

**部署（2026-11-26 22:38；Skyrim/SKSE 未运行）**：v128 三件套备份 `dist/v130-track-diag-20261126/CharacterPanel-pre.{dll,pdb,ini}`（DLL `164EACEA…` / PDB `8ADC5234…` / INI `91ACF06F…`，逐位核对）；安装位换为本轮 DLL/PDB，**INI 沿用 v128 验证档**（`DetailedAnimationTrace=true` + `DisplayPose=false`）。

**上机判读（2026-11-26 23:42 起 / 2026-11-27 收）**：日志归档 [CharacterPanel-v130-trackdiag-20261127.log](diagnostics/CharacterPanel-v130-trackdiag-20261127.log)（10,788,879 B `6C9F44FE…`），首行身份与本轮一致。**判据命中**：`tracks=116 hkx-tracks=156` 15 行、`tracks=116 hkx-tracks=242` 8 行、`tracks=99 hkx-tracks=99` 312 行，`skeleton-bones` 恒 116 → **引擎读到的就是原始 242 / 156，`min(track_count, bone_count)` 截断假设成立**。溢出资产共 5 个（全属 Gunslicer）：`Bow/bow_equip`、`Bow/bow_unequip`（242）；`Sword/1hm_equip`、`Sword/1hm_unequip`、`Sword/1hm_idle`（156）——比用户报告的 2 个更多。完整判读见 [取证 §四之二](diagnostics/equip-track-overflow-20261126/README.md)。**同日逐轨解码关闭根因**：前 97 条与标准 99 轨布局逐位一致、旋转止于 track 96、异常资产的 `scale=DYN` 轨道（bow 107 / axe 12）为健康资产所无 → **多出轨道 = 分量展开的 scale 段**，"一轨=一骨"假设自 track 97（附加骨/挂点区）起错位，见 [取证 §五之二](diagnostics/equip-track-overflow-20261126/README.md)。
**安装位未改动**，仍为 v128（`164EACEA…`）——用户决定不再上机验证，故本版仅为后续会话备用的取证工具，不构成新的运行结论。下次需要时替换 DLL/PDB、保持 `DetailedAnimationTrace=true`，日志出现 `OAR CORRECTION actor=… effect=… asked-active-only=… correction=all:… active:…` 即为修正实际被应用。

### v131 交接修复 + 探针退役（2026-11-28；已构建、已部署，待上机）

**动机**：`d15cb3d`（探针退役 + 预览稳定化）与 `4d18137`（武器交接保留）两个提交此前均无构建记录、无部署产物；本轮部署前安装位实测为 v130（DLL `BD1246E5…` / PDB `80B56B00…` / INI `91ACF06F…`），不含这两天任何运行时改动。[待上机清单](diagnostics/README.md)的换装交接、轨道回退、IED 卸下挂点判据全部依赖这些改动，须先构建部署。

**构建前状态注记**：退役记录在 `d15cb3d` 时点称 15 个离线测试通过且插件编译链接完成，但 `build/` 无对应产物、本文无该轮身份；`4d18137` 的改动（交接保留、`src/base/util.{h,cpp}` 入库）在本轮之前从未编译。本轮为两个提交的首次完整构建。

**内容**：
- **探针退役**（[退役记录](diagnostics/verification-instrument-retirement-20261126/README.md)）：移除已完结的独立图仪器单元，`PLUGIN_SOURCES` 39 → **36**（删 `frame_trace`/`control_sample`/`source_event_capture`/`source_write_capture`，新增共享读取器 `animation_resource_identity.cpp`）；已删键从 INI 与 settings 移除，旧 INI 中的已删键被忽略。
- **预览稳定化**（`d15cb3d`）：卸下完成后预置待机；旧装备改用 IED 作用域挂点快照；姿态写只更新旋转/平移、保留节点缩放；空绑定表且轨道数超骨骼数的片段立即回退基础动画（`reason=unmapped-track-overflow` → `outcome=fallback target=original-base`）。
- **武器交接**（`4d18137`）：左手火把回归沿用武器 Equip 序列；被移除武器模型保留到 `weaponSheathe`（无该注释时到动作结束）再隐藏（`SCOPY WEAPON state=retained→hidden`）；Unequip 中途换装当帧隐藏旧模型。新增 `src/base/util.{h,cpp}`，未列入 `PLUGIN_SOURCES`，不参与编译。

**构建（2026-11-28 15:06）**：干净树（HEAD `4d18137`，submodule `94faaed0`）configure exit 0（12.4 s，仅既有 `CMAKE_SKIP_INSTALL_RULES` 警告）；build exit 0，仅既有 D9025 `/Ob2`→`/Ob3`。生成 vcxproj 37 个 ClCompile = 36 清单单元 + 生成 `cmake_pch.cxx`。身份 `CharacterPanel-scenegraph-v131-handoff-20261128-4d18137cfc-cl94faaed0c6-20261128T070619Z`（无 `+dirty`）。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,060,800 | `734EA8F7D188555BB37B383E0AE62F43389C69E81D0810590CF6467D96449F2C` |
| CharacterPanel.pdb | 57,192,448 | `F9EDA96ECCADBA6825C44B85E6C53E45B8A98B623BE94A521602C08953472FE5` |

**部署（2026-11-28 15:12；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v131-handoff-20261128/CharacterPanel-pre.{dll,pdb,ini}`（DLL `BD1246E5…` / PDB `80B56B00…` / INI `91ACF06F…`，逐位核对）。安装位换为 v131 DLL/PDB + INI `E92EB7E4…`（15,235 B，CRLF 214 行，无 BOM）＝仓库配置 `886B93A2…` 的唯一改动 `DetailedAnimationTrace=false→true`；与[待上机清单](diagnostics/README.md)要求的测试档一致（`IndependentGraph=off`、`DisplayPose=false`、`DetailedAnimationTrace=true`，其余实验键全 off）。安装位三件逐位核对一致。

**清单计数**：`PLUGIN_SOURCES` 现为 **36** 项；`src/` 下 37 个 `.cpp` 中仅 `src/base/util.cpp` 不在清单且无任何 include 引用（随 `4d18137` 入库，暂不编译）。

### v132 scale 段裁剪 + 手臂层过渡（2026-11-28；已构建、已部署，待上机）

**动机**：v131 上机（[日志](diagnostics/CharacterPanel-v131-handoff-20261128.log)，9,379,805 B `35FB09A8…`，首行身份与 v131 一致）出三项判读：①面板弓 equip 仍回退原版 base（`SCOPY PUPPET resolve UNAVAILABLE reason=unmapped-track-overflow hkx-tracks=242` ×2 行），与世界播放的 Gunslicer 资产不一致；②火把卸到空手左臂瞬切——`tor_idle.hkx` 无 OAR 替换 → `interrupt_blend=0` → handover `blend_duration==0` → `outgoing.reset()`，举着的左臂在切换帧直接消失；③单手斧 equip 抽刀侧与世界不一致——面板选 `Smooth Moveset - 1hm\1hm Equip Base\1hm_equip.hkx`（`variant='none'`），世界侧选片证据待补（[清单 P1 项](diagnostics/README.md#axe-equip-draw-side)）。头发亮度差异经用户 A/B 实测确认随 Community Shaders Hair Specular 的 Screen-Space Self Shadow 开关出现、关闭即消失——后置到渲染线。

**实现（提交 `2523fdb`）**：
- [track_mapping.h](../src/animation/track_mapping.h) 新增 `TrackComponentMask`/`resolve_unmapped_overflow_tracks`：空绑定表溢出片段不再直接回退，改为读 block 0 逐轨 4 字节 mask（[equip-track-overflow §五之二](diagnostics/equip-track-overflow-20261126/README.md) 验证过的布局），保留连续 transform 前缀（Gunslicer 实测 97 轨）、跳过 scale 分量段；前缀外再遇 transform 轨、前缀超过骨骼数、全 scale 三种未知布局保持原回退。
- [clip.cpp](../src/animation/clip.cpp) `read_track_component_masks` 从 `blockOffsets[0]` 读 mask；走新路径时 `out_mapping=identity-transform-prefix` 并打印 `reason=scale-track-section skipped=N`。
- [idle_policy.h](../src/animation/idle_policy.h) 新增 `handover_blend_seconds`：手臂层出现/消失且 clip blend 为零的 handover 下限 0.3 s（`Arm_Layer_Blend_Seconds`），左臂经混合放下/抬起。
- 离线测试：[animation_mapping_test](../../tests/animation_mapping_test.cpp) **4 例**（新增弓 242 / 斧 156 / 超骨 / 前缀空洞 / 全 scale / 恰好填满）、[torch_shield_policy_test](../../tests/torch_shield_policy_test.cpp) **5 例**（新增混合下限），MSVC 14.52 `cl /W4 /WX` exit 0。

**构建（2026-11-28 16:32）**：干净树（HEAD `2523fdb`，submodule `94faaed0`）。一次中间构建（amend 前的 `f8f0ccd`）因 controller.cpp:1194 C4244 double→float 失败——`/WX` 生效，显式 `static_cast<float>` 后 amend 为 `2523fdb`，重新 configure + build exit 0，仅 34 处既有 D9025。身份 `CharacterPanel-scenegraph-v132-scale-section-20261128-2523fdba72-cl94faaed0c6-20261128T083200Z`。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,064,896 | `11798059EA178EF0E0304032DBEE09D711C57203996D9B0ED269DB8B4ED24A50` |
| CharacterPanel.pdb | 57,192,448 | `1C05D93F894395087701140D52A9CA44605CDCC566705C38988535D38BA3BE43` |

**部署（2026-11-28 16:34；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v132-scale-section-20261128/CharacterPanel-pre.{dll,pdb,ini}`（DLL `734EA8F7…` = v131 / INI `E92EB7E4…`）。安装位换为 v132 DLL/PDB + INI `E92EB7E4…`（与 v131 部署档相同：`IndependentGraph=off`、`DisplayPose=false`、`DetailedAnimationTrace=true`），三件逐位核对一致。

**待上机（v132 判据）**：
- 弓 equip：同一请求应出现 `reason=scale-track-section`（`hkx-tracks=242 skeleton-bones=116 transform-tracks=97 skipped=145`），`ANIMATION PANEL` 接受 Gunslicer `Bow\bow_equip.hkx`（不再 `status=base`），目视不变形。
- 火把卸到空手：handover 后 `POSE SAMPLE` 的 blend 应为 0.3000（不再 0.0000），左臂平滑放下；装回同样平滑抬起。
- 斧 equip 抽刀侧：面板选片已知；**世界侧命中哪个子模组仍缺证据**，见[清单](diagnostics/README.md#axe-equip-draw-side)。

> **2026-11-28 同日被 v133 取代**：v132 未经游戏运行即被后续修复（typed equip base）覆盖——根因不在 scale 段而在此处第 3 项；部署档备份保留在 `dist/v132-scale-section-20261128/`。

### v133 typed equip base（2026-11-28；已构建、已部署，待上机）

**根因（P1 关闭取证）**：用户实测世界拔斧为右腰抽刀（斧挂右腰）。离线行为图 dump（`0_master_v2.txt`）证明**原版图按武器类型引用 `1HM_EquipAxe.hkx`/`1HM_EquipDagger.hkx`/`1HM_EquipMace.hkx`**（unequip 同理 `1HM_UnequipAxe/…`），而 `panel_transition_bases` 只查通用 `1HM_Equip.hkx|1hm_equip.hkx`。没有任何 OAR 包以这些类型名发布替换资产，故世界拔斧播的是**原版 typed 资产**；面板查询小写 `1hm_equip.hkx` 却命中 Smooth `1hm Equip Base`（左腰拔）→ 与世界分歧。v131 日志 request=5 的 `variant='none'` 与候选拒绝链与此完全自洽。

**实现（提交 `e2c5e31`）**：
- [idle_policy.h](../src/animation/idle_policy.h) 新增 `one_handed_typed_base(weapon_type, unequip)`：dagger=2/axe=3/mace=4 → `1HM_{Equip,Unequip}{Dagger,Axe,Mace}.hkx`，其余返回空。
- [controller.cpp](../src/animation/controller.cpp) 两处 equip/unequip 查询把 typed base **前插**到 base 列表（equip 用当前右手武器、unequip 用被移除武器），OAR 无替换时按序落到原版 typed 资产 = 世界行为。
- pending 效果刷新路径改为**复用原查询解析出的 base 名**（`stage.clip.base_name` 前插），防止刷新后漂回其它包。
- 离线测试：[torch_shield_policy_test](../../tests/torch_shield_policy_test.cpp) **6 例**（新增 typed base 选择）。

**构建（2026-11-28 17:20）**：干净树（HEAD `e2c5e31`，submodule `94faaed0`）configure + build exit 0，仅既有 D9025。身份 `CharacterPanel-scenegraph-v133-typed-equip-20261128-e2c5e31b96-cl94faaed0c6-20261128T091924Z`。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,066,944 | `A5C107C5477207BF65A68AF0C112B885AF7CEB9EC3B548FDBC3E43D6B3DBED8F` |
| CharacterPanel.pdb | 57,192,448 | `B3A168EDCA4F56EB2FC4ABECB77CF039FD347C16873794E87EE7CD49E82478A` |

**部署（2026-11-28 17:22；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v133-typed-equip-20261128/CharacterPanel-pre.{dll,pdb,ini}`（DLL `11798059…` = v132）。安装位换为 v133 DLL/PDB + INI `E92EB7E4…`（与 v131/v132 部署档相同），三件逐位核对一致。

**待上机（v133 判据）**：
- 斧 equip：`ANIMATION actor=… transition=equip` 行的查询 base 应为 `Animations\1HM_EquipAxe.hkx`；OAR 无替换 → `ANIMATION PANEL … accepted … original='Animations\1HM_EquipAxe.hkx' … status=base`，目视为右腰抽刀、与世界一致。斧 unequip 同理 `1HM_UnequipAxe.hkx`。
- 弓/火把两项沿用 v132 判据（scale 段裁剪 + 手臂混合下限），本次一并复测。

> **2026-11-28 上机判读（v133）**：typed base 进了列表但**该图动画名表没有它**（回落 base=22 小写 `1hm_equip.hkx`）；equip 实际命中 **DynamicAnimationReplacer `_CustomConditionsp31907`**（Pretty Combat Animations - Spell Master / Diverse Magic Casting 双 mod 同号，条件=左手类型 12–15 + 右手非 12–16）——左手火把命中 → Spell Master 背拔资产，即用户报告的"从背上装备"。弓 equip 仍回退：**v132 的 mask 读取从未执行**——CommonLib `AnimationType` 把 kSplineCompressedAnimation 排为 5，而文件 type=3（Havok 标准 spline），type 门禁恒假；且 mask 真值（HkxAnimDump 扩展后 242 轨）证明布局不是干净的 transform 前缀（track 0 纯 scale、96 后有静态 rot 轨）。火把卸下仍瞬切：下限键在 torch_clip（手臂层只在 1H 武器+火把组合存在），而 tor_idle（form=kTorch）把抬臂烤在身体 clip 里。三项判读 → [v134](#v134-engine-clamp-20261128-已构建已部署待上机)。

### v134 引擎对等夹取 + kTorch 边界下限（2026-11-28；已构建、已部署，待上机）

**实现（提交 `28a99cf`）**：
- **撤销溢出回退**：[audit25](../behavior-graph-construction-audit.md#audit25) 证明引擎 `ConvertTrackPoseToBonePose` 对空表直接恒等映射、循环上界=轨道数，可见世界结果在骨架处截断。面板恢复恒等夹取（`resolve_animation_tracks` 按 bone_count 截断），scale 写入已在 d15cb3d 移除——v130 的错位来自写 per-component scale，不是夹取本身。`BindingPlaybackStatus::e_unmapped_track_overflow` 与 v132 的 mask/salvage 机制移除；溢出时打 `mapping=identity-clamped-overflow` + `reason=overflow-clamped-identity` 行。
- **火把下限重键**：[idle_policy.h](../src/animation/idle_policy.h) `handover_blend_seconds(clip_blend, arm_pose_changed)` 单标志；controller 在手递时计算 `torch_clip 出现/消失 XOR || kTorch 形态 XOR`（tor_idle 抬臂在身体 clip）。kTorch 形态经 v133 日志 `equipment-target=torch` 证实。
- 离线测试：mapping 3 例（salvage 例随机制移除）、torch/shield 6 例（重写为单标志）。

**构建（2026-11-28 19:43）**：干净树（HEAD `28a99cf`，submodule `94faaed0`）configure + build exit 0，仅既有 D9025。身份 `CharacterPanel-scenegraph-v134-engine-clamp-20261128-28a99cf726-cl94faaed0c6-20261128T114224Z`。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,062,848 | `8A44D76DEA7DD71508825791F88C37C7D9ADFB44D45E650FDCCF62CEF2936DA9` |
| CharacterPanel.pdb | 57,192,448 | `476747BF49F68FBBFD849ACCC4E142C0FC0E9DE878F33DEC741DBA6699A5C9E2` |

**部署（2026-11-28 19:45；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v134-engine-clamp-20261128/CharacterPanel-pre.{dll,pdb,ini}`（DLL `A5C107C5…` = v133）。安装位换为 v134 DLL/PDB + INI `E92EB7E4…`，三件逐位核对一致。

**待上机（v134 判据）**：
- 弓 equip：`SCOPY PUPPET resolve … reason=overflow-clamped-identity … hkx-tracks=242 skeleton-bones=116 applied-tracks=116`，`ANIMATION PANEL` 接受 Gunslicer `Bowow_equip.hkx`（`status=replacement`、`mapping=identity-clamped-overflow`）。目视：equip 全程不变形（重点武器/挂点骨骼；`POSE SCALE` 探针仍开着可对照）。若错位复现，记录骨骼名——mask 真值表可逐轨定位下一档策略。
- 火把卸到空手：tor_idle → h2h 的 handover `blend=0.300`（`ANIMATION PANEL` 行），左臂经混合放下；装回同理。
- 斧 equip（DAR 裁决）：面板命中 Spell Master 背拔是**条件忠实的结果**（左手火把 ∈ DAR 类型 12–15）。需用户在世界做同装备对照：**左手火把+右手斧，世界拔斧是否也是背拔**？若是 → 面板忠实，先前差异源于对照时左手装备不同；若否 → DAR 条件存在上下文分歧，下一轮在 `OAR QUERY` 行补 DAR 条件取值证据。

> **2026-11-28 上机判读（v134）**：火把修复生效（用户确认）。弓 equip 的 PUPPET resolve 走到了 `overflow-clamped-identity`，但接受行仍 `status=base`——**resolver 内部的 d15cb3d 溢出早退还在**（`resolve_animation_tracks` 对溢出返回空绑定）→ `no-copy-nodes tracks=0` → 资产回落 base。斧 equip 各次接受随左手物品变化：左手火把(00043324)+斧 → DAR 16031907 背拔；左手火把+右手其它武器(560c2a4c) → Smooth Equip Base；左手空+斧 → 原版 base——全部与"条件只看装备类型"自洽。

### v135 resolver 内部夹取（2026-11-28；已构建、已部署，待上机）

**实现（提交 `995d05c`）**：[track_mapping.h](../src/animation/track_mapping.h) `resolve_animation_tracks` 移除溢出早退——空表恒等映射按 bone_count 截断（tracks 0..115 → bones 0..115），表内越界骨跳过；测试改为断言夹取语义（242/156 → 116 条）。其余不变。

**构建（2026-11-28 20:56）**：干净树（HEAD `995d05c`，submodule `94faaed0`）configure + build exit 0，仅既有 D9025。身份 `CharacterPanel-scenegraph-v135-resolver-clamp-20261128-995d05c1a4-cl94faaed0c6-20261128T125546Z`。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,062,848 | `4A9596CA969BFF1AD7F31E3924C4E3670EE50A14124B7BC24B416A1D1C878A8D` |
| CharacterPanel.pdb | 57,192,448 | `3ADDB75DDFE96613B5B8D1CF709992821A2D82384DE149D7A24FF24D46BFF1B6` |

**部署（2026-11-28 21:00；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v135-resolver-clamp-20261128/CharacterPanel-pre.{dll,pdb,ini}`（DLL `8A44D76D…` = v134）。安装位换为 v135 DLL/PDB + INI `E92EB7E4…`，逐位核对一致。

**待上机（v135 判据）**：
- 弓 equip：`SCOPY PUPPET resolve` 不再出现 `no-copy-nodes`；`asset ready` 行 mapping=`identity-clamped-overflow`、`tracks=116`；`ANIMATION PANEL` 接受 Gunslicer `Bowow_equip.hkx`（`status=replacement`）。目视全程是否变形——若变形，记录骨骼名（mask 真值表可逐轨定位）。
- 世界侧对照（斧与弓通用）：**世界里拔出武器后 1 秒内打开背包**——`ANIMATION WORLD` 快照会显示仍在播放的 equip clip 及其 `oar-path`，即世界实际使用的资产，直接终结"面板 vs 世界"的资产比对。斧：左手火把+右手斧状态下做一次；弓：同样做一次。

> **2026-11-28 上机判读（v135）**：**弓关闭**——面板接受 Gunslicer `Bowow_equip.hkx`（`status=replacement`），用户目视与世界一致；世界侧证据 = 用户拔弓后 1 秒内开包，`ANIMATION WORLD` 快照 3 行 `oar-path='…Gunslicer…\Bowow_equip.hkx'`（世界资产即 Gunslicer）。[清单弓项已关闭](diagnostics/README.md)。**斧新事实**：F7 源时间线（开 `SourcePoseCapture` 后）抓到世界 equip 的 clip 名 = **`Axe_Equip.hkx`**（unequip=`Axe_Unequip.hkx`）——Smooth 补丁给行为图加了按类型的 clip 名（`Axe_*`/`Dag_*`，见 0_master dump 枚举），面板从未查询过这些名字，所以一直解析通用 `1hm_equip` base → 与世界的 Smooth Axe 资产错开。装备变量：`iMagicEquipped 0→1`、`iLeftHandEquipped 0→9`（左手烛光术）、`iRightHandEquipped 0→3`（斧）；左手法术下 DAR 16031907 不命中（其类型 12–15 不含编号 9）→ 面板按条件落原版 base，忠实但 base 名不同。日志 [v135-f7-world-pose](diagnostics/CharacterPanel-v135-f7-world-pose-20261128.log)。

### v136 补丁图按类型 clip 名（2026-11-28；已构建、已部署，待上机）

**实现（提交 `5dc143b`）**：[idle_policy.h](../src/animation/idle_policy.h) `one_handed_typed_base` 重写——斧(3)→`Animations\Axe_Equip.hkx`/`Axe_Unequip.hkx`、匕首(2)→`Dag_Equip.hkx`/`Dag_Unequip.hkx`（补丁图实际名，F7 抓取）、钉锤(4)→`1HM_EquipMace.hkx`（原版 typed）前插；名字缺失时回落通用 base，未打补丁的图不受影响。测试更新（6 例）。

**构建（2026-11-28 21:19）**：干净树（HEAD `5dc143b`，submodule `94faaed0`）configure + build exit 0，仅既有 D9025。身份 `CharacterPanel-scenegraph-v136-typed-graph-names-20261128-5dc143bb20-cl94faaed0c6-20261128T131854Z`。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,062,848 | `08C1F4FBF830BBB18B173E425F165173D9085E08EDE808944380FCF47F1C3D0D` |
| CharacterPanel.pdb | 57,192,448 | `CBF484182F9509064F1E9AAC0B0F08537AD5080E8B74F927C70AA3D647695C59` |

**部署（2026-11-28 21:21；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v136-typed-graph-names-20261128/CharacterPanel-pre.{dll,pdb,ini}`（DLL `4A9596CA…` = v135）。安装位换为 v136 DLL/PDB + INI `B99C83A6…`（含 `SourceTimeline=true` + `SourcePoseCapture=true`，复测后可关），逐位核对一致。

**待上机（v136 判据）**：
- 斧 equip：`ANIMATION actor=… transition=equip` 行查询 base 应含 `Animations\Axe_Equip.hkx`；`ANIMATION PANEL` 接受 Smooth `…Smooth Moveset - Axe\Axe Equip Base\Axe_equip.hkx`（`status=replacement`）——即世界的右腰拔资产。斧 unequip 同理 `Axe_Unequip.hkx`。目视与世界一致。
- 复测后把部署 INI 的 `SourceTimeline`/`SourcePoseCapture` 改回 `false`（日常档）。


### v137 typed base 种子落表（2026-11-29；已构建、已部署，待上机）

**动机（v136 上机判读，日志 [v136-axe-retest](diagnostics/CharacterPanel-v136-axe-retest-20261129.log)）**：查询列表**正确**——`ANIMATION QUERY` 行 `bases='Animations\Axe_Equip.hkx|Animations\1HM_Equip.hkx|Animations\1hm_equip.hkx'`（typed 前插生效）；但 `ANIMATION PANEL` 仍接受 `original='Animations\1hm_equip.hkx'` → DAR 16031907 背拔。根因：OAR base 缓存条目按种子列表预建（[base_animation_cache.h](../src/animation/oar/base_animation_cache.h) 构造函数枚举 `panel_base_animation_names()`；`resolve()` 只解析命中种子键的表条目），而 v136 只把 typed 名字加进了查询列表、**没加进种子列表** → 缓存里不存在 `animations\axe_equip.hkx` 条目 → `find` 必落空。大小写无关（`canonical_animation_path` 两侧统一转小写），排除大小写假设。

**实现（提交 `20b14bf`）**：`one_handed_typed_base` 从 idle_policy.h 移到 [action.h](../src/animation/action.h)（与 `panel_transition_bases` 同层，供种子函数调用）；`panel_base_animation_names()` 追加斧/匕首/钉锤 × equip/unequip 六个 typed 名字种子。新增回归测试 `typed_equip_names_are_seeded_into_the_base_animation_table`（6 名字逐一断言在种子列表）；torch/shield 套件 6→7 例。离线测试 3+7 全过。

**构建（2026-11-29 19:36）**：干净树（HEAD `20b14bf`，submodule `94faaed0`）configure + build exit 0。身份 `CharacterPanel-scenegraph-v137-typed-base-seed-20261129-20b14bf026-cl94faaed0c6-20261129T113632Z`。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,063,360 | `C7BEAD275F28FE33580136CA56D398E463ED4A5B783A138C80F876FC5E163120` |
| CharacterPanel.pdb | — | `652418028DB8DA884F3B31E81E1E750AB9FF55CDCB03B23D8D308E1870FA7E9E` |

**部署（2026-11-29 19:38；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v137-typed-base-seed-20261129/CharacterPanel-pre.{dll,pdb,ini}`（DLL `08C1F4FB…` = v136）。安装位换为 v137 DLL/PDB，INI 保持 `B99C83A6…`（`SourceTimeline`/`SourcePoseCapture` 仍开，斧复测通过后一并关闭），逐位核对一致。

**待上机（v137 判据）**：斧 equip `ANIMATION PANEL` 接受行应变为 `…Smooth Moveset - Axe\Axe Equip Base\Axe_equip.hkx`（`status=replacement`，`original='Animations\Axe_Equip.hkx'`）；unequip 对应 `Axe_Unequip.hkx`。目视与世界一致（右腰拔）。

> **2026-11-29 上机判读（v137）**：**斧关闭，三问题全部收口**——用户确认面板斧的拔/收与世界一致。日志 [v137-axe-final](diagnostics/CharacterPanel-v137-axe-final-20261129.log)：斧 equip 接受行 `original='Animations\axe_equip.hkx'` → `…Smooth Moveset - Axe\Axe Equip Base\Axe_equip.hkx`（`status=replacement`，即 F7 抓到的世界右腰拔资产）；unequip `original='Animations\axe_unequip.hkx'` `status=base`（世界同播 `Axe_Unequip.hkx`，两侧一致）。部署 INI 已回日常档（`SourceTimeline=false`/`SourcePoseCapture=false`，哈希 `e92eb7e4`）。三问题闭环：弓（v135 `995d05c`）、火把（v134 `28a99cf`）、斧（v136 查询 + v137 种子 `5dc143b`/`20b14bf`）。[README 斧条目已按最终根因重写](diagnostics/README.md)，v133 的 vanilla-typed 理论标注为已被取代。

### v138 图数据走读选名（2026-11-29；已构建、已部署，待上机）

**实现（提交 `f8d86c6`）**：新增 [selector_walk.cpp](../src/animation/oar/selector_walk.cpp)——走读运行实例的行为图（`rootGenerator` 模板树，vtable 分派 SM/ManualSelector/Blender/Clip），收集变量绑定集里 `member=startStateId`/`selectedGeneratorIndex` 写入 **hand-type/equipped 变量**（iRightHandType/iLeftHandType/…Equipped 及 _DG 变体）的选择器；查询时按武器 `RE::WEAPON_TYPE` 码取“当前应选名”（SM 取 stateId==码的状态、MSG 取数组下标）排最前，全部候选随后（unequip 名字的选择器在 unequip 查询先行）；hand 域之外的结构变量（i1stPerson/iIsInSneak/iDynamicGripMode）不入选。布局依据 = 审计底稿（StateInfo `generator+0x58/stateId+0x68`、MSG `generators+0x48/selected+0x58`、SM `states+0x90`）。种子扩展：`selector_seed_names` 经 `prepare()` 的惰性回调注入 `BaseAnimationProject`（v137 的“未种子不可解析”教训推广到 per-graph 数据）。controller 的 equip/unequip 两条查询路径与 retained 刷新路径改为 walk 先行 + 策略表兜底（walk 空列表时行为与 v137 一致）。

**构建（2026-11-29 22:20，干净树 HEAD `f8d86c6`）**：configure + build exit 0。身份 `CharacterPanel-scenegraph-v138-selector-walk-20261129-f8d86c6e9b-cl94faaed0c6-20261129T142025Z`。离线测试 3+7 全过。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,081,280 | `7DE3385127FE857F91B499C994E35B32D911B90505ACDBAF2C94050128CF1580` |
| CharacterPanel.pdb | — | `286F1582D337812501A5CB61341706EE673DEF0709AB7209D4D5A9E5CA15708E` |

**部署（2026-11-29；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v138-selector-walk-20261129/`（DLL `7DE33851…` 前 = v137 `7DE33851`? 否，pre = v137 `C7BEAD27…` 前份核对见 dist）。安装位换 v138 DLL/PDB，INI 保持日常档 `e92eb7e4`（`DetailedAnimationTrace=true`，F7 取证关）。

**待上机（v138 判据）**：
- 日志首行身份 = `v138-selector-walk-20261129-f8d86c6e9b`；面板打开后应出现一次 `SELECTOR WALK build graph=… selectors=… seeds=…`（选择器清点行）。
- 斧 equip：`ANIMATION QUERY` 行 `bases=` 应以 `Animations\Axe_Equip.hkx` 开头（走读解析），`ANIMATION PANEL` 接受 Smooth Axe Equip Base（`status=replacement`）；卸斧同理 `Axe_Unequip.hkx`——即 v137 行为不回归。
- **钉锤（新覆盖）**：equip 查询应以 `Animations\Mac_Equip.hkx` 开头（走读纠正，v137 的 `1HM_EquipMace` 只作兜底）——若背包里有一把钉锤，面板内装备应与世界的 Smooth Mac 分支一致。
- 匕首（顺手）：`Dag_Equip.hkx` 开头。
- 每次装备查询有一条 `SELECTOR WALK query type=… phase=… resolved=…` 行，判读用。

> **2026-11-29 首测判读（v138 `f8d86c6`）**：**无回归**——斧 equip/unequip 由 v137 兜底照常命中 Smooth Axe 资产（[v138 首测日志](diagnostics/CharacterPanel-v138-selector-walk-20261129.log)）；但 `SELECTOR WALK build … selectors=0` 走读空转。根因：dump BIND 行 `type=0` = 绑定方向 **kGet（变量→成员）**，走读却只收 kSet——方向筛反，全部绑定被滤掉；且 0_master 全图节点数可能超出 16384 预算截断装备子树。修复（`b9529c5`）：改按**绑定变量名**过滤（权威判据，去 mode/memberOffset 检查）、预算 16384→262144、新增走读清点行（visited/sm/msg/blender/clip/other）与选择器明细行。重部署 DLL `86C31360…`（2,086,400 B），身份 `…-v138-selector-walk-20261129-b9529c505c-…`。用户本轮顺带测了钉锤（Smooth 有 `Mace Non-Combat idle` 包）——钉锤查询仍走 v137 兜底 `1HM_EquipMace`（错误名），走读生效后应为 `Mac_Equip`。

> **2026-11-29 二测判读（v138 `b9529c5`）**：走读清点 `visited=13 sm=2 msg=0 blender=1 clip=3 other=7`——遍历在主图根链就断了，装备子树根本不在主图里：`Weap_Equip_State/mg -> behaviors\weapequip.hkx`（**hkbBehaviorReferenceGenerator 子行为引用**，dump 9227 行），那 7 个 other 正是引用生成器。修复（`d9de399`）：从主图 activeNodes（hkbNodeInfo，owning graph +0x60，子图对象本身也作为记录出现——G 系审计实测）发现已装载的子图实例，逐图走读其模板树（各自变量名空间），图集合变化时重建清单。重部署 DLL `94429810…`（2,088,960 B），身份 `…-v138-selector-walk-20261129-d9de39911b-…`。v137 兜底全程无回归（斧 equip 仍 Smooth Axe Equip Base ✓）。

> **2026-11-29 三测判读（v138 `d9de399`）**：子图发现生效（`graphs=3`：主图 13 节点 + weapequip 56 节点 sm=9/clip=45 + 一图 38 节点），但 **msg=0/blender=0**——weapequip 作者树有 143 MSG/79 Blender/55 SM，运行时只访问到 56 节点且没有任何 MSG 被识别，遍历在半途截断而非分类失败。加逐节点追踪（每图前 24 节点：深度/分类/作者名/裸 vtable）定位分歧点，重部署 DLL `2692EC3A…`，身份 `…-v138-selector-walk-20261129-838660e569-…`。

> **2026-11-29 四测判读（v138 `838660e5`，逐节点追踪）**：分歧点精确定位——主图根 SM `Master_Behavior` 的 states 链着 **hkbModifierGenerator**（RootModifierGenerator/AnimToRagdollModGen/MG_VampireLord，七个 other 同一 vtable `0x…f1f8`），走读当叶子截断；另有 `SkyParkour_Behavior.hkb`（vtable `0x…ea20`）= 行为引用生成器 ✓。修复（`405de0e`）：vtable 分派 hkbModifierGenerator（审计外布局：modifier+0x48、childGenerator+0x50，待 trace 复核）、递归其 childGenerator；walk 的 readable 换成 hooks 的 VirtualQuery 探针（modgen 子指针现在必须探测而非假设）。重部署 DLL `23C83ABE…`，身份 `…-v138-selector-walk-20261129-405de0ea4e-…`。

> **2026-11-29 事故记录：进存档卡死（v138 `405de0e`）**。四测修复把 walk 的 readable 换成 VirtualQuery 探针后，探针落在了**每字符**（节点名/clip 串逐字节探测）与**每个审计偏移读**上——加载 prewarm 路径全图 ~10 万节点 × 每串 ~20 字符 ≈ 百万次系统调用，进存档卡死。修复（`1a7293ab`）：字符串改**每串一次 256 字节窗口探测**（hkx 串在打包 blob 内，窗口覆盖即可），审计偏移（hkArray/StateInfo/绑定集指针）全部退回空指针检查；探针只保留在垃圾可能出现的两处——modgen childGenerator（+0x50 未审计）与 vtable 读。重部署 DLL `E9719AD7…`（2,091,520 B），身份 `…-v138-selector-walk-20261129-1a7293ab47-…`。

> **2026-11-29 卡死未解（v138 `1a7293ab`）→ 二次修复（`1ceb5bae`）**。字符串窗口化后仍卡——真正的性能杀手是**遍历本身的分类探针**：每个被访问节点做 ~5 次 vtable readable（clip/sm/msg/blender/modgen 链式判定）× 262144 预算 × 3 图 ≈ 400 万次 VirtualQuery。修复：审计结构上可达的节点**裸读 vtable 分类**（零探针），探针只剩 modgen childGenerator（+0x50 未审计，每次递归前一次）与每串一次 256 字节窗口；子图发现改为纯记录扫描（只读 owning-graph 字段）。重部署 DLL `E4E5B42C…`，身份 `…-v138-selector-walk-20261129-1ceb5baef3-…`。离线测试 3+7 全过。

> **2026-11-29 五测判读（v138 `1ceb5baef3`，进存档恢复 ✓）**：走读深入生效但**崩溃于钉锤切换**。清点行：`visited=103059 sm=1509 msg=257 blend=768 modgen=48748 clip=50691 other=1086 budget-left=0`——0_master 模板树 ≥10 万节点，预算耗尽；**两子图 visited=0**（预算被主图吃光，weapequip 未走读）；`selectors=256` **触顶**（Max_Selectors=256，明细显示大量重复——共享节点无访问集被重复走读）；`seeds=78219`（collect_clips 不去重）→ OAR 缓存 resolve 变成 名表×种子 的十亿次级比较，崩在钉锤切换。日志 [v138f-crash](diagnostics/CharacterPanel-v138f-crash-20261130.log)。**正面确认**：modgen 分派正确（48748 个被识别、trace 显示 `Master_Behavior → RootModifierGenerator → RootBoneSwitch_MSG` 链打通）、msg=257 个选择器被走到、变量名过滤工作正常（iRightHandType/iLeftHandType 全部命中）。待修四项：①节点访问集（去共享重走）②选择器按节点去重 ③种子去重+上限 ④预算预留子图（先走子图或按图配额）。判据不变：钉锤 `Mac_Equip` 开头 + 斧不回归。

### v139 走读有界化（2026-11-30；已构建、已部署，待上机）

**实现（提交 `e0e1b49`）**：v138 五测崩溃的四项全部落地——①节点访问集 `std::unordered_set<void const*>` 去共享重走（`find_selectors` / `collect_clips` 各一份 seen 集）②选择器按节点去重、每角色封顶 `Max_Selectors_Per_Role=8`（四角色共 32）③候选名去重 + `Max_Candidates=16` 上限，`BaseAnimationProject` 改为 `m_fixed_count` 分区（固定策略种子 + 动态候选 ≤ `Max_Dynamic_Bases=64`，`resolve_candidates` 只解析新增条目）④预算改为按图配额：`Max_Graph_Nodes=8192` / `Max_Graph_Edges=32768` / `Max_Depth=32`，**先走联动装备图再走主图**（`WeapEquip.hkb` 优先）。另：`selector_equip_bases` 改为只对**右手武器实际变化**的迁移生效（`form == kOneHanded && previous_hands[0] != observation.hands[0]`），retained 刷新路径回退到「typed base 前置 + 策略兜底 + 已解析 base 前置」，不再重走读。`invalidate_selector_inventory()` 在 `character_manager` 的图生命周期点清空缓存（至多 4 个 Inventory）。

**构建（2026-11-30 22:06，干净树 HEAD `92a3cc9`，submodule `94faaed0`）**：PATH 里的 cmake 3.31.4 不识别 `Visual Studio 18 2026` 生成器，改用 VS 自带 **cmake 4.3.1-msvc1** 配置；configure + build exit 0，仅 34 处既有 D9025 `/Ob2`→`/Ob3`。身份 `CharacterPanel-scenegraph-v139-selector-bounded-20261130-92a3cc9013-cl94faaed0c6-20261130T140510Z`（无 `+dirty`；四个未跟踪 v138 日志构建前临时移出、构建后原样移回，哈希不变）。离线测试 3+7 全过（mapping 3 例 / torch-shield 7 例，MSVC `cl /W4 /WX` exit 0）。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,099,200 | `B4432432DF7421A9869B10429F3B6551B74B1E8DF6D7651148636160C56DCA85` |
| CharacterPanel.pdb | 57,192,448 | `7973C3C627B59CBC568ACEF08AE58A6DA97271975F96C2728BD07F54BC5534B5` |

**部署（2026-11-30 22:06；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v139-selector-bounded-20261130/CharacterPanel-pre.{dll,pdb,ini}`（DLL `E4E5B42C…` = v138 崩溃版；INI `E92EB7E4…` 日常档 `DetailedAnimationTrace=true`，未改动）。安装位换 v139 DLL/PDB，逐位核对一致（DLL `B4432432…`、PDB `7973C3C6…`、INI `E92EB7E4…` 不变）。

**待上机（v139 判据，与 v138 相同 + 有界化验证）**：
- 日志首行身份 = `v139-selector-bounded-20261130-92a3cc9013`；进存档不得卡死（v138 `1a7293ab`/`1ceb5bae` 两轮事故回归项）。
- `SELECTOR WALK build graph=… graphs=… selectors=… elapsed_ms=…`：`selectors` 应 ≤ 32（四角色 × 8），`graphs` 应 ≥ 2（主图 + WeapEquip 子图），`elapsed_ms` 应为个位到几十毫秒量级。
- 每图 `SELECTOR WALK graph=… visited=… edges=… selectors=…`：`visited` 应 ≤ 8192，`edges` 应 ≤ 32768（v138 五测的 `visited=103059` 不应复现），且 WeapEquip 子图的 `visited` 不再为 0。
- 钉锤 equip：`SELECTOR WALK query type=… phase=equip candidates=… first='Animations\Mac_Equip.hkx'`，`ANIMATION QUERY` 行 `bases=` 以 `Animations\Mac_Equip.hkx` 开头，`ANIMATION PANEL` 接受 Smooth Mac 分支（`status=replacement`）。**切换武器到钉锤不得崩溃**（v138 五测回归项）。
- 斧 equip/unequip 不回归：仍为 `Animations\Axe_Equip.hkx` / `Animations\Axe_Unequip.hkx` 开头 + Smooth Axe 资产。
- 匕首（顺手）：`Animations\Dag_Equip.hkx` 开头。

> **2026-11-30 上机判读（v139 `92a3cc9013`）**：**钉锤 unequip 正常，equip 仍与世界不一致**。日志 [v139](diagnostics/CharacterPanel-v139-selector-bounded-20261130.log)。有界化全部生效：进存档不卡死、`visited=7751`（v138 五测的 103059 未复现）、`build elapsed_ms=1801.607`。但 `build … graphs=3 selectors=1` 只得到**一个**选择器，且 **census 只打印 1 条**（`graphs=3` 应有 3 条）→ 另外两张图**从未进入 `find_selectors`**。唯一选择器是主图里内联的 `WeapDefault_Unequip`，所以 unequip 查询 `candidates=1 first='Animations\Mac_Unequip.hkx'` ✓（斧/匕首同理 `Axe_Unequip`/`Dag_Unequip` ✓），而 **equip 查询全部 `candidates=0`**，回落到 v137 策略表 `Animations\1HM_EquipMace.hkx|1HM_Equip|1hm_equip`（错误名）→ OAR 命中 DAR 16031907 背拔。根因：`e0e1b49` 引入的子图名白名单 `is_linked_equipment_graph()` 只认 `WeapEquip.hkb`/根名 `WeapEquip`/`WeapEquipRoot`，真实装备子图叫 `weapequip.hkx`（dump `FILE` 分节在 `0_master_v3.txt:86304` 起，equip 选择器 `WeapRightReplaceDefault_ForceEquipState` 在其 200 行、`iRightHandType` 是它自己变量表的 var[12]）——名字不匹配被整体跳过。附带损失：`e0e1b49` 把 v138e 的按类型清点（`sm=/msg=/blend=/modgen=/clip=/other=`）删成只剩 `visited/edges`，所以这轮无法从日志直接看出"图被跳过"，只能从"3 图 1 条 census"反推。

### v140 子图全走读（2026-11-30；已构建、已部署，待上机）

**实现（提交 `968d022`）**：[selector_walk.cpp](../src/animation/oar/selector_walk.cpp) 三处——
1. **删除 `is_linked_equipment_graph()` 名白名单**，`inventory()` 对 `activeNodes` 发现的**每一张非主图**都调 `find_selectors`（v138 `d9de399` 的原始行为）。配额本来就是按图独立的（每图 `Max_Graph_Nodes=8192` / `Max_Graph_Edges=32768`），全走不会互相挤占。注意 v138c 曾把一张 56 节点图当作 `weapequip`（`sm=9 clip=45`），而 v138d 逐节点 trace 显示当时 3 张图的根是 `Master_Behavior`/`Behavior00`/`MT_RootBehavior`——**运行时是否真的装载了 weapequip 仍待本轮日志确认**，本轮把图名打出来就是为了判定这一点。
2. **恢复按类型清点**：census 行改为 `graph=… behavior='…' root='…' visited=… edges=… sm=… msg=… blend=… modgen=… clip=… other=… selectors=…`，把 `GeneratorKind` 逐类计数与 `other` 分开记。
3. **补两条早退日志**：`SELECTOR WALK skip graph=… reason=missing-root-or-data` 与 `reason=no-iRightHandType`，并把 `build` 行加 `graph-names="A | B | C"`——被跳过的图与"走了但没选择器"的图从此在日志上可区分。

**待上机（v140 判据）**：
- `SELECTOR WALK build … graphs=N graph-names="…"`：`graph-names` 里应能看到装备子图（`weapequip` 或同义名字）；若仍是 `Master_Behavior | Behavior00 | MT_RootBehavior`，则说明运行时 `activeNodes` 不含装备子图，问题在子图发现而非名字过滤，需改走 `hkbBehaviorReferenceGenerator` 的 `behavior` 指针。
- 钉锤 equip：`SELECTOR WALK query type=4 phase=equip candidates>0 first='Animations\Mac_Equip.hkx'`，`ANIMATION QUERY` 行 `bases=` 以 `Mac_Equip.hkx` 开头，`ANIMATION PANEL` 接受 Smooth Mac 分支（`status=replacement`）。
- 斧/匕首 equip 不回归：`Axe_Equip.hkx` / `Dag_Equip.hkx` 开头；unequip 仍全部正常（v139 已成立）。
- 进存档不卡死、切钉锤不崩（v138/v139 回归项）。

**构建（2026-11-30 22:24，干净树 HEAD `968d022`，submodule `94faaed0`）**：configure + build exit 0，无 `+dirty`，无新告警。身份 `CharacterPanel-scenegraph-v140-walk-all-graphs-20261130-968d0229cb-cl94faaed0c6-20261130T142442Z`。离线测试 3+7 全过。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,102,272 | `E17EDD155C85C862C476C2EEA025D6DCC16F049FCE01BF28561BAFD3C44ECF72` |
| CharacterPanel.pdb | 57,208,832 | `F484888E3CE956889CA65632ADDC4774A3A26A32036EFAC3F92D6916F552A50C` |

**部署（2026-11-30 22:25；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v140-walk-all-graphs-20261130/CharacterPanel-pre.{dll,pdb,ini}`（DLL `B4432432…` = v139；INI `E92EB7E4…` 日常档，未改动）。安装位换 v140 DLL/PDB，逐位核对一致（DLL `E17EDD15…`、PDB `F484888E…`、INI `E92EB7E4…` 不变）。

**v140 判据补充（对上文"待上机"的关键一项）**：若 `graph-names` 里仍只有 `Master_Behavior | Behavior00 | MT_RootBehavior` 而没有装备子图，则说明运行时 `activeNodes` 根本不装载 `weapequip`——`hkbBehaviorReferenceGenerator` 的 `behavior` 指针（vtable `VTABLE_hkbBehaviorReferenceGenerator`，审计外布局）才是子图入口，届时要改子图发现而不是名字过滤。

> **2026-11-30 上机判读（v140 `968d0229cb`）**：**equip 仍空，但暴露出真正的瓶颈**。日志 [v140](diagnostics/CharacterPanel-v140-walk-all-graphs-20261130.log)。清点健康（`behavior='0_Master.hkb' root='Master_Behavior' visited=7751 sm=133 msg=36 blend=34 modgen=3714 clip=3758 other=76 selectors=1`，与 v138 五测同量级），但 **`graphs=1 graph-names="0_Master.hkb"`**——`activeNodes` 这次一个子图都没给。对比 v139 的 `graphs=3`（`Master_Behavior`/`Behavior00`/`MT_RootBehavior`），同一份逻辑两次运行发现数不同，且那 3 张图里同样**没有** weapequip。结论：`activeNodes` 不是进入装备子图的可靠路径，`weapequip.hkx` 是通过 `hkbBehaviorReferenceGenerator` 引用的（dump `0_master_v3.txt:9227` `REF … -> behaviors\weapequip.hkx`）。

### v141 走 BFR 引用进入装备子图（2026-11-30；已构建、已部署，待上机）

**实现**：[selector_walk.cpp](../src/animation/oar/selector_walk.cpp) 增加 `GeneratorKind::e_behavior_reference`（第 6 个 vtable，`VTABLE_hkbBehaviorReferenceGenerator`），走读遇到该节点时按 **C-G5-TRANS v5 已审计布局**读 `+0x50`（`transition_probe.cpp` 读同一对偏移：`+0x48` behaviorName、`+0x50` 行为图），把被引用的 `hkbBehaviorGraph` 收进待走读队列；主图走完后逐个展开，直到不再出现新图（`Max_Linked_Graphs=16` 封顶），每张图**用自己的变量表**解析 `iRightHandType`。`activeNodes` 路线保留（先走），BFR 是补充路线而非替换。清点行新增 `bfr=` 计数，`build` 行的 `graph-names` 会列出展开后的全部图名。

**待上机（v141 判据，这是决定性一轮）**：
- `SELECTOR WALK build … graphs=N graph-names="…"`：`graph-names` 里应出现 `weapequip`（或多张图，且某张的 `root` 下有 `WeapRightReplace_ForceEquipRoot`）。主图 census 的 `bfr=` 应 > 0。
- 钉锤 equip：`SELECTOR WALK query type=4 phase=equip candidates>0 first='Animations\Mac_Equip.hkx'`；`ANIMATION QUERY` 行 `bases=` 以 `Mac_Equip.hkx` 开头；`ANIMATION PANEL` 接受 Smooth Mac 分支（`status=replacement`）。
- 斧/匕首 equip 同样应有 candidates；unequip 全部不回归。
- 进存档不卡死（BFR 展开每次只跟着已审计的 +0x50 走一次，且用 `walked` 集防环）；`elapsed_ms` 应仍为秒级以内。
- 若 `bfr=0` 且图仍只有 `0_Master.hkb`，说明装备子图既不在 `activeNodes` 也没有 BFR 挂在主图模板树上——那条路只能从**克隆实例**（`nodeClone`）而非模板（`nodeTemplate`）取，需要再改取值来源。

**构建（2026-11-30 22:40，干净树 HEAD `25137fb`，submodule `94faaed0`）**：configure + build exit 0，无 `+dirty`，无新告警。身份 `CharacterPanel-scenegraph-v141-bfr-linked-graph-20261130-25137fb57f-cl94faaed0c6-20261130T143951Z`。离线测试 3+7 全过。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,103,808 | `23631ECDC5071A2392C14ACD4DD85A8854FF040FFD2E33905052F591B85C73F1` |
| CharacterPanel.pdb | 57,212,928 | `DD9B451888AF63AF8CB01F1DB6E4EFE5C2EC6CA0C5A5BE787C3BFACAF705FC79` |

**部署（2026-11-30 22:40；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v141-bfr-linked-graph-20261130/CharacterPanel-pre.{dll,pdb,ini}`（DLL `E17EDD15…` = v140）。安装位换 v141 DLL/PDB，逐位核对一致（DLL `23631ECD…`、INI `E92EB7E4…` 未动）。

> **2026-11-30 上机判读（v141 `25137fb57f`）**：**BFR 展开成功，但装备子图仍缺席——这次定位到遍历截断**。日志 [v141](diagnostics/CharacterPanel-v141-bfr-linked-graph-20261130.log)。`build graphs=16 graph-names="0_Master.hkb | MagicMountedBehavior.hkb | BashBehavior.hkb | BlockBehavior.hkb | ShoutMounted_Behavior.hkb | 1HM_Locomotion.hkb | MagicBehavior.hkb | Shout_Behavior.hkb | SprintBehavior.hkb | 1HM_Behavior.hkb | Bow_Direction_Behavior.hkb | CrossBow_Direction_Behavior.hkb | NEW_BEHAVIOR | MT_Behavior.hkb | HorseBehavior.hkb | StaggerBehavior.hkb" selectors=1 elapsed_ms=2057`。主图 `bfr=17`，BFR 路线**工作正常**（`Weap_Readied_State/b` → `1HM_Behavior.hkb`、`MT_Behavior_State` → `MT_Behavior.hkb` 等都展开了），但 **`weapequip.hkx` 不在其中**。根因：主图 census `visited=7754`，而当时 `Max_Graph_Nodes=8192`——**只剩 438 个节点余量，遍历在到达 `Weap_Equip_State`（dump 第 9227 行，位于模板树后段）之前就被节点上限截断**。旁证：深度 9（上限 32）、边 8068/32768 都远未触顶，只有节点数贴着上限。同时 `bfr=17` 少于 dump 的 19 个 REF，差的正是被截断子树里的引用。附带修复：BFR 目标原用 `readable(referenced, sizeof(RE::hkbBehaviorGraph))`（0x130 整对象范围检查）判可读，与 `transition_probe.cpp` 只查指针+vtable 的既有审计口径不一致，可能误拒位于已提交区域末尾的图对象——改为只验指针与 `VTABLE_hkbBehaviorGraph`。

### v142 遍历预算放开 + BFR 逐条追踪（2026-11-30；已构建、已部署，待上机）

**实现**：[selector_walk.cpp](../src/animation/oar/selector_walk.cpp) 两处——
1. **`Max_Graph_Nodes` 8192 → 262144、`Max_Graph_Edges` 32768 → 524288**。依据：v138 五测在 262144 预算下主图实测 `visited=103059`，说明模板树 ≥10 万节点；8192 从 v138e 后的有界化改写里进来，v140/v141 两轮都停在同一量级（7751/7754）证明是它截断。种子膨胀（v138 五测崩溃的原因）已在 v140 由 `Max_Candidates=16` + 名字去重 + `Max_Dynamic_Bases=64` 解决，放开节点预算不会复现那轮崩溃。
2. **BFR 逐条追踪日志**：`SELECTOR WALK bfr name='…' referenced=0x… vtable-match=… accepted=…`，直接给出每个 BFR 的目标指针与采纳结果——下一轮无需再从"图少了几个"反推。

**待上机（v142 判据）**：
- `graph-names` 里**出现 `weapequip.hkb`**（这是决定性判据）；主图 census 的 `visited` 应显著大于 7754（预期 ~10 万量级），`bfr` 应达到 19 或接近 dump 的 REF 总数。
- 钉锤 equip：`SELECTOR WALK query type=4 phase=equip candidates>0 first='Animations\Mac_Equip.hkx'`；`ANIMATION QUERY` 行 `bases=` 以 `Mac_Equip.hkx` 开头；`ANIMATION PANEL` 接受 Smooth Mac 分支。
- 斧/匕首 equip 同样应有 candidates；unequip 不回归。
- 进存档不卡死（v139 的 1801 ms、v141 的 2057 ms 是 8192 预算下的成本；放开到 262144 后 `elapsed_ms` 会上升，需确认仍在秒级且不冻载入）。若载入明显变慢，把 `Max_Graph_Nodes` 降到能覆盖装备子树的最小值（用 `bfr` 计数与 `graph-names` 是否含 weapequip 作判据）。

**构建（2026-11-30 22:48，干净树 HEAD `e1e4e13`，submodule `94faaed0`）**：configure + build exit 0，无 `+dirty`，无新告警。身份 `CharacterPanel-scenegraph-v142-walk-budget-20261130-e1e4e13044-cl94faaed0c6-20261130T144716Z`。离线测试 3+7 全过。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,104,320 | `6DCE0A207A674BC3DE1167C1DB9A270B503EE2BE82D1EA998B0BEB3304E97CD0` |
| CharacterPanel.pdb | 57,217,024 | `7673D36B909B6EA75A559C6DA73566597D696623322AF15D3A5CAD94710B547C` |

**部署（2026-11-30 22:48；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v142-walk-budget-20261130/CharacterPanel-pre.{dll,pdb,ini}`（DLL `23631ECD…` = v141）。安装位换 v142 DLL/PDB，逐位核对一致（DLL `6DCE0A20…`、INI `E92EB7E4…` 未动）。

> **2026-11-30 上机判读（v142 `e1e4e13044`）**：**决定性证据到手——`WeapEquipBFR` 被找到并采纳，但没被走读**。日志 [v142](diagnostics/CharacterPanel-v142-walk-budget-20261130.log)。放开节点预算后主图仍是 `visited=7754 edges=8068 bfr=17 other=62`，与 v141 **逐位相同**——v141 的"节点上限截断"判断被证伪，遍历是自然结束的。逐条 BFR 追踪直接给出答案：`SELECTOR WALK bfr name='WeapEquipBFR' referenced=0x1a5b5082070 vtable-match=true accepted=true`（共 17–19 条 BFR 全部 `accepted=true`），但 `build graphs=16` 且 `graph-names` 里**没有 weapequip**——`Max_Linked_Graphs=16` 只容得下主图 + 15 张，而主图引用数（dump 19 个 REF）超过这个额度，`weapequip` 排在队列后段被挤掉。`bfr` 计数与 `accepted=true` 证明发现与指针解析都正确，缺的只是展开配额。

### v143 放开联动图配额 + 丢弃计数（2026-11-30；已构建、已部署，待上机）

**实现**：[selector_walk.cpp](../src/animation/oar/selector_walk.cpp) 两处——
1. **`Max_Linked_Graphs` 16 → 64**。依据：dump 的 `0_Master` 单独就有 19 个 REF 目标，加上被引用图自身的 BFR（`1HM_Behavior.hkb` 一个就 `bfr=9`）会更多；16 从 v141 引进时是按当时观察到的 3 图规模估的。展开循环改为**不因达上限而提前退出**，超额时计数并在 `build` 行报 `dropped=`。
2. **`build` 行加 `dropped=`**：达上限丢弃的图数直接可见，避免再出现"引用被采纳却悄悄没走"这种只能靠数图名反推的情况。

**待上机（v143 判据）**：
- `graph-names` 里**出现 `weapequip.hkb`**（决定性）；`dropped=0`。
- 钉锤 equip：`SELECTOR WALK query type=4 phase=equip candidates>0 first='Animations\Mac_Equip.hkx'`；`ANIMATION QUERY` 的 `bases=` 以 `Mac_Equip.hkx` 开头；`ANIMATION PANEL` 接受 Smooth Mac（`status=replacement`）。
- 斧/匕首 equip 同样应有 candidates；unequip 不回归。
- `elapsed_ms` 观察是否因多走若干子图而明显上升；进存档不卡死。

**构建（2026-11-30 22:56，干净树 HEAD `6dbecce`，submodule `94faaed0`）**：configure + build exit 0，无 `+dirty`，无新告警。身份 `CharacterPanel-scenegraph-v143-linked-graph-cap-20261130-6dbecceb54-cl94faaed0c6-20261130T145521Z`。离线测试 3+7 全过。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,104,320 | `A606CC108D4F3250AF34ED977B4E869BB6D34ABF33AD85067D3167C1E38B5AED` |
| CharacterPanel.pdb | 57,221,120 | `E0F2ABA92593836C311B28B1785B33B3472E0CB5922BBB7016C231BB463202FF` |

**部署（2026-11-30 22:56；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v143-linked-graph-cap-20261130/CharacterPanel-pre.{dll,pdb,ini}`（DLL `6DCE0A20…` = v142）。安装位换 v143 DLL/PDB，逐位核对一致（DLL `A606CC10…`、INI `E92EB7E4…` 未动）。

### v143 判读：**钉锤 equip 关闭**（2026-11-30，用户目视确认）

日志 [v143](diagnostics/CharacterPanel-v143-linked-graph-cap-20261130.log)（1,394,536 B，SHA-256 `6382186d…`）。**用户确认面板内钉锤拔刀动作与世界一致**，v138 起追了六轮的 equip 分歧就此关闭。

| 指标 | v142 | v143 |
| --- | --- | ---: |
| `WeapEquip.hkb` 在图列表 | ✗ | **✓** |
| `graphs` | 16 | **23** |
| `dropped` | （无字段） | **0** |
| `selectors` | 1 | **4** |
| 钉锤 equip | `candidates=0` | **`candidates=1 first='Animations\Mac_Equip.hkx'`** |
| 斧 equip | `candidates=0` | **`candidates=1 first='Animations\Axe_Equip.hkx'`** |

**装备子树 census**：`graph=0x1cbb5082070 behavior='WeapEquip.hkb' root='WeapEquipRoot' visited=82 edges=242 sm=15 msg=15 blend=18 modgen=0 clip=33 bfr=1 other=0 selectors=3` —— 3 个选择器 + 主图内联的 `WeapDefault_Unequip` = 4，与 `build selectors=4` 自洽。主图 `visited=7754 bfr=17` 与 v141/v142 逐位相同，确认放开节点预算后遍历自然结束、无截断。

**查询与接受链**：
- `ANIMATION QUERY … pending-action=equip … bases='Animations\Mac_Equip.hkx|Animations\1HM_EquipMace.hkx|Animations\1HM_Equip.hkx|Animations\1hm_equip.hkx'`（走读名在前，v137 策略表降为兜底）
- `ANIMATION PANEL … original='Animations\mac_equip.hkx' … logical='…Smooth Moveset - Mace\Mace Equip Base\Mac_equip.hkx' status=replacement`

**注意一处判据偏差**：v140–v142 三轮判据写的是"`graph-names` 里出现 `weapequip.hkb`"，实际运行时该行为图的名字是 **`WeapEquip.hkb`**（root `WeapEquipRoot`）——dump 文件名与运行时行为图名不同。v141 引入的 `is_linked_equipment_graph()` 白名单匹配的正是 `WeapEquip.hkb`（本来是对的），当时失败的真实原因是 `activeNodes` 里没有它，而非名字。判据应以运行时 `graph-names` 为准。

**至此 v138 走读线闭合**：`f8d86c6` 建立走读 → 六轮定位（kSet/kGet 方向 → 子图引用 → modgen 分派 → 探针性能 → 有界化 → 子图名筛选 → 节点预算 → 联动图配额）→ v143 达成。走读现为装备名查询的主路径，v137 typed base 与策略表保留兜底。

### 走读策略离线回归测试（2026-11-30）

v143 关闭钉锤 equip 后补的回归网。走读本身读活的行为图、无法离线跑，但把这轮八个失败轮次里**做过错的判断**抽成了纯策略头 [selector_walk_policy.h](../src/animation/oar/selector_walk_policy.h)，供离线钉住：

| 例 | 钉住的内容 | 失败时意味着 |
| --- | --- | --- |
| `equip_state_is_an_equipment_route` | `Weap_Equip_State` / `WeapEquipRoot` 等 12 个优先路由名 | 装备子树不再被优先访问，equip 查询回到空 |
| `selector_roles_match_the_audited_names` | 四个选择器名的角色判定 + 角色名本身也是路由 | 某相位的图内分支失效，回落策略表 |
| `phase_filter_separates_equip_from_unequip` | equip/unequip 相位互斥过滤 | 拔刀查询取到收刀 clip（v139 的症状） |
| `candidates_are_phase_matched_deduplicated_and_capped` | 去重 + `Max_Candidates=16` 上限 | 重复候选挤掉真实替换；或种子膨胀（v138 五测崩溃） |
| `linked_graph_cap_exceeds_the_observed_reference_count` | `Min_Linked_Graphs ≥ 32` 且 > 19 | v142 的 `WeapEquipBFR accepted=true` 却未走读 |
| `typed_hand_types_are_the_three_one_handed_codes` | 只对 type 2/3/4 走读 | 走读对无分支的武器族做无谓查询 |
| `canonical_keys_are_lowercase_and_backslashed` | 小写 + 反斜杠的键口径，含 `/` 路径的已知行为 | 键不匹配 → 缓存查不到（v137 教训） |

**实现**：策略从 `selector_walk.cpp` 的匿名命名空间迁出（`selector_role` / `equipment_route` / 候选过滤 / 上限常量），`selector_walk.cpp` 改为 `using walk_policy::…` 与常量引用，行为不变。**测试**：[tests/selector_walk_policy_test.cpp](../tests/selector_walk_policy_test.cpp) **7 例**，MSVC `/W4 /WX` exit 0。与既有 mapping 3 例、torch/shield 7 例一并全过（3+7+7）。主工程重新构建 exit 0，仅既有 D9025。

**构建（2026-11-30 23:05，干净树 HEAD `12ad01f`，submodule `94faaed0`）**：configure + build exit 0，无 `+dirty`，无新告警。身份 `CharacterPanel-scenegraph-v144-walk-policy-refactor-20261130-12ad01f51d-cl94faaed0c6-20261130T150555Z`。离线测试 **3+7+7 全过**。此为纯重构（策略迁出到 `selector_walk_policy.h`，逻辑常量与判定不变），equip 行为应与 v143 逐位一致。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,104,320 | `87E2CF1F14DA5C4843B30FB0CF50F556BF37379104386E396932C81072BD2EBA` |
| CharacterPanel.pdb | 57,225,216 | `EE904434D2D2D799968A4C96DD2E66100F7D49855A3380DE77B660522F214A36` |

**部署（2026-11-30 23:05；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v144-walk-policy-refactor-20261130/CharacterPanel-pre.{dll,pdb,ini}`（DLL `A606CC10…` = v143，已实机验证钉锤 equip 正常）。安装位换 v144 DLL/PDB，逐位核对一致（DLL `87E2CF1F…`、INI `E92EB7E4…` 未动）。**注意**：v144 为重构版，仅离线验证过；若实机出现与 v143 不一致的装备行为，回退到 `dist/v144-walk-policy-refactor-20261130/CharacterPanel-pre.dll`（v143）即可。

### v144 判读：重构无行为变化，三武器族全通（2026-11-30，用户实机确认）

日志 [v144](diagnostics/CharacterPanel-v144-walk-policy-refactor-20261130.log)（1,367,805 B）。**用户确认钉锤/斧/匕首拔收均与游戏一致**，v144 与 v143 的走读输出逐项一致。

**离线对账**（去时间戳与指针后比对两轮全部 `SELECTOR WALK graph=/skip/build` 行）：

| 项 | 结果 |
| --- | --- |
| 逐图 census 行（`graph=… behavior='…' root='…' visited=… sm=… …`） | **完全一致**（`diff` 空） |
| `WeapEquip.hkb` census | `visited=82 edges=242 sm=15 msg=15 blend=18 clip=33 bfr=1 selectors=3`，两轮逐字段相同 |
| `dropped` | 均为 0 |
| `selectors` | 均为 4 |
| `elapsed_ms` | 2105.852 / 2087.337，与 v143 的 2119.870 / 2101.056 同量级 |

**唯一差异**：v143 有 4 次 `graphs=22`、2 次 `graphs=23`；v144 全部 8 次 `graphs=23`。差的那张是 **`IdleBehavior.hkb`**（`MT_State` 下的闲置行为，与装备无关）——属 `activeNodes` 在面板打开瞬间的挂载时机差异，两轮各自内部也不一致（v143 自己就 22/23 混出），非重构引入。

**三武器族完整证据**：

| 武器 | equip 查询首名 | unequip 查询首名 | 面板接受 |
| --- | --- | --- | --- |
| 钉锤 type=4 | `Animations\Mac_Equip.hkx` | `Animations\Mac_Unequip.hkx` | `original='Animations\mac_equip.hkx'` ✓ |
| 斧 type=3 | `Animations\Axe_Equip.hkx` | `Animations\Axe_Unequip.hkx` | `original='Animations\axe_equip.hkx'` ✓ |
| 匕首 type=2 | `Animations\Dag_Equip.hkx` ×2 | `Animations\Dag_Unequip.hkx` ×2 | `original='Animations\dag_equip.hkx'` ×2 ✓ |

`ANIMATION QUERY` 的 `bases=` 均为走读名在前（钉锤 `Mac_Equip.hkx|1HM_EquipMace.hkx|…`，斧 `Axe_Equip.hkx|…`，匕首 `Dag_Equip.hkx|…`），v137 typed base 与策略表按设计降为兜底。

**v138–v144 走读线至此闭合**：策略已抽出到 [selector_walk_policy.h](../src/animation/oar/selector_walk_policy.h) 并由 [7 例离线测试](../tests/selector_walk_policy_test.cpp) 钉住；v144 为纯重构版且实机验证通过，可作为后续开发的基线。

### v145 clip 激活观测与走读对账（2026-11-30；已构建、已部署，待上机）

**动机**：v143/v144 关闭了钉锤 equip，但验证的只是"面板动作看起来对"。走读给出的是**预测**名，从未与引擎**实际激活**的 clip 对账过。本轮回补这条因果链，并把不一致时的处理从"看起来对"变成"取引擎值"。

**实现**：
- 新增 [clip_activate.{h,cpp}](../src/animation/oar/clip_activate.h)——只读 detour 挂在 `hkbClipGenerator` 虚表第 4 槽（`Activate`，地址库 ID 59252 / RVA `0xACD750`，AE 1.6.1170 离线审计一致）。**先调原函数再读**：OAR 在同一个槽上有自己的 hook 并在其调用栈内决定替换，因此读到的 `animationName` 是 OAR 处理后的值——正是引擎实际播放的名字。环形缓冲 256 条，超额丢弃并计数；`hkbContext::behavior` 作为图身份，用来区分 puppet 图与世界图。
- [selector_walk_policy.h](../src/animation/oar/selector_walk_policy.h) 增 `ActivationMatch`（equal/mismatch/not_comparable）与 `adopt_engine_name()`：**只有真实 mismatch 才采纳引擎名**。空侧（走读没找到 / 尚未观测到激活）一律 not_comparable——否则会把正确的 typed base 换成恰好最后激活的 clip（idle、locomotion 变体、别的武器分支），比走读自身的答案更差。
- controller 的 equip/unequip 查询路径：drain 观测 → 与 `walked.front()` 比对 → mismatch 时把引擎名插到 `bases` 最前，其余候选照旧随后；打 `CLIP ACTIVATE actor=… predicted='…' activated='…' match=… adopt=…` 行（mismatch 无条件记，equal/not_comparable 仅在 `DetailedAnimationTrace` 下记）。
- INI 新键 `[Experiment] ClipActivateWatch`（默认 false）。默认关闭时不安装 detour，行为与 v144 完全一致。

**离线测试**：`tests/selector_walk_policy_test.cpp` 7 → **9 例**（新增 `activation_comparison_separates_match_mismatch_and_absence`、`engine_name_is_adopted_only_on_a_real_mismatch`）。3+7+9 全过。

**待上机（v145 判据）**：
- 默认档（`ClipActivateWatch=false`）行为必须与 v144 完全一致——这是本轮的回归底线，走读 census 与 `bases=` 应与 v144 逐位相同。
- 打开 `ClipActivateWatch=true` 后，日志应出现 `CLIP ACTIVATE watch installed (hkbClipGenerator::Activate)`。若报 `unavailable`，记录原因（槽不可读 / detour 失败），说明该运行时布局不符。
- 打开后钉锤/斧/匕首拔收：每次装备查询应伴随 `CLIP ACTIVATE … match=equal`（走读预测与引擎一致）**或** `match=mismatch adopt=true`（不一致并被修正）。两种结果都算本轮成功——本轮要的是**看清**，不是一定相等。
- 若大量 `match=not-comparable`，说明观测没抓到装备 clip（可能 Activate 未在该帧触发，或 OAR 走了别的路径），记待补证。

**构建（2026-11-30 23:28，干净树 HEAD `ef9addc`，submodule `94faaed0`）**：configure + build exit 0，无 `+dirty`，无新告警。身份 `CharacterPanel-scenegraph-v145-clip-activate-watch-20261130-ef9addce60-cl94faaed0c6-20261130T152725Z`。离线测试 **3+7+9 全过**。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,112,512 | `29D7D654E4FC83B815E6D159328B1BC440F62C387BC3EB98D9F6C6C0081A6B87` |
| CharacterPanel.pdb | 57,241,600 | `478B91DF69954A64E18706B6D6A7D7AEC29A02E929C27B96B1B40ED0584F5317` |

**部署（2026-11-30 23:28；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v145-clip-activate-watch-20261130/CharacterPanel-pre.{dll,pdb,ini}`（DLL `87E2CF1F…` = v144；INI `E92EB7E4…` 日常档）。安装位换 v145 DLL/PDB，INI **只插入新键及其注释**，其余与 v144 逐字节相同（`diff` 仅 175a176,181）。运行 INI 现为 `8FAD76C9…`。

**部署过程修正**：首次部署误将仓库 `config/CharacterPanel.ini` 整份覆盖到安装位，导致日常档的 `DetailedAnimationTrace` 从 `true` 掉到 `false`（会让走读 census 消失、干扰判读）。已从备份恢复并在原文件上仅插入新键，`diff` 确认无其他改动。**教训**：安装位 INI 是运行配置，与仓库默认档不同步，不得整份覆盖。

> **2026-11-30 上机判读（v145 默认档，`ClipActivateWatch=false`）**：**回归底线成立——零影响**。日志 [v145-default](diagnostics/CharacterPanel-v145-default-watch-off-20261130.log)。身份 `…v145-clip-activate-watch-20261130-ef9addce60-…`。三项对账：
> 1. **`CLIP ACTIVATE` 行数 = 0**——默认档下 detour 未安装，观测模块完全静默。
> 2. **逐图 census 与 v144 `diff` 为空**——`WeapEquip.hkb` 仍为 `visited=82 edges=242 sm=15 msg=15 blend=18 modgen=0 clip=33 bfr=1 other=0 selectors=3`，其余 22 张图与 skip 行逐位相同。
> 3. **`graphs=23 dropped=0 selectors=4`** 两轮一致；三武器族 `bases=` 首名与 `ANIMATION PANEL` 接受行一致（`Mac_Equip` / `Axe_Equip` / `Dag_Equip`，各自 unequip 对应）。
>
> 结论：v145 新增的 hook 代码在关闭态下对既有功能零影响，可作为打开观测的干净基线。**下一步 = `ClipActivateWatch=true` 的观测轮**。

> **2026-11-30 上机判读（v145 观测档，`ClipActivateWatch=true`）**：**hook 装上但零对账行**。日志 [v145-watch](diagnostics/CharacterPanel-v145-watch-on-zero-hits-20261130.log)。`CLIP ACTIVATE watch installed (hkbClipGenerator::Activate)` 正常打印、`EXPERIMENT setting ClipActivateWatch=true` 已解析、`installed()` 为真，但 `CLIP ACTIVATE actor=…` 一条都没有；同轮 6 次装备查询全部正常执行（`Mac_Equip`/`Axe_Equip`/`Dag_Equip` 各 equip+unequip）。
>
> **根因（设计前提错误）**：面板预览**从不调用 `Activate`**。[preview_clip.h](../src/animation/oar/preview_clip.h) 的载体契约写明"`never registered, activated, updated or sent events`"——面板用的是合成的 `hkbClipGenerator` 存储，只供装载器和条件求值读取，不进行为图的激活路径。时间线也吻合：`Panel menu opening=true` 在 23:36:37，装备查询在 23:36:42，期间世界图停在 idle、没有新的 clip 激活。此前把"面板会驱动行为图并触发 clip 激活"当作前提，是错的。
>
> **静态核对（已确认无问题）**：解包镜像 `SkyrimSE.original.exe.unpacked.exe` 实测 `hkbClipGenerator` 虚表 RVA `0x1963E78` 第 4 槽 = RVA `0xACD750`，与文档记录及地址库 ID 59252 一致。slot 号与安装均正确，问题只在"谁触发 Activate"。

### v146 观测改为世界图 + 相位过滤（2026-11-30；已构建、已部署，待上机）

**改动**（用户裁定方向：改为观测世界图）：
1. `clip_activate` 的环形缓冲**不再被 drain 清空**——`drain()` 改为返回副本，`latest_for()` 从同一缓冲向前扫描。理由：面板查询发生在世界图激活之后，清空会让对账在会话剩余时间里永久失效（原实现每轮把证据丢掉，正是零命中的第二个可能来源，一并修掉）。
2. 新增两个 `latest_for` 重载：按图取最近一次激活；以及**按相位取**（文件名须含 `equip`，且 `exclude_contains` 时排除 `unequip`）。装备查询只读同相位的激活，环里残留的 equip 不会回答 unequip 查询，idle 激活也不会回答任何装备查询。
3. controller 改为 `latest_for(query_graph, "equip", unequip)`，日志加 `phase=` 字段与 `observed=none` 分支——没观测到比观测到更重要，必须能看见。

**离线测试**：9 → **10 例**（新增 `phase_filter_selects_the_requested_direction_from_the_ring`）。3+7+10 全过。

**待上机（v146 判据）**：
- **在世界里拔收武器**（不是面板内），让世界图真正激活装备 clip；随后打开面板做同类装备切换，查询时应能读到那条世界激活。
- 预期日志：`CLIP ACTIVATE actor=… phase=equip predicted='Animations\Mac_Equip.hkx' activated='…' match=equal|mismatch adopt=…`。
- 若仍是 `observed=none`：说明世界图的装备 clip 在本次会话从未经 `Activate`（可能一直是复用同一 clip 实例），需改在**面板关闭时的世界拔收瞬间**打印，而不是等面板查询时回溯。

**构建（2026-11-30 23:42，干净树 HEAD `2e1d23b`，submodule `94faaed0`）**：configure + build exit 0，无 `+dirty`，无新告警。身份 `CharacterPanel-scenegraph-v146-world-graph-observe-20261130-2e1d23b826-cl94faaed0c6-20261130T154205Z`。离线测试 **3+7+10 全过**。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,112,512 | `B84088F081BD7CB4F436F85380F42FDE4C9E5AE07B86F08B208EC8C9B6CCC059` |
| CharacterPanel.pdb | 57,245,696 | `46BC5CE4478143791CEDB660ACE355E46DF52F5B1C7BD2ACA347145C8B21FF8C` |

**部署（2026-11-30 23:42；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v146-world-graph-observe-20261130/CharacterPanel-pre.{dll,pdb,ini}`（DLL `29D7D654…` = v145）。安装位换 v146 DLL/PDB；INI **保持 `ClipActivateWatch=true` 不动**（`5716965F…`，与 v145 观测轮同一份），使下一轮直接进入观测状态。

### v147 选择器运行时明细（2026-12-01；已构建、已部署，待上机）

**动机**：静态审计已确认选名不是一次查询，而是三段——①变量绑定把 `iRightHandType` 写进选择器的索引成员；②`Update` 用该成员索引子节点数组（`hkbStateMachine::Update` 反汇编：`movzx [rsi+0x102]` → `shr 1` → `states[index]`）；③名字是 `hkbClipGenerator::animationName`（`+0x48`）的字段读取。引擎不暴露“给定变量→哪个 clip”的可调用查询，所以走读的**唯一**校验方式是打印它读到的索引，与运行时字段比对。

**本轮静态产出（供后续引用）**：
- `hkbStateMachine` 真实 vtable = **`0x1964250`**；`Offsets_VTABLE.h` 里的 `0x17a5fb0` 不是地址（该头给的是重定位 ID 量级的相对值），`hkbClipGenerator` 同现象（头 `0x17a5bd8` → 实测 `0x1963E78`）。
- `hkbStateMachine::Update` = `0xAD82C0`，**冷热代码拆分**（`.pdata` 仅 41 字节，实体跨 `0xad82c0`/`0xad82e9`… 多段），任何只按 `.pdata` 边界做的分析都会截断。
- `+0x102` = state 索引，**bit0 是脏标志**（Update 里 `shr rax,1` 后才索引 `states[]`）；`+0x80` = `currentStateID`，写入点 `0xADF120` 为 `mov [rcx+0x80], edx`（stateId 由参数传入，该函数只写不算）。
- 该镜像 **RTTI 不可用**：`TypeDescriptor` 存在但无任何引用（0 命中），不能靠 RTTI 反查 vtable。
- 结论：装备三族的选名是**纯索引型**（MSG 数组下标 / SM stateId），走读复现的就是这一次索引读取；历史八轮失败均来自找错图/截断遍历/认错选择器，而非选名算法。

**实现**：`selector_walk.cpp` 新增 `log_selector_detail()`，在每次采纳选择器时打一行（`DetailedAnimationTrace` 门控）：

```
SELECTOR WALK detail role=… kind=msg name='…' vtable=0x… var=12 count=13 selected=4 picked='…'
SELECTOR WALK detail role=… kind=sm  name='…' vtable=0x… var=35 currentStateID=3 index-field=0x6 decoded=3
```

同时给出**运行时 vtable**（下一步据此反查地址库 ID，补上 MSG 的真实 vtable 地址）与**运行时索引值**（与走读从模板算出的索引直接比对）。

**待上机（v147 判据）**：
- 钉锤 equip 时应有 `kind=msg … var=12 selected=4 picked='…'`（`Mac_Equip` 对应数组下标 4），`kind=sm … var=35 currentStateID=3`（斧 unequip 域）。
- **关键比对**：`selected=` 应等于走读 `query … first=` 推出的那个下标；`picked` 的名字应与 `bases=` 首名一致。若不一致，说明模板与克隆的索引分歧，需改为在克隆上读取。
- `vtable=` 值记下，用于补全 MSG 的真实 vtable 地址（当前只有 SM/Clip 已确认）。

**构建（2026-12-01 00:17，干净树 HEAD `03c9852`，submodule `94faaed0`）**：configure + build exit 0，无 `+dirty`，无新告警。身份 `CharacterPanel-scenegraph-v147-selector-detail-20261201-03c9852ede-cl94faaed0c6-20261130T161702Z`。离线测试 3+7+10 全过。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,113,024 | `10E950927F1E39F80A16BD577EAE86AD92E26709B04F00C72D4ED26296C9CB60` |
| CharacterPanel.pdb | 57,249,792 | `CCE48C796B9DCB6F308ED57D70F12CEFF7945B13BA849F8F6EEEB486C56EA000` |

**部署（2026-12-01 00:17；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v147-selector-detail-20261201/CharacterPanel-pre.{dll,pdb,ini}`（DLL `B84088F0…` = v146）。安装位换 v147 DLL/PDB；INI 保持 `5716965F…`（`ClipActivateWatch=true`、`DetailedAnimationTrace=true`，明细行需要后者），未改动。

> **2026-12-01 上机判读（v147，二次运行成功）**：首轮进存档必现 crash（加载条阶段，CrashLogger 未捕获），二次运行完整通过——crash 归为间歇性（见下方 v148 修复的两个风险点）。日志 [v147](diagnostics/CharacterPanel-v147-selector-detail-20261201.log)。**三个决定性发现**：
> 1. **运行时选择器与 dump 模板不同名**：明细行给出 `WeapRightReplace_ForceEquipMSG` / `Weap_Equip_MSG` / `WeapForceEquip_LocomotionMSG`（带 `MSG` 后缀）与 SM `WeapUnequipTypeBehavior`——模板 dump 里的 `WeapRightReplaceDefault_ForceEquipState` 等名字在运行时不存在。vtable= 已拿到（48 条明细），可反查地址库 ID。
> 2. **`selected=0` 恒定**：绑定虽指向 var[12]，但面板不驱动图、Update 没跑，绑定从未执行写入——**直接证实**选名是 Update 的副作用、不跑就没有。同时 `count=13` 与 dump 一致，数组结构没变。
> 3. **`adopt=true` 全部是误采纳**：对账 12 条里 5 条 `mismatch adopt=true`，匕首 equip 读到的是**残留的** `Mac_Unequip.hkx`。根因是 `latest_for` 相位过滤的**子串陷阱**：`"unequip"` 包含 `"equip"`，`contains("equip")` 对 unequip 名恒真，而 `exclude_contains` 参数实现时只用于启用一个硬编码的 `contains("unequip")` 过滤——equip 方向完全没被滤。v147 的"采纳引擎名"功能因此把错误家族+错误相位的名插到了查询最前。
>
> **另外**：`observed=none` 的 7 条均为 unequip 方向——世界图激活的 unequip clip 在激活时可能走了别的名字（或环里被 equip 命中行挡住），待 v148 修复过滤后再判。

### v148 相位过滤词界修复 + 明细行防护（2026-12-01；已构建、已部署，待上机）

**实现**：
1. **`latest_for` 相位过滤重写**：不再用 `contains("equip")`（子串陷阱），改为剥掉 `.hkx` 后按词界判断——`un` 前缀 + 词干含 `equip` 判 unequip 方向，`exclude_contains` 真正决定接受哪个方向。离线测试补断言：`mac_unequip` 在 equip 方向必须被拒（v147 的误采纳由此钉死）。
2. **`log_selector_detail` 防护**：`generators[selected]` 原为无保护解引用（模板数组的 `+0x48` 指针在克隆上可能是陈旧值），v147 首轮进存档 crash 的头号嫌疑；现在 `generators` 本身先过 `readable`，`count` 校验 0<`count`≤512，`picked` 只在通过 `readable(sizeof(void*))` 后才取名。SM 分支只在确认 kind 后才读（避免对 msg 节点读 +0x102）。

**离线测试**：3+7+10 全过。

**待上机（v148 判据）**：
- 进存档不崩（防护修复的回归项）。
- 匕首 equip 查询不得再出现 `activated='Animations\Mac_Unequip.hkx'`——相位过滤修好后，环里残留的 unequip 名在 equip 方向会被拒，预期回到 `observed=none`（世界没激活过匕首 equip clip）或正确的同族名。
- 明细行照常输出 48 条量级；`selected=0` 恒定结论待复核（若面板查询时绑定的写入口在别处触发过，可能出现非 0 值）。

**构建（2026-12-01 00:34，干净树 HEAD `937dd9b`，submodule `94faaed0`）**：configure + build exit 0，无 `+dirty`，无新告警。身份 `CharacterPanel-scenegraph-v148-phase-word-boundary-20261201-937dd9b779-cl94faaed0c6-20261130T163439Z`。离线测试 3+7+10 全过。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,113,024 | `51BF9E065D7F15CE9F15657F6C6FE283AF2FF0B73816AA14630154778CBF9692` |
| CharacterPanel.pdb | 57,253,888 | `6D5C08D6E5CD69376F98C1FA6DB2757EDAB8ED3C4C726891BA42C6C2FD67A724` |

**部署（2026-12-01 00:34；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v148-phase-word-boundary-20261201/CharacterPanel-pre.{dll,pdb,ini}`（DLL `10E95092…` = v147）。安装位换 v148 DLL/PDB；INI 保持 `5716965F…`（`ClipActivateWatch=true` + `DetailedAnimationTrace=true`）未改动。

### v149 明细行加变量值——闭环绑定写入验证（2026-12-01；已构建、已部署，待上机）

**目的（回到主线：找装备选名环节）**：选名三环节中 ②（Update 索引）③（读 +0x48 字段）已有静态+运行证据，唯独 **① 绑定写入**（`iRightHandType → selectedGeneratorIndex`）没有运行时实证。静态定位绑定执行函数未果（+0x58 的 32 位直接写在全 Havok 区仅 1 处且是构造器 `0xA83897`；`Binding+0x10/0x1C` 的访问点逐一排除：56944=变量拷贝展开、57031=析构清理、57039=事件队列、56965/57040/57044 边界外）——绑定写走 `memberOffset` 寄存器间接寻址，特征搜索不可靠。

**改用运行时闭环**：绑定若真的把变量值拷进索引成员，那么**同一时刻**读到的 `变量值` 与 `selected` 必然相等。v147 明细行只打了 `selected`，没打变量值，无法验证。v149 在明细行加 `value=`（`iRightHandType` 的运行时值，经已审计的 `variableValueSet+0x10` 词数组读出，与 `transition_probe.cpp` 同口径）。

**判读（下一轮上机即可闭环）**：
- `value=4 selected=4` → 绑定写入实证成立，环节 ① 落定：**绑定=变量值→索引成员的拷贝**，走读复现的就是它。
- `value=4 selected=0` → 绑定未执行（图未激活或激活时 `needsValueAtActivation` 未触发），选名环节比预想更晚（在 Activate 之后的首次 Update）。
- `value=X selected=X`（X≠0..12）→ 索引成员语义不是"数组下标"，需要重审 MSG 布局。
- 世界里拔收武器后再看：如果绑定是激活时执行，值会停留在最后装备的武器码上。

**离线测试**：3+7+10 全过。

**构建（2026-12-01 00:45，干净树 HEAD `4fb15a9`，submodule `94faaed0`）**：configure + build exit 0，无 `+dirty`，无新告警。身份 `CharacterPanel-scenegraph-v149-binding-value-proof-20261201-4fb15a9510-cl94faaed0c6-20261130T164521Z`。离线测试 3+7+10 全过。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,113,536 | `0F08620E54D11CF6BF79635A655A1440E176F5179068EBEEA1710BE49C6C0025` |
| CharacterPanel.pdb | 57,258,496 | `F29AD53BB47D5265D31C4BBE150A83D9CB3DDBD34BD9FF5ADDCBD58EB727637A` |

**部署（2026-12-01 00:45；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v149-binding-value-proof-20261201/CharacterPanel-pre.{dll,pdb,ini}`（DLL `51BF9E06…` = v148）。安装位换 v149 DLL/PDB；INI 保持 `5716965F…` 未动。

> **2026-12-01 上机判读（v149）**：**环节①的最终答案 + 两项附带验证**。日志 [v149](diagnostics/CharacterPanel-v149-binding-value-proof-20261201.log)。
>
> 1. **SM 运行时 vtable 验证通过**：明细行 `vtable=0x7ff76d974250`（ASLR 后低 16 位 `4250`）与静态审计的 `0x1964250` 完全对上——SM 明细行的布局读法（`+0x80` currentStateID、`+0x102` 索引+脏位）被运行时确认。
> 2. **变量表是活的、索引成员是死的**：SM `WeapUnequipTypeBehavior` 的 `var=35 value=` 随武器变化（4=钉锤→3=斧→2=匕首，完整跟随用户换装），但 `currentStateID` 与 `index-field` **恒 0**；三个 MSG 所在子图的 `iRightHandType` 恒 0、`selected` 恒 0。**绑定从未把变量值写进选名成员**——"绑定在 Activate 时灌值"的假设被证伪。结合"面板不驱动图"，环节①的结论落定：**变量绑定是活的（引擎在向这张图的变量表写），但选名成员只在状态机实际 Update 时才被解算写入，而面板读的这张图从未步进**。选名环节因此不在"某个可截获的绑定函数"里，而只在**图运行**中存在——面板要拿准确名，只有让引擎真的跑一次（克隆图驱动），或读世界图真的跑过之后留下的激活记录。
> 3. **词界修复有漏洞**：`Mac_Unequip` 的 `un` 在词中（非前缀），v148 的 `starts_with("un")` 判不出，斧/匕首 equip 查询仍误采纳 `Mac_Unequip`/`Axe_Unequip`。修复（本提交）：方向判据改为**词干含 "unequip" 即 unequip 方向**（"equip" 永不包含 "unequip"，反向包含才是安全判别式）。离线测试补 5 断言钉死。

### v150 方向判别修正（2026-12-01；已构建、已部署，待上机）

**实现**：`latest_for` 的方向判断从 `starts_with("un")` 改为 `stem.contains("unequip")`。修后预期：equip 查询环里残留的任何 unequip 名（`Mac_Unequip`/`Axe_Unequip`，无论 `un` 在词首还是词中）全部被拒，回到 `observed=none`；unequip 查询不受影响。

**待上机（v150 判据）**：
- `adopt=true` 不应再出现（观测环里只剩 idle/locomotion 等 equip 方向不相关的激活，全部被方向+家族双重过滤拒绝）。
- 世界拔收一轮钉锤→斧→匕首后，`observed=` 应能读到**同族同相**的正确激活名（若世界图确实在面板外激活了装备 clip）。
- 明细行结论复现：SM `value=` 跟武器、索引成员恒 0（绑定不写成员的结论应稳定重现）。

**构建（2026-12-01 00:52，干净树 HEAD `3d85393`，submodule `94faaed0`）**：configure + build exit 0，无 `+dirty`，无新告警。身份 `CharacterPanel-scenegraph-v150-direction-word-20261201-3d853938ed-cl94faaed0c6-20261130T165249Z`。离线测试 3+7+10 全过。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,113,536 | `747D251CF6F0DFCE0310C365DD906471F23C8425A0ED3BE58B25BAAE5C365E66` |
| CharacterPanel.pdb | 57,262,592 | `0B3DDD5191C6025A196F848A8562893598A54C786624DC731A20EE87A887B43D` |

**部署（2026-12-01 00:52；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v150-direction-word-20261201/CharacterPanel-pre.{dll,pdb,ini}`（DLL `0F08620E…` = v149）。安装位换 v150 DLL/PDB；INI 保持 `5716965F…` 未动。

### v151 站立装备 clip 投影实验（2026-12-01；已构建，未部署）

**实现**：`535aa92`。从 [截面快照](#装备选名环节调查结案快照2026-12-01v143v150) 的"两条路"里选了**第 1 条（克隆图驱动）**并落地为可关闭实验：

- `src/animation/behavior_graph/panel_clip_projection.cpp`（533 行）新增 `standing_equip_base()`：深克隆源图（`CloneGraph` ID 58341）→ 构造私有 `hkbCharacter`/setup/eventQueue/worldFromModel → 激活（`ActivateCharacter` 58453）→ 写六个输入变量（sneak=0、locomotion=0、`iRightHandType`、右侧 equipped、左侧两词）→ 派发 `WeapEquip`（58377）→ 最多 3 次 `UpdateGraph`（58329）→ 沿 active parent path 收集**唯一**站立装备 clip 名。任一环节不成立即 `outcome=fallback` 回到既有选择器。
- `src/animation/oar/clip_activate.cpp` 扩展出 `ProjectionScope` 与私有 character 守卫，保证世界调用仍走原链、逐流回调不被私有实例截胡。
- `AnimationController::request` 的入场条件（`controller.cpp:1039`）限定：实验开 + 有前次观测 + 非 unequip + `kOneHanded` + 右手 form 变化 + 类型落在 `kOneHandSword..kOneHandMace` + `UI::GameIsPaused()`。
- 开关 `[Experiment] PanelClipProjection`（默认 `false`），仓库 INI 已加键。
- 新策略头 `panel_clip_projection_policy.h`（`UniqueBase`：重名归一、异名置 ambiguous → 强制 fallback）与 engine-free 测试 `tests/panel_clip_projection_test.cpp`（2 例）。

**构建（2026-12-01 22:18，干净树 HEAD `535aa92`，submodule `94faaed0`）**：`cmake --preset Release -DCHARACTER_PANEL_BUILD_LABEL=panel-clip-projection-20261201` + `cmake --build --preset Release`，均 exit 0，无 `+dirty`，无新告警（仅既有 D9025 `/Ob2`→`/Ob3`）。身份 `CharacterPanel-scenegraph-panel-clip-projection-20261201-535aa9225a-cl94faaed0c6-20261201T141830Z`。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,143,232 | `D59AB494422A109857D956D017FD34429717E0B68EA3D569218BE2CDE6E8A19F` |
| CharacterPanel.pdb | 57,798,656 | `5B43F84A64F96C4FDAC88669B18D5840BA519C7961E3BA67F0E26CE36D449120` |

**离线测试（本次新跑，MSVC 14.52 `cl /std:c++latest /W4 /WX /utf-8`，四组全过）**：`selector_walk_policy_test` **10** 例、`torch_shield_policy_test` **7** 例、`animation_mapping_test` **3** 例、`panel_clip_projection_test` **2** 例（新增，首次编译）。脚本 `build/offline-v151/run_tests.bat`，命令行如下（`/utf-8` 必需：源码含中文注释，缺省代码页 936 下 `C4819` 在 `/WX` 下为错误）：

```batch
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
for %D in (selector_walk_policy_test torch_shield_policy_test animation_mapping_test panel_clip_projection_test) do (
  cl /nologo /std:c++latest /utf-8 /EHsc /W4 /WX /I src "tests\%D.cpp" /Fobuild\offline-v151\%D.obj /Febuild\offline-v151\%D.exe
  build\offline-v151\%D.exe
)
```

**状态**：已构建、已部署，**未上机**。

**部署（2026-12-01 22:26；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v151-panel-clip-projection-20261201/CharacterPanel-pre.{dll,pdb,ini}`（DLL `747D251CF6F0DFCE0310C365DD906471F23C8425A0ED3BE58B25BAAE5C365E66` = v150、PDB `0B3DDD51…` = v150、INI `5716965F…` = v150 观测档）。安装位换 v151 DLL/PDB（`D59AB494…` / `5B43F84A…`）；INI **只在 `ClipActivateWatch=true` 之后插入新键及其注释**，其余逐字节不变（`diff` 仅 `181a182,184`）。运行 INI 现为 `226B5F2E…`，实验键状态：`PanelClipProjection=true`、`ClipActivateWatch=true`、`DetailedAnimationTrace=true`、`DisplayPose=false`、`IndependentGraph=off`。

**回退**：恢复 `CharacterPanel-pre.*` 三件套并重启即可回到 v150。

上机步骤与逐项判据见 [Animation § Standing equip clip projection](animation.md#standing-equip-clip-projection)（站立 + 潜行两次背包试验）。离线结果不建立原生行为、视觉等价或 teardown 安全。

> **2026-12-01 22:27 上机判读（v151）：站立装备直接崩溃。** [崩溃报告](../diagnostics/v152-projection-crash-20261201/crash-2026-12-01-22-27-18.log) 的栈 `CharacterPanel.dll!standing_equip_base (panel_clip_projection.cpp:468)` → `58341+0xDE` → `60121+0x1E1` → `57620+0x60 (mov rax,[rcx], rcx=0)` 三帧在 1.6.1170 address library 上逐字节咬合，说明 **`REL::ID(58341)` 不是 `hkbBehaviorGraph` 深克隆**——它是一个需要非空接收者的例程，被错误签名调用后对空指针做虚调用。面板日志全文只有 `hooks=installed` 一行、**没有任何 `phase=` 行**，与"崩溃早于函数内第一条日志"一致。同轮还查出 `58315` 被声明成返回 `hkbContext*`，而 G2 已验证的签名是 **void 返回、填调用者传入的 context**。安装位已回退 v150。判读全文 [v152 crash README](../diagnostics/v152-projection-crash-20261201/README.md)。

### v152 投影改用已验证装载配方（2026-12-01；已构建，未部署）

**实现**（`b48e15d`）：删掉 58341 与 `CloneGraph` 声明，改用 G2 全程验证过的 **63555 构造 + 63585 装载**——63585 取 `behaviorPath + projectName` 完整路径、失败回退裸 `projectName`，装载后校验 `behaviorGraph` 非空、`rootGenerator` 不等于源、未激活、无 activeNodes，任一不成立即 `outcome=fallback`。`58315` 改正为 void 返回并填调用者 context。入场条件、六个输入、`WeapEquip` 派发、三次 `UpdateGraph`、唯一名收集、`ProjectionScope` 守卫与 teardown 顺序全部不变。

**构建（2026-12-01 22:42，干净树 HEAD `b48e15d`，submodule `94faaed0`）**：configure + build exit 0，无 `+dirty`，无新告警。身份 `CharacterPanel-scenegraph-panel-clip-projection-v152-load-recipe-20261201-b48e15d9d8-cl94faaed0c6-20261201T144238Z`。离线测试 10+7+3+2 全过。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,143,744 | `36D019B0F4C49FDC6C9F46450D83F8732EA8C0C77A2C09E96B2C83B66B514BD3` |
| CharacterPanel.pdb | 57,798,656 | `45FBB542C8BD519F9440F803D916F431442C78A30BC34E1991A5262EF547647F` |

**状态**：已构建、已部署，**未上机**。修复后装载/激活/取名/teardown 是否走通全部未验。

**部署（2026-12-01 22:50；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v152-load-recipe-20261201/CharacterPanel-pre.{dll,pdb,ini}`（DLL `747D251C…`、PDB `0B3DDD51…`、INI `5716965F…`，均为 v150）。安装位换 v152 DLL/PDB（`36D019B0…` / `45FBB542…`）；INI **只在 `ClipActivateWatch=true` 之后插入新键及其注释**，其余逐字节不变（`diff` 仅 `181a182,186`）。运行 INI 现为 `D0D438D5…`，实验键状态：`PanelClipProjection=true`、`ClipActivateWatch=true`、`DetailedAnimationTrace=true`、`DisplayPose=false`、`IndependentGraph=off`。

**回退**：恢复 `CharacterPanel-pre.*` 三件套并重启即可回到 v150。

> **2026-12-01 22:50 上机判读（v152）：不再崩溃，但装载全被拒。** 日志 [v152](diagnostics/CharacterPanel-v152-projection-fallback-20261201.log)，零新 crash 文件。投影共 4 行：`hooks=installed` + **3 次 `outcome=fallback reason=project-load-unavailable detail='DefaultFemale'`**。对比 v151 只有 `hooks=installed` 一行（崩在函数首条日志之前）——**58341 崩溃点已彻底移除，63555 构造路径实测安全**。但 `63585` 装载被拒：v152 只试 `stringData->behaviorPath+projectName` 与裸 `projectName`，而源工程 `stringData` 行为路径为空、`projectName` 是无扩展名 `DefaultFemale`，两个候选退化成同一字符串。同轮 `ANIMATION QUERY/PANEL` 全部正常回落既有选择器（`1hm_idle`/`1hm_unequip` 均 `status=replacement`），实验失败未影响面板动画。判读全文 [v152 fallback README](../diagnostics/v152-projection-fallback-20261201/README.md)。**`ActivateCharacter`(58453)/`UpdateGraph`(58329)/`DeactivateGraph`(58331) 与 clip 收集链仍完全未验**——一次都没走到。

### v153 装载候选改为 race 字段序列（2026-12-01；已构建、已部署）

**实现**（`45ab223`）：完整复刻 2026-10-24 loader 审计登记的候选顺序——`race->behaviorGraphs[sex].model` → `behaviorGraphProjectNames[sex]` → `rootBehaviorGraphNames[sex]` → `stringData->behaviorPath+projectName`，去重、上限 4、任一接受即停。新增 `phase=paths`（sex / behavior-path / project-name / 候选数）与逐次 `phase=load-try i/N source=… outcome=…` 诊断行，下一轮若仍失败可直接看出哪个字段为空、哪个候选被拒。

**构建（2026-12-01 22:51，干净树 HEAD `45ab223`，submodule `94faaed0`）**：configure + build exit 0，无 `+dirty`，无新告警。身份 `CharacterPanel-scenegraph-panel-clip-projection-v153-race-paths-20261201-45ab223656-cl94faaed0c6-20261201T145158Z`。离线测试 10+7+3+2 全过。

| 件 | 字节 | SHA-256 |
| --- | ---: | --- |
| CharacterPanel.dll | 2,148,864 | `A7B90D19FBD471E1A1DE2FEE9E9FF0C38482DFC72CA0D3B09A580089A1608660` |
| CharacterPanel.pdb | 57,798,656 | `9876C0C33AF71D79000992DDB1D4A7E644C11CD2220DC4C9827A3D30388789F7` |

**部署（2026-12-01 22:53；Skyrim/SKSE 未运行）**：部署前三件套备份 `dist/v153-race-paths-20261201/CharacterPanel-pre.{dll,pdb,ini}`（= v152：`36D019B0…` / `45FBB542…` / `D0D438D5…`）。安装位换 v153 DLL/PDB；**INI 未改动**（实验键已就位，`diff` 为空）。

**回退**：恢复 `dist/v153-race-paths-20261201/CharacterPanel-pre.*` 回 v152，或 `dist/v152-load-recipe-20261201/CharacterPanel-pre.*` 回 v150。

> **2026-12-01 23:00 上机判读（v153）：装载成功，teardown 崩溃。** 日志 [v153](diagnostics/CharacterPanel-v153-crash-20261201.log)，[崩溃报告](diagnostics/v153-projection-teardown-crash-20261201/crash-2026-12-01-23-00-51.log)。**v153 的候选修复完全生效**：`phase=paths sex=1 behavior-path='' project-name='DefaultFemale' candidates=3` → `phase=load-try 1/3 source=race-bg-model path='Actors\Character\DefaultFemale.hkx' outcome=accepted`，`63585` 第一次装载成功，与 v152 判读的根因诊断一致。但随后 `outcome=fallback reason=loaded-graph-not-private`——该判据写错了：G1 审计记录"加载器把项目级生成器树作为共享数据借给候选"，**共享 `rootGenerator` 是正常现象**。fallback 导致 `ScratchShell` 析构销毁一张"装载成功但从未激活"的图，`63556+0x64` → `58331+0x53`（`movsxd r15,[rax+8]`，`rax=0`）崩溃。地址库解析两帧精确咬合（`58331`=`0xAB1F70`、`0xAB1FC3`=+0x53；`63556`=`0xBAD2C0`、`0xBAD324`=+0x64）。**这是 G1 审计（2026-10-28）早已判 NO-GO 的操作**：`Deactivate` 对 `activeNodes` 无空检查（未激活的图 `activeNodes=0`），且候选与源共享 `rootGenerator`、销毁可能污染源图——审计原话"崩溃可复现、可放弃；源图被污染会跟着存档走"。`independent_graph.cpp:1813` 的现成契约也写明装载图"cannot be destroyed while unactivated"，既有做法是永不释放。判读全文 [v153 teardown README](../diagnostics/v153-projection-teardown-crash-20261201/README.md)。

### v153 回滚（2026-12-01 23:04）

安装位已回滚到 **v150**（DLL `747D251C…` / PDB `0B3DDD51…`，来自 `dist/v152-load-recipe-20261201/CharacterPanel-pre.*`），运行 INI 的 `PanelClipProjection=false`。这条投影线若要继续，必须先按 G1 门槛裁定三件事：未激活装载图能否安全销毁（G1 判不能）、`rootGenerator` 共享是否导致污染源图、以及能否绕开 `63556` 或改为先 Activate 再 Deactivate 的配对路径。**都是取证级问题，不是改几行代码能定的。**

## 站立装备投影：隔离图路线（2026-12-02/03，v154–v165）

> 本节是 v151 起的「面板内装备 clip 投影」调查线的收官记录。每轮的整份日志与判读 README 都在 `docs/diagnostics/v15x-*` / `v16x-*` 下，结论以文首不改写历史段落。工具链：VS 自带 CMake 4.3.1-msvc1（`C:/Program Files/Microsoft Visual Studio/18/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe`）；standalone 3.31.4 建不了 `Visual Studio 18 2026` 生成器。离线测试固定 10+7+3+2（`selector_walk_policy` / `torch_shield_policy` / `animation_mapping` / `panel_clip_projection`），`/utf-8` 必需。

### 起点与前置修复

- HEAD `39b8a60` 把投影从「装载后销毁」改成**隔离图**路线：冷退出先清 `behaviorGraph` 引用再走 `63556`，避开 v153 的 `Deactivate` 崩溃；12 个 `Guarded_Clones` 私有化节点副本；`preflight_authored` 遍历作者树；`SourceControl` 前后快照防源污染。
- `9447fb1`：**submodule pin 回退**。docs 提交 `0775de9` 误把 CommonLibSSE 从 `94faaed0`(v11) 提到 `92a4f91b5`(v17)。v17 需 `SPDLOG_WCHAR_TO_UTF8_SUPPORT`（vcpkg 默认关）→ `REX/LOG.cpp` C2665；且重写了 `hkbVariableBindingSet::Binding`、把 `hkbCharacterSetup` 从 0x68 缩到 0x58 并删掉 `criticalSection`，与 1.6.1170 实测布局冲突。v151–v153 全部基于 v11，故回退。**v17 升级是独立的待办**，须先重核 1.6.1170 布局。

### 逐轮结果

| 轮 | 改动 | 上机结论 |
| --- | --- | --- |
| v154 | 首次构建 HEAD；identity `…9447fb1382…` | `hooks=unavailable reason=shared-node-callbacks`。自检里 `pose[25]` 写 `REL::ID(58533)`(=0xAC1B10，graph vtable slot 19)，真值是 `58538`(0xAC1C60)。5 次装备全在自检处 fallback，未装载图、未崩溃 |
| v155 | `ec062d9` 改 58538；identity `…ec062d9d42…` | 钩子装上、装载 `outcome=matched`，但 `preflight_authored` 以 `child-limit` 拒绝 `BillyysGroup_Root`。反汇编确认它是 `hkbStateMachine`，slot 9 (`0xAD86D0`) 在 flags=0 时枚举**全部 state**，子节点数超 512 上限 |
| v156 | `5ac45a1` 上限 512→32768 + 规模日志；identity `…44a342fbfb…` | 首次跑通完整链路：`authored-walk nodes=35447 widest-children=2878 widest-node='1HM_AttackBehavior'`、`setup-ready active=97`、`dispatch`、`cleanup path=active-stop`。但 `no-standing-equip-activation`；且 request 2 报 `source-control changed` |
| v157 | `ac3aef8` 四项只读诊断（逐字段哈希 / 中间快照 / step 与 capture 计数 / shell 身份）；identity `…ac3aef808c…` | **源图安全**：四次请求里只有 `cloneState` 动（且仅 request 2 一次），六个指针/身份字段全恒定 → 无共享模板写入。`private-character` 同址是 `std::optional` 栈槽复用（构造/析构严格成对）。`active=111` 恒定、`single-play=0` → 根因是驱动配方不完整 |
| v158 | `15d2d81` 换 G2 已验证的完整帧配方（`63602` + `updateActiveNodes` + `63587` + `63581`），并把 `SourceControl` 判据排除 `cloneState`；identity `…15d2d81c7b…` | `update` 第一次生效（`111→97`）；`outcome=stable`。但仍无 clip —— 输入槽写错：`iRightHandType`/`iRightHandEquipped` 都写了 `weapon_type` |
| v159 | `039731a` 按 K2/D3 五字集写 `iRightHandType=1`、`iRightHandEquipped=1`；identity `…ca3eb23d5d…` | **首次捕获作者 clip**：`base='Animations\1HM_Equip.hkx' node='DG_1hmEquip' owner='WeapEquip.hkb' posture-node='Weap_EquipBehavior' standing-state=0 new-active=true`，`captured=1 single-play=1`。但 `confirm` 复查要求 drive 后 clip 仍活跃，single-play 早已结束 → `projected-clip-no-longer-active` |
| v160 | `ab72124` 去掉 drive 后 confirm；identity `…ab72124070…` | **第一次 `outcome=preferred-base`**。但实机 Equip 用了剑的动作：投影给 `1HM_Equip.hkx`，OAR 小写归一化后命中 `Gunslicer...\Sword\1hm_equip.hkx`；世界 `ANIMATION WORLD` 播的是 `Mac_Equip.hkx` → Smooth Mace |
| v161 | `90ae8a7` 把 `iRightHandType` 改回 `weapon_type`(4)；identity `…90ae8a77cb…` | 写 4 **反而不捕获**（`captured=0 single-play=0`）。暴露输入集不完整：世界装备是 `currentDefaultState 0→10→1`、`iState 0→9` 的域迁移 |
| v162 | `e698878` 导出 10 个域变量；identity `…e698878833…` | 10 个变量全存在（无 missing），但 `WeapEquip` 派发后 `iState`/`currentDefaultState` 全静止、`bIsInMT=1` 全程不变 → 事件没被状态机消费 |
| v163 | `351cd74` 派发前写 `bIsInMT=0`（可选槽）；identity `…351cd7409c…` | 写 0 后被图覆盖回 1。dump 证实 `bIsInMT` 是 `MT_Behavior_State::isActive` 的 **kGet 输出**（0_master_v3:8838），且该状态机的 `WeapEquip` 转移是 `cond=null`（8836），不是门 |
| v164 | `8ce49b7` 追加 `IsNPC`/`IsPlayer`/`iIsPlayer` 诊断；identity `…8ce49b7b62…` | `IsNPC=0 IsPlayer=1`，`EXPR[IsNPC == 0]`（9234）通过。**更重要的发现**：`iRightHandType` 是 `hkbManualSelectorGenerator::selectedGeneratorIndex`（8688 / weapequip_v3_full:534，各 n=13），是 0..12 的分支索引，不是 `WEAPON_TYPE` |
| — | `SourceTimeline` 采集世界真值（`SourceTimeline=on` + `SourceTransientWatch=true`） | **拿到决定性数据**：世界装备钉锤时 `iRightHandType 0→4`(idx 35)、`currentDefaultState 0→10→1`(idx 113)、`IsEquipping 0→1→0`、`bIsInMT 1→0`、**`iRightHandEquipped 0→4`(idx 179)**。census 命中 `DefaultFemale` 652/106，47 行无丢弃。归档 [world-equip-truth](../diagnostics/world-equip-truth-20261203/README.md) |
| v165 | `d3637fa` `iRightHandEquipped=weapon_type`；identity `…d3637fae05…` | **Equip 修好**：面板 `accepted action=2 original='Animations\mac_equip.hkx' bound='…Smooth Moveset - Mace\Mace Equip Base\mac_equip.hkx'`。投影仍 `no-standing-equip-activation` fallback（正确结果由旧 selector 路径给出）。Unequip 世界稳定 `match=equal` 到 `Mac_Unequip`，面板同名但 `status=base` 无 OAR 替换 |

### 当前结论

> **2026-12-04 收官增补**：下面几条是 v165 当时的快照，判词不改写。后续 v166–v175 已把「钉锤投影回退待复核」推进到确定结论——**真实装备流程不经 58377 事件驱动，投影的 `dispatch(WeapEquip)` 走了一条世界侧不走的入口；应复刻「引擎写变量 → 状态机按条件转移」**。见 [v175 路径 A](diagnostics/v175-path-a-20261204/README.md) 与 [independent-behavior-graph.md 的收官节](independent-behavior-graph.md#projection-line-conclusion-20261204)。

- **已证**：源图不会被污染（六个指针/身份字段全恒定，仅 `cloneState` 一次性落定）；`active-stop` / `cold-release` 双 teardown 路径都无崩溃，v153 的 `Deactivate` 崩溃不再复现；完整 G2 驱动配方能推进隔离图；`isActive`/`IsNPC`/`IsPlayer` 等门全部通过。
- **钉锤投影回退待复核。** v165 记录了驱动前后的域变量快照。实际状态机转移与 `iRightHandEquipped` 时序由[诊断 DLL 的 A/B 测试](diagnostics/v165-equip-verdict-20261203/README.md#测试机复核)判定。
- **用户报告的两个播放问题**：Equip 已在 v165 修好（由旧 selector 路径达成，不依赖投影）；Unequip 名字与世界一致但缺 OAR 替换，属于 OAR 层独立问题。
- **当前安装**：v165 DLL `F0DD6F93…` / PDB `5650955A…`，`PanelClipProjection=true`。回退链 `dist/v165-*/CharacterPanel-pre.*` → v164，逐级可回 v150。
- **开放项**。钉锤投影的写入时序和实际状态机分支、Unequip 的 OAR 替换缺失、CommonLibSSE v17 升级（须先重核 1.6.1170 布局）。

## v166 世界侧节点增量追踪（2026-12-03；已构建、已部署，待上机）

> 目标转向：不再猜驱动配方的常量，改为先拿世界侧的 active-set 演化。判读口径见 [v166 README](diagnostics/v166-source-node-trace-20261203/README.md)。

- **为什么是节点名**：v165 之后变量侧的数据已齐（`iRightHandType 0→4`、`iRightHandEquipped 0→4`、`currentDefaultState 0→10→1` 全部有世界真值），但投影 `captured=0` 仍有两种解释——没进装备态，或进了但选择器没选中。`nodes count=` 只有数字，两种解释都成立；节点名单能分开它们。
- **静态侧本轮新增两处结论**：(1) `weapequip_v3_full.txt:602-619` 完整枚举了右手选择器的 13 个分支，顺序为 `H2H, 1HM, Dag, Axe, Mac, 2HC, 2HW×5, Bow, Stf`，**索引 4 正是 `Mac_Equip`**，v165 的写值正确，可永久结案；(2) 严格解析 state-machine 归属后，主图唯一的装备转移 `0_master_v3.txt:8836` 属于 `Default_State`（外层 SM 的 `startStateId=14`），`cond=null` 无条件——此前把 `8946`/`9234` 当作同源转移是读错了归属，`8946` 在 `MT_Torch_State/Tor_Locomotion`，`9234` 在 `Weap_Unequip_State/.../b`，都与站立装备无关。
- **`currentDefaultState` 是输出型变量**：主图内只有两处读绑定（`11271` stagger selector、`11607` DragonRider SM），没有图内写入点；它由引擎回填。因此不能用它判定投影是否进入装备态，判据必须是 active set。
- **历史结论的范围修正**：`independent-behavior-graph.md:2683` 的「typed setter 路线判死」挂的是 REL 63607/63609，零命中后该段自己推断真实写入「更可能是 manager 层 **AE32886**(`0x54B7B0`)」。`AE32886` 从未被挂过，故原裁定只覆盖「不经 63607/63609」。本轮不做写入栈采集（写入时序已证非阻塞点），仅记录该区分。
- **实现**：`SourceNodeTrace` 新 INI 键（默认 off），在 `sample_nodes` 的 settle 瞬间复用同一 `tsc` 调用 `sample_node_delta`。纯逻辑抽到 `source_node_trace_policy.h`（`SourceNodeTraceState`：按指针身份做集合差分，首采样为基线，重排不算变化，空指针忽略）。节点通道独立 20000 行预算，不与 800 行变量账本共用。逐节点行含 `clone`/`template` 指针与 id、`copy=`（`cloneState`，可确认世界侧是否为克隆）、`name`/`template-name`；移除项只记身份（节点已离表，名字内存可能被复用）。
- **本轮配置**：`SourceTimeline=on` + `SourceTransientWatch=true` + `SourceNodeTrace=true` + `PanelClipProjection=false`（投影会 arm 自己的 concurrent 窗口，与世界窗口互斥）。
- **产物**：DLL `F0C094BF…159144` 2,192,896 B；离线 10+7+3+2+**7**（新增 `source_node_trace_policy_test`）；回退 `dist/v166-source-node-trace-20261203/CharacterPanel-pre.*`（v165）。

### v166 上机判读（2026-12-03，[全文](diagnostics/v166-source-node-trace-20261203/verdict.md)）

**结论：世界装备钉锤时，`0_master` 的 activeNodes 在整个装备态里没有出现任何 `*_Equip` clip。** 纯世界窗口（面板零参与）里 `currentDefaultState 0→10→1` 完整发生（01.470→02.393，约 0.92 s），该段新增节点只有 1 个 `bAttachedTrueExpression`；同窗口卸下时 `Mac_Unequip`/`Mac_UnequipMSG` 明确出现在新增里。面板内那次 `SELECTOR WALK ... first='Mac_Equip.hkx'` + `CLIP ACTIVATE observed=none` + `ANIMATION PANEL ... status=replacement` 给出同样形态：名字由选择器算出、资源由 OAR 加载，不经图内 clip 激活。

**三条原假设被判否**：(1)「世界靠 `Default_State` 的 `WeapEquip→state 10` 激活 `Mac_Equip`」——转移发生了但该态不激活 equip clip；(2)「投影缺口是进不了 state 10」——进去了也不产生目标结果，判据本身要换；(3)「装备与卸下同一套图内路径」——卸下经 `Weap_Unequip_State` 并在 activeNodes 出现 `Mac_Unequip`，装备不出现。v159 能捕获 `1HM_Equip` 是单手剑经 idle 家族恰好触发了图内激活，钉锤不经此路。

**对路线的含义**：投影「驱动私有图 → 从 activeNodes 捕获 clip 名」的目标形态在原理上覆盖不到钉锤。正确形态是复刻**选择器求值**（`SELECTOR WALK` 已有能力），而当前代码事实上已如此——v165 的正确结果正是由旧 selector 路径给出。

**仪器缺陷（v167 已修）**：`sample_node_delta` 原嵌在 `take_line` 内，受变量账本 800 行预算约束，导致 `count=120`（`currentDefaultState 0→10` 瞬间）那次 delta 被静默丢弃。v167（DLL `73FE0245…15f05`）把两通道预算拆开：count 行仍受变量账本（耗尽时标 `ledger=exhausted`），delta 只受自身 20000 行预算。该帧缺失不改变结论（01.731「移除 27」说明 01.602 是缩小而非新增），v167 上机可补齐确认。

## v168 补齐世界侧探测（2026-12-03；已构建、已部署，待上机）

> 目标是回答「原角色为什么选到 mace 的 clip」。v166 失败于两处装置缺陷，本轮同时修掉。[判读口径](diagnostics/v168-world-probe-20261203/README.md)

- **缺陷一：settle-3 对单帧节点系统性失明**。`sample_nodes` 要求 count 连续 3 次采样相同才落地，只存在 1–2 帧的 clip 根本不进入比较。装备转移恰好可以是这个形状（v166 的 `01.602 count=120 → 01.731 count=93` 移除 27 是嫌疑区间）。**修复**：节点 delta 改为每帧比对；count 行保留 settle（它喂 G5 配对账本，语义不能改）。
- **缺陷二：写入方从未被观测**。v166 证实名字来自选择器（`SELECTOR WALK ... value=0 picked='H2HEquipMSG'` → `query type=4 phase=equip first='Mac_Equip.hkx'`），即「选到 mace」的充分必要条件是 `iRightHandType` 变成 4。但谁写的 4 没有运行时证据：2026-10-31 的 v56 探针挂 REL 63607/63609 零命中，它自己推断真实路径是 manager 层 `AE32886`，而该函数从未被挂过。**修复**：新增 `SourceVariableWriteProbe` 挂 `AE32886`（`0x54B7B0`，序言 `44 89 44 24 18 48 83 EC 28` 共 9 字节、RIP 无关）。
- **实现取舍**：`AE32886` 是通用整数 setter，不过滤会淹没日志，故按 10 个名字过滤（选择器输入 + 世界真值观察到的状态词）；调用栈只取 6 帧（判读只需区分 `RightHandWeaponDrawHandler` `0x7B803E` 与 `Actor::OnItemEquipped` `0x66BA85`，两者都在 setter 上一层）；计数三分离 `seen`/`matched`/`dropped`，使「没有写入」与「有写入但被过滤」不混淆。
- **产物**：DLL `1059E00D…2109e4e6` 2,196,480 B；离线 **10+7+3+2+7+5**（新增 `variable_write_probe_policy_test` 5 例）；回退 `dist/v168-world-probe-complete-20261203/CharacterPanel-pre.dll`（v167）。
- **三种待判结果**：写入行来源指向拔出处理器（静态推断成立）／来源是 `OnItemEquipped` 或未知（推断不完整）／零写入行但值确实变 4（写入不经 AE32886，转挂 `0xBB683D`）。配合每帧节点 delta，可用同一 TSC 基准对齐「写入时刻 / `Mac_Equip` 节点出现时刻 / `currentDefaultState 0→10`」三者顺序。

## v168/v169 世界内重测与探针修复（2026-12-03）

> **重要更正**：v166 段落的「世界不激活 `Mac_Equip`」「投影图内捕获路线判死」两条结论作废——该轮采集在暂停背包内（`snapshot=paused-source`），暂停态的图不步进。[v168 verdict](diagnostics/v168-world-probe-20261203/verdict.md) · [v166 更正横幅](diagnostics/v166-source-node-trace-20261203/verdict.md)

- **世界内拔刀确实激活 `Mac_Equip`**。用户指出的场景错误修正了整条结论链。真实序列（日志 SHA-256 `232baf99…`）：`23:23:16` 背包内装备写入 `iRightHandType=4` → 约 7 秒正常帧循环 → `23:23:23.759` 世界内拔刀，`WeapEquip` 使 `currentDefaultState 0→10`，**同一 tsc (13416237880472) 新增 15 个节点**，含 `Mac_Equip`(`copy=1`)、`MacEquipMSG`、`Weap_Equip_MSG`（选择器）、`WeapEquipRoot`、`WeapEquip.hkb`、`WeapEquipBFR` 等。父子关系与静态 dump 一致：`WeapEquipRoot → Weap_Equip_MSG → Mac_Equip`。
- **「是否两阶段」的回答：不是**。原角色没有「先写类型 + update 一次，再派发 WeapEquip」这种拆解。类型写入在背包内装备时发生，之后经历数秒真实帧循环自然落地；拔刀时选择器读的是已稳定的值。间隔来自真实时间，不是刻意的两次 update。因此投影不能靠照抄两阶段解决——它没有数秒可等，必须让写入在派发前对选择器可见。
- **v169 修复调用栈探针**。v168 的 `frames=[0,0,0,0,0,0]` 全零有两个原因：代码范围硬编码 `0x140000000..0x141800000` 而游戏 ASLR 装载在 `0x7ff6…`（实测 setter `0x7ff6b001b7b0`，基址 `0x7ff6afad0000`）；`_AddressOfReturnAddress()` 指向自身返回槽，扫描起点偏移错误。修复：范围取 `REL::Module::segment(REL::Segment::textx)`，直接调用者用 `_ReturnAddress()`，日志改写相对 RVA `frames-rva=[…]`。离线 8 例（新增地址范围判定 3 例）。
- **产物**：v168 DLL `1059E00D…`、v169 DLL `95D6361A…`；离线 **10+7+3+2+7+8**；回退 `dist/v169-frame-rva-fix-20261203/CharacterPanel-pre.dll`（v168）。
- **下一步**：用 v169 重采，读 `iRightHandType=4` 的 `frames-rva[0]`，判定来源是 `0x7B803E`（draw handler）还是 `0x66BA85`（`OnItemEquipped`）——这决定投影该把类型写入挂在哪个时机。

### v169 判读：写入方归属与真实时序（2026-12-03，[全文](diagnostics/v169-writer-attribution-20261203/README.md)）

**`iRightHandType=4` 有两处写入方，决定选择器行为的是背包内那一处。**

| 场景 | 调用点 | 含义 |
| --- | --- | --- |
| 背包内装备 | `frames-rva[1]=0x66b972` → `0x66BA85` | `Actor::OnItemEquipped`，**决定因素** |
| 世界内拔刀 | `frames-rva[1]=0x7b7fd7` / `0x7b80ad`，`iRightHandEquipped` 的 `[2]=0x7b8044` | `RightHandWeaponDrawHandler`，确认刷新 |
| 卸下 | `frames-rva[2]=0x6ca1ce` | `OnItemEquipped` 清零分支 |

**关键时序**：`Mac_Equip` 节点激活于 `18.155`（tsc 18027362005539），draw handler 的写入在 `18.639`（tsc 18029439021537）——**节点比写入早约 484 ms**。故拔刀路径是「用几秒前写好的类型值选分支，再顺手确认刷新」，不是「draw handler 写完才选择」。

**对投影**：现有形态（派发前写 `iRightHandType=weapon_type`）原理正确，模拟的正是背包装备那一步。v161「写 4 反而不捕获」的最可能原因是写入未在 `hkbVariableValueSet` 落地就被同序列的选择器读走——世界侧不存在此问题（写入早数秒、中间大量正常帧）。下一步验证 `AE32886` 写入到 value set 的可见时点。

**日志提示**：`frames-rva[0]` 恒为 `0xced9dd`（setter 内部返回点），判读调用方一律从 `[1]` 起。

## v170 父图→子图同步探针（2026-12-04；已构建、已部署，待上机）

> 目标：确认引擎的父图→子图变量同步是否落在投影那 3 次 update 的窗口内。[口径](diagnostics/v170-child-sync-probe-20261204/README.md)

- **先排除了三种解释**：写入未落地（`SetGraphVariableInt` 同步直写 values 数组，[v169 静态核实](diagnostics/v169-writer-attribution-20261203/write-path-static.md)）、写错图（投影写的就是私有图的 `variableValueSet`）、索引指向别的变量（私有图与源图共享同一 `hkbBehaviorGraphData`，装载时 `data.get() == &data` 强制校验）。
- **剩下唯一缺口**：`iRightHandType` 在主图是 `var[35]`、在 `weapequip.hkx` 子图是 `var[12]`（19 vs 389 个变量，全部同名变量序号都不同）。两个图之间**没有任何显式映射**——`hkbBehaviorReferenceGenerator` 只有 `behaviorName`、`hkbVariableBindingSet` 只绑节点成员到本图索引、`hkbVariableInfo` 只有 6 字节无映射字段。跨图对应只能靠运行时按名配对，值靠引擎复制，而**这个复制的时机从未被观测**（投影只跑 3 次 update 且 dispatch 前零次；世界持续 60fps）。
- **探针设计**：挂 `hkbBehaviorReferenceGenerator::UpdateSync`（slot 0x19，RVA `0xACCE90`）。子图偏移 `+0x50` 不是猜的——反汇编里该函数有 `48 8B 41 50  mov rax,[rcx+50h]` 紧接 `80 78 42 02  cmp byte [rax+42h],2`（`+0x42` 是 `hkbNode::cloneState`，2 = `kClone`），随后转发进子图。探针读子图自己的 `variableValueSet`，按名查四个词并输出子图侧索引与值。
- **四种判读**：出现 `child-value=4` → 同步到达，投影缺「等待一次同步」；只有 `child-value=0` → 父图当时仍是 0，写入顺序有问题；完全没有该名字行 → 子图不声明该名或不走此同步；`head-mismatch` → 版本不符需重核 RVA。
- **产物**：DLL `7B933384…b713d6`；离线 **10+7+3+2+7+8+5**（新增 `child_sync_probe_policy_test` 5 例）；回退 `dist/v170-child-sync-probe-20261204/CharacterPanel-pre.dll`（v169）。

### v170 判读：探针零输出，shareable 子图不走同步（2026-12-04，[全文](diagnostics/v170-child-sync-probe-20261204/verdict.md)）

**`hkbBehaviorReferenceGenerator::UpdateSync` 只对 `cloneState == kClone(2)` 的子图转发变量。`WeapEquip.hkb` 与 `WeapEquipBFR` 都是 `copy=3`（`kShareable`），从不经过这条路径——它们直接共享值数组，无需复制。探针零事件。**

- 反汇编实证：`0xaccea7  cmp byte [rax+42h], 2` / `0xacceab  jne +0x0B`，非克隆直接跳过转发。
- 本轮装备新增节点 copy 值：`WeapEquip.hkb` 与 `WeapEquipBFR` 均 `copy=3`；`Mac_Equip`/`Weap_Equip_MSG`/`WeapEquipRoot` 为 `copy=1`；`DefaultBlendResetTransition` 为 `copy=2`。
- **重要含义**：此前「父图→子图复制有延迟」的假设对这条路径**不成立**——shareable 子图本就没有延迟，世界侧写一次即全局可见。投影 `captured=0` 的原因需重新框定：投影强制私有化（`nodeTemplateToCloneMap`/`nodeCloneToTemplateMap` 必须与源图不同），私有图不是 shareable，有自己的值数组；而 `weapequip` 在世界侧与源图共值。
- **v171 诊断**：对 child 为 null 与 `copy-state != clone` 各输出一次（固定容量去重、钩子内不分配、单写者自旋锁保护）。上机可判：出现 `copy-state=3 skipped=not-a-clone` → 确认 shareable 路径，转向查 shareable 子图与私有图值数组是否同源；仍零输出 → 该函数本场景不被调用，需换挂载点。
- **产物**：v170 DLL `7B933384…`（零输出）、v171 DLL `2364D66D…bab323`（已部署）；离线 10+7+3+2+7+8+5。

### v172 路径一验证：子图读的是哪份值（2026-12-04，[口径](diagnostics/v172-path-one-check-20261204/README.md)）

**已确认的链条**：`weapequip` 是 shareable 子图（`copy=3`，v171 实测 `copy-state=3 skipped=not-a-clone`）→ 私有图的 `rootGenerator` 就是源图那一个对象（装载校验强制）→ BFR 被 `shared_wrapper()` 显式排除在私有化之外 → `weapequip` 对 `iRightHandType` 只有读绑定（38 处全是 `selectedGeneratorIndex`）。推论：子图的值数组属于源图，投影写的是私有图自己的数组，两者不是同一份。

**但世界侧引擎已在背包期间写入 `iRightHandType 0→4`**（`OnItemEquipped`，`0x66BA85`）。若子图直接读源图那份，它本应已经看到 4。本轮就是要测这个。

- **实现**：`sample_child_values(graph, tag)` 在私有图 activeNodes 里按 vtable 找 BFR，读 `+0x50` 子图指针与其 `variableValueSet`，按名输出四个词。调用点包在 `dispatch` 前后。纯只读。
- **判读**：`before-dispatch` 为 `4` → 投影根本不需要写该变量，去掉写入即可（零风险）；为 `0`/旧值 → 子图读的不是引擎写的那份，路径一失败，转评彻底私有化子图（路径二）；`no-reference-node` → 采样点需移到 dispatch 后。
- **产物**：DLL `1EB84375…bb306d`；离线 10+7+3+2+7+8+5；配置需 `PanelClipProjection=true` 才走到采样点；回退 `dist/v172-path-one-check-20261204/CharacterPanel-pre.dll`（v171）。

### v173 判读：派发前子图尚未激活（2026-12-04，[全文](diagnostics/v172-path-one-check-20261204/verdict.md)）

**路径一的采样点在 dispatch 前后都问不出答案**：`before-dispatch` 活动集 `active=97` 里没有 `WeapEquipBFR`；`after-dispatch` 找到了它（`ref-name='WeapEquipBFR'`，`child` 与 `SELECTOR WALK ... referenced` 完全一致），但子图 `variableValueSet` 仍为空——未激活。同轮投影 `capture-calls=1 single-play=0` → `fallback no-standing-equip-activation`。

`copy-state` 在子图上读出 0，而 v171 的 `UpdateSync` 对同一偏移读出 3，说明 `+0x42` 跨对象类型不是可靠判据，已移除。

**v174**：采样点后移到第一次 `drive_step` 之后（`after-update-1`），那时引用目标已激活；改打印子图 `vtable`、`+0x88` data、`+0xD8` values 原始指针以判定对象类型与值数组。DLL `82F340D2…0d528bc`，已部署。

### v174 判读：缺的是状态机转移，不是变量值（2026-12-04，[全文](diagnostics/v172-path-one-check-20261204/verdict-v174.md)）

**结论：投影 `captured=0` 的根因是 `WeapEquip` 没有让状态机真正进入装备态。** 投影 `currentDefaultState` 全程 0、`bIsInMT` 全程 1；世界侧是 `currentDefaultState 0→10→1`、`bIsInMT 1→0`。子图连值数组都没建立，所以「读哪份值」不是阻塞点。

- **现场**：`before-dispatch active=97` 无 BFR → `after-dispatch` 找到 `WeapEquipBFR` 但 `values=null` → `after-update-1 active=97` BFR 又消失。投影各步 `97→111→97→97→97`，`capture-calls=1 single-play=0`。
- **三条查证**：(1) `currentDefaultState` 从未经 `AE32886` 写入（本轮监听计数 0），是图内写的；(2) `0_master_v3.txt:11607/11609` 把它绑到 `hkbStateMachine::currentStateId`，属 kSet 输出；(3) `8836` 的 `WeapEquip → toState=10` 属于**内层** `MT_Behavior_State`（states=9），外层 `Default_State`（states=68, startStateId=14）才对应 `currentDefaultState`——两个 state 10 不是同一个。
- **机制**：内层 MT 转移发生了（97→111），但外层没走到装备态，子图刚激活即被收回。世界侧 `0→10` 由引擎多帧更新驱动，投影只有 3 次 `drive_step`。
- **修正**：v166「世界不激活 Mac_Equip」已作废；此前追「子图读哪份值」方向偏了。
- **下一步三案**：A 离线查 `Default_State` 装备转移条件后补齐前置变量（推荐，零风险）；B 提高 `Update_Steps` 让状态机自己走完（改动小，有 teardown 风险）；C 直接写 `currentDefaultState=10`（伪造引擎输出，v163 写 `bIsInMT` 被覆盖的教训表明不稳，风险最高）。

### 路径 A 结论：真实装备流程不经事件驱动（2026-12-04，[全文](diagnostics/v175-path-a-20261204/README.md)）

**结论：投影 `dispatch(WeapEquip)` 走 `REL::ID(58377)`，而 2026-10-31 的 E2 探针已判明「真实装备/卸下流程不经 58377 可见的事件驱动」。世界侧是引擎直接写图变量、状态机按变量条件转移。投影走的是一条真实世界不走的入口。**

- **外层 `Default_State` 清单**：`SM root/Root/mg/msg/msg/msg states=68 startStateId=14`（`8697`）；`8836` 的 `WeapEquip→toState=10` 属**内层** `MT_Behavior_State`（`8829`，9 states），两者 state 10 不是同一个。
- **`currentDefaultState` 绑定方向**：完整非去重 dump（12 GB / 6100 万行）里 342 处 `member=currentStateId var[113]` **全部在 `DragonRider_State/mg`**（骑龙机，5 states），无一处绑到外层机；其余用法是 `selectedGeneratorIndex`（读）与 `EXPR[currentDefaultState ...]` 转移条件（读）。它属输出型，显式绑定只落在骑龙机上，外层怎么写无法从 HKX 确定。
- **决定性历史证据**：`independent-behavior-graph.md:2565` —— "**真实装备/卸下流程不经 58377 可见的事件驱动**……引擎代码直接写图变量、状态机按变量条件转移"；`2240` —— "Bool/Int typed setter 调用 E2 零调用，装备态写也不走此路径"；并记着 v52 的 `WeapEquip` 注入能推进候选相位但真实流程不走它。
- **世界侧真实序列**（v169 实测）：`IsEquipping 0→1` / `currentDefaultState 0→10` / `bIsInMT 1→0` / `iRightHandEquipped 0→4` / `bAttached 0→1` / `IsAttackReady 0→1` / `currentDefaultState 10→1` / `IsEquipping 1→0` —— 全是变量写入 + 状态机按条件自行转移。投影只写 10 个 `Input_Names`，缺这一整套域变量（`IsEquipping`、`bAttached`、`IsAttackReady`、`bVoiceReady` 从不写；`bIsInMT` 写 0 被覆盖回 1）。
- **A 的答案**：不要在 `WeapEquip` 事件路径上补条件，那条路径本身不是世界侧走的路；正确复刻对象是「变量序列 → 状态机按条件转移」。但 `bIsInMT`/`currentDefaultState` 是输出型，写它们无效（v163 已证），所以下一步先做离线分类：把世界侧 8 个变化变量按 `FLAG_OUTPUT` 分成输入型/输出型，再定投影该写哪几个。仍是零运行风险。

## 装备选名环节调查：结案快照（2026-12-01，v143–v150）

> 本节是"面板内查装备动作名"这条调查线的收官记录。结论与证据链如下，后续会话直接引用，不必重开。

### 问题

面板预览需要知道"给定武器类型，原角色行为图会选哪个装备 clip"，拿这个名去 OAR 求值得到与世界一致的替换。v138 之前用策略表猜名（对钉锤是错的 `1HM_EquipMace`）。

### 结论：选名没有独立环节，只存在于图运行中

选名的完整链条（全部有静态反汇编 + 运行时实证）：

| 环节 | 状态 | 证据 |
| --- | --- | --- |
| ① 变量绑定（`iRightHandType` 写变量表） | **活**（引擎持续写） | v149 明细行 `value=` 跟随换装 4→3→2（钉锤→斧→匕首） |
| ② 绑定写入选名成员（`selectedGeneratorIndex`/`startStateId`） | **从未发生**（在从不步进的图上） | v149：SM `currentStateID`/`+0x102` 恒 0，MSG `selected` 恒 0，而 `value=` 在变 |
| ③ Update 按索引选节点 | 只在图步进时发生 | `hkbStateMachine::Update`=`0xAD82C0` 反汇编：读已存 `+0x102`（`shr 1` 去脏位）→ `states[index]` → 递归；无解算逻辑 |
| ④ 读名字 | 纯字段读取 | `hkbClipGenerator::animationName`=`+0x48`；`PreviewClip` 同偏移伪造载体佐证 |

**"绑定在 Activate 时灌值"假设被证伪**；"存在可截获/可调用的选名查询函数"被证伪（`+0x58` 全 Havok 区唯一 32 位直接写是构造器 `0xA83897`；`0xADF120` 只写不算；MSG/SM 选名例程均与图运行态纠缠）。**选名 = 图运行的副作用**，截获点只有图步进本身或其结果。

### 静态基线（反汇编确认，供后续引用）

- `hkbStateMachine` 真实 vtable = **`0x1964250`**（运行时 `0x7ff76d974250` ASLR 对上）；`Offsets_VTABLE.h` 里的值**不是地址**（clip 头 `0x17a5bd8` → 实测 `0x1963E78`），是重定位 ID 量级的相对值。
- `hkbStateMachine::Update` = `0xAD82C0`，**冷热代码拆分**（`.pdata` 仅 41 字节，实体跨段）——只按 `.pdata` 边界的反汇编必然截断。
- `+0x102` = state 索引（bit0 脏标志）；`+0x80` = `currentStateID`；写入点 `0xADF120` `mov [rcx+0x80], edx`（stateId 由参数传入）。
- 该镜像 **RTTI 不可用**（TypeDescriptor 存在但 0 引用），vtable 定位只能靠运行时读。
- 运行时选择器真名：`WeapRightReplace_ForceEquipMSG` / `Weap_Equip_MSG` / `WeapForceEquip_LocomotionMSG`（msg，var=12，count=13）+ `WeapUnequipTypeBehavior`（sm，var=35）——与 dump 模板名不同。

### 面板拿准确名的两条路（后续工作）

1. **克隆图驱动（正解）**：面板查询时在克隆图上写 `iRightHandType` + 跑一次 `EngineUpdateWrapper`/`GenerationEntry`（`IndependentGraph=inject` 已验证的全部机制），从克隆 activeNodes 读选中的 clip 名。与引擎完全同源。
2. **世界激活记录（旁证）**：`ClipActivateWatch`（v145，INI `[Experiment] ClipActivateWatch`）挂在 `hkbClipGenerator::Activate`（vtable slot 04 = RVA `0xACD750`，ID 59252），记录世界图真实激活的 clip 名。相位方向判别已修到词级（`stem.contains("unequip")`——"equip" 永不包含 "unequip"）。

### 本线已关闭的缺陷（8 轮）

| 轮 | 缺陷 |
| --- | --- |
| v138a | 绑定方向筛反（dump `type=0`=kGet，代码只收 kSet） |
| v138b/c/d | 装备子树在 `hkbBehaviorReferenceGenerator` 引用里；modgen 当叶子截断 |
| v138e | 每节点 ~5 次 VirtualQuery → 进存档卡死 |
| v138f | 预算耗尽 + 选择器触顶 + 种子 78219 → 切钉锤崩溃 |
| v139 | 自加的子图名白名单挡掉装备子图 |
| v140/v141 | `activeNodes` 无子图 → BFR `+0x50` 路线（布局经 C-G5-TRANS v5 审计） |
| v142 | `Max_Linked_Graphs=16` 挤掉已接受的 WeapEquipBFR → v143 放开到 64，**钉锤 equip 关闭**（用户目视确认） |
| v147–v150 | 观测侧相位过滤两轮子串陷阱（"unequip" ⊃ "equip"；`Mac_Unequip` 的 `un` 在词中） |

当前部署 **v150**（`747D251C…`，INI `ClipActivateWatch=true` + `DetailedAnimationTrace=true`），离线测试 3+7+10 全过。v150 待验项：`adopt=true` 清零。
