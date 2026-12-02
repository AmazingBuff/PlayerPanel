# v164 玩家标记正常；iRightHandType 是选择器索引，不是武器类型（2026-12-03）

**结论：隔离壳的 `IsNPC=0`、`IsPlayer=1`，`WeapEquip` 的 `IsNPC == 0` 条件通得过，玩家标记不是阻塞点。顺着 dump 查到更重要的东西：`iRightHandType` 是 `hkbManualSelectorGenerator::selectedGeneratorIndex` 的绑定变量，`n=13`，即它是 0..12 的**分支槽位索引**，不是 `WEAPON_TYPE`。写 1 与写 4 选中不同分支，这正是两轮行为不同的原因；"写 4 = 钉锤"这个推断从 v161 起就是错的。**

## 现场

- 身份 `CharacterPanel-scenegraph-panel-clip-projection-v164-player-flags-20261203-8ce49b7b62-cl94faaed0c6-20261202T170842Z`。
- 进程 37552 启动、27268 执行两次装备请求（request 3 / 7）。
- 产物：[完整面板日志](CharacterPanel-v164-session.log)（SHA-256 `007390d4…36bd58d`）。

## 玩家标记

```
setup-ready  ... IsNPC=0 IsPlayer=1 iIsPlayer=0
drive-done   ... IsNPC=0 IsPlayer=1 iIsPlayer=0
```

两次请求一致。`IsNPC=0` 满足 `0_master_v3:9234` 的 `EXPR[IsNPC == 0]`，所以那条转移条件不是阻塞点。

`iIsPlayer=0` 与 `IsPlayer=1` 并存，说明这两个是不同名字的独立变量，本轮不据此下判断。

## iRightHandType 是选择器索引

`0_master_v3.txt`：

```
8688: BIND gen[root/Root/mg]hkbManualSelectorGenerator member=selectedGeneratorIndex var[35]=iRightHandType type=0
8689: MSG root/Root/mg selected=0 n=13
```

`weapequip_v3_full.txt`：

```
19:   VAR 12 iRightHandType
534:  BIND gen[.../WeapRightReplaceDefault_ForceEquipState]hkbManualSelectorGenerator
        member=selectedGeneratorIndex var[12]=iRightHandType type=0
535:  MSG .../WeapRightReplaceDefault_ForceEquipState selected=0 n=13
```

两个选择器都以 `iRightHandType` 为 `selectedGeneratorIndex`，各 `n=13`。即该变量的语义是「选中第几个子生成器」，取值 0..12。

这纠正了从 v161 起的错误前提。此前把 `setup-ready right-type=4` 读成「钉锤的 WEAPON_TYPE 是 4」，并因此断言「写 4 才是对的」。实际上：

- 4 是源图当时恰好停在的分支索引；
- 写 4 选中第 4 个分支，写 1 选中第 1 个，两者本就不同；
- 世界的 `Mac_Equip` 由它所处的分支决定，不由此变量的「正确值」决定。

## 仍未取得的证据

dump 对 `WeapRightReplaceDefault_ForceEquipState`（n=13）的子项展开不完整——只追到 `.../msg/msg/b` 一条链，全部落在 `H2H_Equip`，这是模板默认而非运行时实况。因此「哪个索引对应钉锤分支」目前**没有证据**，不能推断。

同样未取得：世界在装备钉锤瞬间 `iRightHandType` 到底是多少。`setup-ready=4` 是源图当前值，但那一刻源图尚未装备完成（`right-equipped=0`），4 可能是上一个状态的残留，也可能是钉锤分支的索引，无法仅凭现有日志区分。

## 下一步候选

1. **用 `SourceTimeline` 读世界真值**：既有功能可以在面板外开 20 秒窗口，记录世界装备钉锤时 `iRightHandType` 的实际变化。这是唯一能确定「世界走哪一支」的直接证据，且不需要改投影逻辑。
2. **索引扫描（退路）**：在隔离图里对 `iRightHandType` 取 0..12 各驱动一次，记录每个索引是否产出 single-play 装备 clip 及其名字。13 次驱动成本高，可能触发预算或状态残留问题，优先级低于方案 1。

本轮不建议再猜写入值。此前 v159 写 1、v161 写 4 都是基于"这个变量该填什么"的推断，两次都被实机否定；在拿到世界的真实索引之前，第三次猜测同样没有依据。

## 本轮边界

- 没有验证 `root/Root/mg`（主图 n=13）与 `weapequip` 的（n=13）是否是同一套枚举；两个选择器绑定同名变量但在不同图里各有变量表（主图 var[35]，weapequip var[12]），值是否存在映射关系未验证。
- 没有验证 `iLeftHandType` 在 `n=12` 选择器里的索引语义。
- 未做任何写入改动；v164 只增加三个只读字段。
