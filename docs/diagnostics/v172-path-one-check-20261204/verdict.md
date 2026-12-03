# v172/v173 判读：派发前子图尚未激活（2026-12-04）

**结论：路径一的前提无法在 `dispatch` 前后验证——派发前 `WeapEquipBFR` 根本不在活动集里（`active=97`），派发后它引用的目标还没有 `variableValueSet`。所以采样点必须移到第一次 update 之后。**

## v173 现场

- 日志 [CharacterPanel-v173-sample.log](CharacterPanel-v173-sample.log)（SHA-256 `96fc9585…621839b`）。
- `PanelClipProjection=true`，投影确实跑了：`authored-walk nodes=35447`、`captured=0`、`single-play=0`、`fallback reason=no-standing-equip-activation`。

```
[00:41:45.724] CHILD SAMPLE tag=before-dispatch status=no-reference-node active=97
[00:41:45.724] CHILD SAMPLE tag=after-dispatch ref=0x204345f9d30 ref-name='WeapEquipBFR'
[00:41:45.724] CHILD SAMPLE tag=after-dispatch status=child-unavailable ref=0x204345f9d30 child=0x20435302070 copy-state=0
```

对象找对了——同轮 `SELECTOR WALK bfr name='WeapEquipBFR' referenced=0x20435302070 vtable-match=true` 与探针读到的 `child` 完全一致。

但：
- `before-dispatch active=97` 里没有 BFR
- `after-dispatch` 时子图 `variableValueSet` 仍为空（未激活）
- `copy-state` 读出 0，而 v171 在 `UpdateSync` 里对同一偏移读出 3 —— 说明 `+0x42` 跨对象类型不是可靠的 cloneState 判据，**已从 v174 起移除**

## 有效结论

1. **派发前子图未激活**，所以「子图读到的值」这个问题在 dispatch 前后都问不出来。
2. 投影这轮仍是 `capture-calls=1 single-play=0`，即有一个 clip 被触及但没过 single-play 门槛，`collect` 判 `no-standing-equip-activation`。
3. 现有探针的 `child` 指针是正确的（与 `SELECTOR WALK` 的 `referenced` 一致），但值数组要在子图激活后才存在。

## v174 改动

- 采样点从 `dispatch` 前后移到**第一次 `drive_step` 之后**（`after-update-1`），那时引用目标已激活、值数组已分配。
- 移除不可靠的 `+0x42` copy-state 读取；改为打印子图的 `vtable`、`+0x88` data、`+0xD8` values 原始指针，直接判定对象类型与值数组是否存在。
- 保留 `before-dispatch` / `after-dispatch` 两行作对照（它们现在能说明「何时还没激活」）。

## 下一步判读（v174 上机后）

| `after-update-1` 输出 | 含义 |
| --- | --- |
| `name='iRightHandType' child-value=4` | 子图已读到正确值 → 投影不需要写该变量 |
| `child-value=0` 或旧值 | 子图读的不是投影写的那份 → 路径一失败 |
| `values=null` / `words-unavailable` | 子图仍未激活，采样点还要后移 |
| `vtable` 与 `hkbBehaviorGraph` 不符 | `+0x50` 指向的不是图对象，需改类型解释 |

## 构建

- v172 DLL `1EB84375…bb306d`（首次采样）
- v173 DLL `37115871…e9ce0c`（按名匹配 + 原始字段）
- v174 DLL `82F340D2…0d528bc`（采样点后移，已部署）
- 离线 10+7+3+2+7+8+5
