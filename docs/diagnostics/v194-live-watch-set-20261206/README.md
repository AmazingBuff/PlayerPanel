# v193 判读：集合匹配生效，但集合太小、采样又二次过滤（2026-12-06）

**v193 把「归因」这条链推进了两步，同时暴露两个自己引入的 bug。**

## 一、读数

日志 [CharacterPanel-v193-run.log](CharacterPanel-v193-run.log)（SHA-256 `42ed87df…941aae3`，281,757 B）。

```
23:16:48.379  status=window graph=00000257739B9A40 vars=652 active=106 watched-graphs=3
23:16:54.393  status=clip-attribution seen=15 ctx-field=15 via-character=0 unresolved=0
              watched-graphs=3 watched=7 watched-dropped=0 missed=8
23:16:54.393  status=clip-miss index=0 graph=0x25735002070 name='Animations\Mac_Equip.hkx'
23:16:54.393  status=clip-miss index=1 graph=0x25744c11900 name='Animations\Mac_Equip.hkx'
23:16:54.393  status=clip-miss index=2 graph=0x2573503b6c0 name='Animations\1HM_Idle.hkx'
23:16:54.393  status=clip-miss index=14 graph=0x25773384dc0 name='Animations\Mac_Unequip.hkx'
23:16:54.130  channel=clips t=5751 ms ring-index=6 pre-window=1 name='Animations\Mac_Unequip.hkx'
23:16:54.393  window-close ... activation-rows=1 foreign-activations=6
```

**好消息：`watched=7`** —— 集合匹配确实生效了，7 条激活进了环。**坏消息：`missed=8` 里仍然有两条 `Mac_Equip`。**

## 二、Bug A：集合在错误时刻固定

`collect_watched_graphs()` 只在**窗口首帧**跑一次。那一刻世界图处于 idle 状态（`active=106`，全是 `MT_*`），只找得到 3 个图。

`Mac_Equip` 的归属图 `0x25735002070` / `0x25744c11900` **只在 equip 链运行时才加入活跃集**（世界侧第一份 `channel=settle` 快照在 t≈1205 ms 才看到 `active=93` 的另一套集合）。窗口首帧固定的 3 个图永远覆盖不到它们。

## 三、Bug B：采样循环还按根图二次过滤

`sample_activations()` 里还留着：

```cpp
if (!world_equip_activation_in_graph(reinterpret_cast<std::uintptr_t>(entry.graph), wanted))
{
    ++s.window.foreign_activations;   // 6 条
    continue;
}
```

`wanted` 是**根图**。而 watched 环里现在装的是 3 个图的激活 → 6 条真激活被当成"外来"扔掉了。`foreign-activations=6` 就是这 6 条。

集合本来就是为了接受子图，采样时再拿根图过滤，等于把 v193 的改动抵消了一半。

## 四、v194 的修正

### 1. 集合改成每帧增量扩展

新增 `extend_watched_graphs()`：只增不清，保留环和诊断。探针每帧重新扫活跃集，把新出现的 `nodeInfo.behavior` 加进去。新增时打一行：

```
status=watched-graphs t=<ms> count=<n> active=<n>
```

只在计数变化时打，不刷屏。

### 2. 采样循环去掉二次过滤

`sample_activations()` 不再接收图参数。环的作用域就是「已武装集合」，唯一还需要判断的是「这一行上一帧是否已报过」。

`channel=clips` 行新增 `graph=` 字段，直接标出每条激活归属的图，读的时候不用猜。

### 3. `foreign-activations` 语义修正

它现在恒为 0（环里不可能有集合外的条目）。这个字段留在关闭行里只是为了向后兼容，真正该看的指标变成：

- `watched-graphs=`：集合最终大小
- `missed=`：真正落在集合外的激活数（应趋近 0）
- `channel=clips` 的 `graph=`：每条激活的归属

## 五、产物

- **v194 已部署**：DLL `e0830a5b…670b8cc9`。
- 回退：`dist/v194-live-watch-set-20261206/CharacterPanel-pre-v193.dll`（v193，`1a651002…300e9681`）。
- 离线测试 **14 + 24 + 8 + 10 + 2 + 7** 全过。
- 开关不变：`WorldEquipProbe=true`。

## 六、下一步

v194 跑一次应该看到：

- `watched-graphs` 从 3 逐步增长（`status=watched-graphs` 若干行）
- `channel=clips` 里出现 `Mac_Equip`，带 `graph=0x...` 归属
- `missed` 显著下降

拿到 `Mac_Equip` 的激活时刻后，把它和 `currentDefaultState` 的 `0→10→1` 对齐，就能确定投影缺的那一步。
