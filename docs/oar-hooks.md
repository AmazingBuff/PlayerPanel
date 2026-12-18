# OAR 查询与 IED 兼容

检查顺序为项目身份 → 基名和索引 → 历史手位与装备 → OAR 条件 → 实际绑定 → 采样与交接。只有当前角色、请求和预览 clip 匹配时才允许条件覆盖。原始角色在世界侧的选片与面板查询分别记录。

| 层级 | 规则 |
| --- | --- |
| 版本 | 依 [binary_profile.h](../src/animation/oar/binary_profile.h) 核对 PE、CodeView、入口和布局。知道版本号不够。公开 Animations API 读取当前替换，空响应不能证明没有替换 |
| 候选 | 按项目缓存基名，绑定表或来源变化后重建。查询原生条件，递归审计组件和预设。未支持的历史条件保守拒绝。变体历史仅在实际接受后提交 |
| 条件 | root-false 表示顶层真实拒绝原因。first-false 可来自 OR 子项。unsupported-or-metadata 与 native-false 分开计，提案的 first-query-rejection 不重复计数 |
| 卸装 | 保留旧双手和匹配的历史挂点，v238 在收回武器时把 IsWeaponDrawn、WeaponDrawn 和 IsUnequipping 设为持出收鞘阶段。换到待机后不继承旧状态 |
| 运动与效果 | 站立时速度和方向为 0。HasGraphVariable 区分存在与数值。保留 DAC 有效标记、作用域隔离和同一请求刷新逻辑 |

<a id="native-ied-placement-conditions-2026-10-21"></a>

## IED 挂点

The preview query explicitly audits three condition schemas from `OpenAnimationReplacer-IEDConditionExtensions`, with loaded provider version **1.0.2.0** (`0x01000020`) and required condition version **1.0.0.0** for those schemas. The supplied archive is labelled **1.0.3**; its embedded SKSE version is 1.0.2.0. Admission uses module/SKSE metadata cached at PostPostLoad hook installation, then checks the exact ordered public component signature:

| Condition | Components (type / name) |
| --- | --- |
| `IED_GearNodeEquippedPlacementHint` | Bool / `Left hand`; Comparison / `Comparison`; Numeric / `Weapon placement ID` |
| `IED_GearNodePlacementHint` | Numeric / `Gear node ID`; Comparison / `Comparison`; Numeric / `Weapon placement ID` |
| `SDS_IsShieldOnBackEnabled` | No components; native source Actor shield-on-back setting |

[适配器](../src/animation/oar/ied_conditions.h)先检查提供方、版本、名称和组件布局。相同手位用原生值。变化手只允许同一把武器、同一侧、同一查询的旧值。0 是合法挂点值，缺失不得伪造为 0。换装、中断或卸装结束后清理旧值。保留原条件的比较、禁用和取反。

v237 的历史接口不可用，盾剑与钉锤候选存在拒绝。v238 将原有读取钩子的安装延后至 DataLoaded，保持提供方和接口身份校验。先查启动 reason，再查历史读取和清理行。只有 available 不足以证明命中。[复测步骤](diagnostics/v238-unequip-staff-torch/README.md)列出负例与成功条件。

<a id="native-clip-activation-test"></a>

## 证据边界

正常验证关闭 ClipActivateWatch 和 WorldEquipProbe。世界绑定、面板查询、私有图捕获的基名分属不同阶段。旧全局观察器有崩溃疑点，按[隔离条例](diagnostics/world-staff-crossbow-20261213/README.md#probe-isolation)单独复测。

### 归档 3.1.6 身份

| 项目 | 值 |
| --- | --- |
| DLL 文件版本 | 3.1.6.0 |
| DLL SHA-256 | `d94e55f257d404e4f30bc6d60983e94c1379f92d916598b2b069930c5ad31434` |
| PDB SHA-256 | `bce55bee19d57839ba2e2fd5219266018ee8fb7057e95887701f39c59ed596e1` |
| DLL CodeView／PDB GUID | `735b4f73-d7d0-4e6c-aa8d-3e9f8384c6b5`，age 1 |
| PE timestamp | `0x6a40292a` |
| SizeOfImage | `0x3b3000` |
| 源码提交 | `0c1c8b38a5323b9e26df41ff9d10ce801b984a45`（`Version 3.1.6`） |

[完整 OAR 兼容审计与 3.2.1 身份](https://github.com/AmazingBuff/PlayerPanel/blob/13f5832b3b2241a16b8eafb60f7e5372c39a56c1/docs/oar-hooks.md)
