# PlayerPanel 上机测试任务归档

**2026-12-14 · Skyrim AE 1.6.1170 · v234 · 待上机**

共 7 组 27 项。用 [Markdown 清单](CHECKLIST.md) 逐项核对，或把 [交互清单](CHECKLIST.html) 下载到本地，用浏览器打开、填写并导出 TXT。导出的结果与每轮的日志另存，归档保留空白清单。

## 测试顺序

若仍保留原 v232，先做 00 稳定性复测。时间有限时优先做 01、02、04。v234 已包含 v233 的时钟记录及 v233b 的弩挂点改动。

| 组别 | 配置 | 验证目标 |
| --- | --- | --- |
| 00 | 原 v232 配置，见[崩溃隔离条例](../world-staff-crossbow-20261213/README.md#probe-isolation) | Scrap 在场时关包后是否崩溃。仅有 v234 时单独记为新版本复测 |
| 01 | [01-world.ini](profiles/01-world.ini) | 面板外 F7 采集世界侧弩动画。核对第三人称项目名 |
| 02 | [02-panel.ini](profiles/02-panel.ini) | 面板动作基线、弩换手、卸装方向和最终 OAR 绑定 |
| 03 | [03-loaded.ini](profiles/03-loaded.ini) | 首次开包执行候选图初始化，观察启动成本和稳定性 |
| 04 | [04-shadow.ini](profiles/04-shadow.ini) | 与 03 仅相差 `DisplayShadow`，按帧推进候选图并记录差异，画面仍由原播放器生成 |
| 04+ | [04-shadow.ini](profiles/04-shadow.ini) | 中途换装、面板内 F7 重捕获、关包重开和读档 |
| 扩展 | [02-panel.ini](profiles/02-panel.ini) · [05-mt-idle.ini](optional/05-mt-idle.ini) · [06-ied.ini](optional/06-ied.ini) | 其他装备族、混持、收鞘展示和 IED 显示 |

每次切换配置都完全退出游戏，先备份本轮完整的 `CharacterPanel.log` 和实际 INI，再重启。六份样例均关闭 `ClipActivateWatch` 和 `WorldEquipProbe`。发生崩溃时保留 CrashLogger 日志，暂停该组。不要覆盖原存档。

判读时分开检查[装备换手](../world-staff-crossbow-20261213/README.md#crossbow-draw)、[卸装播放方向](../world-staff-crossbow-20261213/README.md#crossbow-playback)及[常驻图并行对照](../v234-native-shadow-20261214/README.md)。弩卸装反放仍在取证。

## 版本与校验

- 对应代码提交为 `b2a7e5d4141e1bf48c247d151e295af0bde9938d`。15 个离线测试程序通过，游戏内结果尚未回传。
- 测试包在代码提交前构建，启动日志中的原始标识为 `CharacterPanel-scenegraph-v234-native-shadow-20261214-7f78c98168+dirty-cl94faaed0c6-20261214T090815Z`。从提交重新构建会产生新的标识。
- 原测试包 `PlayerPanel-game-tests-20261214.zip` 的 SHA-256 为 `4C2CFE133C6F38E7CB89755C7589345BF0980C7881FE336D7230A4192965933B`。
- [SHA256.txt](SHA256.txt) 保留原测试包的 10 条校验值。仓库归档了其中两份清单及六份 INI。另两条对应原包 `v234/` 下的 DLL 和 PDB，二进制文件与 ZIP 仅在本地构建目录保存。
