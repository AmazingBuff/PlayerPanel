//
// Created by AmazingBuff on 2026/10/20.
//
#include "character/held_equipment.h"
#include "character/ied_displays.h"
#include "character/weapon_mount_policy.h"
#include "base/util.h"
#include "animation/settings.h"
#include "RE/B/BipedAnim.h"
#include "RE/B/BSVisit.h"
#include "RE/T/TESObjectWEAP.h"
#include <unordered_set>
#include <algorithm>
#include <array>
#include <utility>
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
            if (!node || node == copies.front() || mounted_hand(node) >= 0 || is_in_ied_display(*node)) return false;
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

    void mount_model(RE::NiAVObject& model, RE::NiNode& mount, RE::NiTransform const& local)
    {
        if (model.parent != &mount)
        {
            RE::NiPointer<RE::NiAVObject> retained(&model);
            if (model.parent) model.parent->DetachChild(&model);
            mount.AttachChild(&model, true);
            model.local = local;
        }
        mount.SetAppCulled(false);
        model.SetAppCulled(false);
    }

    struct ScabbardNodes
    {
        RE::NiAVObject* regular = nullptr;
        RE::NiAVObject* mirrored = nullptr;

        void add(RE::NiAVObject* object)
        {
            const std::string_view name = trace_object_name(object);
            if (name == Scabbard_Node && !regular) regular = object;
            if (name == Left_Scabbard_Node && !mirrored) mirrored = object;
        }

        [[nodiscard]] RE::NiAVObject* select(bool left) const
        {
            return weapon_scabbard_name(left, mirrored != nullptr) == Left_Scabbard_Node ? mirrored : regular;
        }
    };

    RE::NiPointer<RE::NiAVObject> retain_scabbard(RE::NiAVObject& model, RE::NiNode* sheath,
        bool left, std::span<HeldCopyMount const> mounts)
    {
        RE::NiPointer<RE::NiAVObject> scabbard;
        if (sheath)
        {
            ScabbardNodes embedded;
            RE::BSVisit::TraverseScenegraphObjects(&model, [&](RE::NiAVObject* object)
            {
                if (object != &model) embedded.add(object);
                return RE::BSVisit::BSVisitControl::kContinue;
            });
            RE::NiAVObject* const attached = embedded.select(left);
            if (model.parent != sheath || !attached)
            {
                ScabbardNodes already_stowed;
                for (const auto& child : sheath->children)
                {
                    if (child && !child->GetAppCulled() && std::ranges::none_of(mounts, [&](HeldCopyMount const& mount)
                        { return mount.scabbard.get() == child.get(); }))
                        already_stowed.add(child.get());
                }
                scabbard.reset(already_stowed.select(left));
            }
            if (!scabbard && attached)
            {
                scabbard.reset(attached);
                // The sheath receives the transform of the original model plus any nested offsets.
                RE::NiTransform local = scabbard->local;
                for (const RE::NiAVObject* parent = scabbard->parent; parent; parent = parent->parent)
                {
                    local = parent->local * local;
                    if (parent == &model) break;
                }
                mount_model(*scabbard, *sheath, local);
            }
        }
        RE::BSVisit::TraverseScenegraphObjects(&model, [](RE::NiAVObject* object)
        {
            if (object && is_weapon_scabbard_node(trace_object_name(object))) object->SetAppCulled(true);
            return RE::BSVisit::BSVisitControl::kContinue;
        });
        return scabbard;
    }
}
void hold_copy_equipment(RE::Actor& source, std::span<RE::NiAVObject* const> originals,
    std::span<RE::NiAVObject* const> copies, std::vector<HeldCopyMount>* mounts, HeldDiagnosticIds ids)
{
    if (mounts) mounts->clear();
    const auto& biped = source.GetBiped(false);
    std::array<RE::TESForm*, 2> hands{ source.GetEquippedObject(false), source.GetEquippedObject(true) };
    const bool source_drawn = Util::actor_weapon_drawn(source);
    std::unordered_set<RE::NiAVObject*> held;
    std::unordered_set<RE::NiAVObject*> unplaced_weapons;
    std::size_t attached = 0, missing = 0;
    const auto copy_of = [&](RE::NiAVObject* original) -> RE::NiAVObject*
    {
        const auto at = std::ranges::find(originals, original);
        return at != originals.end() ? copies[static_cast<std::size_t>(at - originals.begin())] : nullptr;
    };
    for (std::size_t hand = 0; hand < hands.size(); ++hand)
    {
        RE::TESForm* form = hands[hand];
        if (!form) continue;
        RE::TESObjectWEAP const* weapon = form->As<RE::TESObjectWEAP>();
        if (!weapon) continue;
        const bool two_handed = both_hands(*weapon);
        const bool same_form_dual = !two_handed && hands[1 - hand] == form;
        RE::NiAVObject* model = nullptr;
        bool ambiguous = false;
        const auto consider_copy = [&](RE::NiAVObject* candidate)
        {
            if (!candidate || held.contains(candidate) || is_in_ied_display(*candidate) ||
                (same_form_dual && !belongs_to_weapon_side(*candidate, weapon->GetWeaponType(), hand)))
                return;
            if (model && model != candidate) ambiguous = true;
            model = candidate;
        };
        if (biped)
        {
            const auto consider = [&](RE::BIPOBJECT const& part)
            {
                if (part.item != form || !part.partClone) return;
                RE::NiAVObject* candidate = copy_of(part.partClone.get());
                if (candidate && !held.contains(candidate)) unplaced_weapons.insert(candidate);
                consider_copy(candidate);
            };
            for (RE::BIPOBJECT const& part : biped->objects) consider(part);
        }
        if (!model)
        {
            std::array<char, 1024> node_name{};
            weapon->GetNodeName(node_name.data());
            for (RE::NiAVObject* original : originals)
                if (original->name.c_str() && std::string_view(original->name.c_str()) == node_name.data())
                    consider_copy(copy_of(original));
        }
        const bool left = hand == 1 && !two_handed;
        RE::NiNode* const weapon_sheath = model && !ambiguous ? resolve_sheath_parent(
            *model, copies, weapon_sheath_nodes(weapon->GetWeaponType(), left), source_drawn) : nullptr;
        const std::span<HeldCopyMount const> already_mounted = mounts ?
            std::span<HeldCopyMount const>(*mounts) : std::span<HeldCopyMount const>{};
        if (model && !ambiguous)
        {
            const RE::NiTransform local = model->local;
            RE::NiPointer<RE::NiAVObject> scabbard;
            if (weapon_sheath)
            {
                scabbard = retain_scabbard(*model, weapon_sheath, left, already_mounted);
                mount_model(*model, *weapon_sheath, local);
                ++attached;
                if (animation::detailed_animation_trace())
                    logger::info("SCOPY SHEATH actor={:08x} request={} capture={} form={:08x} side={} node='{}' scabbard='{}'",
                        source.GetFormID(), ids.request, ids.capture, form->GetFormID(), hand == 0 ? "right" : "left",
                        trace_object_name(weapon_sheath), trace_object_name(scabbard.get()));
            }
            else
            {
                model->SetAppCulled(true);
                ++missing;
                logger::warn("SCOPY SHEATH actor={:08x} request={} capture={} form={:08x} side={} outcome=missing-node",
                    source.GetFormID(), ids.request, ids.capture, form->GetFormID(), hand == 0 ? "right" : "left");
            }
            if (mounts)
                mounts->push_back({ model, form->GetFormID(), hand, !weapon_sheath, std::move(scabbard) });
            held.insert(model);
        }
        else ++missing;
        if (two_handed) break;
    }
    for (RE::NiAVObject* model : unplaced_weapons)
        if (!held.contains(model)) model->SetAppCulled(true);
    logger::info("SCOPY HELD actor={:08x} attached={} missing={} source-graph=read-only", source.GetFormID(), attached, missing);
}
PLUGIN_NAMESPACE_END
