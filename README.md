# CharacterPanel

`feature/panel-rendering` 从 `02bd883` 分出。保留独立棚灯和取景，优先对齐世界角色的皮肤、头发、透明材质与着色效果。详见[渲染验证](docs/scene-graph.md#render-parity)。

本分支使用第三人称场景树副本，只循环播放基础 `MT_Idle.hkx`。换装刷新武器和鞘的挂载，不切换动作。物理和表情尚未接入。

[待机与挂载](docs/animation.md) · [上机检查](docs/testing.md) · [构建与验证](docs/build.md)

## 使用与构建

在 VS 2026 的 x64 开发环境中设置 `VCPKG_ROOT`，使用支持该生成器的 CMake。详见[构建与验证](docs/build.md)。

```powershell
git submodule update --init --recursive
cmake --preset Release
cmake --build --preset Release
```

将 `CharacterPanel.dll` 与 [INI](config/CharacterPanel.ini) 放入模组的 `SKSE/Plugins`。面板内 F7 重捕获，F8 切换展示。配置只保留 IED 显示和诊断日志。更改后重启。

主线动作研究及历史测试按 [归档](docs/README.md#archive) 查阅。清理前的源码、工具和配置保存在提交 `a02331e`。
