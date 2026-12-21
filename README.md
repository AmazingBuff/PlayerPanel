# CharacterPanel

PlayerPanel 是 Skyrim 的 SKSE 背包角色预览插件。默认使用第三人称场景树副本，面板自行控制动作顺序，OAR 选择替换，DAC 在受限范围内暂时管理来源角色的相位效果。当前预览不创建第二个 Actor。

**[文档导航](docs/README.md) · [按功能查结果](docs/README.md#results) · [v238 上机检查](docs/testing.md#v238)**

## 使用与构建

在 VS 2026 的 x64 开发环境中设置 `VCPKG_ROOT`，使用支持该生成器的 CMake。详见[构建与验证](docs/build.md)。

```powershell
git submodule update --init --recursive
cmake --preset Release
cmake --build --preset Release
```

将 `CharacterPanel.dll` 与 [INI](config/CharacterPanel.ini) 放入模组的 `SKSE/Plugins`，升级保留已有配置。更改配置后重启。面板内 F7 重捕获，面板外仅在启用时启动 20 秒世界时间线。F8 切换展示，F9 保留游戏读档功能。

## 当前边界

- 实验投影在样例 INI 中默认关闭。[v237](docs/animation.md#retained-left) 的投影实测仅覆盖部分组合。v238 修正收鞘查询、IED 初始化和火把混合，已上机（2026-12-19）；[v239](docs/diagnostics/v239-left-spell-arm-layer/README.md) 补左手法术/卷轴 `MLh_Idle` 左臂层，实机反馈仍有多项待处理。
- [动作编排方案](docs/native-animation-query-feasibility.md)按每段意图验收。原生查询替代投影尚未在游戏内验证。
- 已装载候选图和普通副本各有保留成本。历史关包崩溃尚未排除探针因素，日常回归关闭两项全局记录器。详见[隔离条例](docs/testing.md#probe-isolation)。

[产品需求](docs/player-panel-prd.md) · [维护入口](docs/build.md#maintenance) · [原始证据恢复](docs/README.md#archive) · [变更历史](CHANGELOG.md)
