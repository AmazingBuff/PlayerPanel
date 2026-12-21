# DAC 临时效果与恢复

原生 DAC 对真实来源 Actor 施加受控标记。只有当前会话的有效动作才允许消费注释。预览无法恢复的规则应拒绝整个事件。下列限制与签名来自已核验版本，旧数据和验证命令见[原始记录](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/dac.md)。

## Architecture and lifecycle ordering

Each `SceneGraph` owns a `dac::Session`. A coordinator keeps weak registrations; queued UI tasks retain their own shared task state, so display retirement cannot silently lose an entry snapshot.

1. The private DAC InventoryMenu sink marks the menu open and captures each registered Actor's controlled effects once. Records created while open capture on their first valid UI-task initialization, before any preview dispatch. DAC metadata is read at this later boundary, after all plugins' DataLoaded handlers have finished; `TomlLoaded=false` means wait, rather than a permanent identity failure.
2. Accepted HKX annotations enqueue native processing through SKSE's `AddUITask` queue. Menu/world epochs and animation request generation are checked before dispatch and immediately before mutation. Appearance-only refresh adopts the new request generation without rewinding accepted playback; old queued requests remain stale.
3. Each whole event is preflighted against all native-loaded rules with that tag. A supported event calls only DAC's `ProcessEvent`, with the real Actor as holder. Its PC/NPC wrappers are excluded because they also call the original Actor graph sinks. The instant caster's prior dual-casting flag is restored after the call.
4. Native effect signatures are observed on valid UI tasks. Actual visible effect changes increment a revision used by animation's interrupt/loop queries and pending-choice checks. A completed function call does not prove that a paused engine has activated the effects; later observation remains authoritative. No virtual expiration clock is used.
5. On the actual InventoryMenu close callback, the coordinator first closes the menu epoch, rejects queued events, then synchronously closes each transaction and restores it before returning. It does not wait for a later render poll. Engine callbacks run outside bookkeeping locks. [SKSE's UI queue](https://github.com/ianpatt/skse64/blob/master/skse64/Hooks_UI.cpp) runs `AddUITask` delegates after the original UI command/event processing in the same `UIManager::ProcessCommands` invocation. A close event therefore invalidates epochs/restores before previously queued UI work is considered; the queue continues with paused UI.
6. PreLoadGame/NewGame invalidate world/menu epochs and discard old-world snapshots before CharacterManager releases previews. They never restore old values onto a newly loaded Actor with the same form ID. Actor handles also prevent form-ID reuse from identifying a different live source.

Recapture, appearance/equipment changes, source graph replacement and temporary display hiding do not recapture or close the DAC transaction. They still update animation requests and pose-node mappings. Actor deletion/record retirement invalidates future events; a retained cleanup task restores only while the original world and Actor handle remain valid.

## Event tag matching

`event_scope` and `smooth_idle_goal` share [event_matches](../src/animation/dac/event_match.h): equal lengths plus the same MSVC `_strnicmp` comparison used by the pinned `BSFixedString` string-view operator. The actual `Smooth_Loop` annotation therefore matches native rules named `Smooth_loop`. Matching remains whole-tag, so `Smooth_Loop_off` is distinct. No annotation payload or native rule is lowercased or rewritten; `dispatch_now` in [session.cpp](../src/animation/dac/session.cpp) passes the original spelling to `native_dispatch`.

Every case variant of a matching rule enters the existing whole-event loop. Any rejection, non-entry spell/cost or unrelated keyword collision still prevents the entire native call; touched groups, snapshots, menu/world/request guards and restoration are unchanged. Case-insensitive matching must not be applied only to an allowlist while leaving unsafe aliases invisible.

The [two focused cases](../tests/dac_event_match_test.cpp), `mixed_case_annotation_matches_native_rule` and `loop_off_event_remains_distinct`, call the production comparator with assertions enabled. The old exact string comparison rejects the first pair. These tests cover the matching boundary only: preservation of whole-event rejection and original dispatch spelling is source-reviewed, not an offline execution of Actor preflight or native DAC. From an MSVC x64 developer prompt using toolset 14.44, at the repository root:

```powershell
New-Item -ItemType Directory -Force build/investigation-20261022 | Out-Null
cl /nologo /std:c++latest /EHsc /W4 /WX /I src tests/dac_event_match_test.cpp /Fobuild/investigation-20261022/dac_event_match_test.obj /Febuild/investigation-20261022/dac_event_match_test.exe
./build/investigation-20261022/dac_event_match_test.exe
```

No test framework, CMake target or runtime dependency is added. Game verification must show the original mixed-case event in `native call completed`, an observed marker revision and a subsequent actual Loop selection. The [axe pose/projection probe](animation.md#world) separately investigates the immediate equip size report; the matching fix is not evidence of a visual correction.

## Original binary compatibility and provenance

Runtime support is for the user's untouched original `loki_DynamicAnimationCasting.dll` from **Dynamic Animation Casting NG Plus 3.2.4**. Its embedded PE FileVersion/ProductVersion is **3.2.3**. The package label and embedded version are distinct; no source commit is inferred from either.

| Item | Original package identity |
| --- | --- |
| Archive | `Dynamic Animation Casting NG Plus-73293-3-2-4-1686888583.zip` |
| Archive SHA-256 | `668c6e0b7eb63e51b21077ab60db8c011671a1077858ecfd94782551fbe3be5a` |
| DLL | `loki_DynamicAnimationCasting.dll`, 1,676,800 bytes |
| DLL SHA-256 | `86fbe560e425ae61721194a79874ada5a9f1b5bad31509f4a0e6c8ce07db964a` |
| Matching PDB | 34,107,392 bytes, SHA-256 `448f269bd9e76f166043dcabea778edbe5629bd6a1dceee8688bb2effb470b9e` |
| PE timestamp / image size | `0x648BDAC4` / `0x19E000` |
| DLL RSDS and PDB GUID / age | `{F32C3083-CFB0-4B85-A0AE-FD8F7E09F9E7}` / 3 |
| DAC-only ProcessEvent RVA | `0x61FA0` |
| loaded CastTriggers / TomlLoaded RVA | `0x17A780` / `0x182A80` |
| LoadTomls / native Invoke RVA | `0x61370` / `0x82A00` |
| CastTrigger / WeaponTrigger size | 232 / 40 bytes |

`native_profile.h` contains the generated original module name, entry prefixes, field offsets and identity. Runtime matching requires the exact PE/CodeView identity, handler/LoadTomls prefixes and bounded native vector layout. A version label alone admits no other build. The original PDB confirms the fields; disassembly shows the handler iterating its vector with stride `0xE8`, calling native Invoke and returning directly. PC/NPC wrappers (`0x62170`/`0x621C0`) additionally forward to saved original Actor handlers and are never used for preview dispatch.

This binary lacks the later source's `isSprinting` field. Its small spell/custom arrays are 24 bytes: allocator at offset 0, count base at 16, inline/heap storage at 8, allocator capacity in bits 0–30 and local flag in bit 31. These measured layouts match the pinned SDK's read-only array access used by the adapter. No native rule pointer is stored as snapshot state.

Missing or mismatched original DAC disables native phase events with one diagnostic; detached preview playback remains available. Users keep their original DAC installation untouched and replace only CharacterPanel.dll. The plugin is not renamed, patched, rebuilt or deployed by this project.

## Controlled scope and restoration

Supported native-loaded rules use literal spells, self-targeting, zero resources/cooldown and chance one. Dynamic/custom spells, external targets, weapon/hand-node casts, replacement-casting globals and non-restorable spell records reject the whole preview event, even when another matching rule is supported. Native conditions are never reimplemented or weakened.

Loaded Spell/Ability records and their MGEFs must be self-targeted constant/ability or FireAndForget markers, with no effect conditions, nonzero spell cost, hostile/counter-dispel behavior or area/projectile/explosion/associated-form gameplay. Script archetypes and zero-magnitude ValueModifier/PeakValueModifier effects also require a script-free contributing MGEF definition, checked before dispatch. Native casting owns constant presence, instant-off behavior, keyword dispelling and any paused activation timing. The supplied Smooth source asset fits the static subset; winning game overrides and native-loaded acceptance still require a game log.

### Marker script attachment preflight

`restorable_spell` shares the same definition check between native rule copying and keyword-collision entry scope. For each MGEF, `GetFile()` selects its last contributing plugin; `GetFile(0)` would incorrectly inspect only the original source. An independent read-only stream opens that file's SDK path/name. A small scanner reads standard top-level MGEF groups and VMAD metadata only. The SDK's `GetRuntimeFormID` maps raw record IDs through the contributing file's masters and full/light plugin indices; matching local-ID suffixes alone is insufficient. No engine file cursor or Papyrus instance is borrowed.

The result is explicitly `clear`, `attached` or `unavailable`. A bounded, valid MGEF payload with no VMAD is clear. Supported VMAD is version 5, object format 1 or 2: a six-byte header with script count zero is clear, and a positive script count is attached. Other versions/formats or extra empty payload data are unavailable. An attached or unavailable definition rejects the entire matching event, including when another rule for that event is supported. Missing owners/dynamic forms, inaccessible files, missing records, malformed boundaries, deleted/ignored records and compressed target MGEFs are unavailable with a rejection reason. Compression is deliberately unsupported; skipping a compressed definition would not prove script absence.

Successful classifications are cached by runtime MGEF ID and contributing `TESFile` identity on the existing UI-task path. Unavailable results are not cached as clear. Source definitions and load order are assumed stable during the process. The cache never reuses an original plugin's classification for an overriding file. Runtime definition edits by other plugins are outside this check.

`TESForm::HasVMAD()` only compares a VM object handle with the empty handle. It neither reads the VMAD subrecord nor proves an attached script or even why a handle exists. It is not called for preflight or reported as script evidence. Running-script enumeration is also insufficient because a definition may attach scripts before any effect/script instance exists. The original Smooth asset has 19 SPEL and 19 MGEF records, no VMAD and no compression; these offline source facts do not describe the game's winning overrides.

The entry scope includes supported literal spells and existing restorable spell groups that share incoming dispel keywords. Before every event, collisions with newly active unrelated/non-entry groups are rejected. Touched scope includes keyword-affected groups, not only the event's literal spells.

Snapshots contain values: source spell/effect/index, caster handle, source item ID, casting source, inactive/dual flags, magnitude, duration and elapsed time. They contain no saved `ActiveEffect*`, Papyrus instance state or script side effects. Close compares controlled groups with the entry values, leaves identical groups intact, dispels changed groups using `MagicTarget::DispelEffect` outside the effect-list visitor, and recreates baseline effects using `MagicTarget::AddTarget` plus a bounded post-creation modifier. Unrelated effects and current equipment remain outside the transaction. `restore ... result=matched` proves only the compared controlled effect values, not arbitrary side-effect restoration.

The pinned SDK declares `IPostCreationModification`'s destructor without defining a linkable implementation. The adapter uses a local borrowed MSVC mirror of its documented destructor/ModifyActiveEffect vtable slots for synchronous AddTarget; it does not guess an engine destructor address. Callback invocation and AddTarget results are checked, then the actual logical effect list is compared. A `MISMATCH` log is a restoration failure, not success. Dispelled entries are treated as logically removed. Exact paused engine cleanup and callback timing still require runtime verification.

## Dependencies and offline inspection

The root project retains one CharacterPanel Release target/preset and its existing CommonLib/SKSE dependencies. There is no DAC build target, source fetch/patch route or tomlplusplus requirement. Runtime only needs the supported original DAC installation; PDBs, Python and LLVM tools are maintenance-time inputs, not runtime dependencies.

Maintainers can inspect read-only original files with the Python standard library and existing LLVM readers. From the repository root:

```powershell
python src/animation/dac/inspect_binary.py --dll "<original-folder>/loki_DynamicAnimationCasting.dll" --pdb "<original-folder>/loki_DynamicAnimationCasting.pdb" --header src/animation/dac/native_profile.h --evidence build/dac-stock-validation/inspection
cmake --preset Release
cmake --build --preset Release
```

The inspector checks PDB GUID/age against DLL RSDS before emitting a profile. It records original DLL/PDB hashes, module name, package label, embedded-version label, field lists, publics and raw/wrapper disassembly. Its supplied defaults are package NG Plus 3.2.4 and embedded version 3.2.3; `--package-label`/`--embedded-version` make alternate maintenance input labels explicit. It never certifies a source revision. Output paths cannot overwrite either input.

Only original bytes and paired symbols establish compatibility. A maintainer must review the native entry/call path and reader layouts before adopting a different artifact. The tool never compiles, patches, loads, installs or deploys DAC. The unnecessary construction helpers and generated reference output were removed; prior immutable task records remain historical evidence only.

<a id="smooth-moveset-compatibility-boundary"></a>

## Smooth 与实测

只按受支持动作包的 Smooth_loop 规则走原生处理。替换文件、效果状态和最终画面分开核对。查询排除已驱散实例，保留相同效果中仍有效的实例。查看 DAC OBSERVED、OAR CORRECTION、实际 Start/Loop 接受序列及关包 DAC restore。signature 变化优先时，缺少单独 correction-change 行不能判定修正失败。

| [日志](log-index.tsv) | 实际观察 | 判断边界 |
| --- | --- | --- |
| L133 | 关闭候选姿态后出现 36 次边界，双手武器等有起手重复。同一标记组合下不同武器可分别选 Loop 和 Start | `DisplayPose=true` 会提前返回，跳过面板 OAR 播放器。仅靠优先级或标记不能解释差异 |
| L162 | 世界 722 行旧 `phase` 均为 unknown。按 `markers` 十六进制末三位重算，仅 801 有 24 行，801 与 802 共存 401 行，仅 802 为 0 行，两者皆无 297 行 | 世界可在标记共存时进入 Loop。不能据此给玩家额外派发清除效果 |
| L136–137 | v128 的 8 个可判定请求都从 Start 到 Loop，26 次观察没有单独的 correction-change。v130 有 `OAR CORRECTION` 记录 | 改善有样本，单一原因未证 |
| L001、L132、L183 | r4、G6 第三轮、v237 的恢复匹配分别有 5、9、4 次 | 只覆盖纳入的受控效果。中断重入、自定义规则、依赖缺失和其他模组组合仍需复测 |

如需单独复核世界标记，`WorldPhaseProbe` 默认关闭。开启后不开面板，收刀站立至少 5 秒，拔刀站立至少 15 秒，走动 5 秒后停 10 秒，再做两轮收拔。每 250 ms 至多一行，核对原始标记与录像，不能把相位标签当成实际绑定。按[新增探针条例](testing.md#probe-isolation)隔离。

[会话](../src/animation/dac/session.cpp) · [原生边界](../src/animation/dac/native.cpp) · [脚本附件检查](../src/animation/dac/script_attachment.cpp) · [许可](../src/animation/dac/MIT-DAC.txt)
