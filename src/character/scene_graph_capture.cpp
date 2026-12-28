//
// Created by AmazingBuff on 2026/10/08.
//

#include "character/scene_graph.h"

#include "animation/settings.h"
#include "animation/diagnostic_trace.h"

#include "character/figure_audit.h"
#include "character/held_equipment.h"
#include "character/snapshot_transform.h"
#include "render/studio/figure_material.h"

#include <cmath>
#include <limits>
#include "RE/N/NiQuaternion.h"

PLUGIN_NAMESPACE_BEGIN

namespace
{
    constexpr size_t Max_Graph_Objects = 16384;

    // C-G6 v1: the retired-copy park moved from a function-local static to this
    // file-scope owner so the lifecycle ledger can read the total. Semantics are
    // unchanged: the heap owner intentionally survives static teardown until
    // native release is proven safe.
    std::vector<RE::NiPointer<RE::NiAVObject>>* const s_parked_graphs = new std::vector<RE::NiPointer<RE::NiAVObject>>;

    const char* trace_object_name(RE::NiAVObject const* object)
    {
        if (!object) return "<none>";
        const char* const name = object->name.c_str();
        return name && *name ? name : "<unnamed>";
    }

    // The source graph can be re-driven between the copy and the re-read (the paused
    // world still runs animation and physics), so per-node transforms are compared with
    // a tolerance and only the object set decides the outcome. Exact float equality
    // reported drifts of a few ULPs as a changed source graph.
    constexpr float Source_Drift_Epsilon = 0.001f;
    constexpr float Source_Drift_Tight_Epsilon = 0.000001f;

    struct GraphInventory
    {
        std::vector<RE::NiAVObject*> objects;
        std::vector<RE::NiPointer<RE::NiAVObject>> keep_alive;
        std::unordered_set<RE::NiAVObject*> nodes;
        std::unordered_set<RE::NiSkinInstance*> skins;
        std::unordered_set<RE::BSShaderProperty*> properties;
        std::unordered_set<const void*> mutable_buffers;
        std::unordered_set<const RE::NiTransform*> bone_transforms;
        std::unordered_set<RE::BSRenderPass*> passes;
        size_t geometries;
        size_t dynamic_geometries;
    };

    // Recompute a subtree's world transforms by composing a world-space delta onto the captured
    // worlds are copied without advancing source controllers.

    bool transform_drifted(const RE::NiTransform& lhs, const RE::NiTransform& rhs, float epsilon)
    {
        if (std::abs(lhs.scale - rhs.scale) > epsilon)
            return true;
        for (int row = 0; row < 3; ++row)
            for (int column = 0; column < 3; ++column)
                if (std::abs(lhs.rotate.entry[row][column] - rhs.rotate.entry[row][column]) > epsilon)
                    return true;
        return lhs.translate.GetDistance(rhs.translate) > epsilon;
    }

    bool bound_drifted(const RE::NiBound& lhs, const RE::NiBound& rhs, float epsilon)
    {
        return lhs.center.GetDistance(rhs.center) > epsilon || std::abs(lhs.radius - rhs.radius) > epsilon;
    }

    void record_passes(GraphInventory& inventory, RE::BSShaderProperty* property)
    {
        const auto record = [&](RE::BSRenderPass* pass)
        {
            while (pass && inventory.passes.size() < Max_Graph_Objects)
            {
                if (!inventory.passes.insert(pass).second)
                    break;
                pass = pass->next;
            }
        };
        record(property->renderPassList.head);
        record(property->debugRenderPassList.head);
        if (RE::BSLightingShaderProperty* lighting = netimmerse_cast<RE::BSLightingShaderProperty*>(property))
        {
            for (const RE::BSShaderProperty::RenderPassArray& queue : lighting->arrayQueue)
                record(queue.head);
            record(lighting->shadowMapOrMaskPasses.head);
            record(lighting->occlusionPasses.head);
            record(lighting->volumetricShadowUtilityPasses.head);
            record(lighting->depthPass);
        }
    }

    bool inventory_graph(RE::NiAVObject* root, GraphInventory& out)
    {
        out.geometries = 0;
        out.dynamic_geometries = 0;
        std::vector<RE::NiAVObject*> pending{ root };
        while (!pending.empty())
        {
            RE::NiAVObject* object = pending.back();
            pending.pop_back();
            if (!out.nodes.insert(object).second || out.nodes.size() > Max_Graph_Objects)
                return false;
            out.objects.push_back(object);
            out.keep_alive.emplace_back(object);
            out.bone_transforms.insert(&object->world);
            if (RE::NiNode* node = object->AsNode())
            {
                for (const RE::NiPointer<RE::NiAVObject>& child : node->children)
                    if (child)
                        pending.push_back(child.get());
            }
            if (RE::BSGeometry* geometry = object->AsGeometry())
            {
                ++out.geometries;
                const RE::BSGeometry::GEOMETRY_RUNTIME_DATA& runtime = geometry->GetGeometryRuntimeData();
                if (RE::BSShaderProperty* property = runtime.shaderProperty.get())
                {
                    out.properties.insert(property);
                    if (property->lightData)
                        out.mutable_buffers.insert(property->lightData);
                    record_passes(out, property);
                }
                if (RE::NiSkinInstance* skin = runtime.skinInstance.get())
                {
                    out.skins.insert(skin);
                    for (const void* buffer : { static_cast<const void*>(skin->bones), static_cast<const void*>(skin->boneWorldTransforms), static_cast<const void*>(skin->boneMatrices), static_cast<const void*>(skin->prevBoneMatrices), static_cast<const void*>(skin->skinToWorldWorldToSkinMatrix) })
                        if (buffer)
                            out.mutable_buffers.insert(buffer);
                }
                if (RE::BSDynamicTriShape* dynamic = object->AsDynamicTriShape())
                {
                    ++out.dynamic_geometries;
                    if (dynamic->GetDynamicTrishapeRuntimeData().dynamicData)
                        out.mutable_buffers.insert(dynamic->GetDynamicTrishapeRuntimeData().dynamicData);
                }
            }
        }
        return true;
    }

    struct SourceDiff
    {
        bool root_same;
        bool parent_same;
        bool same_object_set;
        bool local_drift;
        size_t world_tight;
        size_t world_loose;
        size_t bound_loose;
        size_t skin_bones;
    };

    SourceDiff diff_source_graph(RE::NiAVObject* root, const GraphInventory& before, const std::vector<RE::NiTransform>& worlds, const std::vector<RE::NiTransform>& locals,
        const std::vector<RE::NiBound>& bounds, RE::NiNode* parent, bool root_still_current)
    {
        SourceDiff diff{ root_still_current, root->parent == parent, true, false, 0, 0, 0, 0 };
        GraphInventory after{};
        if (!inventory_graph(root, after) || after.objects.size() != before.objects.size() || after.geometries != before.geometries)
            diff.same_object_set = false;
        else
            for (size_t i = 0; i < before.objects.size(); ++i)
                if (before.objects[i] != after.objects[i])
                {
                    diff.same_object_set = false;
                    break;
                }
        for (size_t i = 0; i < before.objects.size(); ++i)
        {
            RE::NiAVObject* object = before.objects[i];
            if (transform_drifted(object->local, locals[i], Source_Drift_Tight_Epsilon))
                diff.local_drift = true;
            if (transform_drifted(object->world, worlds[i], Source_Drift_Tight_Epsilon))
                ++diff.world_tight;
            if (transform_drifted(object->world, worlds[i], Source_Drift_Epsilon))
                ++diff.world_loose;
            if (bound_drifted(object->worldBound, bounds[i], Source_Drift_Epsilon))
                ++diff.bound_loose;
        }
        for (RE::NiSkinInstance* skin : before.skins)
        {
            if (!skin->skinData)
                continue;
            const uint32_t count = std::min(skin->allocatedSize, skin->skinData->GetBoneCount());
            for (uint32_t i = 0; i < count; ++i)
                if (skin->bones && skin->bones[i] && before.bone_transforms.contains(&skin->bones[i]->world))
                    ++diff.skin_bones;
        }
        logger::info("SCOPY SOURCE-DIFF capture-diff root-same={} parent-same={} object-set-same={} local-drift={} world-tight={} world-loose={} bound-loose={} objects={} skin-bones={}",
            diff.root_same, diff.parent_same, diff.same_object_set, diff.local_drift, diff.world_tight, diff.world_loose, diff.bound_loose, before.objects.size(), diff.skin_bones);
        return diff;
    }

    bool audit_copy(const GraphInventory& source, const GraphInventory& copy)
    {
        size_t shared_nodes = 0;
        size_t shared_skins = 0;
        size_t shared_properties = 0;
        size_t shared_buffers = 0;
        size_t shared_passes = 0;
        size_t external_roots = 0;
        size_t external_bones = 0;
        size_t external_transforms = 0;
        size_t external_pass_geometry = 0;
        size_t external_fade_nodes = 0;
        size_t unbound_slots = 0;
        size_t invalid_arrays = 0;
        for (RE::NiAVObject* object : copy.objects)
            shared_nodes += source.nodes.contains(object) ? 1 : 0;
        for (RE::BSShaderProperty* property : copy.properties)
        {
            shared_properties += source.properties.contains(property) ? 1 : 0;
            if (property->fadeNode && !copy.nodes.contains(property->fadeNode))
                ++external_fade_nodes;
        }
        for (const void* buffer : copy.mutable_buffers)
            shared_buffers += source.mutable_buffers.contains(buffer) ? 1 : 0;
        for (RE::BSRenderPass* pass : copy.passes)
        {
            shared_passes += source.passes.contains(pass) ? 1 : 0;
            if (pass->geometry && !copy.nodes.contains(pass->geometry))
                ++external_pass_geometry;
        }

        for (RE::NiSkinInstance* skin : copy.skins)
        {
            if (source.skins.contains(skin))
            {
                ++shared_skins;
                continue;
            }
            if (!skin->rootParent || !copy.nodes.contains(skin->rootParent))
                ++external_roots;
            if (!skin->skinData || skin->numMatrices > skin->allocatedSize)
            {
                ++invalid_arrays;
                continue;
            }
            const uint32_t count = std::min(skin->allocatedSize, skin->skinData->GetBoneCount());
            if (skin->bones && !source.mutable_buffers.contains(skin->bones))
            {
                for (uint32_t i = 0; i < count; ++i)
                {
                    if (!skin->bones[i])
                        ++unbound_slots;
                    else if (!copy.nodes.contains(skin->bones[i]))
                        ++external_bones;
                }
            }
            else if (!skin->bones)
                unbound_slots += count;
            if (skin->boneWorldTransforms && !source.mutable_buffers.contains(skin->boneWorldTransforms))
            {
                for (uint32_t i = 0; i < count; ++i)
                    if (skin->boneWorldTransforms[i] && !copy.bone_transforms.contains(skin->boneWorldTransforms[i]))
                        ++external_transforms;
            }
        }
        logger::info("SCOPY AUDIT shared-nodes={} shared-skins={} shared-properties={} shared-buffers={} shared-passes={} external-roots={} external-bones={} external-transforms={} external-pass-geometry={} external-fade-nodes={} invalid-arrays={} unbound-slots={}",
            shared_nodes, shared_skins, shared_properties, shared_buffers, shared_passes, external_roots, external_bones, external_transforms, external_pass_geometry, external_fade_nodes, invalid_arrays, unbound_slots);
        logger::info("SCOPY CENSUS source-nodes={} copy-nodes={} source-geoms={} copy-geoms={} source-skins={} copy-skins={} source-dynamic={} copy-dynamic={}",
            source.nodes.size(), copy.nodes.size(), source.geometries, copy.geometries, source.skins.size(), copy.skins.size(), source.dynamic_geometries, copy.dynamic_geometries);
        return shared_nodes == 0 && shared_skins == 0 && shared_properties == 0 && shared_buffers == 0 && shared_passes == 0 &&
            external_roots == 0 && external_bones == 0 && external_transforms == 0 && external_pass_geometry == 0 && external_fade_nodes == 0 && invalid_arrays == 0 &&
            source.nodes.size() == copy.nodes.size() && source.geometries == copy.geometries && copy.geometries > 0;
    }
}

void SceneGraph::retire_graph(RE::NiPointer<RE::NiAVObject> graph)
{
    if (!graph) return;
    static constexpr size_t s_warning_threshold = 12;
    s_parked_graphs->push_back(std::move(graph));
    logger::info("SCOPY PARK actor={:08x} scope=process retained-total={} retention=intentional-process-lifetime",
        source_id(), s_parked_graphs->size());
    if (s_parked_graphs->size() == s_warning_threshold + 1)
        logger::warn("SCOPY PARK scope=process diagnostic-threshold={} retained-total={} retention=intentional-process-lifetime memory-bound=none",
            s_warning_threshold, s_parked_graphs->size());
}

std::size_t parked_graph_total() noexcept
{
    return s_parked_graphs->size();
}

RE::NiPointer<RE::NiAVObject> SceneGraph::capture_graph(RE::Actor& actor)
{
    // Re-select the target on the graph this capture produces: the cached one now points into the
    // parked copy the panel no longer draws. The idle's joints are the same kind of per-graph state.
    ++m_capture_id;
    RE::Actor* const player = &actor;
    RE::NiPointer<RE::NiAVObject> source(actor.Get3D(false));
    if (!source || !source->AsNode() || !std::isfinite(source->world.scale) || std::abs(source->world.scale) < 0.0001f)
    {
        logger::warn("SCOPY FAILED capture={} reason=no-valid-third-person-root", m_capture_id);
        return {};
    }
    GraphInventory source_inventory{};
    if (!inventory_graph(source.get(), source_inventory))
    {
        logger::error("SCOPY FAILED capture={} reason=source-cycle-or-object-limit", m_capture_id);
        return {};
    }
    const bool show_ied = animation::show_ied_displays();
    const std::optional<std::size_t> ied_signature = show_ied && ied_display_provider_loaded() ?
        std::optional{ ied_display_signature(*source) } : std::nullopt;
    std::vector<RE::NiTransform> source_worlds;
    std::vector<RE::NiTransform> source_locals;
    std::vector<RE::NiBound> source_bounds;
    const bool trace_source = animation::detailed_animation_trace() && m_source_snapshot_request != m_monitor.request_generation;
    std::array<std::size_t, animation::Trace_Body_Nodes.size()> trace_indices;
    if (trace_source) trace_indices.fill(std::numeric_limits<std::size_t>::max());
    for (RE::NiAVObject* object : source_inventory.objects)
    {
        if (trace_source)
        {
            const std::string_view name = object->name.c_str() ? object->name.c_str() : "";
            const auto found = std::ranges::find(animation::Trace_Body_Nodes, name);
            if (found != animation::Trace_Body_Nodes.end())
            {
                const std::size_t slot = static_cast<std::size_t>(found - animation::Trace_Body_Nodes.begin());
                if (trace_indices[slot] == std::numeric_limits<std::size_t>::max()) trace_indices[slot] = source_locals.size();
            }
        }
        source_worlds.push_back(object->world);
        source_locals.push_back(object->local);
        source_bounds.push_back(object->worldBound);
    }
    if (trace_source)
    {
        m_source_snapshot_request = m_monitor.request_generation;
        logger::info("SCOPY SOURCE-SNAPSHOT actor={:08x} request={} accepted-request={} capture={} graph={} snapshot=paused-source phase=before-clone nodes=15 translation-units=game scale=ratio rotation=qxyzw",
            source_id(), m_monitor.request_generation, m_animation.diagnostic_accepted_request(), m_capture_id, static_cast<void*>(source.get()));
        for (std::size_t slot = 0; slot < trace_indices.size(); ++slot)
        {
            const std::size_t index = trace_indices[slot];
            if (index == std::numeric_limits<std::size_t>::max())
            {
                logger::info("SCOPY SOURCE-NODE actor={:08x} request={} capture={} requested='{}' node=missing",
                    source_id(), m_monitor.request_generation, m_capture_id, animation::Trace_Body_Nodes[slot]);
                continue;
            }
            RE::NiAVObject const* const object = source_inventory.objects[index];
            const RE::NiTransform& local = source_locals[index];
            const RE::NiTransform& world = source_worlds[index];
            const RE::NiQuaternion local_q(local.rotate), world_q(world.rotate);
            logger::info("SCOPY SOURCE-NODE actor={:08x} request={} capture={} requested='{}' node={} name='{}' parent={} parent-name='{}' local-t=({:.4f},{:.4f},{:.4f}) local-qxyzw=({:.4f},{:.4f},{:.4f},{:.4f}) local-s={:.6f} world-t=({:.4f},{:.4f},{:.4f}) world-qxyzw=({:.4f},{:.4f},{:.4f},{:.4f}) world-s={:.6f}",
                source_id(), m_monitor.request_generation, m_capture_id, animation::Trace_Body_Nodes[slot], static_cast<void const*>(object), trace_object_name(object),
                static_cast<void*>(object->parent), trace_object_name(object->parent),
                local.translate.x, local.translate.y, local.translate.z, local_q.x, local_q.y, local_q.z, local_q.w, local.scale,
                world.translate.x, world.translate.y, world.translate.z, world_q.x, world_q.y, world_q.z, world_q.w, world.scale);
        }
    }
    RE::NiNode* const source_parent = source->parent;
    logger::info("SCOPY BEGIN capture={} actor={:08x} source={} parent={} nodes={} geoms={} api=NiObject::Clone id=68835/70187", m_capture_id, player->GetFormID(),
        static_cast<void*>(source.get()), static_cast<void*>(source_parent), source_inventory.nodes.size(), source_inventory.geometries);

    RE::NiPointer<RE::NiObject> copied(source->Clone());
    logger::info("SCOPY CLONE-RETURN capture={} copy={}", m_capture_id, static_cast<void*>(copied.get()));
    RE::NiNode* root = copied ? copied->AsNode() : nullptr;
    if (!root || root == source.get() || root->parent)
    {
        logger::error("SCOPY FAILED capture={} reason=null-aliased-or-parented-root", m_capture_id);
        return {};
    }
    GraphInventory copy_inventory{};
    if (!inventory_graph(root, copy_inventory))
    {
        logger::error("SCOPY FAILED capture={} reason=copy-cycle-or-object-limit", m_capture_id);
        return {};
    }
    const SourceDiff diff = diff_source_graph(source.get(), source_inventory, source_worlds, source_locals, source_bounds, source_parent, player->Get3D(false) == source.get());
    if (!diff.same_object_set)
    {
        logger::error("SCOPY BLOCKED capture={} reason=source-object-set-differs (no pose or draw was performed)", m_capture_id);
        return {};
    }
    const bool accepted = audit_copy(source_inventory, copy_inventory);
    if (!accepted)
    {
        logger::error("SCOPY BLOCKED capture={} reason=isolation-audit (no pose or draw was performed)", m_capture_id);
        return {};
    }
    for (size_t i = 0; i < source_inventory.objects.size(); ++i)
    {
        RE::NiAVObject* original = source_inventory.objects[i];
        RE::NiAVObject* target = copy_inventory.objects[i];
        if (original->name != target->name || std::strcmp(original->GetRTTI()->GetName(), target->GetRTTI()->GetName()) != 0)
        {
            logger::error("SCOPY BLOCKED capture={} reason=structural-correspondence index={} source-name='{}' copy-name='{}'", m_capture_id, i, original->name.c_str(), target->name.c_str());
            return {};
        }
    }
    // Only pair geometries once both isolation and structural correspondence have passed.
    align_figure_materials(source_inventory.objects, copy_inventory.objects, m_capture_id);
    size_t removed_controllers = 0;
    size_t removed_collisions = 0;
    for (size_t i = 0; i < copy_inventory.objects.size(); ++i)
    {
        RE::NiAVObject* object = copy_inventory.objects[i];
        const RE::NiAVObject& original = *source_inventory.objects[i];
        object->world = source_worlds[i];
        object->previousWorld = object->world;
        object->worldBound = source_bounds[i];
        if (show_ied && is_in_ied_display(original))
            object->SetAppCulled(!ied_display_visible(original, *source));
        removed_controllers += object->controllers ? 1 : 0;
        removed_collisions += object->collisionObject ? 1 : 0;
        object->controllers = nullptr;
        object->collisionObject = nullptr;
        object->SetUserData(nullptr);
    }
    for (RE::BSShaderProperty* property : copy_inventory.properties)
    {
        removed_controllers += property->controllers ? 1 : 0;
        property->controllers = nullptr;
    }
    hold_copy_equipment(actor, source_inventory.objects, copy_inventory.objects, &m_held_mounts,
        { m_monitor.request_generation, m_animation.diagnostic_accepted_request(), m_capture_id });
    logger::info("SCOPY READY actor={:08x} capture={} controllers-removed={} collisions-removed={}",
        actor.GetFormID(), m_capture_id, removed_controllers, removed_collisions);
    if (animation::detailed_animation_trace())
        for (RE::NiAVObject* object : copy_inventory.objects)
            if (object->AsGeometry())
                logger::info("SCOPY GEOMETRY capture={} name='{}' type='{}'", m_capture_id, object->name.c_str() ? object->name.c_str() : "", object->GetRTTI()->GetName());
    if (ied_signature) m_monitor.ied_displays.captured(*ied_signature);
    return RE::NiPointer<RE::NiAVObject>(root);
}

PLUGIN_NAMESPACE_END
