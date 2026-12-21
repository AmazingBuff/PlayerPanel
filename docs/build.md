# 构建、验证与维护

<a id="dependencies-and-checkout"></a>

## 环境

Windows x64，Visual Studio 2026 的 C++ 桌面工具和 Windows SDK。使用支持 `Visual Studio 18 2026` 的 CMake，例如 VS 随附版本。`VCPKG_ROOT` 指向含 `scripts/buildsystems/vcpkg.cmake` 的 vcpkg 根目录。依赖与 triplet 分别见 [vcpkg.json](../vcpkg.json) 和 [Release 预设](../CMakePresets.json)。切换生成器时使用独立构建目录，避免混用缓存。运行时诊断以 AE 1.6.1170 为限。

```powershell
git submodule update --init --recursive
git submodule status
cmake --preset Release
cmake --build --preset Release
```

使用仓库锁定的 CommonLibSSE 子模块。预设使用 `x64-windows-static-md` 与动态 CRT。若已有完整兼容的依赖目录，可在配置时传入 `-DVCPKG_MANIFEST_INSTALL=OFF` 与 `-DVCPKG_INSTALLED_DIR=<绝对路径>`。缺包时仍须正常安装依赖。

## 交付与复测

1. 在 [CMakeLists.txt](../CMakeLists.txt) 的 `PLUGIN_SOURCES` 显式登记源文件。更改标签、提交或子模块后重新配置，按需指定 `-DCHARACTER_PANEL_BUILD_LABEL=...`。配置时生成 `build/src/plugin.h`，构建时嵌入着色器。
2. 保留 `build/Release/CharacterPanel.dll` 与同次 PDB。核对 DLL 内构建串、启动日志 `SCENEGRAPH BUILD`、运行时版本以及 DLL、INI 的 SHA-256。脏树构建不会被后续提交重新标记。
3. 安装到模组的 `SKSE/Plugins`。升级时先保留已有 INI。每次切换配置后重启，按启动日志确认实际设置。默认投影关闭，不能替代[投影基线配置](../config/test-profiles/02-panel.ini)。
4. [v238 复测](testing.md#v238)记录单独测试包身份。不要用旧 ZIP 名称、旧构建成功或空错误计数代替本轮验收。

<a id="fixed-base-index-verification"></a>
<a id="v67-g5e1-liveness-2026-11-03"></a>

## 离线检查

在 MSVC x64 开发者 PowerShell 中从仓库根目录运行。以下命令执行独立 C++ 测试和 Python 配对、精度测试。保持断言启用。

```powershell
New-Item -ItemType Directory -Force -Path build/checks | Out-Null
$cases = Get-ChildItem tests -File -Filter '*_test.cpp' | Where-Object Name -ne 'snapshot_transform_test.cpp'
if (-not $cases) { throw '没有找到独立测试' }
foreach ($case in $cases) {
    $name = $case.BaseName
    cl.exe /nologo /std:c++latest /EHsc /W4 /WX /utf-8 /Isrc "/Fobuild/checks/$name.obj" "/Febuild/checks/$name.exe" $case.FullName
    if ($LASTEXITCODE) { throw "编译失败 $name" }
    & "./build/checks/$name.exe"
    if ($LASTEXITCODE) { throw "断言失败 $name" }
}
foreach ($test in Get-ChildItem tools -File -Filter '*_test.py') {
    python -I -X utf8 -B $test.FullName
    if ($LASTEXITCODE) { throw "测试失败 $($test.Name)" }
}
```

[场景快照集成测试](../tests/snapshot_transform_test.cpp)单独构建。沿用插件的编译定义、生成的 plugin.h、预编译头和 CommonLibSSE 依赖，链接 event_clock、d3d11_util 与对应的 D3D 库。测试通过 WARP 创建设备，覆盖场景变换、OAR、透明绘制与渲染状态恢复。

装卸和火把的历史修复用例并入 [torch_shield_policy](../tests/torch_shield_policy_test.cpp)。行为图按显示、候选、域同步、观察和姿态分组。探针分别检查[采样窗口和参数](../tests/probe_liveness_test.cpp)、[姿态比较](../tests/probe_pose_test.cpp)与[世界时间线](../tests/source_timeline_test.cpp)。旧版测试与工具可用 `git archive --format=zip --output=build/tests-tools-b973dc2.zip b973dc2 tests tools` 提取。

<a id="maintenance"></a>

## 维护入口

| 现象 | 先查 | 核对 |
| --- | --- | --- |
| 配置不生效、版本混用 | [启动顺序](../src/main.cpp) · [构建环境](#dependencies-and-checkout) | SCENEGRAPH BUILD、DLL/PDB、实际 INI、开关与安装状态 |
| 换装漏掉或重播 | [装备快照](../src/character/equipment_state.cpp) · [控制器](../src/animation/controller.cpp) | 来源代次、请求号、接受号、新旧双手、当前段和目标待机 |
| 私有图不返回基名 | [投影](../src/animation/behavior_graph/panel_clip_projection.cpp) | 预置与采集分开。读 dispatch、选中链、playback、source-control 和最终 outcome |
| 基名正确但动作不符 | [OAR](oar-hooks.md) · [DAC](dac.md) | 条件拒绝、实际绑定、速度、局部时间、注释与恢复 |
| 模型错位或消失 | [场景树](scene-graph.md) | 模型身份、父节点、手位、可见性、局部变换和最终提交 |
| 崩溃 | [隔离步骤](testing.md#probe-isolation) | 先保存日志、同次构建和异常签名，功能与稳定性分开 |

### 修改边界

- 观察状态与显示状态分开。只修改副本及允许的临时效果，回调不能使用过期请求、跨代指针或失效 Actor。
- 热路径不要引入无界日志或每帧重查全集。只对明确版本和组件布局使用适配器。版本不符应安全跳过。
- 进程内组合键使用 [hash_combine](../src/base/def.h) 和由 Plugin_Author 推导的 Amazing_Hash，逐字段按固定顺序组合。持久证据用文件 SHA-256 或 Git 对象，不能拿指针或进程键跨会话比较。
- 更改接口同步源清单、测试和当前文档。历史复现用[旧版本](README.md#archive)，原始日志和冻结数据不做换行转换。
