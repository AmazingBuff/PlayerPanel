# v210 取证结果（2026-12-11）

> 运行身份 `…-v210-probe-formtype-20261211-64543976cd-…`。

## 一、`GetFormType()` 也不行

v210 把分类改成 `held->GetFormType()`，结果：

```
left-kind=other left-form=00043324 left-ftype=22
```

`FormType` 是十六进制枚举，`0x22` = `Static`。**火把不可能是 Static**，
所以 `GetEquippedObject(true)` 返回的那个对象指针不可信，`GetFormType()` 读的是它的
`+0x1A` 字段——一个错误对象的字段。

## 二、`iLeftHandType` 给出了矛盾信息

同一窗口的 `channel=words`：

```
name='iLeftHandType' value=9
name='iMagicEquipped' value=0
```

`9` 在 `WEAPON_TYPE` 里是 `kCrossbow`（弩），在行为图自己的 `GraphHandType` 里是 `e_magic`。
两种解释都与「左手持火把」不符，且 `iMagicEquipped=0` 排除了 magic。

**这一轮没有产出可用的火把/盾数据**——`channel=hands` 认错，事件无法归因。

## 三、根因与修法（v211）

投影侧 `read_equipment_hands`（`panel_clip_projection.cpp:597`）已经有一套被验证过的分类：

```cpp
const RE::TESForm* const form = RE::TESForm::LookupByID(id);
if (weapon = form->As<TESObjectWEAP>())            → weapon
else if (form->Is(FormType::Spell|Scroll))          → magic
else if (form->Is(FormType::Light))                 → torch
else if (armor && armor->IsShield())                → shield
```

**关键差异**：它用 `TESForm::LookupByID(formID)` 重新取对象，而不是直接用
`GetEquippedObject` 返回的指针。

v211 已按此重写 `observe_hand`。若 `GetEquippedObject` 返回的指针本身不可靠，
`LookupByID(held->GetFormID())` 至少能从 FormID 拿到正确的 form。

## 四、若 v211 仍失败

说明 `GetEquippedObject(true)` 返回的 FormID 也不可信。那时应改为：

- 只依赖 `channel=words` 的 `iLeftHandType` / `iRightHandType`
- 用 `GraphHandType` 语义解释（`panel_clip_projection_policy.h:16`）
- 不再尝试从 Actor 读装备对象

但 `iLeftHandType=9` 与"火把"的矛盾仍未解释，需要先用一个**确定是火把**的场景验证
该词的实际取值。
