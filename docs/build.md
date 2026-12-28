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
3. 安装到模组的 `SKSE/Plugins`。升级时先保留已有 INI。每次切换配置后重启，按启动日志确认实际设置。本分支只读取 IED 显示和诊断日志设置，按[待机检查](testing.md)复测。

## 离线检查

在 MSVC x64 开发者 PowerShell 中从仓库根目录运行。以下命令执行独立 C++ 测试。保持断言启用。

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
```

[场景快照集成测试](../tests/snapshot_transform_test.cpp)单独构建。沿用插件的编译定义、生成的 plugin.h、预编译头和 CommonLibSSE 依赖，链接 d3d11_util 与对应的 D3D 库。测试通过 WARP 创建设备，覆盖场景变换、待机加载器、透明绘制与渲染状态恢复。

旧动作模块与配套工具可从 `a02331e` 查阅。

<a id="maintenance"></a>

### 修改边界

- 观察状态与显示状态分开。只修改副本及允许的临时效果，回调不能使用过期请求、跨代指针或失效 Actor。
- 热路径不要引入无界日志或每帧重查全集。只对明确版本和组件布局使用适配器。版本不符应安全跳过。
- 进程内组合键使用 [hash_combine](../src/base/def.h) 和由 Plugin_Author 推导的 Amazing_Hash，逐字段按固定顺序组合。持久证据用文件 SHA-256 或 Git 对象，不能拿指针或进程键跨会话比较。
- 更改接口同步源清单、测试和当前文档。历史复现用[旧版本](README.md#archive)，原始日志和冻结数据不做换行转换。
