# CharacterPanel

本分支使用第三人称场景树副本，只循环播放待机动作。面板在主体层与左臂层的每个循环边界向 OAR 重新求值条件、优先级和变体，而不是读取来源角色图中已经激活的 clip。无火把时查询 `MT_Idle`；纯左手火把按 `TOR_Idle` replacement → `MT_Idle` replacement → 基础 `TOR_Idle` 选取；右手单手武器配左火把时使用 `1hm_idle` 主体与 `Tor_1HMPose` 左臂层；右手法杖配左火把时使用 `StaffRight_Idle`/`Staff_Idle`/`StaffLeft_Idle` 主体与 `TOR_Idle` 左臂层。其他右手类型配火把时安全回退 `MT_Idle`，不抬左臂。

主体与左臂分别计时，资源身份改变时异步加载并以 0.3 秒短弧混合；卸下火把会清除左臂层并让主体重新覆盖左臂骨骼。加载失败或两秒超时按有限回退链继续。OAR 查询只允许经过 PE/PDB、入口前缀和查询 RVAs 校验的 3.1.6 或 3.2.1；其他版本会关闭查询并回退基础动作。面板内 `IdleTime` 是 `panel-session` 计时，首次打开从 0 开始，UI 暂停时仍按面板帧累计，不读取来源角色的世界内部计时。

换装按待机上下文和所选资源刷新武器、鞘与动作，不播放装备过渡。物理和表情尚未接入。离线验证包含七项独立测试，其中 `oar_query_logic_test` 覆盖 profile 守卫与条件/变体策略，`pose_layer_test` 覆盖左臂遮罩、合成与混合。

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
