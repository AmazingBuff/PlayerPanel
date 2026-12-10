//
// Created by AmazingBuff on 2026/10/20.
//
#include "character/held_equipment.h"
#include "character/weapon_mount_policy.h"
#include "animation/settings.h"
#include "RE/B/BipedAnim.h"
#include "RE/B/BSVisit.h"
#include "RE/T/TESObjectWEAP.h"
#include "RE/N/NiQuaternion.h"
#include <array>
PLUGIN_NAMESPACE_BEGIN
namespace
{
    const char* trace_object_name(RE::NiAVObject const* object)
    {
        if (!object) return "<none>";
        const char* const name = object->name.c_str();
        return name && *name ? name : "<unnamed>";
    }
    bool both_hands(RE::TESObjectWEAP const& weapon)
    {
        const RE::WEAPON_TYPE type = weapon.GetWeaponType();
        return type == RE::WEAPON_TYPE::kTwoHandSword || type == RE::WEAPON_TYPE::kTwoHandAxe ||
            type == RE::WEAPON_TYPE::kBow || type == RE::WEAPON_TYPE::kCrossbow;
    }

    int mounted_hand(RE::NiAVObject const* object)
    {
        for (; object; object = object->parent)
        {
            const std::string_view name = trace_object_name(object);
            if (name == "WEAPON" || name == "Weapon" || name == "NPC R Hand [RHnd]") return 0;
            if (name == "SHIELD" || name == "Shield" || name == "NPC L Hand [LHnd]") return 1;
        }
        return -1;
    }

    bool is_weapon_sheath_name(std::string_view name, WeaponSheathNodes nodes)
    {
        return (!nodes.primary.empty() && name == nodes.primary) || (!nodes.alternate.empty() && name == nodes.alternate);
    }

    bool belongs_to_weapon_side(RE::NiAVObject const& model, RE::WEAPON_TYPE type, std::size_t hand)
    {
        const int attached_hand = mounted_hand(model.parent);
        if (attached_hand >= 0) return static_cast<std::size_t>(attached_hand) == hand;
        const WeaponSheathNodes nodes = weapon_sheath_nodes(type, hand == 1);
        for (const RE::NiAVObject* parent = model.parent; parent; parent = parent->parent)
            if (is_weapon_sheath_name(trace_object_name(parent), nodes)) return true;
        return false;
    }

    RE::NiNode* resolve_sheath_parent(RE::NiAVObject const& model, std::span<RE::NiAVObject* const> copies,
        WeaponSheathNodes nodes, bool source_drawn)
    {
        const auto valid = [&](RE::NiNode const* node)
        {
            if (!node || node == copies.front() || mounted_hand(node) >= 0) return false;
            if (std::string_view(trace_object_name(node)) == "NPC Root [Root]") return false;
            for (const RE::NiAVObject* parent = node; parent; parent = parent->parent)
                if (parent == &model) return false;
            return true;
        };
        if (RE::NiNode* previous = model.parent; valid(previous) &&
            (!source_drawn || is_weapon_sheath_name(trace_object_name(previous), nodes)))
            return previous;

        for (const std::string_view name : { nodes.primary, nodes.alternate })
        {
            if (name.empty()) continue;
            RE::NiNode* found = nullptr;
            for (RE::NiAVObject* object : copies)
            {
                if (trace_object_name(object) != name) continue;
                RE::NiNode* candidate = object->AsNode();
                if (!valid(candidate)) continue;
                if (found)
                {
                    found = nullptr;
                    break;
                }
                found = candidate;
            }
            if (found) return found;
        }
        return nullptr;
    }

    void mount_sheathed_weapon(RE::NiAVObject& model, RE::NiNode& sheath, bool left)
    {
        if (model.parent != &sheath)
        {
            // A drawn weapon can leave a visible, separate scabbard at the sheath node.
            const bool separate_scabbard = RE::BSVisit::TraverseScenegraphObjects(&sheath, [](RE::NiAVObject* node)
            {
                const std::string_view name = trace_object_name(node);
                return (name == "Scb" || name == "ScbLeft") && !node->GetAppCulled() ?
                    RE::BSVisit::BSVisitControl::kStop : RE::BSVisit::BSVisitControl::kContinue;
            }) == RE::BSVisit::BSVisitControl::kStop;
            const bool has_left_scabbard = left && RE::BSVisit::TraverseScenegraphObjects(&model, [](RE::NiAVObject* node)
            {
                return std::string_view(trace_object_name(node)) == "ScbLeft" ?
                    RE::BSVisit::BSVisitControl::kStop : RE::BSVisit::BSVisitControl::kContinue;
            }) == RE::BSVisit::BSVisitControl::kStop;
            const std::string_view scabbard = has_left_scabbard ? "ScbLeft" : "Scb";

            RE::NiPointer<RE::NiAVObject> retained(&model);
            const RE::NiTransform local = model.local;
            if (model.parent) model.parent->DetachChild(&model);
            sheath.AttachChild(&model, true);
            model.local = local;
            RE::BSVisit::TraverseScenegraphObjects(&model, [&](RE::NiAVObject* object)
            {
                const std::string_view name = trace_object_name(object);
                if (name == "Scb" || name == "ScbLeft")
                    object->SetAppCulled(separate_scabbard || name != scabbard);
                return RE::BSVisit::BSVisitControl::kContinue;
            });
        }
        sheath.SetAppCulled(false);
        model.SetAppCulled(false);
    }
}
void hold_copy_equipment(RE::Actor& source, std::span<RE::NiAVObject* const> originals,
    std::span<RE::NiAVObject* const> copies, std::vector<HeldCopyMount>* mounts, HeldDiagnosticIds ids)
{
    if (mounts) mounts->clear();
    const auto& biped = source.GetBiped(false);
    std::array<RE::TESForm*, 2> hands{ source.GetEquippedObject(false), source.GetEquippedObject(true) };
    const bool sheathed_preview = animation::panel_animation_mode() == animation::PanelAnimationMode::e_mt_idle;
    const bool source_drawn = sheathed_preview && source.IsWeaponDrawn();
    std::unordered_set<RE::NiAVObject*> held;
    std::unordered_set<RE::NiAVObject*> unplaced_weapons;
    std::size_t attached = 0, missing = 0;
    const auto copy_of = [&](RE::NiAVObject* original) -> RE::NiAVObject*
    {
        const auto at = std::ranges::find(originals, original);
        return at != originals.end() ? copies[static_cast<std::size_t>(at - originals.begin())] : nullptr;
    };
    const auto mount = [&](std::string_view name) -> RE::NiNode*
    {
        for (RE::NiAVObject* object : copies)
            if (object->name.c_str() && name == object->name.c_str()) return object->AsNode();
        return nullptr;
    };
    for (std::size_t hand = 0; hand < hands.size(); ++hand)
    {
        RE::TESForm* form = hands[hand];
        if (!form) continue;
        RE::TESObjectWEAP const* weapon = form->As<RE::TESObjectWEAP>();
        if (sheathed_preview && !weapon) continue;
        if (!weapon && !form->IsArmor() && !form->As<RE::TESObjectLIGH>()) continue;
        const bool two_handed = weapon && both_hands(*weapon);
        const bool same_form_dual = sheathed_preview && weapon && !two_handed && hands[1 - hand] == form;
        const bool bow = weapon && (weapon->GetWeaponType() == RE::WEAPON_TYPE::kBow || weapon->GetWeaponType() == RE::WEAPON_TYPE::kCrossbow);
        const std::string_view target_name = bow || hand == 1 || form->IsArmor() ? "SHIELD" : "WEAPON";
        RE::NiNode* target = mount(target_name);
        RE::NiAVObject* model = nullptr;
        RE::NiAVObject* source_model = nullptr;
        bool ambiguous = false;
        const auto consider_copy = [&](RE::NiAVObject* candidate, RE::NiAVObject* original)
        {
            if (!candidate || held.contains(candidate) ||
                (same_form_dual && !belongs_to_weapon_side(*candidate, weapon->GetWeaponType(), hand)))
                return;
            if (model && model != candidate) ambiguous = true;
            model = candidate;
            source_model = original;
        };
        if (biped)
        {
            const auto consider = [&](RE::BIPOBJECT const& part)
            {
                if (part.item != form || !part.partClone) return;
                RE::NiAVObject* candidate = copy_of(part.partClone.get());
                if (sheathed_preview && candidate && !held.contains(candidate)) unplaced_weapons.insert(candidate);
                consider_copy(candidate, part.partClone.get());
            };
            if (form->IsArmor())
            {
                if (RE::BIPOBJECT const* shield = biped->GetShieldObject()) consider(*shield);
            }
            else
                for (RE::BIPOBJECT const& part : biped->objects) consider(part);
        }
        if (!model && weapon)
        {
            std::array<char, 1024> node_name{};
            weapon->GetNodeName(node_name.data());
            for (RE::NiAVObject* original : originals)
                if (original->name.c_str() && std::string_view(original->name.c_str()) == node_name.data())
                    consider_copy(copy_of(original), original);
        }
        if (sheathed_preview && model && !ambiguous)
        {
            const bool left = hand == 1 && !two_handed;
            RE::NiNode* const sheath = resolve_sheath_parent(*model, copies,
                weapon_sheath_nodes(weapon->GetWeaponType(), left), source_drawn);
            if (sheath)
            {
                mount_sheathed_weapon(*model, *sheath, left);
                ++attached;
                if (animation::detailed_animation_trace())
                    logger::info("SCOPY SHEATH actor={:08x} request={} capture={} form={:08x} side={} node='{}'",
                        source.GetFormID(), ids.request, ids.capture, form->GetFormID(), hand == 0 ? "right" : "left",
                        trace_object_name(sheath));
            }
            else
            {
                model->SetAppCulled(true);
                ++missing;
                logger::warn("SCOPY SHEATH actor={:08x} request={} capture={} form={:08x} side={} outcome=missing-node",
                    source.GetFormID(), ids.request, ids.capture, form->GetFormID(), hand == 0 ? "right" : "left");
            }
            if (mounts)
                mounts->push_back({ model, target, sheath, model->local, form->GetFormID(), hand,
                    sheath ? HeldWeaponState::e_equipped : HeldWeaponState::e_hidden });
            held.insert(model);
            if (two_handed) break;
            continue;
        }
        if (!target || !model || ambiguous || model == target)
        {
            ++missing;
            const char* const reason = ambiguous ? "unique-equipped-root" :
                (target || sheathed_preview) ? "mapped-equipped-root" : "copy-hand-node";
            logger::warn("SCOPY HELD actor={:08x} form={:08x} side={} mount={} missing={}", source.GetFormID(), form->GetFormID(),
                hand == 0 ? "right" : "left", target_name, reason);
        }
        else
        {
            RE::NiPointer<RE::NiAVObject> retained(model);
            const RE::NiTransform local = model->local;
            RE::NiNode* const sheath_parent = model->parent;
            if (animation::detailed_animation_trace())
            {
                const RE::NiQuaternion rotation(local.rotate);
                logger::info("SCOPY MOUNT-MAP actor={:08x} request={} accepted-request={} capture={} graph={} form={:08x} side={} source-model={} source-name='{}' copy-model={} copy-name='{}' previous-parent={} previous-name='{}' target-parent={} target-name='{}' retained-local-t=({:.4f},{:.4f},{:.4f}) qxyzw=({:.4f},{:.4f},{:.4f},{:.4f}) s={:.6f}",
                    source.GetFormID(), ids.request, ids.accepted_request, ids.capture, static_cast<void*>(copies.front()), form->GetFormID(),
                    hand == 0 ? "right" : "left", static_cast<void*>(source_model), trace_object_name(source_model),
                    static_cast<void*>(model), trace_object_name(model), static_cast<void*>(sheath_parent), trace_object_name(sheath_parent),
                    static_cast<void*>(target), trace_object_name(target), local.translate.x, local.translate.y, local.translate.z,
                    rotation.x, rotation.y, rotation.z, rotation.w, local.scale);
            }
            if (model->parent != target)
            {
                if (model->parent) model->parent->DetachChild(model);
                target->AttachChild(model, true);
                model->local = local;
            }
            if (mounts && (weapon || (sheath_parent && sheath_parent != target)))
                mounts->push_back({ model, target, sheath_parent, local, weapon ? form->GetFormID() : 0, hand });
            target->SetAppCulled(false);
            model->SetAppCulled(false);
            RE::BSVisit::TraverseScenegraphObjects(model, [](RE::NiAVObject* object)
            {
                const std::string_view name = object->name.c_str() ? object->name.c_str() : "";
                const bool sheath = name == "Scb" || name == "ScbLeft";
                if (sheath) object->SetAppCulled(true);
                return RE::BSVisit::BSVisitControl::kContinue;
            });
            held.insert(model);
            ++attached;
        }
        if (two_handed) break;
    }
    for (RE::NiAVObject* model : unplaced_weapons)
        if (!held.contains(model)) model->SetAppCulled(true);
    logger::info("SCOPY HELD actor={:08x} attached={} missing={} source-graph=read-only", source.GetFormID(), attached, missing);
}
PLUGIN_NAMESPACE_END
