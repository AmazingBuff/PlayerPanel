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

    IdleFamily source_idle_family(RE::Actor& source)
    {
        auto* const left = source.GetEquippedObject(true);
        return idle_family(left && left->As<RE::TESObjectLIGH>());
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

    void materialize_variant(oar::AnimationSelection& selection, RE::hkbCharacter& character,
        oar::QuerySession& session)
    {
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
    }

    oar::AnimationSelection query_idle(RE::Actor& source, RE::hkbCharacter& character,
        IdleFamily family, double idle_seconds, oar::QuerySession& session, std::uint64_t request)
    {
        const std::array bases{ idle_base(family) };
        auto selected = oar::query_animation(source, character, bases,
            make_preview_state(family == IdleFamily::tor_idle, idle_seconds), session, { 2, request });
        if (selected.found)
            materialize_variant(selected, character, session);
        return selected;
    }

    enum class IdlePollStatus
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

    class LoadedIdle
    {
    public:
        using Clock = std::chrono::steady_clock;

        LoadedIdle(RE::BShkbAnimationGraph& graph, RE::hkRefPtr<RE::hkbBehaviorGraph> behavior,
            IdleFamily family, std::uint64_t request, oar::AnimationSelection selection)
            : m_graph(&graph), m_behavior(std::move(behavior)), m_family(family),
              m_request(request), m_selection(std::move(selection))
        {
            queue_current();
        }

        ~LoadedIdle()
        {
            release_carrier();
        }

        LoadedIdle(LoadedIdle const&) = delete;
        LoadedIdle& operator=(LoadedIdle const&) = delete;

        [[nodiscard]] bool ready() const { return m_playback.valid(); }
        [[nodiscard]] bool take_fell_back() noexcept { return std::exchange(m_fell_back, false); }
        [[nodiscard]] IdleFamily family() const { return m_family; }
        [[nodiscard]] std::uint64_t request_id() const { return m_request; }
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
            logger::warn("MT_Idle retarget request={} role=body outcome=pending reason=rebind path='{}'",
                m_request, m_selection.name);
            return false;
        }

        IdlePollStatus poll(RE::NiAVObject* root)
        {
            if (m_failed)
                return IdlePollStatus::failed;
            if (ready())
                return IdlePollStatus::ready;
            if (!root || !m_graph)
                return IdlePollStatus::pending;

            PreviewContext preview_context(&m_graph->characterInstance, m_behavior.get());
            auto* loader = RE::AnimationFileManagerSingleton::GetSingleton();
            if (loader && m_carrier.user_data() == 8)
                loader->Load(preview_context.get(), m_carrier.get(), nullptr);

            if (m_bind_pending && m_retained_binding)
            {
                const BindOutcome outcome = install_playback(m_retained_binding.get(), *root, true);
                if (outcome == BindOutcome::ready)
                    return IdlePollStatus::ready;
                if (outcome == BindOutcome::rejected)
                    return activate_fallback("rebind-rejected") ? IdlePollStatus::pending : IdlePollStatus::failed;
            }
            else if (RE::hkaAnimationBinding* const binding = lookup_binding(m_graph->characterInstance, m_selection.index))
            {
                const BindOutcome outcome = install_playback(binding, *root, false);
                if (outcome == BindOutcome::ready)
                    return IdlePollStatus::ready;
                if (outcome == BindOutcome::rejected)
                    return activate_fallback("binding-rejected") ? IdlePollStatus::pending : IdlePollStatus::failed;
            }

            if (Clock::now() - m_started > std::chrono::seconds(2))
            {
                logger::warn("MT_Idle load request={} role=body outcome=timeout index={} path='{}'",
                    m_request, m_selection.index, m_selection.name);
                return activate_fallback("load-timeout") ? IdlePollStatus::pending : IdlePollStatus::failed;
            }
            return IdlePollStatus::pending;
        }

        double seconds = 0.0;

        void refresh(std::uint64_t request, oar::AnimationSelection selection)
        {
            m_request = request;
            m_selection = std::move(selection);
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
                logger::warn("MT_Idle load request={} role=body outcome=unavailable reason=loader path='{}'",
                    m_request, m_selection.name);
                m_failed = true;
                return;
            }
            PreviewContext preview_context(&m_graph->characterInstance, m_behavior.get());
            loader->Queue(preview_context.get(), m_carrier.get(), nullptr);
            m_queued = true;
            m_started = Clock::now();
            logger::info("MT_Idle load request={} role=body outcome=queued index={} base-index={} path='{}' replacement={:016x}",
                m_request, m_selection.index, m_selection.base_index,
                m_selection.name, m_selection.replacement_key);
        }

        BindOutcome install_playback(RE::hkaAnimationBinding* binding, RE::NiAVObject& root, bool quiet)
        {
            if (!binding || !readable(binding, sizeof(*binding)))
                return BindOutcome::pending;
            if (binding->blendHint != RE::hkaAnimationBinding::BlendHint::kNormal)
            {
                if (!quiet)
                    logger::warn("MT_Idle bind request={} role=body outcome=rejected reason=additive path='{}'",
                        m_request, m_selection.name);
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
            const bool covered = covers_standing_body(bones);
            if (!covered)
            {
                if (!quiet)
                    logger::warn("MT_Idle bind request={} role=body outcome=rejected reason=coverage path='{}' coverage='{}'",
                        m_request, m_selection.name, coverage);
                return BindOutcome::rejected;
            }
            m_playback = std::move(next);
            m_retained_binding = m_playback.binding_owner;
            m_bind_pending = false;
            logger::info("MT_Idle load request={} role=body outcome={} index={} path='{}' duration={:.3f} mapping={} coverage='{}'",
                m_request, quiet ? "rebind-ready" : "ready", m_selection.index,
                m_selection.name, m_playback.duration, mapping, coverage);
            return BindOutcome::ready;
        }

        bool activate_fallback(char const* reason)
        {
            if (!m_selection.replaced)
            {
                m_failed = true;
                logger::warn("MT_Idle load request={} outcome=exhausted reason={} path='{}'",
                    m_request, reason, m_selection.name);
                return false;
            }
            logger::warn("MT_Idle load request={} outcome=fallback reason={} from='{}' base='{}'",
                m_request, reason, m_selection.name, m_selection.base_name);
            m_fell_back = true;
            m_selection = direct_base_selection(std::move(m_selection), m_graph->characterInstance);
            queue_current();
            return !m_failed;
        }

        RE::BShkbAnimationGraph* m_graph = nullptr;
        RE::hkRefPtr<RE::hkbBehaviorGraph> m_behavior;
        IdleFamily m_family;
        std::uint64_t m_request = 0;
        oar::AnimationSelection m_selection;
        PreviewClip m_carrier;
        ClipPlayback m_playback{};
        RE::hkRefPtr<RE::hkaAnimationBinding> m_retained_binding;
        Clock::time_point m_started{};
        bool m_queued = false;
        bool m_bind_pending = false;
        bool m_fell_back = false;
        bool m_failed = false;
    };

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
    PoseNodeIndex nodes;
    PoseBuffer initial_pose;
    std::uint64_t request = 0;
    double idle_seconds = 0.0;
    std::uint32_t deferred = 0;
    IdleTimingPolicy timing;
    bool behavior_recovery_pending = false;
    bool behavior_recovery_logged = false;
    bool behavior_recovery_had_active = false;
    Clock::time_point next_behavior_recovery_attempt{};
    bool handover_recentre_pending = false;
    std::unique_ptr<LoadedIdle> active;
    std::unique_ptr<LoadedIdle> pending;
    std::unique_ptr<LoadedIdle> outgoing;
    double blend_seconds = 0.0;
    double blend_duration = Idle_Blend_Seconds;
    Clock::time_point last_tick = Clock::now();

    ~State()
    {
        outgoing.reset();
        pending.reset();
        active.reset();
    }

    void clear_playback()
    {
        outgoing.reset();
        pending.reset();
        active.reset();
        blend_seconds = 0.0;
        blend_duration = Idle_Blend_Seconds;
        request = 0;
        deferred = 0;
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
        const RE::Actor* const previous_source = source_handle.get().get();
        const bool had_previous_reference = source_id != 0 || previous_source != nullptr;
        const bool same_reference = source_id == source.GetFormID() && previous_source == &source;
        idle_seconds = reset_idle_time_for_reference(idle_seconds, had_previous_reference, same_reference);
        clear_playback();
        session.reset();
        graph.reset();
        behavior.reset();
        source_handle.reset();
        source_id = source.GetFormID();
        graph = std::move(next_graph);
        source_handle = source.GetHandle();
        if (graph)
            behavior = graph->characterInstance.behaviorGraph;
    }

    bool request_idle(RE::Actor& source, std::uint64_t request_id)
    {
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
                idle_base(source_idle_family(source)));
            behavior_recovery_pending = request_id != 0 && source_handle;
            behavior_recovery_logged = behavior_recovery_pending;
            next_behavior_recovery_attempt = Clock::now();
            return false;
        }

        behavior_recovery_pending = false;
        behavior_recovery_logged = false;
        behavior_recovery_had_active = false;
        next_behavior_recovery_attempt = {};
        pending.reset();
        deferred = 0;
        session.reset();
        return select_idle(source, source_idle_family(source), false);
    }

    void commit(const oar::AnimationSelection& selected)
    {
        if (selected.variants)
            session.conditions.commit(*selected.variants, selected.variant, selected.clip_key);
        else
            session.conditions.deactivate(selected.clip_key);
    }

    bool select_idle(RE::Actor& source, IdleFamily family, bool boundary)
    {
        auto selected = query_idle(source, graph->characterInstance, family, idle_seconds, session, request);
        if (!selected.found)
        {
            logger::warn("MT_Idle request={} base='{}' outcome=unavailable diagnostic='{}'",
                request, idle_base(family), selected.diagnostic);
            return false;
        }
        const bool same = active && active->ready() &&
            same_idle(active->family(), active->selection(), family, selected);
        logger::info("MT_Idle {} request={} role=body base='{}' path='{}' index={} origin={} evaluated={} "
            "overrides={} accepted={} diagnostic='{}'", boundary ? "boundary query" : "select", request,
            selected.base_name, selected.name, selected.index, selected.replaced ? "oar-replacement" : "base-table",
            selected.evaluated, selected.overrides, same ? "same" : "changed", selected.diagnostic);
        if (same)
        {
            commit(selected);
            active->refresh(request, std::move(selected));
            return true;
        }
        pending = std::make_unique<LoadedIdle>(*graph, behavior, family, request, std::move(selected));
        return true;
    }

    void retarget(RE::NiAVObject& new_root)
    {
        if (root == &new_root) return;
        root = &new_root;
        nodes = index_pose_nodes(new_root);
        initial_pose.clear();
        for (auto* clip : { active.get(), pending.get(), outgoing.get() })
            if (clip) (void)clip->rebind(new_root);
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
            behavior_recovery_had_active = static_cast<bool>(active);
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
        const bool had_active = behavior_recovery_had_active || static_cast<bool>(active);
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
                request_id, static_cast<bool>(active), static_cast<bool>(pending));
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
        if (active)
        {
            if (active->poll(root) == IdlePollStatus::failed)
            {
                active.reset();
                outgoing.reset();
                deferred = 0;
            }
            else if (active->ready() && active->take_fell_back())
            {
                active->seconds = 0;
                handover_recentre_pending = true;
            }
        }
        if (outgoing && outgoing->poll(root) == IdlePollStatus::failed)
            outgoing.reset();
        if (!pending) return;
        const auto status = pending->poll(root);
        if (status == IdlePollStatus::failed)
        {
            pending.reset();
            return;
        }
        if (status != IdlePollStatus::ready || outgoing) return;

        const bool fallback = pending->take_fell_back();
        const bool changed = active && active->family() != pending->family();
        if (active && active->ready() && same_idle(active->family(), active->selection(),
                pending->family(), pending->selection()))
        {
            // A failed replacement may have fallen back to the already playing base.
            commit(pending->selection());
            active->refresh(request, pending->selection());
            pending.reset();
            return;
        }
        commit(pending->selection());
        if (changed) deferred = 0;
        if (active && active->ready()) outgoing = std::move(active);
        active = std::move(pending);
        blend_seconds = 0.0;
        last_tick = Clock::now();
        timing.reset_phase();
        handover_recentre_pending |= idle_handover_requires_recalibration(
            static_cast<bool>(outgoing), changed, true, fallback);
        logger::info("MT_Idle handover request={} old='{}' new='{}' blend={:.3f} deferred={}",
            request, outgoing ? outgoing->selection().name : "", active->selection().name,
            outgoing ? blend_duration : 0.0, deferred);
    }

    void handle_boundaries(std::uint32_t crossings, RE::Actor* source)
    {
        if (!crossings && !deferred) return;
        const IdleFamily family = pending ? pending->family() : active->family();
        deferred = pending_loops(active->family(), family, deferred, crossings);
        if (pending || !source || source != graph->holder) return;
        const auto current = source_idle_family(*source);
        if (current != family)
        {
            // A previous switch may have failed to load. Retry the current base on the next loop.
            deferred = 0;
            select_idle(*source, current, true);
            return;
        }
        consume_idle_loops(deferred, [&] {
            session.conditions.loop(active->selection().clip_key);
            select_idle(*source, family, true);
            return !pending;
        });
    }

    // Remember a copied bone before its first animation write. A replacement
    // may omit tracks present in the other full-body clip, especially fingers.
    void remember_pose(const PoseBuffer& pose)
    {
        for (const auto& entry : pose)
        {
            const auto& name = entry.first;
            if (initial_pose.contains(name)) continue;
            const auto at = nodes.find(name);
            if (at != nodes.end() && at->second)
                initial_pose.try_emplace(name, at->second->local);
        }
    }

    std::size_t advance(RE::NiAVObject& target_root)
    {
        if (root != &target_root || !ready()) return 0;
        const auto now = Clock::now();
        const double elapsed = std::chrono::duration<double>(now - last_tick).count();
        last_tick = now;
        const auto source = source_handle.get();
        if (source && source_id == source->GetFormID())
            idle_seconds = advance_panel_session_idle_seconds(idle_seconds, elapsed,
                source_idle_time_signals(*source));
        const double delta = timing.sample(elapsed);
        const auto advance_clip = [delta](LoadedIdle& clip)
        {
            const auto clock = advance_idle_clock(clip.seconds, delta, clip.playback().duration);
            clip.seconds = clock.seconds;
            return clock.crossings;
        };
        handle_boundaries(advance_clip(*active), source.get());
        auto pose = sample_animation_clip(active->playback(), static_cast<float>(active->seconds));
        remember_pose(pose);
        if (outgoing)
        {
            if (outgoing->ready())
            {
                advance_clip(*outgoing);
                const auto previous = sample_animation_clip(outgoing->playback(), static_cast<float>(outgoing->seconds));
                remember_pose(previous);
                blend_seconds += delta;
                const float weight = handover_blend_weight(blend_seconds, blend_duration);
                pose = blend_panel_pose_layers(initial_pose, previous, pose, weight, blend_panel_pose);
                if (weight >= 1.0f) outgoing.reset();
            }
            else outgoing.reset();
        }
        const auto written = write_pose_buffer(nodes, pose);
        recompute_subtree_worlds(target_root, 0);
        return written;
    }

    bool apply_standing_pose(RE::NiAVObject& target_root)
    {
        const auto status = standing_pose_status(root == &target_root,
            pending || behavior_recovery_pending, ready());
        if (status != IdleStandingPoseStatus::ready) return false;
        const auto pose = sample_animation_clip(active->playback(), Standing_Pose_Sample_Seconds);
        remember_pose(pose);
        if (!write_pose_buffer(nodes, pose)) return false;
        recompute_subtree_worlds(target_root, 0);
        return true;
    }

    bool ready() const
    {
        return !behavior_recovery_pending && active && active->ready();
    }

    bool selection_matches(RE::Actor& source) const
    {
        if (behavior_recovery_pending || (!active && !pending)) return false;
        const auto current = source_graph(source);
        if (!graph || !current || current.get() != graph.get() || source_id != source.GetFormID() ||
            source_handle.get().get() != &source) return false;
        return (pending ? pending->family() : active->family()) == source_idle_family(source);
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
    return m_state->active || m_state->pending ||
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
    return ready() ? m_state->active->request_id() : 0;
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
