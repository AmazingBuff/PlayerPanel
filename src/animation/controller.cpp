#include "animation/controller.h"
#include "animation/clip.h"
#include "animation/idle_policy.h"
#include "animation/oar/query.h"
#include "animation/pose.h"
#include "animation/preview_clip.h"
#include "character/snapshot_transform.h"
#include "RE/A/Actor.h"
#include "RE/A/AnimationFileManagerSingleton.h"
#include "RE/B/BSAnimationGraphManager.h"
#include "RE/B/BShkbAnimationGraph.h"
#include "RE/H/hkaAnimationBinding.h"
#include "RE/H/hkbAnimationBindingSet.h"
#include "RE/H/hkbBehaviorGraph.h"
#include "RE/H/hkbCharacterData.h"
#include "RE/H/hkbCharacterSetup.h"
#include "RE/H/hkbCharacterStringData.h"
#include "RE/H/hkaAnimation.h"
#include "RE/H/hkaSkeleton.h"
#include "RE/S/SpellItem.h"
#include "RE/T/TESObjectLIGH.h"
#include "RE/T/TESObjectWEAP.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#undef MEM_COMMIT
#undef PAGE_NOACCESS

PLUGIN_NAMESPACE_BEGIN
namespace animation
{
namespace
{
    constexpr double Idle_Blend_Seconds = 0.3;

    bool readable(void const* address, std::size_t size)
    {
        if (!address)
            return false;
        REX::W32::MEMORY_BASIC_INFORMATION info{};
        if (!REX::W32::VirtualQuery(address, &info, sizeof(info)) || info.state != REX::W32::MEM_COMMIT ||
            (info.protect & (REX::W32::PAGE_NOACCESS | 0x100)) != 0)
            return false;
        const std::uintptr_t first = reinterpret_cast<std::uintptr_t>(address);
        const std::uintptr_t end = reinterpret_cast<std::uintptr_t>(info.baseAddress) + info.regionSize;
        return first <= end && size <= end - first;
    }

    RE::BSTSmartPointer<RE::BShkbAnimationGraph> source_graph(RE::Actor& source)
    {
        RE::BSTSmartPointer<RE::BSAnimationGraphManager> manager;
        if (!source.GetAnimationGraphManager(manager) || !manager)
            return {};
        RE::BSTSmartPointer<RE::BShkbAnimationGraph> fallback;
        for (RE::BSTSmartPointer<RE::BShkbAnimationGraph> const& graph : manager->graphs)
        {
            if (!graph || graph->holder != &source || !graph->characterInstance.setup ||
                !graph->characterInstance.setup->animationSkeleton || !graph->characterInstance.setup->data ||
                !graph->characterInstance.setup->data->stringData)
                continue;
            if (graph->rootNode == source.Get3D(false))
                return graph;
            char const* const project_name = graph->projectName.c_str();
            const std::string name = normalized_path(project_name ? project_name : "");
            if (!fallback && name.find("1stperson") == std::string::npos)
                fallback = graph;
        }
        return fallback;
    }

    RE::hkbAnimationBindingSet* binding_set(RE::hkbCharacter& character)
    {
        auto* set = character.animationBindingSet.get();
        if (set)
            return set;
        return character.setup ? character.setup->animationBindingSet.get() : nullptr;
    }

    RE::hkaAnimationBinding* lookup_binding(RE::hkbCharacter& character, std::uint16_t index)
    {
        auto* set = binding_set(character);
        if (!set || !readable(set, sizeof(*set)) || static_cast<std::size_t>(index) >= set->bindings.size() ||
            !readable(set->bindings.data(),
                (static_cast<std::size_t>(index) + 1u) * sizeof(set->bindings[0])))
            return nullptr;
        const void* entry = set->bindings[index];
        if (!readable(entry, 0x18))
            return nullptr;
        RE::hkaAnimationBinding* binding = nullptr;
        std::memcpy(&binding, static_cast<const std::byte*>(entry) + 0x10, sizeof(binding));
        return binding;
    }

    IdleRightHand source_right_hand(RE::Actor& source)
    {
        RE::TESForm* const right = source.GetEquippedObject(false);
        if (!right)
            return IdleRightHand::empty;
        auto* const weapon = right->As<RE::TESObjectWEAP>();
        return classify_idle_right_hand(true, weapon != nullptr,
            weapon ? static_cast<std::uint32_t>(weapon->GetWeaponType()) : 0);
    }

    IdleContext source_idle_context(RE::Actor& source)
    {
        RE::TESForm* const left = source.GetEquippedObject(true);
        const bool left_torch = left && left->As<RE::TESObjectLIGH>();
        return classify_idle_context(left_torch, source_right_hand(source));
    }

    IdleTimeSignals source_idle_time_signals(RE::Actor& source)
    {
        IdleTimeSignals signals{
            .moving = source.IsMoving(),
            .attacking = source.IsAttacking(),
            .blocking = source.IsBlocking(),
        };
        const RE::ActorState* const actor_state = source.AsActorState();
        if (actor_state && actor_state->GetWeaponState() > RE::WEAPON_STATE::kSheathed)
        {
            const auto check_hand = [&](bool left_hand)
            {
                RE::TESForm* const equipped = source.GetEquippedObject(left_hand);
                if (!equipped)
                    return;
                if (auto* const spell = equipped->As<RE::SpellItem>())
                {
                    signals.casting = signals.casting || source.IsCasting(spell);
                    return;
                }
                auto* const weapon = equipped->As<RE::TESObjectWEAP>();
                if (weapon && weapon->IsStaff())
                {
                    std::int32_t staff_state = 0;
                    signals.using_staff = signals.using_staff ||
                        (source.GetGraphVariableInt("iState", staff_state) && staff_state == 10);
                }
            };
            check_hand(false);
            check_hand(true);
        }
        bool shouting = false;
        if (source.GetGraphVariableBool("IsShouting", shouting))
            signals.shouting = shouting;
        return signals;
    }

    oar::PreviewState make_preview_state(bool drawn, double idle_seconds)
    {
        oar::PreviewState state;
        state.weapon_drawn = drawn;
        if (std::isfinite(idle_seconds) && idle_seconds >= 0.0)
            (void)oar::set_preview_idle_seconds(state, idle_preview_seconds(idle_seconds));
        else
            oar::clear_preview_idle_seconds(state);
        for (char const* name : { "Speed", "SpeedSampled", "Direction", "TurnDelta", "IsSneaking",
                 "IsSprinting", "IsSwimming", "bInJumpState", "IsInAir", "IsAttacking", "IsBlocking" })
            state.graph_variables.emplace(name, 0.0f);
        state.graph_variables.emplace("WeaponDrawn", drawn ? 1.0f : 0.0f);
        state.graph_variables.emplace("IsEquipping", 0.0f);
        state.graph_variables.emplace("IsUnequipping", 0.0f);
        return state;
    }

    oar::AnimationSelection direct_base_selection(oar::AnimationSelection selection,
        RE::hkbCharacter& character, std::string diagnostic = {})
    {
        selection.index = selection.base_index;
        selection.name = selection.base_name;
        selection.replaced = false;
        selection.replacement_key = 0;
        selection.reevaluate_on_loop = true;
        selection.interruptible = false;
        selection.interrupt_blend = 0.0f;
        selection.loop_blend = 0.0f;
        selection.variant = {};
        selection.variants.reset();
        if (!diagnostic.empty())
            selection.diagnostic = std::move(diagnostic);
        selection.binding_name = oar::animation_binding_name(character, selection.index);
        return selection;
    }

    bool materialize_variant(oar::AnimationSelection& selection, RE::hkbCharacter& character,
        oar::QuerySession& session)
    {
        if (!selection.found)
            return false;
        if (selection.variants)
        {
            const std::optional<oar::VariantPick> pick =
                session.conditions.variant(*selection.variants, selection.clip_key);
            std::string path;
            if (pick)
            {
                if (pick->position < selection.variants->sequence.size())
                    path = selection.variants->sequence[pick->position].path;
                else
                {
                    const auto at = std::ranges::find(selection.variants->random, pick->index);
                    if (at != selection.variants->random.end())
                    {
                        const auto position = static_cast<std::size_t>(at - selection.variants->random.begin());
                        if (position < selection.variants->random_paths.size())
                            path = selection.variants->random_paths[position];
                    }
                }
            }
            if (!pick || path.empty())
                selection = direct_base_selection(std::move(selection), character, "variant-unavailable");
            else
            {
                selection.variant = *pick;
                selection.index = pick->index;
                selection.name = std::move(path);
                selection.replaced = true;
            }
        }
        else if (!selection.replaced)
        {
            selection.index = selection.base_index;
            selection.name = selection.base_name;
        }
        selection.binding_name = oar::animation_binding_name(character, selection.index);
        return true;
    }

    oar::AnimationSelection fallback_selection(IdleFallbackAsset const& fallback, RE::hkbCharacter& character)
    {
        oar::AnimationSelection selection;
        selection.found = true;
        selection.base_index = fallback.index;
        selection.index = fallback.index;
        selection.base_name = fallback.path;
        selection.name = fallback.path;
        selection.binding_name = oar::animation_binding_name(character, fallback.index);
        return selection;
    }

    oar::AnimationSelection query_one(RE::TESObjectREFR& source, RE::hkbCharacter& character,
        std::span<std::string_view const> bases, bool drawn, double idle_seconds, oar::QuerySession& session,
        std::uint32_t channel, std::uint64_t diagnostic_request)
    {
        return oar::query_animation(source, character, bases, make_preview_state(drawn, idle_seconds), session,
            { channel, diagnostic_request });
    }

    void append_loop_key(std::vector<std::uint64_t>& keys, std::uint64_t key)
    {
        if (key != 0 && std::ranges::find(keys, key) == keys.end())
            keys.push_back(key);
    }

    void merge_loop_keys(std::vector<std::uint64_t>& target, std::span<std::uint64_t const> source)
    {
        for (std::uint64_t key : source)
            append_loop_key(target, key);
    }

    void append_candidate_base_fallbacks(std::vector<IdleFallbackAsset>& fallbacks,
        RE::hkbCharacter& character, IdleFamily family, std::span<std::string_view const> bases,
        oar::AnimationSelection const& primary_selection)
    {
        const IdleAssetKey primary = idle_asset_key(
            family, primary_selection.index, primary_selection.name);
        for (std::string_view candidate : bases)
        {
            const std::array<std::string_view, 1> singleton{ candidate };
            if (const std::optional<oar::BaseAnimation> base = oar::base_animation(character, singleton))
                (void)append_idle_fallback(fallbacks, family, base->index, base->name, primary);
        }
    }

    struct LayerSelectionResult
    {
        bool usable = false;
        IdleContext context = IdleContext::no_torch;
        IdleLayerRole role = IdleLayerRole::body;
        IdleFamily family = IdleFamily::none;
        std::uint64_t request = 0;
        oar::AnimationSelection selection;
        std::vector<std::uint64_t> loop_keys;
        std::vector<IdleFallbackAsset> fallbacks;
        PureTorchOutcome pure_torch = PureTorchOutcome::none;
    };

    std::string variant_report(oar::AnimationSelection const& selection)
    {
        if (selection.variant.index == 0xFFFF)
            return "-";
        if (selection.variant.position == std::numeric_limits<std::size_t>::max())
            return fmt::format("index={}", selection.variant.index);
        return fmt::format("index={},position={}", selection.variant.index, selection.variant.position);
    }

    void log_candidate(IdleFamily family, LayerSelectionResult const& result, oar::AnimationSelection const& selection,
        char const* label)
    {
        logger::info("MT_Idle torch candidate request={} role={} family={} label={} found={} replaced={} base-index={} index={} base='{}' path='{}' replacement={:016x} variant={} evaluated={} overrides={} diagnostic='{}'",
            result.request, idle_layer_role_name(result.role), idle_family_name(family), label, selection.found,
            selection.replaced, selection.base_index, selection.index, selection.base_name, selection.name,
            selection.replacement_key, variant_report(selection), selection.evaluated, selection.overrides,
            selection.diagnostic);
    }

    LayerSelectionResult query_body(RE::TESObjectREFR& source, RE::hkbCharacter& character,
        IdleContext context, double idle_seconds, oar::QuerySession& session, std::uint64_t request_id)
    {
        LayerSelectionResult result;
        result.context = context;
        result.role = IdleLayerRole::body;
        result.request = request_id;
        const bool drawn = idle_context_has_torch(context);

        if (context == IdleContext::torch_only)
        {
            static constexpr std::array<std::string_view, 1> s_tor{ "Animations\\TOR_Idle.hkx" };
            static constexpr std::array<std::string_view, 1> s_mt{ "Animations\\MT_Idle.hkx" };

            oar::AnimationSelection tor = query_one(source, character, s_tor, drawn, idle_seconds, session, 2,
                request_id);
            const bool tor_found = tor.found;
            const std::uint16_t tor_base_index = tor.base_index;
            const std::string tor_base_name = tor.base_name;
            if (tor.found)
            {
                (void)materialize_variant(tor, character, session);
                append_loop_key(result.loop_keys, tor.clip_key);
            }
            const bool tor_replacement_usable = tor.found && tor.replaced;
            log_candidate(IdleFamily::tor_idle, result, tor, "TOR_Idle");

            std::optional<oar::AnimationSelection> mt;
            std::optional<oar::BaseAnimation> mt_base;
            std::uint16_t mt_base_index = 0xFFFF;
            std::string mt_base_name;
            bool mt_replacement_usable = false;
            bool mt_base_available = false;
            if (!tor_replacement_usable)
            {
                mt = query_one(source, character, s_mt, drawn, idle_seconds, session, 2, request_id);
                mt_base_available = mt->found;
                mt_base_index = mt->base_index;
                mt_base_name = mt->base_name;
                if (mt->found)
                {
                    (void)materialize_variant(*mt, character, session);
                    append_loop_key(result.loop_keys, mt->clip_key);
                }
                mt_replacement_usable = mt->found && mt->replaced;
                log_candidate(IdleFamily::mt_idle, result, *mt, "MT_Idle");
            }
            else
            {
                mt_base = oar::base_animation(character, s_mt);
                mt_base_available = mt_base.has_value();
                if (mt_base)
                {
                    mt_base_index = mt_base->index;
                    mt_base_name = mt_base->name;
                }
            }

            result.pure_torch = choose_pure_torch_outcome(tor_replacement_usable, tor_found,
                mt_replacement_usable, mt_base_available);
            switch (result.pure_torch)
            {
            case PureTorchOutcome::tor_replacement:
                result.family = IdleFamily::tor_idle;
                result.selection = std::move(tor);
                result.usable = true;
                break;
            case PureTorchOutcome::mt_replacement:
                result.family = IdleFamily::mt_idle;
                result.selection = std::move(*mt);
                result.usable = true;
                break;
            case PureTorchOutcome::base_tor:
                result.family = IdleFamily::tor_idle;
                result.selection = direct_base_selection(std::move(tor), character);
                result.usable = true;
                break;
            case PureTorchOutcome::base_mt:
                result.family = IdleFamily::mt_idle;
                if (mt)
                    result.selection = direct_base_selection(std::move(*mt), character);
                else
                {
                    result.selection = direct_base_selection(std::move(tor), character);
                    result.selection.index = result.selection.base_index = mt_base->index;
                    result.selection.name = result.selection.base_name = mt_base->name;
                    result.selection.binding_name = oar::animation_binding_name(character, mt_base->index);
                }
                result.usable = true;
                break;
            case PureTorchOutcome::none: break;
            }

            if (!result.usable)
                return result;

            const IdleAssetKey primary = idle_asset_key(
                result.family, result.selection.index, result.selection.name);
            if (tor_found && tor_base_index != 0xFFFF)
                (void)append_idle_fallback(result.fallbacks, IdleFamily::tor_idle,
                    tor_base_index, tor_base_name, primary);
            if (mt_base_index != 0xFFFF)
                (void)append_idle_fallback(result.fallbacks, IdleFamily::mt_idle,
                    mt_base_index, mt_base_name, primary);

            logger::info("MT_Idle torch outcome request={} outcome={} family={} origin={} base='{}' path='{}' replacement={:016x} variant={} diagnostic='{}'",
                request_id, pure_torch_outcome_name(result.pure_torch), idle_family_name(result.family),
                idle_origin_name(result.selection.replaced ? IdleAssetOrigin::oar_replacement : IdleAssetOrigin::base_table),
                result.selection.base_name, result.selection.name, result.selection.replacement_key,
                variant_report(result.selection), result.selection.diagnostic);
            return result;
        }

        const auto bases = idle_body_bases(context);
        result.family = idle_body_family_for_context(context);
        result.selection = query_one(source, character, bases, drawn, idle_seconds, session, 2, request_id);
        if (!result.selection.found)
            return result;
        (void)materialize_variant(result.selection, character, session);
        result.usable = true;
        append_loop_key(result.loop_keys, result.selection.clip_key);
        append_candidate_base_fallbacks(result.fallbacks, character, result.family, bases, result.selection);
        if (context == IdleContext::torch_with_unsupported_right)
        {
            logger::warn("MT_Idle request={} context={} torch-layer=unsupported right={} outcome=mt-idle-safe-fallback family={} base='{}' path='{}'",
                request_id, idle_context_name(context), idle_right_hand_name(IdleRightHand::unsupported),
                idle_family_name(result.family), result.selection.base_name, result.selection.name);
        }
        return result;
    }

    LayerSelectionResult query_arm(RE::TESObjectREFR& source, RE::hkbCharacter& character,
        IdleContext context, double idle_seconds, oar::QuerySession& session, std::uint64_t request_id)
    {
        LayerSelectionResult result;
        result.context = context;
        result.role = IdleLayerRole::left_arm;
        result.request = request_id;
        const auto bases = idle_arm_bases(context);
        if (bases.empty())
            return result;
        result.family = idle_arm_family_for_context(context);
        result.selection = query_one(source, character, bases, true, idle_seconds, session, 3, request_id);
        if (!result.selection.found)
            return result;
        (void)materialize_variant(result.selection, character, session);
        result.usable = true;
        append_loop_key(result.loop_keys, result.selection.clip_key);
        append_candidate_base_fallbacks(result.fallbacks, character, result.family, bases, result.selection);
        return result;
    }

    const char* selection_origin(oar::AnimationSelection const& selection)
    {
        return idle_origin_name(selection.replaced ? IdleAssetOrigin::oar_replacement : IdleAssetOrigin::base_table);
    }

    enum class LayerPollStatus
    {
        pending,
        ready,
        failed
    };

    enum class BindOutcome
    {
        ready,
        pending,
        rejected
    };

    class LoadedLayer
    {
    public:
        using Clock = std::chrono::steady_clock;

        LoadedLayer(RE::BShkbAnimationGraph& graph, RE::hkRefPtr<RE::hkbBehaviorGraph> behavior,
            IdleLayerRole role, IdleFamily family, std::uint64_t request, oar::AnimationSelection selection,
            std::vector<IdleFallbackAsset> fallbacks)
            : m_graph(&graph), m_behavior(std::move(behavior)), m_role(role), m_family(family),
              m_request(request), m_selection(std::move(selection)), m_fallbacks(std::move(fallbacks))
        {
            queue_current();
        }

        ~LoadedLayer()
        {
            release_carrier();
        }

        LoadedLayer(LoadedLayer const&) = delete;
        LoadedLayer& operator=(LoadedLayer const&) = delete;

        [[nodiscard]] bool ready() const { return m_playback.valid(); }
        [[nodiscard]] bool take_fell_back() noexcept { return std::exchange(m_fell_back, false); }
        [[nodiscard]] IdleLayerRole role() const { return m_role; }
        [[nodiscard]] IdleFamily family() const { return m_family; }
        [[nodiscard]] oar::AnimationSelection const& selection() const { return m_selection; }
        [[nodiscard]] ClipPlayback const& playback() const { return m_playback; }

        bool rebind(RE::NiAVObject& root)
        {
            m_playback = {};
            m_bind_pending = true;
            m_started = Clock::now();
            if (!m_retained_binding)
                return false;
            const BindOutcome outcome = install_playback(m_retained_binding.get(), root, true);
            if (outcome == BindOutcome::ready)
                return true;
            logger::warn("MT_Idle retarget request={} role={} outcome=pending reason=rebind path='{}'",
                m_request, idle_layer_role_name(m_role), m_selection.name);
            return false;
        }

        LayerPollStatus poll(RE::NiAVObject* root)
        {
            if (m_failed)
                return LayerPollStatus::failed;
            if (ready())
                return LayerPollStatus::ready;
            if (!root || !m_graph)
                return LayerPollStatus::pending;

            PreviewContext preview_context(&m_graph->characterInstance, m_behavior.get());
            auto* loader = RE::AnimationFileManagerSingleton::GetSingleton();
            if (loader && m_carrier.user_data() == 8)
                loader->Load(preview_context.get(), m_carrier.get(), nullptr);

            if (m_bind_pending && m_retained_binding)
            {
                const BindOutcome outcome = install_playback(m_retained_binding.get(), *root, true);
                if (outcome == BindOutcome::ready)
                    return LayerPollStatus::ready;
                if (outcome == BindOutcome::rejected)
                    return activate_fallback("rebind-rejected") ? LayerPollStatus::pending : LayerPollStatus::failed;
            }
            else if (RE::hkaAnimationBinding* const binding = lookup_binding(m_graph->characterInstance, m_selection.index))
            {
                const BindOutcome outcome = install_playback(binding, *root, false);
                if (outcome == BindOutcome::ready)
                    return LayerPollStatus::ready;
                if (outcome == BindOutcome::rejected)
                    return activate_fallback("binding-rejected") ? LayerPollStatus::pending : LayerPollStatus::failed;
            }

            if (Clock::now() - m_started > std::chrono::seconds(2))
            {
                logger::warn("MT_Idle load request={} role={} outcome=timeout index={} path='{}'",
                    m_request, idle_layer_role_name(m_role), m_selection.index, m_selection.name);
                return activate_fallback("load-timeout") ? LayerPollStatus::pending : LayerPollStatus::failed;
            }
            return LayerPollStatus::pending;
        }

    private:
        void release_carrier()
        {
            m_playback = {};
            m_retained_binding.reset();
            if (m_queued && m_carrier.user_data())
            {
                alignas(16) std::array<std::byte, sizeof(RE::hkbCharacter)> storage{};
                auto* pinned = m_behavior.get();
                std::memcpy(storage.data() + 0x58, &pinned, sizeof(pinned));
                PreviewContext preview_context(reinterpret_cast<RE::hkbCharacter*>(storage.data()), pinned);
                if (auto* loader = RE::AnimationFileManagerSingleton::GetSingleton())
                    loader->Unload(preview_context.get(), m_carrier.get(), nullptr);
            }
            m_queued = false;
            m_carrier.reset();
        }

        void queue_current()
        {
            release_carrier();
            m_failed = false;
            m_bind_pending = false;
            if (!m_graph)
            {
                m_failed = true;
                return;
            }
            m_carrier.initialize(m_selection.index, m_selection.name, true);
            auto* loader = RE::AnimationFileManagerSingleton::GetSingleton();
            if (!loader)
            {
                logger::warn("MT_Idle load request={} role={} outcome=unavailable reason=loader path='{}'",
                    m_request, idle_layer_role_name(m_role), m_selection.name);
                m_failed = true;
                return;
            }
            PreviewContext preview_context(&m_graph->characterInstance, m_behavior.get());
            loader->Queue(preview_context.get(), m_carrier.get(), nullptr);
            m_queued = true;
            m_started = Clock::now();
            logger::info("MT_Idle load request={} role={} outcome=queued index={} base-index={} path='{}' replacement={:016x}",
                m_request, idle_layer_role_name(m_role), m_selection.index, m_selection.base_index,
                m_selection.name, m_selection.replacement_key);
        }

        BindOutcome install_playback(RE::hkaAnimationBinding* binding, RE::NiAVObject& root, bool quiet)
        {
            if (!binding || !readable(binding, sizeof(*binding)))
                return BindOutcome::pending;
            if (binding->blendHint != RE::hkaAnimationBinding::BlendHint::kNormal)
            {
                if (!quiet)
                    logger::warn("MT_Idle bind request={} role={} outcome=rejected reason=additive path='{}'",
                        m_request, idle_layer_role_name(m_role), m_selection.name);
                return BindOutcome::rejected;
            }
            ClipPlayback next{};
            std::string mapping;
            std::string coverage;
            if (resolve_binding_playback(*m_graph, root, binding, m_selection.name, next, mapping, coverage) !=
                BindingPlaybackStatus::e_ready)
                return BindOutcome::pending;
            std::vector<std::string_view> bones;
            bones.reserve(next.nodes.size());
            for (RE::NiAVObject const* node : next.nodes)
                if (node && node->name.c_str())
                    bones.emplace_back(node->name.c_str());
            const bool covered = m_role == IdleLayerRole::body ? covers_standing_body(bones) : covers_left_arm(bones);
            if (!covered)
            {
                if (!quiet)
                    logger::warn("MT_Idle bind request={} role={} outcome=rejected reason=coverage path='{}' coverage='{}'",
                        m_request, idle_layer_role_name(m_role), m_selection.name, coverage);
                return BindOutcome::rejected;
            }
            m_playback = std::move(next);
            m_retained_binding = m_playback.binding_owner;
            m_bind_pending = false;
            logger::info("MT_Idle load request={} role={} outcome={} index={} path='{}' duration={:.3f} mapping={} coverage='{}'",
                m_request, idle_layer_role_name(m_role), quiet ? "rebind-ready" : "ready", m_selection.index,
                m_selection.name, m_playback.duration, mapping, coverage);
            return BindOutcome::ready;
        }

        bool activate_fallback(char const* reason)
        {
            if (m_fallbacks.empty())
            {
                m_failed = true;
                logger::warn("MT_Idle load request={} role={} outcome=exhausted reason='{}' path='{}'",
                    m_request, idle_layer_role_name(m_role), reason, m_selection.name);
                return false;
            }
            IdleFallbackAsset next;
            if (!take_next_idle_fallback(m_fallbacks, next))
            {
                m_failed = true;
                return false;
            }
            logger::warn("MT_Idle load request={} role={} outcome=fallback reason='{}' from='{}' family={} index={} path='{}'",
                m_request, idle_layer_role_name(m_role), reason, m_selection.name,
                idle_family_name(next.family), next.index, next.path);
            m_fell_back = true;
            m_family = next.family;
            m_selection = fallback_selection(next, m_graph->characterInstance);
            queue_current();
            return !m_failed;
        }

        RE::BShkbAnimationGraph* m_graph = nullptr;
        RE::hkRefPtr<RE::hkbBehaviorGraph> m_behavior;
        IdleLayerRole m_role = IdleLayerRole::body;
        IdleFamily m_family = IdleFamily::none;
        std::uint64_t m_request = 0;
        oar::AnimationSelection m_selection;
        std::vector<IdleFallbackAsset> m_fallbacks;
        PreviewClip m_carrier;
        ClipPlayback m_playback{};
        RE::hkRefPtr<RE::hkaAnimationBinding> m_retained_binding;
        Clock::time_point m_started{};
        bool m_queued = false;
        bool m_bind_pending = false;
        bool m_fell_back = false;
        bool m_failed = false;
    };

    struct LayerCursor;
    IdleLayerIdentity cursor_identity(LayerCursor const& cursor);

    struct LayerCursor
    {
        IdleLayerRole role = IdleLayerRole::body;
        IdleFamily family = IdleFamily::none;
        oar::AnimationSelection selection;
        std::vector<std::uint64_t> loop_keys;
        std::shared_ptr<LoadedLayer> resource;
        double seconds = 0.0;
        bool commit_on_accept = false;
        bool fell_back = false;
    };

    struct Composite
    {
        IdleContext context = IdleContext::no_torch;
        std::uint64_t request = 0;
        std::optional<LayerCursor> body;
        std::optional<LayerCursor> arm;
    };

    struct CompositeSample
    {
        PoseBuffer base;
        PoseBuffer pose;
    };

    IdleLayerIdentity cursor_identity(LayerCursor const& cursor)
    {
        return make_idle_layer_identity(cursor.role, cursor.family, cursor.selection.base_index,
            cursor.selection.index, cursor.selection.replacement_key, cursor.selection.clip_key,
            cursor.selection.name);
    }

    IdleLayerIdentity selection_identity(IdleLayerRole role, IdleFamily family,
        oar::AnimationSelection const& selection)
    {
        return make_idle_layer_identity(role, family, selection.base_index, selection.index,
            selection.replacement_key, selection.clip_key, selection.name);
    }

    bool same_selection_identity(LayerCursor const& cursor, LayerSelectionResult const& result)
    {
        return cursor_identity(cursor) == selection_identity(result.role, result.family, result.selection);
    }

    bool same_composite_identity(Composite const& first, Composite const& second)
    {
        const bool first_arm = first.arm.has_value();
        const bool second_arm = second.arm.has_value();
        if (first.context != second.context || first_arm != second_arm || !first.body || !second.body)
            return false;
        if (cursor_identity(*first.body) != cursor_identity(*second.body))
            return false;
        return !first_arm || cursor_identity(*first.arm) == cursor_identity(*second.arm);
    }

    PoseBuffer blend_handover_pose(PoseBuffer const& base, PoseBuffer const& outgoing,
        PoseBuffer const& incoming, float weight)
    {
        return blend_panel_pose_layers(base, outgoing, incoming, weight,
            [](RE::NiTransform const& before, RE::NiTransform const& after, float blend_weight)
            {
                return blend_panel_pose(before, after, blend_weight);
            });
    }
}

class AnimationController::State
{
public:
    using Clock = std::chrono::steady_clock;

    RE::BSTSmartPointer<RE::BShkbAnimationGraph> graph;
    RE::hkRefPtr<RE::hkbBehaviorGraph> behavior;
    RE::NiAVObject* root = nullptr;
    RE::FormID source_id = 0;
    RE::ActorHandle source_handle;
    oar::QuerySession session;
    IdleContext target_context = IdleContext::no_torch;
    std::uint64_t request = 0;
    double idle_seconds = 0.0;
    IdleBoundaryDebt deferred_boundaries;
    IdleTimingPolicy timing;
    bool behavior_recovery_pending = false;
    bool behavior_recovery_logged = false;
    bool behavior_recovery_had_active = false;
    Clock::time_point next_behavior_recovery_attempt{};
    bool handover_recentre_pending = false;
    std::optional<Composite> active;
    std::optional<Composite> pending;
    std::optional<Composite> outgoing;
    double blend_seconds = 0.0;
    double blend_duration = Idle_Blend_Seconds;
    Clock::time_point last_tick = Clock::now();

    ~State()
    {
        outgoing.reset();
        pending.reset();
        active.reset();
    }

    void clear_layers()
    {
        outgoing.reset();
        pending.reset();
        active.reset();
        blend_seconds = 0.0;
        blend_duration = Idle_Blend_Seconds;
        target_context = IdleContext::no_torch;
        request = 0;
        deferred_boundaries = {};
        timing.reset_phase();
        behavior_recovery_pending = false;
        behavior_recovery_logged = false;
        behavior_recovery_had_active = false;
        next_behavior_recovery_attempt = {};
        handover_recentre_pending = false;
        last_tick = Clock::now();
    }

    void initialize_lifetime(RE::Actor& source, RE::BSTSmartPointer<RE::BShkbAnimationGraph> next_graph)
    {
        RE::NiAVObject* const preserved_root = root;
        const RE::Actor* const previous_source = source_handle.get().get();
        const bool had_previous_reference = source_id != 0 || previous_source != nullptr;
        const bool same_reference = source_id == source.GetFormID() && previous_source == &source;
        idle_seconds = reset_idle_time_for_reference(idle_seconds, had_previous_reference, same_reference);
        clear_layers();
        session.reset();
        graph.reset();
        behavior.reset();
        source_handle.reset();
        source_id = source.GetFormID();
        root = preserved_root;
        graph = std::move(next_graph);
        source_handle = source.GetHandle();
        if (graph)
            behavior = graph->characterInstance.behaviorGraph;
    }

    bool request_idle(RE::Actor& source, std::uint64_t request_id)
    {
        const bool replacing_pending = pending.has_value();
        auto next_graph = source_graph(source);
        const auto held = source_handle.get();
        const bool same_lifetime = next_graph && graph.get() == next_graph.get() && held.get() == &source &&
            source_id == source.GetFormID() && behavior &&
            next_graph->characterInstance.behaviorGraph.get() == behavior.get();
        if (!same_lifetime)
            initialize_lifetime(source, std::move(next_graph));
        request = request_id;
        idle_seconds = advance_panel_session_idle_seconds(idle_seconds, 0.0,
            source_idle_time_signals(source));
        logger::info("MT_Idle idle-clock request={} clock={} seconds={:.3f}", request_id,
            Panel_Session_Idle_Clock, idle_seconds);
        if (!graph || !behavior)
        {
            logger::warn("MT_Idle request={} context={} no source animation graph", request_id,
                idle_context_name(source_idle_context(source)));
            behavior_recovery_pending = request_id != 0 && source_handle;
            behavior_recovery_logged = behavior_recovery_pending;
            next_behavior_recovery_attempt = Clock::now();
            return false;
        }

        behavior_recovery_pending = false;
        behavior_recovery_logged = false;
        behavior_recovery_had_active = false;
        next_behavior_recovery_attempt = {};
        target_context = source_idle_context(source);
        deferred_boundaries = discard_replaced_pending_boundaries(deferred_boundaries, replacing_pending);
        pending.reset();
        session.reset();

        auto& character = graph->characterInstance;
        LayerSelectionResult body = query_body(source, character, target_context, idle_seconds, session, request_id);
        if (!body.usable)
        {
            logger::warn("MT_Idle request={} context={} no matching idle base='{}' path='{}' diagnostic='{}'",
                request_id, idle_context_name(target_context), body.selection.base_name,
                body.selection.name, body.selection.diagnostic);
            if (active)
                target_context = active->context;
            return false;
        }

        std::optional<LayerSelectionResult> arm;
        if (idle_context_has_left_arm(target_context))
        {
            LayerSelectionResult selected_arm = query_arm(source, character, target_context, idle_seconds,
                session, request_id);
            if (selected_arm.usable)
                arm = std::move(selected_arm);
            else
                logger::warn("MT_Idle request={} context={} role=left-arm outcome=body-only diagnostic='{}'",
                    request_id, idle_context_name(target_context), selected_arm.selection.diagnostic);
        }

        Composite next;
        next.context = target_context;
        next.request = request_id;
        const LayerCursor* reusable_body = active && active->body ? &*active->body : nullptr;
        next.body = make_cursor(body, reusable_body, request_id);
        if (arm)
        {
            const LayerCursor* reusable_arm = active && active->arm ? &*active->arm : nullptr;
            next.arm = make_cursor(*arm, reusable_arm, request_id);
        }
        if (next.body)
            next.body->commit_on_accept = next.body->selection.variants.has_value();
        if (next.arm)
            next.arm->commit_on_accept = next.arm->selection.variants.has_value();

        const char* const arm_base = next.arm ? next.arm->selection.base_name.c_str() : "";
        const char* const arm_path = next.arm ? next.arm->selection.name.c_str() : "";
        const char* const arm_origin = next.arm ? selection_origin(next.arm->selection) : "none";
        const std::string arm_variant = next.arm ? variant_report(next.arm->selection) : std::string("-");
        logger::info("MT_Idle select request={} context={} family={} origin={} body-base='{}' body-path='{}' body-index={} replacement={:016x} variant={} arm-present={} arm-base='{}' arm-path='{}' arm-origin={} arm-index={} arm-replacement={:016x} arm-variant={} retained-seconds={:.3f} diagnostic='{}'",
            request_id, idle_context_name(target_context), idle_family_name(next.body->family),
            selection_origin(next.body->selection), next.body->selection.base_name, next.body->selection.name,
            next.body->selection.index, next.body->selection.replacement_key,
            variant_report(next.body->selection), next.arm.has_value(), arm_base, arm_path, arm_origin,
            next.arm ? next.arm->selection.index : static_cast<std::uint16_t>(0xFFFF),
            next.arm ? next.arm->selection.replacement_key : 0ULL, arm_variant,
            next.body->seconds, next.body->selection.diagnostic);

        if (active && same_composite_identity(*active, next))
        {
            active->request = request_id;
            active->context = target_context;
            refresh_same_cursor(*active->body, body);
            commit_selection_now(*active->body);
            if (active->arm && arm)
            {
                refresh_same_cursor(*active->arm, *arm);
                commit_selection_now(*active->arm);
            }
            logger::info("MT_Idle request={} context={} outcome=accepted-same retained-seconds={:.3f}",
                request_id, idle_context_name(target_context), active->body->seconds);
            return true;
        }

        pending = std::move(next);
        logger::info("MT_Idle request={} context={} outcome=pending body='{}' arm='{}' blend={:.3f}",
            request_id, idle_context_name(target_context), pending->body->selection.name,
            pending->arm ? pending->arm->selection.name : "", Idle_Blend_Seconds);
        return true;
    }

    std::optional<LayerCursor> make_cursor(LayerSelectionResult const& result,
        LayerCursor const* reusable, std::uint64_t request_id)
    {
        if (!result.usable)
            return std::nullopt;
        LayerCursor cursor;
        cursor.role = result.role;
        cursor.family = result.family;
        cursor.selection = result.selection;
        cursor.loop_keys = result.loop_keys;
        if (reusable && reusable->resource && same_selection_identity(*reusable, result))
        {
            cursor.resource = reusable->resource;
            merge_loop_keys(cursor.loop_keys, reusable->loop_keys);
            cursor.seconds = reusable->seconds;
            cursor.commit_on_accept = false;
            return cursor;
        }
        cursor.resource = std::make_shared<LoadedLayer>(*graph, behavior, result.role, result.family,
            request_id, result.selection, result.fallbacks);
        cursor.commit_on_accept = result.selection.variants.has_value();
        return cursor;
    }

    void refresh_same_cursor(LayerCursor& cursor, LayerSelectionResult const& result)
    {
        cursor.selection = result.selection;
        cursor.family = result.family;
        merge_loop_keys(cursor.loop_keys, result.loop_keys);
        cursor.commit_on_accept = false;
    }

    void commit_cursor(LayerCursor& cursor)
    {
        if (!cursor.commit_on_accept)
            return;
        cursor.commit_on_accept = false;
        if (cursor.selection.variants)
            session.conditions.commit(*cursor.selection.variants, cursor.selection.variant, cursor.selection.clip_key);
    }

    void commit_selection_now(LayerCursor& cursor)
    {
        cursor.commit_on_accept = false;
        if (cursor.selection.variants)
            session.conditions.commit(*cursor.selection.variants, cursor.selection.variant, cursor.selection.clip_key);
    }

    bool sync_cursor_from_resource(LayerCursor& cursor)
    {
        if (!cursor.resource || !cursor.resource->ready() || !cursor.resource->take_fell_back())
            return false;
        cursor.selection = cursor.resource->selection();
        cursor.family = cursor.resource->family();
        cursor.commit_on_accept = false;
        cursor.fell_back = true;
        return true;
    }

    void sync_cursor_from_active(LayerCursor& next, LayerCursor const& current)
    {
        if (!next.resource || !current.resource || next.resource != current.resource)
            return;
        next.seconds = current.seconds;
    }

    void retarget(RE::NiAVObject& new_root)
    {
        if (root == &new_root)
            return;
        root = &new_root;
        std::unordered_set<LoadedLayer*> unique;
        const auto rebind_composite = [&](std::optional<Composite>& composite)
        {
            if (!composite)
                return;
            for (std::optional<LayerCursor>* cursor : { &composite->body, &composite->arm })
            {
                if (!cursor->has_value() || !(*cursor)->resource)
                    continue;
                LoadedLayer* const layer = (*cursor)->resource.get();
                if (unique.insert(layer).second)
                    (void)layer->rebind(new_root);
            }
        };
        rebind_composite(active);
        rebind_composite(pending);
        rebind_composite(outgoing);
        last_tick = Clock::now();
        timing.reset_phase();
    }

    void recover_behavior_graph()
    {
        const auto now = Clock::now();
        if (!behavior_recovery_pending)
        {
            behavior_recovery_pending = true;
            behavior_recovery_logged = false;
            behavior_recovery_had_active = active.has_value();
            next_behavior_recovery_attempt = now;
            logger::warn("MT_Idle request={} behavior graph changed outcome=recovery-scheduled old={} current={}",
                request, behavior ? static_cast<void*>(behavior.get()) : nullptr,
                graph ? static_cast<void*>(graph->characterInstance.behaviorGraph.get()) : nullptr);
        }

        const auto source_ptr = source_handle.get();
        const bool source_available = source_ptr && request != 0 && (!graph || source_ptr.get() == graph->holder);
        bool current_behavior_available = false;
        void* current_behavior = nullptr;
        if (source_available)
        {
            auto candidate_graph = source_graph(*source_ptr);
            current_behavior_available = candidate_graph && candidate_graph->characterInstance.setup &&
                candidate_graph->characterInstance.behaviorGraph;
            if (candidate_graph)
                current_behavior = candidate_graph->characterInstance.behaviorGraph.get();
        }
        const bool retry_due = now >= next_behavior_recovery_attempt;
        const IdleRecoveryAction action = decide_idle_recovery(behavior_recovery_pending,
            static_cast<bool>(source_available), current_behavior_available, request != 0, retry_due);
        if (action == IdleRecoveryAction::wait)
        {
            if (!behavior_recovery_logged)
            {
                logger::warn("MT_Idle request={} behavior graph recovery outcome=waiting source={} behavior={} retry-due={}",
                    request, static_cast<bool>(source_available), current_behavior_available, retry_due);
                behavior_recovery_logged = true;
            }
            return;
        }

        const std::uint64_t request_id = request;
        const bool had_active = behavior_recovery_had_active || active.has_value();
        logger::warn("MT_Idle request={} behavior graph recovery outcome=reissuing old={} current={}",
            request_id, behavior ? static_cast<void*>(behavior.get()) : nullptr, current_behavior);
        if (request_idle(*source_ptr, request_id))
        {
            behavior_recovery_pending = false;
            behavior_recovery_logged = false;
            behavior_recovery_had_active = false;
            next_behavior_recovery_attempt = {};
            if (had_active)
                handover_recentre_pending = true;
            logger::info("MT_Idle request={} behavior graph recovery outcome=reissued active={} pending={}",
                request_id, active.has_value(), pending.has_value());
        }
        else
        {
            behavior_recovery_pending = true;
            behavior_recovery_logged = true;
            behavior_recovery_had_active = had_active;
            next_behavior_recovery_attempt = now + std::chrono::seconds(1);
            logger::warn("MT_Idle request={} behavior graph recovery outcome=retry-scheduled retry=1.000",
                request_id);
        }
    }

    void poll()
    {
        if (!graph && !behavior_recovery_pending)
            return;
        if (!graph || !behavior || !graph->characterInstance.setup ||
            graph->characterInstance.behaviorGraph.get() != behavior.get() || behavior_recovery_pending)
        {
            recover_behavior_graph();
            return;
        }
        if (!root)
            return;
        std::unordered_map<LoadedLayer*, LayerPollStatus> statuses;
        const auto poll_resource = [&](std::shared_ptr<LoadedLayer> const& resource) -> LayerPollStatus
        {
            if (!resource)
                return LayerPollStatus::pending;
            const auto found = statuses.find(resource.get());
            if (found != statuses.end())
                return found->second;
            const LayerPollStatus status = resource->poll(root);
            statuses.emplace(resource.get(), status);
            return status;
        };

        if (active)
        {
            if (active->body)
            {
                const LayerPollStatus status = poll_resource(active->body->resource);
                if (status == LayerPollStatus::failed)
                {
                    logger::warn("MT_Idle accepted request={} role=body outcome=dropped after retarget/failure",
                        active->request);
                    active.reset();
                    outgoing.reset();
                    deferred_boundaries = {};
                }
                else if (sync_cursor_from_resource(*active->body))
                {
                    handover_recentre_pending =
                        idle_handover_requires_recalibration(true, false, true, true);
                    logger::warn("MT_Idle handover request={} outcome=active-body-fallback recentre={}",
                        active->request, handover_recentre_pending);
                }
            }
            if (active && active->arm)
            {
                const LayerPollStatus status = poll_resource(active->arm->resource);
                if (status == LayerPollStatus::failed)
                {
                    logger::warn("MT_Idle accepted request={} role=left-arm outcome=dropped",
                        active->request);
                    active->arm.reset();
                    deferred_boundaries.arm = 0;
                }
                else
                    (void)sync_cursor_from_resource(*active->arm);
            }
        }

        if (pending)
        {
            if (pending->body)
            {
                const LayerPollStatus status = poll_resource(pending->body->resource);
                if (status == LayerPollStatus::failed)
                {
                    logger::warn("MT_Idle pending request={} role=body outcome=dropped context={}",
                        pending->request, idle_context_name(pending->context));
                    pending.reset();
                    if (active)
                        target_context = active->context;
                }
                else
                    (void)sync_cursor_from_resource(*pending->body);
            }
            if (pending && pending->arm)
            {
                const LayerPollStatus status = poll_resource(pending->arm->resource);
                if (status == LayerPollStatus::failed)
                {
                    logger::warn("MT_Idle pending request={} role=left-arm outcome=arm-dropped",
                        pending->request);
                    pending->arm.reset();
                }
                else
                    (void)sync_cursor_from_resource(*pending->arm);
            }
        }

        if (outgoing)
        {
            bool failed = false;
            if (outgoing->body && poll_resource(outgoing->body->resource) == LayerPollStatus::failed)
                failed = true;
            if (outgoing->arm && poll_resource(outgoing->arm->resource) == LayerPollStatus::failed)
                failed = true;
            if (failed)
                outgoing.reset();
        }

        if (pending && pending->body && pending->body->resource && pending->body->resource->ready() &&
            (!pending->arm || (pending->arm->resource && pending->arm->resource->ready())) &&
            (!outgoing || handover_blend_weight(blend_seconds, blend_duration) >= 1.0f))
            promote_pending();
    }

    void promote_pending()
    {
        if (!pending || !pending->body)
            return;
        if (active)
        {
            if (active->body)
                sync_cursor_from_active(*pending->body, *active->body);
            if (active->arm && pending->arm)
                sync_cursor_from_active(*pending->arm, *active->arm);
        }

        const bool had_previous = active.has_value();
        const bool previous_arm = active && active->arm.has_value();
        const bool next_arm = pending->arm.has_value();
        bool same_arm = previous_arm == next_arm;
        if (same_arm && previous_arm)
            same_arm = cursor_identity(*active->arm) == cursor_identity(*pending->arm);
        const IdleArmTransition arm_transition = classify_arm_transition(previous_arm, next_arm, same_arm);
        const std::string old_body = active && active->body ? active->body->selection.name : "";
        const std::string new_body = pending->body->selection.name;
        const std::string old_arm = active && active->arm ? active->arm->selection.name : "";
        const std::string new_arm = pending->arm ? pending->arm->selection.name : "";
        const std::uint64_t next_request = pending->request;
        const bool context_changed = had_previous && active->context != pending->context;
        const bool body_identity_changed = had_previous && active && active->body &&
            cursor_identity(*active->body) != cursor_identity(*pending->body);
        const bool body_fallback_occurred = pending->body->fell_back;
        const bool requires_recentre = idle_handover_requires_recalibration(had_previous,
            context_changed, body_identity_changed, body_fallback_occurred);
        const bool same_context = had_previous && !context_changed;

        if (pending->body)
            commit_cursor(*pending->body);
        if (pending->arm)
            commit_cursor(*pending->arm);

        if (active && same_composite_identity(*active, *pending))
        {
            active->request = next_request;
            active->context = pending->context;
            pending.reset();
            logger::info("MT_Idle handover request={} outcome=accepted-same retained-body='{}' retained-arm='{}'",
                next_request, old_body, old_arm);
            return;
        }

        if (had_previous)
            outgoing = std::move(active);
        active = std::move(pending);
        pending.reset();
        deferred_boundaries = retain_idle_boundaries_after_handover(
            deferred_boundaries, same_context, previous_arm, next_arm);
        handover_recentre_pending = handover_recentre_pending || requires_recentre;
        blend_seconds = 0.0;
        blend_duration = Idle_Blend_Seconds;
        last_tick = Clock::now();
        timing.reset_phase();

        logger::info("MT_Idle handover request={} old='{}' new='{}' old-arm='{}' new-arm='{}' arm={} blend={:.3f} initial={} recentre={} deferred-body={} deferred-arm={}",
            next_request, old_body, new_body, old_arm, new_arm,
            idle_arm_transition_name(arm_transition), Idle_Blend_Seconds, !outgoing,
            handover_recentre_pending, deferred_boundaries.body, deferred_boundaries.arm);
        if (outgoing && outgoing->arm && !active->arm)
            logger::info("MT_Idle torch outcome=cleared incoming-arm=0 outgoing-arm=1 request={}", next_request);
        if (!outgoing)
            blend_seconds = blend_duration;
    }

    void handle_boundaries(IdleBoundaryDebt due)
    {
        if (!active)
        {
            if (!due.empty())
                logger::info("MT_Idle boundary query suppressed=no-active discarded-body={} discarded-arm={}",
                    due.body, due.arm);
            return;
        }
        if (due.empty())
            return;
        if (pending)
        {
            deferred_boundaries = merge_idle_boundaries(deferred_boundaries, due);
            logger::info("MT_Idle boundary query request={} context={} suppressed=pending crossings-body={} crossings-arm={} deferred-body={} deferred-arm={}",
                active->request, idle_context_name(active->context), due.body, due.arm,
                deferred_boundaries.body, deferred_boundaries.arm);
            return;
        }

        const auto source_ptr = source_handle.get();
        if (!source_ptr || !graph || source_ptr.get() != graph->holder)
        {
            deferred_boundaries = merge_idle_boundaries(deferred_boundaries, due);
            logger::warn("MT_Idle boundary query request={} context={} suppressed=source-unavailable deferred-body={} deferred-arm={}",
                active->request, idle_context_name(active->context),
                deferred_boundaries.body, deferred_boundaries.arm);
            return;
        }
        RE::Actor& source = *source_ptr;
        const IdleContext current_context = source_idle_context(source);
        if (current_context != active->context)
        {
            logger::info("MT_Idle boundary query request={} context={} discarded=context-changed current={} crossings-body={} crossings-arm={}",
                active->request, idle_context_name(active->context), idle_context_name(current_context),
                due.body, due.arm);
            return;
        }

        while (!due.empty())
        {
            const IdleBoundaryDebt batch = take_next_idle_boundary_batch(due);
            const bool body_crossed = batch.body != 0;
            const bool arm_crossed = batch.arm != 0;
            std::unordered_set<std::uint64_t> reset_keys;
            const auto reset_cursor_keys = [&](LayerCursor const& cursor)
            {
                for (std::uint64_t key : cursor.loop_keys)
                    if (key != 0 && reset_keys.insert(key).second)
                        session.conditions.loop(key);
            };
            if (body_crossed && active->body)
                reset_cursor_keys(*active->body);
            if (arm_crossed && active->arm)
                reset_cursor_keys(*active->arm);

            std::optional<LayerSelectionResult> body_result;
            std::optional<LayerSelectionResult> arm_result;
            if (body_crossed && active->body)
                body_result = query_body(source, graph->characterInstance, active->context, idle_seconds,
                    session, active->request);
            if (arm_crossed && active->arm)
                arm_result = query_arm(source, graph->characterInstance, active->context, idle_seconds,
                    session, active->request);

            bool body_changed = false;
            bool arm_changed = false;
            if (body_result)
            {
                const bool same = body_result->usable && same_selection_identity(*active->body, *body_result);
                if (body_result->usable)
                {
                    logger::info("MT_Idle boundary query request={} role=body context={} base='{}' origin={} replaced={} index={} path='{}' replacement={:016x} variant={} evaluated={} overrides={} diagnostic='{}' accepted={} blend={:.3f} remaining-body={} remaining-arm={}",
                        active->request, idle_context_name(active->context), body_result->selection.base_name,
                        selection_origin(body_result->selection), body_result->selection.replaced,
                        body_result->selection.index, body_result->selection.name,
                        body_result->selection.replacement_key, variant_report(body_result->selection),
                        body_result->selection.evaluated, body_result->selection.overrides,
                        body_result->selection.diagnostic, same ? "same" : "changed",
                        same ? 0.0 : Idle_Blend_Seconds, due.body, due.arm);
                    if (same)
                    {
                        refresh_same_cursor(*active->body, *body_result);
                        commit_selection_now(*active->body);
                    }
                    else
                        body_changed = true;
                }
                else
                    logger::warn("MT_Idle boundary query request={} role=body context={} usable=0 diagnostic='{}'",
                        active->request, idle_context_name(active->context), body_result->selection.diagnostic);
            }
            if (arm_result)
            {
                const bool same = arm_result->usable && same_selection_identity(*active->arm, *arm_result);
                if (arm_result->usable)
                {
                    logger::info("MT_Idle boundary query request={} role=left-arm context={} base='{}' origin={} replaced={} index={} path='{}' replacement={:016x} variant={} evaluated={} overrides={} diagnostic='{}' accepted={} blend={:.3f} remaining-body={} remaining-arm={}",
                        active->request, idle_context_name(active->context), arm_result->selection.base_name,
                        selection_origin(arm_result->selection), arm_result->selection.replaced,
                        arm_result->selection.index, arm_result->selection.name,
                        arm_result->selection.replacement_key, variant_report(arm_result->selection),
                        arm_result->selection.evaluated, arm_result->selection.overrides,
                        arm_result->selection.diagnostic, same ? "same" : "changed",
                        same ? 0.0 : Idle_Blend_Seconds, due.body, due.arm);
                    if (same)
                    {
                        refresh_same_cursor(*active->arm, *arm_result);
                        commit_selection_now(*active->arm);
                    }
                    else
                        arm_changed = true;
                }
                else
                    logger::warn("MT_Idle boundary query request={} role=left-arm context={} usable=0 diagnostic='{}'",
                        active->request, idle_context_name(active->context), arm_result->selection.diagnostic);
            }

            if (!body_changed && !arm_changed)
                continue;

            Composite next = *active;
            if (body_changed)
                next.body = make_cursor(*body_result, &*active->body, active->request);
            else if (next.body)
                next.body->commit_on_accept = false;
            if (arm_changed)
                next.arm = make_cursor(*arm_result, &*active->arm, active->request);
            else if (next.arm)
                next.arm->commit_on_accept = false;
            pending = std::move(next);
            deferred_boundaries = merge_idle_boundaries(deferred_boundaries, due);
            logger::info("MT_Idle boundary decision request={} outcome=accepted-changed pending=1 context={} role={} blend={:.3f} deferred-body={} deferred-arm={}",
                active->request, idle_context_name(active->context),
                body_changed && arm_changed ? "body+left-arm" : (body_changed ? "body" : "left-arm"),
                Idle_Blend_Seconds, deferred_boundaries.body, deferred_boundaries.arm);
            return;
        }
    }

    CompositeSample sample_composite_layers(Composite const& composite, bool standing_first_frame) const
    {
        CompositeSample sample;
        if (composite.body && composite.body->resource && composite.body->resource->ready())
        {
            const double seconds = standing_first_frame ? Standing_Pose_Sample_Seconds : composite.body->seconds;
            const PoseBuffer sampled = sample_animation_clip(composite.body->resource->playback(),
                static_cast<float>(seconds), true);
            compose_contributor(sample.base, sampled, BoneMask::e_full_body);
            compose_contributor(sample.pose, sampled, BoneMask::e_full_body);
        }
        if (composite.arm && composite.arm->resource && composite.arm->resource->ready())
        {
            const double seconds = standing_first_frame ? Standing_Pose_Sample_Seconds : composite.arm->seconds;
            const PoseBuffer sampled = sample_animation_clip(composite.arm->resource->playback(),
                static_cast<float>(seconds), true);
            compose_contributor(sample.pose, sampled, BoneMask::e_left_arm);
        }
        return sample;
    }

    PoseBuffer sample_composite(Composite const& composite, bool standing_first_frame) const
    {
        CompositeSample sample = sample_composite_layers(composite, standing_first_frame);
        return std::move(sample.pose);
    }

    std::size_t advance(RE::NiAVObject& target_root)
    {
        if (root != &target_root)
            return 0;
        const auto now = Clock::now();
        const double elapsed = std::chrono::duration<double>(now - last_tick).count();
        last_tick = now;
        const auto source_ptr = source_handle.get();
        if (source_ptr && source_id == source_ptr->GetFormID())
            idle_seconds = advance_panel_session_idle_seconds(idle_seconds, elapsed,
                source_idle_time_signals(*source_ptr));
        const double delta = timing.sample(elapsed);
        if (!ready())
            return 0;

        std::uint32_t body_crossings = 0;
        std::uint32_t arm_crossings = 0;
        const auto advance_cursor = [&](LayerCursor& cursor, std::uint32_t& crossings)
        {
            if (!cursor.resource || !cursor.resource->ready())
                return;
            const IdleClockAdvance advanced = advance_idle_clock(cursor.seconds, delta,
                static_cast<double>(cursor.resource->playback().duration));
            cursor.seconds = advanced.seconds;
            crossings = add_idle_boundary_count(crossings, advanced.crossings);
        };
        if (active->body)
            advance_cursor(*active->body, body_crossings);
        if (active->arm)
            advance_cursor(*active->arm, arm_crossings);

        if (outgoing)
        {
            const auto advance_outgoing = [&](std::optional<LayerCursor>& cursor)
            {
                if (!cursor || !cursor->resource || !cursor->resource->ready())
                    return;
                cursor->seconds = advance_idle_clock(cursor->seconds, delta,
                    static_cast<double>(cursor->resource->playback().duration)).seconds;
            };
            advance_outgoing(outgoing->body);
            advance_outgoing(outgoing->arm);
            blend_seconds += delta;
        }

        const IdleBoundaryDebt new_crossings{ body_crossings, arm_crossings };
        if (pending)
        {
            if (!new_crossings.empty())
            {
                deferred_boundaries = merge_idle_boundaries(deferred_boundaries, new_crossings);
                logger::info("MT_Idle boundary query request={} context={} suppressed=pending crossings-body={} crossings-arm={} deferred-body={} deferred-arm={}",
                    active->request, idle_context_name(active->context), new_crossings.body,
                    new_crossings.arm, deferred_boundaries.body, deferred_boundaries.arm);
            }
        }
        else
        {
            IdleBoundaryDebt due = deferred_boundaries;
            deferred_boundaries = {};
            due = merge_idle_boundaries(due, new_crossings);
            handle_boundaries(due);
        }

        CompositeSample incoming = sample_composite_layers(*active, false);
        PoseBuffer pose = std::move(incoming.pose);
        if (outgoing)
        {
            const float weight = handover_blend_weight(blend_seconds, blend_duration);
            CompositeSample previous = sample_composite_layers(*outgoing, false);
            // Neutral base: body samples before either arm overlay; the incoming body wins where
            // both carry a track, while the outgoing body supplies tracks absent from the new body.
            PoseBuffer base = std::move(previous.base);
            compose_contributor(base, incoming.base, BoneMask::e_full_body);
            pose = blend_handover_pose(base, previous.pose, pose, weight);
            if (weight >= 1.0f)
                outgoing.reset();
        }
        const std::size_t written = write_pose_buffer(target_root, pose);
        recompute_subtree_worlds(target_root, 0);
        return written;
    }

    bool apply_standing_pose(RE::NiAVObject& target_root)
    {
        const IdleStandingPoseStatus status = standing_pose_status(root == &target_root,
            pending.has_value() || behavior_recovery_pending, ready());
        if (status != IdleStandingPoseStatus::ready)
            return false;
        const PoseBuffer pose = sample_composite(*active, true);
        if (pose.empty())
            return false;
        const std::size_t written = write_pose_buffer(target_root, pose);
        if (written == 0)
            return false;
        recompute_subtree_worlds(target_root, 0);
        logger::info("MT_Idle standing pose request={} context={} body='{}' arm='{}' sample-seconds={:.3f}",
            active->request, idle_context_name(active->context), active->body->selection.name,
            active->arm ? active->arm->selection.name : "", Standing_Pose_Sample_Seconds);
        return true;
    }

    bool ready() const
    {
        if (behavior_recovery_pending)
            return false;
        if (!active || !active->body || !active->body->resource || !active->body->resource->ready())
            return false;
        return !active->arm || (active->arm->resource && active->arm->resource->ready());
    }

    bool selection_matches(RE::Actor& source) const
    {
        if (behavior_recovery_pending || (!active && !pending))
            return false;
        auto current = source_graph(source);
        if (!graph || !current || current.get() != graph.get() || source_id != source.GetFormID())
            return false;
        const auto held = source_handle.get();
        if (held.get() != &source)
            return false;
        const IdleContext expected = pending ? pending->context : active ? active->context : target_context;
        return expected == source_idle_context(source);
    }

    bool consume_handover_recentre()
    {
        return std::exchange(handover_recentre_pending, false);
    }
};

AnimationController::AnimationController() : m_state(std::make_unique<State>()) {}
AnimationController::~AnimationController() = default;

void AnimationController::reset()
{
    m_state = std::make_unique<State>();
}

void AnimationController::request(RE::Actor& source, std::uint64_t request_id)
{
    (void)m_state->request_idle(source, request_id);
}

void AnimationController::retarget(RE::NiAVObject& root)
{
    m_state->retarget(root);
}

void AnimationController::poll()
{
    m_state->poll();
}

bool AnimationController::has_animation_request() const
{
    return m_state->active.has_value() || m_state->pending.has_value() ||
        m_state->behavior_recovery_pending;
}

bool AnimationController::selection_matches(RE::Actor& source) const
{
    return m_state->selection_matches(source);
}

bool AnimationController::ready() const
{
    return m_state->ready();
}

std::uint64_t AnimationController::diagnostic_accepted_request() const
{
    return ready() && m_state->active ? m_state->active->request : 0;
}

bool AnimationController::consume_handover_recentre()
{
    return m_state->consume_handover_recentre();
}

bool AnimationController::apply_standing_pose(RE::NiAVObject& root)
{
    return m_state->apply_standing_pose(root);
}

std::size_t AnimationController::advance(RE::NiAVObject& root)
{
    return m_state->advance(root);
}
}
PLUGIN_NAMESPACE_END
