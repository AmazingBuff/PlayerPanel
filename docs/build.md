# 构建与验证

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
3. 安装到模组的 `SKSE/Plugins`。升级时先保留已有 INI。每次切换配置后重启，按启动日志确认实际设置。默认投影关闭，不能替代[投影基线配置](diagnostics/game-tests-20261214/profiles/02-panel.ini)。
4. [v238 复测](diagnostics/v238-unequip-staff-torch/README.md)记录单独测试包身份。不要用旧 ZIP 名称、旧构建成功或空错误计数代替本轮验收。

<a id="fixed-base-index-verification"></a>
<a id="v67-g5e1-liveness-2026-11-03"></a>

## 离线检查

在 x64 开发者 PowerShell 中从根目录运行。以下为不依赖游戏的代表用例。断言必须启用。

```powershell
New-Item -ItemType Directory -Force -Path build/checks | Out-Null
foreach ($name in 'animation_repair','animation_controller','panel_clip_projection','ied_condition_adapter','base_animation_cache') {
    cl.exe /nologo /std:c++latest /EHsc /W4 /WX /utf-8 /Isrc "/Fobuild/checks/$name.obj" "/Febuild/checks/$name.exe" "tests/${name}_test.cpp"
    if ($LASTEXITCODE) { throw "编译失败 $name" }
    & "./build/checks/$name.exe"
    if ($LASTEXITCODE) { throw "断言失败 $name" }
}
```

校准与配对测试使用 Python 3，逐个运行 `tools/*_test.py`。完整编译记录与旧散列按[归档基线](history.md)查阅。工具链警告与运行时异常分别记录。
