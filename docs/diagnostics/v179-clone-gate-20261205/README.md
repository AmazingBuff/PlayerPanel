# v179：克隆门槛取证（2026-12-05）

**目的：用事实确定 `WeapEquipBFR` 拿不到运行时实例的原因，并给出可实机验证的判据。**

## 静态事实：`cloneState` 是四个入口的共同门槛

镜像 `build/g1-audit-20261023/SkyrimSE.original.exe.unpacked.exe`，SHA-256 `843823C1…`，基址 `0x140000000`。

| 位置 | 指令 | 语义 |
| --- | --- | --- |
| `0xAD64C1` | `cmpb $0x2,0x42(%rbx)` | 活动节点构建器：`kClone` 才查克隆，否则 `rsi` 保持模板（`0xAD64AD`） |
| `0xAB402A` | `cmpb $0x2,0x42(%rdx)` | 克隆查询 58368：非 `kClone` 直接返回输入节点 |
| `0xACCE90` | `cmp byte [rax+42h],2 / jne` | `UpdateSync`：非 `kClone` 跳过变量复制 |
| `0xAB4261` | `movzbl 0x42 / sub 2 / cmp 1 / ja` | 60079 后处理：只对 `{kClone, kShareable}` 走释放 |

构建器的完整路径（`0xAD6480` 内）：

```
140ad64ad: mov  %rcx,%rsi        ; 默认 rsi = 传入节点（模板）
140ad64c1: cmpb $0x2,0x42(%rbx)  ; cloneState == kClone ?
140ad64c5: jne  0x140ad64fb      ; 否 → 保持模板
140ad64fe: call 0x140ab4020      ; 是 → 查/建克隆
140ad6503: mov  %rax,%rsi        ; rsi = 克隆
...
140ad69c8: mov  %rsi,0x58(%rbx)  ; nodeClone = rsi
```

`kDefault(0)` 与 `kTemplate(1)` 因此在所有入口上都被当作共享 authored 数据：不建实例、不进映射、不复制变量、不释放。

## 运行时实测（v178）

```
INPUT TABLES tag=after-dispatch ref-index=7 unk88=1
              node-template=0x1cd34579d30
              node-clone=0x1cd34579d30
              clone-state=0
```

`clone-state=0` + `node-clone == node-template` + `unk88=1`，与静态机制一致：条目会在 60079 里被处理（`unk88` 非 0），但因为不是 `kClone`，槽 7 的 `Deactivate` 作用在共享模板上，条目随后移出活动集（`111→97`）。

## 本轮改动

新增 `census_clone_gate()`（`src/animation/behavior_graph/child_sync_probe.{h,cpp}`），每次投影输出三行（`after-dispatch` / `after-update-1` / `drive-done`）：

```
CLONE GATE tag=<tag> active=<n> shared-instance=<n> default=<n> template=<n> clone=<n> shareable=<n>
```

四个计数对应 `hkbNode::CloneState` 的四值；`shared-instance` 数出 `nodeClone == nodeTemplate` 的条目数。

判据固化在 `child_sync_probe_policy.h`，由离线测试锁定：

```cpp
clone_state_gets_instance(s)     // 只 2 返回 true
clone_state_reaches_free_path(s) // 2 或 3
node_has_runtime_instance(t, c)  // t != 0 && c != 0 && t != c
```

开关：INI `[Experiment] CandidateCloneGateProbe=true`（已写入当前运行档）。**纯只读**——`census_clone_gate` 的 `a_rewrite_index` 默认 -1，不写任何字节。

## 判读

这一次的 `CLONE GATE` 行直接给出问题的范围：

| 读数 | 结论 | 下一步 |
| --- | --- | --- |
| `clone=0 shareable=0`，`shared-instance` 接近 `active` | **私有图整体不克隆**，不是 equip 特有 | 查私有图为何没有克隆（装载/激活路径），与 BFR 无关 |
| `clone>0` 但 `shared-instance` 里包含 BFR 那类 | 大部分克隆了，BFR 等少数被排除 | 查 BFR 为什么被排除（vtable 分组/`shared_wrapper` 的上游） |
| `default` 或 `template` 计数非 0 | 存在非 `kClone` 条目 | 记录具体是哪些（下一步按名打印，不在此轮） |

## 关于"改写 cloneState"的实验（未启用）

`census_clone_gate` 保留了 `a_rewrite_index/a_rewrite_state` 参数，但实现是**写完立即还原**，只留两行日志。这不是有效实验——真正的实验需要在两次 `Activate` 之间保持改写。

之所以先不做：把共享 authored 模板的 `cloneState` 从 0 改成 2，会让引擎把它当克隆去 `Deactivate`/释放，**可能污染源图**。v179 的静态事实显示 `0xAB4261` 的释放路径正是按 `{2,3}` 判定，所以这个风险是具体的、不是推测。

先取 `CLONE GATE` 分布。若分布显示只有 BFR 一类是非克隆，再针对性设计受控实验（届时需要一个真实的前后对账 + 源图 `field_hash` 全等断言，`SourceControl` 已具备）。

## 产物

- DLL `30aef220…04b85b`，已部署。
- 回退：`dist/v179-clone-gate-20261205/CharacterPanel-pre-v178.dll`（`946b79a8…`）。
- 离线测试 **18 + 8 + 10 + 2** 全过（`child_sync_probe_policy_test` 从 15 例扩到 18 例）。

## 采集

判据只看 `CLONE GATE` 三行。流程同前：钉锤不在右手 → 开背包 → 开面板 → 装备钉锤 → 关背包 → 保存日志。
