# CharacterPanel

`feature/panel-rendering` 从 `02bd883` 分出。保留独立棚灯和取景，优先对齐世界角色的皮肤、头发、透明材质与着色效果。详见[渲染验证](docs/scene-graph.md#render-parity)。

本分支使用第三人称场景树副本，只循环播放待机动作。面板在每个循环边界向 OAR 重新求值条件、优先级和变体，而不是读取来源角色图中已经激活的 clip。无火把时查询 `MT_Idle`。只要左手有火把，面板就固定按“右手为空、左手火把、武器收鞘”处理，实际右手武器或法杖只背挂，不参与待机动作决策；此时主体查询 OAR `MT_Idle`（无替换则回退基础 `MT_Idle`），左臂单独查询 OAR `TOR_Idle`（无替换则回退基础 `TOR_Idle`），只把 `TOR_Idle` 的左臂轨道覆盖到主体上。

主体与左臂各自计时并在每个循环边界重查，资源身份改变时异步加载并以 0.3 秒短弧混合。纯火把的两次查询都使用线程局部的右手空装备覆盖和 `WeaponDrawn=false`，不会修改来源角色或世界侧 OAR 求值。加载失败或两秒超时按有限回退链继续；左臂回退到基础 `TOR_Idle`，耗尽后安全丢弃左臂而不把整身切换为 `TOR_Idle`。OAR 查询只允许经过 PE/PDB、入口前缀和查询 RVAs 校验的 3.1.6 或 3.2.1；其他版本会关闭查询并回退基础动作。面板内 `IdleTime` 是 `panel-session` 计时，首次打开从 0 开始，UI 暂停时仍按面板帧累计，不读取来源角色的世界内部计时；纯火把时忽略真实右手法杖/施法信号。

换装按待机上下文和所选资源刷新武器、鞘与动作，不播放装备过渡；纯火把期间更换右手装备只刷新挂载，不改变动作或播放时间。物理和表情尚未接入。离线验证包含七项独立测试，其中 `oar_query_logic_test` 覆盖 profile 守卫、右手空覆盖与条件/变体策略。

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
