# v191 判读：转段能进但留不住；clip 归因被空 identity 全部丢弃（2026-12-06）

**两个独立的结论，都推翻了之前的判断。**

## 一、世界侧 selector 链完整（决定性证据）

日志 [CharacterPanel-v191-run.log](CharacterPanel-v191-run.log)（SHA-256 `f26a3fab…9cfdfc6`，262,252 B）。

```
22:35:44.866  kind=selector name='MacEquipMSG'    count=12 selected-byte=0 picked='Mac_Equip'
22:35:44.867  kind=selector name='Weap_Equip_MSG' count=13 selected-byte=4 picked='MacEquipMSG'
22:35:44.877  kind=selector name='RootBoneSwitch_MSG' count=13 selected-byte=4 picked='DualWieldShieldBoneRootMSG'
```

**完整链：`Weap_Equip_MSG[selected=4] → MacEquipMSG[selected=0] → Mac_Equip`。**

这推翻 v184 的核心判断。之前认定「真正的 mace 选择器是 `WeapRightReplace_ForceEquipMSG`，但它不在活跃集」，实际这条 `Weap_Equip_MSG` 链就是世界侧走的路径，一直都在活跃集里。

**之前看不出来，是因为 `selected` 读错了宽度。** binding 的 `member-offset=0x59` 说明引擎按**字节**写：`+0x58` 是低位填充，`+0x59` 才是 `selectedGeneratorIndex`。按 int32 读 `+0x58` 得到的 `1028 = 0x0404`、`1937178624 = 0x73740000`、`-210763776 = 0xF3700000` 全是两个相邻字节的拼接。改读 `+0x59` 后 `selected-byte=4` 立刻显形。

## 二、投影这一轮进了转段，但第一次 Update 就塌

```
22:35:40.158  phase=dispatch event=WeapEquip right-type=4 right-equipped=4
22:35:40.159  INPUT TABLE after-dispatch:
                iRightHandType      private=4   child-idx=12   ← 子图变量表活了
                IsEquipping         private=1   child-idx=1
                currentDefaultState private=10                 ← 与世界侧一致
              CLONE GATE graph=private active=111 tmpl[default=2 template=106 clone=1]
22:35:40.159  phase=step step=0  active=111
22:35:40.159  CHILD SAMPLE after-update-1 status=no-reference-node active=97   ← BFR 掉出活跃集
22:35:40.159  phase=step step=1  active=97  captured=0
22:35:40.159  phase=step step=2  active=97  captured=0
22:35:40.160  phase=step step=3  active=97  captured=0
22:35:40.160  INPUT TABLE drive-done:
                currentDefaultState private=0    ← 被打回 0
                IsEquipping         private=0
22:35:40.160  phase=drive-done steps=3 captured=0 active=97
22:35:40.160  phase=equip outcome=fallback reason=no-standing-equip-activation
```

**`after-dispatch` 那一刻投影的状态是对的**（`currentDefaultState=10`、`IsEquipping=1`、`active=111`，且 `tmpl[default=2]` 说明有 2 个节点进了默认态）。**但第一次 `Update` 之后 `WeapEquipBFR` 就从活跃集消失，状态回落 0。**

世界侧 `currentDefaultState=10` 保持约 0.94 秒（t=768→1705 ms）；投影保持不到一帧。

### 这否定了「变量不够」的说法

上一轮（v190）的投影 `currentDefaultState` 全程 0，所以判断「缺变量所以进不去」。这一轮同样的代码、同样的 dispatch，`currentDefaultState` 到了 10 —— **说明 dispatch 确实能把状态机推进 `Weap_Equip_State`**。问题变成：**推进去之后谁把它踢出来。**

`WeapEquipBFR` 的 `clone-state=0`（kDefault）在两侧一致（v181 已记录），但它只在 `active=111` 那一帧存在。世界侧同样的 BFR 能活 0.94 秒。

差别的候选：
1. 世界侧的 `Update` 序列里还有别的东西在维持状态（例如 `bIsInMT` / 真实的 transition 对象）；
2. 投影的 3 步 `Update` 时间步长与世界侧不同（世界侧是每帧 1/60，投影是瞬间连跑 3 次）；
3. `WeapEquipBFR` 的激活依赖某个投影没有的上下文。

## 三、clip 通道的根因找到了

```
22:35:49.664  window-close ... activation-rows=1 foreign-activations=0 pre-window-ring=172
```

`foreign-activations=0` 说明 per-graph 过滤生效（没有外来条目），但 `activation-rows=1` 且唯一那条是 `Mac_Unequip`（t=5084，`pre-window=1`）。**世界侧的 `Mac_Equip`（t≈1200 ms）一条都没进来。**

根因在同一份日志的探针输出里：

```
22:35:40.159  CONTEXT TABLE tag=after-dispatch   ctx-behavior=0x0  char-graph=0x23472fe9a40
22:35:40.159  CONTEXT TABLE tag=before-update    ctx-behavior=0x0  char-graph=0x23472fe9a40
```

**`hkbContext::behavior`（`+0x08`）一直是空指针。** 而 `record()` 原来只用它：

```cpp
const RE::hkbBehaviorGraph* const graph = context_graph(&context);   // = null
if (!wanted || graph != wanted) return;                              // null != world_graph → 丢弃
```

**所以世界侧每一条激活都被自己的过滤器扔掉了。** `foreign-activations=0` 不是"没有外来条目"，是"连本图条目也被判成外来"——那个计数只在 `graph` 非空且不等时才加，null 走的是更早的 `return`。

## 四、v192 的修正

### 1. identity 解析加回退链

```cpp
const RE::hkbBehaviorGraph* behavior = context.behavior;                        // +0x08
if (!behavior && character) behavior = character->behaviorGraph.get();          // +0x58
```

`hkbCharacter::behaviorGraph`（`+0x58`）正是 `0xAE5080` 应用绑定时读的那张表（v185 已证），所以 context 字段为空时它是正确权威。

### 2. 归因诊断

窗口关闭时新增一行：

```
WORLD EQUIP ... status=clip-attribution seen=<n> ctx-field=<n> via-character=<n>
              unresolved=<n> watched=<n> watched-dropped=<n> missed=<n>
```

| 观测 | 含义 |
| --- | --- |
| `seen>0`、`via-character>0`、`watched>0` | 回退生效，世界图激活已捕获 |
| `seen>0`、`ctx-field=seen`、`watched=0` | context 字段其实有值，是别的原因丢弃 |
| `seen>0`、`unresolved=seen` | 两个字段都空，`hkbCharacter` 也不是有效图 |
| `seen=0` | `Activate` 根本没被调用（走的不是这个虚函数槽） |

### 3. 未命中样本

最多 16 条 `status=clip-miss index= graph= name='...'`，把解析到的实际图指针和 clip 名都打出来。这样"clip 从未激活"与"激活了但归属对不上"可以分开。

## 五、产物

- **v192 已部署**：DLL `244dca4a…cbfcbccee`。
- 回退：`dist/v192-clip-attribution-20261206/CharacterPanel-pre-v191.dll`（v191，`e0febf16…c66d13`）。
- 离线测试 **14 + 24 + 8 + 10 + 2 + 7** 全过。
- 开关不变：`WorldEquipProbe=true`。

## 六、下一步

v192 跑一次即可确定两件事：

1. `Mac_Equip` 的激活是否被捕获（`clip-attribution` 行 + `channel=clips`）。
2. 若捕获，把它的时刻和 `currentDefaultState` 的 10→1 对齐，看投影缺的是哪一步。

投影侧的新问题是「转段进了但一次 Update 就塌」，这一条与 clip 归因无关，但同一个窗口能一起看：`channel=settle` 的两次快照正好横跨世界侧的 111→93→109 三个活跃集状态。
