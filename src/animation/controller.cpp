#include "animation/controller.h"
#include "animation/clip.h"
#include "animation/idle_policy.h"
#include "animation/pose.h"
#include "animation/preview_clip.h"
#include "character/snapshot_transform.h"
#include "RE/A/Actor.h"
#include "RE/A/AnimationFileManagerSingleton.h"
#include "RE/B/BSAnimationGraphManager.h"
#include "RE/B/BShkbAnimationGraph.h"
#include "RE/H/hkbAnimationBindingSet.h"
#include "RE/H/hkbBehaviorGraph.h"
#include "RE/H/hkbCharacterSetup.h"
#include "RE/H/hkbCharacterData.h"
#include "RE/H/hkbCharacterStringData.h"
#include "RE/H/hkaAnimation.h"
#include "RE/H/hkaSkeleton.h"
#include <chrono>
#include <cmath>
#include <optional>

#undef MEM_COMMIT
#undef PAGE_NOACCESS

PLUGIN_NAMESPACE_BEGIN
namespace animation
{
namespace
{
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

    auto* binding_set(RE::hkbCharacter& character)
    {
        auto* set = character.animationBindingSet.get();
        return set ? set : character.setup->animationBindingSet.get();
    }

    std::optional<std::uint16_t> idle_index(RE::hkbCharacter& character)
    {
        const auto& names = character.setup->data->stringData->animationNames;
        auto* set = binding_set(character);
        if (!character.behaviorGraph || names.size() <= 0 || names.size() > 65535 ||
            !readable(set, sizeof(*set)) || set->bindings.size() < names.size() ||
            !readable(names.data(), names.size() * sizeof(RE::hkStringPtr))) return {};
        std::optional<std::uint16_t> fallback;
        for (int i = 0; i < names.size(); ++i)
        {
            const char* name = names[i].c_str();
            if (!name) continue;
            const auto match = idle_match(name);
            if (match == IdleMatch::exact) return static_cast<std::uint16_t>(i);
            if (!fallback && match == IdleMatch::fallback) fallback = static_cast<std::uint16_t>(i);
        }
        return fallback;
    }
}

class AnimationController::State
{
public:
    using Clock = std::chrono::steady_clock;
    RE::BSTSmartPointer<RE::BShkbAnimationGraph> graph;
    RE::hkRefPtr<RE::hkbBehaviorGraph> behavior;
    RE::NiAVObject* root = nullptr;
    PreviewClip carrier;
    ClipPlayback playback{};
    std::string name;
    std::uint64_t request = 0;
    std::uint16_t index = 0;
    bool queued = false;
    Clock::time_point started{};
    Clock::time_point last_tick{};
    double seconds = 0;

    ~State()
    {
        playback = {};
        if (!queued || !carrier.user_data()) return;
        // The actor may already have switched graphs. Release against the pinned behavior.
        alignas(16) std::array<std::byte, sizeof(RE::hkbCharacter)> storage{};
        auto* pinned = behavior.get();
        std::memcpy(storage.data() + 0x58, &pinned, sizeof(pinned));
        PreviewContext context(reinterpret_cast<RE::hkbCharacter*>(storage.data()), pinned);
        if (auto* loader = RE::AnimationFileManagerSingleton::GetSingleton())
            loader->Unload(context.get(), carrier.get(), nullptr);
    }

    bool bind(RE::hkaAnimationBinding* binding)
    {
        ClipPlayback next{};
        std::string mapping, coverage;
        if (resolve_binding_playback(*graph, *root, binding, name, next, mapping, coverage) != BindingPlaybackStatus::e_ready ||
            binding->blendHint != RE::hkaAnimationBinding::BlendHint::kNormal) return false;
        std::vector<std::string_view> bones;
        for (auto* node : next.nodes)
            if (node && node->name.c_str()) bones.emplace_back(node->name.c_str());
        if (!covers_standing_body(bones)) return false;
        playback = std::move(next);
        last_tick = Clock::now();
        logger::info("MT_Idle request={} index={} path='{}' seconds={:.3f}", request, index, name, seconds);
        return true;
    }
};

AnimationController::AnimationController() : m_state(std::make_unique<State>()) {}
AnimationController::~AnimationController() = default;
void AnimationController::reset() { m_state = std::make_unique<State>(); }

void AnimationController::request(RE::Actor& source, std::uint64_t request_id)
{
    reset();
    auto& state = *m_state;
    state.graph = source_graph(source);
    if (!state.graph) return;
    auto& character = state.graph->characterInstance;
    const auto index = idle_index(character);
    auto* loader = RE::AnimationFileManagerSingleton::GetSingleton();
    if (!index || !loader)
    {
        logger::warn("MT_Idle request={} binding table or loader unavailable", request_id);
        return;
    }
    state.request = request_id;
    state.index = *index;
    state.name = character.setup->data->stringData->animationNames[*index].c_str();
    state.behavior = character.behaviorGraph;
    state.carrier.initialize(*index, state.name, true);
    PreviewContext context(&character, state.behavior.get());
    loader->Queue(context.get(), state.carrier.get(), nullptr);
    state.queued = true;
    state.started = State::Clock::now();
}

void AnimationController::retarget(RE::NiAVObject& root)
{
    auto& state = *m_state;
    if (state.root == &root) return;
    state.root = &root;
    // Drop every node into the retired copy, retaining only the animation and time.
    auto binding = state.playback.binding_owner;
    state.playback = {};
    if (binding && !state.bind(binding.get())) state.started = State::Clock::now();
}

void AnimationController::poll()
{
    auto& state = *m_state;
    if (!state.root || !state.queued || ready()) return;
    auto& character = state.graph->characterInstance;
    if (!character.setup || character.behaviorGraph.get() != state.behavior.get())
    {
        reset();
        return;
    }
    PreviewContext context(&character, state.behavior.get());
    auto* loader = RE::AnimationFileManagerSingleton::GetSingleton();
    if (loader && state.carrier.user_data() == 8)
        loader->Load(context.get(), state.carrier.get(), nullptr);
    auto* set = binding_set(character);
    if (readable(set, sizeof(*set)) && state.index < set->bindings.size() &&
        readable(set->bindings.data(), (state.index + 1u) * sizeof(set->bindings[0])))
    {
        const void* entry = set->bindings[state.index];
        if (readable(entry, 0x18))
        {
            RE::hkaAnimationBinding* binding = nullptr;
            std::memcpy(&binding, static_cast<const std::byte*>(entry) + 0x10, sizeof(binding));
            if (binding && state.bind(binding)) return;
        }
    }
    if (State::Clock::now() - state.started > std::chrono::seconds(2))
    {
        logger::warn("MT_Idle request={} load timed out", state.request);
        reset();
    }
}

bool AnimationController::has_animation_request() const { return m_state->queued; }
bool AnimationController::ready() const { return m_state->playback.valid(); }
std::uint64_t AnimationController::diagnostic_accepted_request() const { return ready() ? m_state->request : 0; }

bool AnimationController::apply_standing_pose(RE::NiAVObject& root)
{
    if (!ready() || m_state->root != &root || !apply_idle(m_state->playback, 0.0f)) return false;
    recompute_subtree_worlds(root, 0);
    return true;
}

std::size_t AnimationController::advance(RE::NiAVObject& root)
{
    auto& state = *m_state;
    if (!ready() || state.root != &root) return 0;
    const auto now = State::Clock::now();
    const double delta = std::clamp(std::chrono::duration<double>(now - state.last_tick).count(), 0.0, 0.1);
    state.last_tick = now;
    state.seconds = std::fmod(state.seconds + delta, std::max(0.05, static_cast<double>(state.playback.duration)));
    const auto written = apply_idle(state.playback, static_cast<float>(state.seconds));
    recompute_subtree_worlds(root, 0);
    return written;
}
}
PLUGIN_NAMESPACE_END
