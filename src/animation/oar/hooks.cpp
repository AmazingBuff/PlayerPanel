#include "animation/oar/hooks.h"

#include "base/def.h"

#include "animation/oar/api/OpenAnimationReplacer-ConditionTypes.h"
#include "animation/oar/api/OpenAnimationReplacerAPI-Animations.h"
#include "animation/oar/binary_profile.h"
#include "animation/oar/ied_conditions.h"
#include "animation/oar/policy.h"
#include "animation/oar/preview_clip.h"
#include "animation/behavior_graph/candidate_window.h"
#include "animation/settings.h"

#include "RE/H/hkbCharacterStringData.h"
#include "RE/H/hkbBehaviorGraph.h"
#include "RE/H/hkbClipGenerator.h"
#include "RE/H/hkbNodeInfo.h"
#include "RE/H/hkbAnimationBindingSet.h"
#include "RE/H/hkbCharacterSetup.h"

#include <Windows.h>
#include <detours/detours.h>

#include <algorithm>
#include <atomic>
#include <bit>
#include <cctype>
#include <cmath>
#include <chrono>
#include <cstring>
#include <limits>
#include <shared_mutex>
#include <vector>

PLUGIN_NAMESPACE_BEGIN
namespace oar
{
    namespace
    {
        using Condition = ::Conditions::ICondition;
        using ComponentType = ::Conditions::ConditionComponentType;
        using Evaluate = bool (*)(Condition const*, RE::TESObjectREFR*, RE::hkbClipGenerator*, void*);
        using NumericValue = float (*)(void const*, RE::TESObjectREFR*);
        Evaluate s_evaluate = nullptr;
        NumericValue s_numeric = nullptr;
        std::atomic_bool s_ready = false;
        using GetSingleton = void* (*)();
        using ForEachProjectData = void (*)(void const*, std::function<void(RE::hkbCharacterStringData*, void*)> const&);
        OAR_API::Animations::IAnimationsInterface* s_animations = nullptr;
        static_assert(sizeof(OAR_API::Animations::ReplacementAnimationInfo) == 0x50);
        using GetReplacements = void* (*)(void const*, std::uint16_t);
        using EvaluateReplacements = void* (*)(void const*, RE::TESObjectREFR*, RE::hkbClipGenerator*);
        using GetIndex = std::uint16_t (*)(void const*, void*&);
        using EvaluateSet = bool (*)(void const*, RE::TESObjectREFR*, RE::hkbClipGenerator*, void*, bool);
        using EvaluateReplacement = bool (*)(void const*, RE::TESObjectREFR*, RE::hkbClipGenerator*);
        using Parent = void const* (*)(void const*);
        using ReplaceOnLoop = bool (*)(void const*);
        GetSingleton s_get_singleton = nullptr;
        ForEachProjectData s_for_each_project_data = nullptr;
        GetReplacements s_get_replacements = nullptr;
        EvaluateReplacements s_evaluate_replacements = nullptr;
        GetIndex s_get_index = nullptr;
        EvaluateSet s_evaluate_set = nullptr;
        EvaluateReplacement s_evaluate_replacement = nullptr;
        Parent s_parent_submod = nullptr;
        Parent s_parent_mod = nullptr;
        ReplaceOnLoop s_replace_on_loop = nullptr;
        ReplaceOnLoop s_interruptible = nullptr;
        using BlendTime = float (*)(void const*, void*, std::int32_t, bool, bool);
        BlendTime s_blend_time = nullptr;
        std::atomic_bool s_query_ready = false;
        using IedEquippedPlacement = std::uint8_t (*)(void const*, RE::TESObjectREFR*, bool);
        IedEquippedPlacement s_ied_equipped_placement = nullptr;
        void const* s_ied_interface = nullptr;

        std::optional<uint32_t> ied_provider_version()
        {
            static const std::optional<uint32_t> s_version = []() -> std::optional<uint32_t>
            {
                HMODULE const module = GetModuleHandleW(L"OpenAnimationReplacer-IEDConditionExtensions.dll");
                SKSE::PluginInfo const* const info = SKSE::GetPluginInfo(Ied_Provider.data());
                if (!module || !info)
                    return std::nullopt;
                return info->version;
            }();
            return s_version;
        }

        struct QueryFrame
        {
            QueryFrame(ScopedEvaluation& evaluation, QuerySession& session, AnimationSelection& result,
                std::uint64_t identity, std::size_t names, std::uint64_t request) : scope(evaluation), context(session), output(result), key(identity), name_count(names), diagnostic_request(request),
                previous(std::exchange(current, this)) {}
            ~QueryFrame() { current = previous; }
            inline static thread_local QueryFrame* current = nullptr;
            ScopedEvaluation& scope;
            QuerySession& context;
            AnimationSelection& output;
            std::uint64_t key;
            std::size_t name_count;
            std::uint64_t diagnostic_request;
            void const* selected = nullptr;
            std::uint16_t index = 0xFFFF;
            std::string candidate_rejection;
            std::string root_false;
            std::vector<std::string> rejection_signatures;
            std::uint32_t candidate_rejections = 0;
            std::uint32_t native_false_rejections = 0;
            std::uint32_t candidate_logged = 0;
            std::uint32_t native_false_logged = 0;
            std::uint32_t corrections_logged = 0;
            std::array<bool, 2> ied_placement_logged{};
            bool movement_seen = false;
            bool movement_answered = false;
            bool candidate_movement_seen = false;
            bool candidate_movement_answered = false;
            std::string first_false;
            QueryFrame* previous;

            void reject(std::string reason)
            {
                ++output.rejected;
                if (animation::detailed_animation_trace() && candidate_rejection.empty()) candidate_rejection = reason;
                if (output.diagnostic.empty())
                    output.diagnostic = std::move(reason);
            }
        };

        struct Frame
        {
            Frame(RE::TESObjectREFR* source, RE::hkbClipGenerator* clip)
                : m_source(source), m_clip(clip), m_previous(std::exchange(current, this)) {}
            ~Frame() { current = m_previous; }
            Frame(Frame const&) = delete;
            Frame& operator=(Frame const&) = delete;
            inline static thread_local Frame* current = nullptr;
            RE::TESObjectREFR* m_source;
            RE::hkbClipGenerator* m_clip;
            Frame* m_previous;
        };

        template <class T>
        T read_at(void const* object, std::size_t offset)
        {
            T value;
            std::memcpy(&value, static_cast<std::uint8_t const*>(object) + offset, sizeof(value));
            return value;
        }

        bool readable(void const* object, std::size_t size)
        {
            if (!object || size > 16 * 1024 * 1024)
                return false;
            std::uintptr_t cursor = reinterpret_cast<std::uintptr_t>(object);
            if (cursor > std::numeric_limits<std::uintptr_t>::max() - size)
                return false;
            const std::uintptr_t end = cursor + size;
            while (cursor < end)
            {
                MEMORY_BASIC_INFORMATION info{};
                if (!VirtualQuery(reinterpret_cast<void const*>(cursor), &info, sizeof(info)) ||
                    info.State != MEM_COMMIT || (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0)
                    return false;
                const std::uintptr_t next = reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
                if (next <= cursor)
                    return false;
                cursor = std::min(next, end);
            }
            return true;
        }

        std::optional<std::uint8_t> historical_ied_placement(
            PreviewState const& state, RE::Actor& source, bool left)
        {
            if (!state.hand_override) return std::nullopt;
            auto const& previous = *state.hand_override;
            const std::size_t slot = left ? 1 : 0;
            const auto placement = saved_ied_placement(state.historical_ied_placements, left, previous[slot]);
            if (!placement) return std::nullopt;

            RE::TESForm const* const item = source.GetEquippedObject(left);
            if (item && (item->GetFormID() == previous[slot] || item->Is(RE::FormType::Weapon)))
                return std::nullopt;
            RE::TESForm const* const other = source.GetEquippedObject(!left);
            if (other && other->Is(RE::FormType::Weapon) && other->GetFormID() != previous[1 - slot])
                return std::nullopt;
            return placement;
        }

        std::uint8_t ied_equipped_placement_thunk(void const* instance, RE::TESObjectREFR* source, bool left)
        {
            QueryFrame* const query = QueryFrame::current;
            ScopedEvaluation* const scope = ScopedEvaluation::current();
            Frame* const frame = Frame::current;
            if (instance == s_ied_interface && query && scope && frame &&
                scope->mode() == ScopeMode::kAudited && frame->m_source == source &&
                scope->matches(source, frame->m_clip) && query->scope.matches(source, frame->m_clip))
            {
                if (RE::Actor* const actor = source->As<RE::Actor>())
                    if (const auto placement = historical_ied_placement(scope->state(), *actor, left))
                    {
                        scope->note_override(Ied_Equipped_Placement_Condition, false);
                        const std::size_t slot = left ? 1 : 0;
                        if (animation::detailed_animation_trace() && !query->ied_placement_logged[slot])
                        {
                            query->ied_placement_logged[slot] = true;
                            logger::info("OAR IED PLACEMENT actor={:08x} request={} left={} weapon={:08x} placement={} source=historical",
                                source->GetFormID(), query->diagnostic_request, left,
                                (*scope->state().hand_override)[slot], *placement);
                        }
                        return *placement;
                    }
            }
            return s_ied_equipped_placement(instance, source, left);
        }

        std::string_view install_ied_placement_hook(LONG& detour_result)
        {
            HMODULE const module = GetModuleHandleW(L"ImmersiveEquipmentDisplays.dll");
            if (!module) return "module-missing";
            const auto get_interface = reinterpret_cast<void const* (*)()>(
                GetProcAddress(module, "SKMP_GetPluginInterface"));
            if (!get_interface) return "export-missing";
            void const* const instance = get_interface();
            if (!instance) return "interface-not-ready";
            if (!readable(instance, sizeof(void*))) return "interface-unreadable";
            void const* const table = read_at<void const*>(instance, 0);
            // The public PluginInterfaceBase has five entries and no virtual destructor.
            // IED interface v1 appends the node and equipped readers in that order.
            if (!readable(table, 7 * sizeof(void*))) return "vtable-unreadable";
            const auto valid_method = [module](void const* method)
            {
                MEMORY_BASIC_INFORMATION entry{};
                return method && VirtualQuery(method, &entry, sizeof(entry)) &&
                    entry.AllocationBase == module && entry.State == MEM_COMMIT &&
                    !(entry.Protect & PAGE_GUARD) &&
                    (entry.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY));
            };
            const auto version = read_at<std::uint32_t (*)(void const*)>(table, 2 * sizeof(void*));
            const auto unique_id = read_at<std::uint64_t (*)(void const*)>(table, 4 * sizeof(void*));
            if (!valid_method(reinterpret_cast<void const*>(unique_id)) ||
                !valid_method(reinterpret_cast<void const*>(version))) return "identity-method-invalid";
            if (unique_id(instance) != 0xBD869D3E87EF7D51ULL) return "interface-id-mismatch";
            if (version(instance) != 1) return "interface-version-mismatch";
            const auto placement = read_at<IedEquippedPlacement>(table, 6 * sizeof(void*));
            if (!valid_method(reinterpret_cast<void const*>(placement))) return "placement-method-invalid";

            detour_result = DetourTransactionBegin();
            if (detour_result != NO_ERROR) return "detour-begin";
            s_ied_interface = instance;
            s_ied_equipped_placement = placement;
            detour_result = DetourUpdateThread(GetCurrentThread());
            if (detour_result == NO_ERROR)
                detour_result = DetourAttach(reinterpret_cast<PVOID*>(&s_ied_equipped_placement),
                    reinterpret_cast<PVOID>(&ied_equipped_placement_thunk));
            if (detour_result == NO_ERROR)
                detour_result = DetourTransactionCommit();
            else
                DetourTransactionAbort();
            if (detour_result == NO_ERROR) return {};
            s_ied_interface = nullptr;
            s_ied_equipped_placement = nullptr;
            return "detour-install";
        }

        template <class T>
        std::span<T const> native_vector(void const* object, std::size_t offset)
        {
            const std::uintptr_t first = read_at<std::uintptr_t>(object, offset);
            const std::uintptr_t last = read_at<std::uintptr_t>(object, offset + sizeof(void*));
            if (last < first || (last - first) % sizeof(T) != 0 || (last - first) / sizeof(T) > 65535)
                return {};
            if (first == last)
                return {};
            if (!readable(reinterpret_cast<void const*>(first), last - first))
                return {};
            return { reinterpret_cast<T const*>(first), (last - first) / sizeof(T) };
        }

        std::string asset_name(RE::hkStringPtr const& name)
        {
            std::string result;
            char const* text = name.c_str();
            std::size_t verified = 0;
            for (std::size_t i = 0; text && i < 1024; ++i)
            {
                if (i >= verified)
                {
                    if (readable(text + i, 64))
                        verified = i + 64;
                    else if (readable(text + i, 1))
                        verified = i + 1;
                    else
                        return {};
                }
                if (text[i] == '\0')
                    return result;
                result.push_back(text[i]);
            }
            return {};
        }

        std::string_view condition_name(Condition const& condition, RE::BSString& storage)
        {
            storage = condition.GetName();
            return storage.c_str() ? storage.c_str() : "";
        }

        std::string condition_diagnostic(Condition const& condition, std::string_view reason)
        {
            if (!animation::detailed_animation_trace()) return std::string(reason);
            const RE::BSString provider = condition.GetRequiredPluginName();
            const RE::BSString argument = condition.GetArgument();
            RE::BSString storage;
            const std::string_view name = condition_name(condition, storage);
            return fmt::format("provider='{}' condition='{}' argument='{}': {}",
                provider.c_str() && *provider.c_str() ? provider.c_str() : "core", name,
                argument.c_str() ? argument.c_str() : "", reason);
        }

        template <class T>
        T* component(Condition const& condition)
        {
            for (std::uint32_t i = 0; i < condition.GetNumComponents(); ++i)
            {
                auto* const item = condition.GetComponent(i);
                if (item && item->GetType() == T::CONDITION_COMPONENT_TYPE)
                    return static_cast<T*>(item);
            }
            return nullptr;
        }

        template <class T>
        T const* named_component(Condition const& condition, std::string_view wanted)
        {
            for (std::uint32_t i = 0; i < condition.GetNumComponents(); ++i)
            {
                auto const* const item = condition.GetComponent(i);
                if (!item || item->GetType() != T::CONDITION_COMPONENT_TYPE)
                    continue;
                const RE::BSString name = item->GetName();
                if (name.c_str() && wanted == name.c_str())
                    return static_cast<T const*>(item);
            }
            return nullptr;
        }

        std::string_view ied_rejection(Condition const& condition, ScopedEvaluation const& scope,
            RE::TESObjectREFR* source)
        {
            const std::optional<uint32_t> version = ied_provider_version();
            const std::string_view schema = ied_condition_rejection(condition, version, false);
            if (!schema.empty() || !scope.state().hand_override) return schema;
            std::optional<bool> unchanged;
            std::optional<std::uint8_t> placement;
            const RE::BSString name = condition.GetName();
            if (name.c_str() && std::string_view(name.c_str()) == Ied_Equipped_Placement_Condition)
            {
                auto const* const hand = static_cast<::Conditions::IBoolConditionComponent const*>(condition.GetComponent(0));
                const bool left = hand->GetBoolValue();
                RE::Actor* const actor = source ? source->As<RE::Actor>() : nullptr;
                if (actor)
                {
                    RE::TESForm const* const item = actor->GetEquippedObject(left);
                    unchanged = (*scope.state().hand_override)[left ? 1 : 0] == (item ? item->GetFormID() : 0);
                    if (s_ied_equipped_placement && QueryFrame::current)
                        placement = historical_ied_placement(scope.state(), *actor, left);
                }
            }
            return ied_condition_rejection(condition, version, true, unchanged, placement);
        }

        std::optional<bool> random_condition(Condition const& condition, RE::TESObjectREFR* source,
            void* submod, ScopedEvaluation& scope)
        {
            QueryFrame* const query = QueryFrame::current;
            auto const* const state = component<::Conditions::IConditionStateComponent>(condition);
            auto const* const minimum = named_component<::Conditions::INumericConditionComponent>(condition, "Minimum random value");
            auto const* const maximum = named_component<::Conditions::INumericConditionComponent>(condition, "Maximum random value");
            auto const* const value = named_component<::Conditions::INumericConditionComponent>(condition, "Numeric value");
            auto const* const comparison = component<::Conditions::IComparisonConditionComponent>(condition);
            if (!query || !state || !minimum || !maximum || !value || !comparison)
            {
                scope.reject("random condition requires the verified component layout and caller query context");
                return false;
            }
            const auto data_scope = state->GetStateDataScope();
            if ((state->GetAllowedDataScopes() & data_scope) == ::Conditions::StateDataScope::kNone ||
                (data_scope != ::Conditions::StateDataScope::kLocal && data_scope != ::Conditions::StateDataScope::kSubMod))
            {
                scope.reject("random condition scope is not Local or Submod");
                return false;
            }
            const bool local = data_scope == ::Conditions::StateDataScope::kLocal;
            if (!local && !submod)
            {
                scope.reject("random condition submod unavailable");
                return false;
            }
            const StateKey key{ local ? DataScope::e_local : DataScope::e_submod,
                local ? query->key : reinterpret_cast<std::uint64_t>(submod) };
            const auto random = query->context.conditions.random(key, reinterpret_cast<std::uint64_t>(&condition),
                query->key, state->ShouldResetOnLoopOrEcho(), minimum->GetNumericValue(source), maximum->GetNumericValue(source));
            const float requested = value->GetNumericValue(source);
            if (!random || !std::isfinite(requested))
            {
                scope.reject("random condition has invalid numeric bounds/value");
                return false;
            }
            return comparison->GetComparisonResult(*random, requested);
        }

        std::optional<bool> compare(Condition const& condition, float value, RE::TESObjectREFR* source,
            ScopedEvaluation& scope)
        {
            const auto* const comparison = component<::Conditions::IComparisonConditionComponent>(condition);
            const auto* const numeric = component<::Conditions::INumericConditionComponent>(condition);
            if (!comparison || !numeric)
            {
                scope.reject("condition component layout mismatch");
                return std::nullopt;
            }
            return comparison->GetComparisonResult(value, numeric->GetNumericValue(source));
        }

        int equipped_type(RE::TESForm const* form)
        {
            if (!form)
                return 0;
            if (RE::TESObjectWEAP const* weapon = form->As<RE::TESObjectWEAP>())
            {
                const int type = static_cast<int>(weapon->GetWeaponType());
                if (type < 0 || type > 9)
                    return -1;
                return weapon->GetWeaponType() == RE::WEAPON_TYPE::kTwoHandAxe &&
                    weapon->HasKeywordString("WeapTypeWarhammer") ? 10 : type;
            }
            if (form->IsArmor())
                return 11;
            if (RE::SpellItem const* spell = form->As<RE::SpellItem>())
            {
                switch (spell->GetAssociatedSkill())
                {
                case RE::ActorValue::kAlteration: return 12;
                case RE::ActorValue::kIllusion: return 13;
                case RE::ActorValue::kDestruction: return 14;
                case RE::ActorValue::kConjuration: return 15;
                case RE::ActorValue::kRestoration: return 16;
                default: return -1;
                }
            }
            if (form->Is(RE::FormType::Scroll))
                return 17;
            return form->Is(RE::FormType::Light) ? 18 : -1;
        }

        std::optional<bool> equipment_condition(Condition const& condition, std::string_view name,
            RE::TESObjectREFR* source, ScopedEvaluation& scope)
        {
            if (!scope.state().hand_override)
                return std::nullopt;
            if (name == "IsEquippedHasEnchantment" || name == "IsEquippedHasEnchantmentWithKeyword" ||
                name == "HasBoundWeaponEquipped")
            {
                scope.reject("previous equipment instance state requires an explicit adapter");
                return false;
            }
            if (name != "IsEquipped" && name != "IsEquippedType" && name != "IsEquippedHasKeyword")
                return std::nullopt;
            const auto* hand = component<::Conditions::IBoolConditionComponent>(condition);
            if (!hand)
            {
                scope.reject("equipment hand component unavailable");
                return false;
            }
            const std::uint32_t id = (*scope.state().hand_override)[hand->GetBoolValue() ? 1 : 0];
            RE::TESForm const* const form = id ? RE::TESForm::LookupByID(id) : nullptr;
            if (id && !form)
            {
                scope.reject("previous equipment form no longer available");
                return false;
            }
            if (name == "IsEquipped")
            {
                const auto* expected = component<::Conditions::IFormConditionComponent>(condition);
                return expected && expected->IsValid() && expected->GetTESFormValue() == form;
            }
            if (name == "IsEquippedHasKeyword")
            {
                const auto* keyword = component<::Conditions::IKeywordConditionComponent>(condition);
                RE::BGSKeywordForm const* keywords = form ? form->As<RE::BGSKeywordForm>() : nullptr;
                return keyword && keywords && keyword->HasKeyword(keywords);
            }
            const auto* numeric = component<::Conditions::INumericConditionComponent>(condition);
            if (!numeric)
            {
                scope.reject("equipment type component unavailable");
                return false;
            }
            const float requested = numeric->GetNumericValue(source);
            if (!std::isfinite(requested) || requested < -128.0f || requested > 127.0f)
            {
                scope.reject("invalid equipment type value");
                return false;
            }
            return equipped_type(form) == static_cast<std::int8_t>(requested);
        }

        // C-G4-A/A2: count any OAR evaluation-machinery activity that fires while native
        // candidate activity is armed. Per-hit rows are capped per window; the window
        // summary reports the full counts. Placed before the scope checks so native
        // (non-product) evaluations are observed too. A2 classifies each clip against the
        // candidate's and the source's activeNodes and logs the clip's animation name.
        // A4: the cap gates detail rows only - the numeric type histogram is counted for
        // every hit, and type-3 hits past the cap get their own bounded attribution rows
        // (Numeric_Type3_Row_Cap in candidate_window.h).
        constexpr std::uint32_t Oar_Context_Hit_Row_Cap = 32;

        std::string clip_name_for_hit(RE::hkbClipGenerator const* clip)
        {
            if (!clip) return {};
            // hkStringPtr carries its managed flag in the pointer's low bit (same masking as
            // the event-name lookup over the graph string data).
            const std::uintptr_t raw = read_at<std::uintptr_t>(clip, 0x48) & ~std::uintptr_t{ 1 };
            if (!raw || !readable(reinterpret_cast<void const*>(raw), 1)) return {};
            const char* const text = reinterpret_cast<char const*>(raw);
            std::size_t length = 0;
            while (length < 64 && readable(text + length, 1) && text[length] != '\0') ++length;
            return { text, length };
        }

        void note_oar_context_hit(animation::behavior_graph::OarHitSite site, RE::TESObjectREFR const* source,
            void const* subject, RE::hkbClipGenerator const* clip = nullptr, std::string_view variable_name = {},
            int numeric_type = -1)
        {
            namespace bg = animation::behavior_graph;
            if (!bg::candidate_window_active()) return;
            const RE::FormID refr = source ? source->GetFormID() : 0;
            bg::note_candidate_window_hit(site, refr, reinterpret_cast<std::uintptr_t>(clip));
            // C-G4-A4: the type histogram counts every armed numeric hit, independently of the
            // detail-row budget below (A3's capped rows could not answer the window's types).
            if (site == bg::OarHitSite::e_numeric) bg::note_candidate_numeric_type(numeric_type);
            if (!animation::oar_context_watch()) return;
            if (bg::g_candidate_window.evaluations <= Oar_Context_Hit_Row_Cap)
            {
                const std::string resolved_clip = clip_name_for_hit(clip);
                logger::info("OAR CONTEXT hit site={} refr={:08x} clip={:#x} clip-name='{}' owner={} subject={:#x} name='{}' type={} cand-count={} evaluations={}",
                    bg::oar_hit_site_name(site), refr, reinterpret_cast<std::uintptr_t>(clip), resolved_clip,
                    bg::oar_clip_owner_name(bg::classify_clip_owner(reinterpret_cast<std::uintptr_t>(clip))),
                    reinterpret_cast<std::uintptr_t>(subject), variable_name, numeric_type,
                    bg::candidate_node_list_count(), bg::g_candidate_window.evaluations);
                return;
            }
            // Beyond the detail budget a type-3 hit still needs its attribution (name, REFR,
            // clip owner); it gets its own bounded per-window row instead of being dropped.
            if (site == bg::OarHitSite::e_numeric && numeric_type == 3 && bg::take_numeric_type3_row())
            {
                const std::string resolved_clip = clip_name_for_hit(clip);
                logger::info("OAR CONTEXT numeric-type3 refr={:08x} clip={:#x} clip-name='{}' owner={} subject={:#x} name='{}' evaluations={} cand-count={}",
                    refr, reinterpret_cast<std::uintptr_t>(clip), resolved_clip,
                    bg::oar_clip_owner_name(bg::classify_clip_owner(reinterpret_cast<std::uintptr_t>(clip))),
                    reinterpret_cast<std::uintptr_t>(subject), variable_name, bg::g_candidate_window.evaluations,
                    bg::candidate_node_list_count());
            }
        }

        bool evaluate_thunk(Condition const* condition, RE::TESObjectREFR* source,
            RE::hkbClipGenerator* clip, void* submod)
        {
            note_oar_context_hit(animation::behavior_graph::OarHitSite::e_evaluate, source, condition, clip);
            ScopedEvaluation* const scope = ScopedEvaluation::current();
            if (!scope)
                return s_evaluate(condition, source, clip, submod);
            Frame frame(source, clip);
            if (!scope->matches(source, clip))
                return s_evaluate(condition, source, clip, submod);
            scope->note_evaluated();
            // A projection wraps OAR's own decision: a condition this module does not model must
            // keep the engine's answer instead of vetoing a replacement OAR would have accepted.
            const bool projected = scope->mode() == ScopeMode::kProjected;
            if (condition->IsDisabled())
                return true;

            const RE::BSString provider = condition->GetRequiredPluginName();
            if (!projected && provider.c_str() && *provider.c_str())
            {
                const std::string_view reason = ied_rejection(*condition, *scope, source);
                if (reason.empty()) return s_evaluate(condition, source, clip, submod);
                scope->reject(condition_diagnostic(*condition, reason));
                return false;
            }

            RE::BSString storage;
            const std::string_view name = condition_name(*condition, storage);
            if (name == "IsMovementDirection" && QueryFrame::current)
            {
                QueryFrame::current->movement_seen = true;
                QueryFrame::current->candidate_movement_seen = true;
            }
            if (name == "HasGraphVariable" && QueryFrame::current)
                return s_evaluate(condition, source, clip, submod);
            std::optional<bool> value = equipment_condition(*condition, name, source, *scope);
            if (name == "HasMagicEffect" && !projected && QueryFrame::current &&
                QueryFrame::current->scope.matches(source, clip) && !scope->state().effect_corrections.empty())
            {
                const auto* const form = component<::Conditions::IFormConditionComponent>(*condition);
                const auto* const active_only = component<::Conditions::IBoolConditionComponent>(*condition);
                if (form && active_only && form->IsValid())
                {
                    RE::TESForm const* const effect = form->GetTESFormValue();
                    if (effect && effect->Is(RE::FormType::MagicEffect))
                    {
                        const auto& corrections = scope->state().effect_corrections;
                        const auto correction = std::ranges::find(corrections, effect->GetFormID(), &dac::EffectCorrection::effect);
                        if (correction != corrections.end() && (active_only->GetBoolValue() ? correction->active_only : correction->all_effects))
                        {
                            // Positive evidence that the dispel correction fired, which the DAC
                            // `cause` field cannot give: a managed effect leaving the dispelled set
                            // also leaves the signature, so that transition always reports
                            // effect-signature-change. Bounded per query like the other traces -
                            // the same leaf is re-evaluated for every candidate.
                            if (animation::detailed_animation_trace() && QueryFrame::current &&
                                QueryFrame::current->corrections_logged < 12)
                            {
                                ++QueryFrame::current->corrections_logged;
                                logger::info("OAR CORRECTION actor={:08x} effect={:08x} asked-active-only={} correction=all:{} active:{}",
                                    source ? source->GetFormID() : 0, effect->GetFormID(),
                                    static_cast<bool>(active_only->GetBoolValue()),
                                    static_cast<bool>(correction->all_effects), static_cast<bool>(correction->active_only));
                            }
                            value = false;
                        }
                    }
                }
            }
            if (name == "Random" && QueryFrame::current)
                value = random_condition(*condition, source, submod, *scope);
            if (!value)
                value = standing_predicate(name, scope->state());
            if (!value)
            {
                if (const auto number = standing_value(name))
                {
                    value = compare(*condition, *number, source, *scope);
                }
                else if (name == "IsCombatState" || name == "IsMovementDirection")
                {
                    const auto* const numeric = component<::Conditions::INumericConditionComponent>(*condition);
                    if (!numeric)
                    {
                        scope->reject("state/direction component layout mismatch");
                    }
                    else
                    {
                        const float requested = numeric->GetNumericValue(source);
                        value = name == "IsMovementDirection" ? standing_movement_direction(requested) : std::trunc(requested) == 0.0f;
                    }
                }
                else if (name == "HasGraphVariable")
                {
                    const auto* const text = component<::Conditions::ITextConditionComponent>(*condition);
                    if (!text)
                    {
                        scope->reject("graph-variable component layout mismatch");
                    }
                    else
                    {
                        const RE::BSString variable = text->GetTextValue();
                        const auto found = scope->state().graph_variables.find(variable.c_str() ? variable.c_str() : "");
                        // HasGraphVariable tests existence, not the variable's numeric truth/value. An
                        // audited caller supplies the preview's complete table; a projection does not.
                        if (found != scope->state().graph_variables.end())
                            value = true;
                        else if (!projected)
                            value = false;
                    }
                }
            }
            if (value)
            {
                if (name == "IsMovementDirection" && QueryFrame::current)
                {
                    QueryFrame::current->movement_answered = true;
                    QueryFrame::current->candidate_movement_answered = true;
                }
                const bool projected_value = finish_predicate(*value, false, condition->IsNegated());
                // The engine's own answer for the SAME evaluation is the only direct measure of
                // "this projection changed an input OAR decides on"; asking it costs one call.
                bool differs = false;
                if (projected)
                {
                    UnprojectedEvaluation original;
                    differs = s_evaluate(condition, source, clip, submod) != projected_value;
                }
                scope->note_override(name, differs);
                if (!projected_value && QueryFrame::current && QueryFrame::current->native_false_logged < 12 && animation::detailed_animation_trace() &&
                    QueryFrame::current->first_false.empty())
                    QueryFrame::current->first_false = condition_diagnostic(*condition, "observed false projected leaf; may be an OR arm");
                return projected_value;
            }
            if (projected || forwards_source(name))
            {
                const bool result = s_evaluate(condition, source, clip, submod);
                if (!result && QueryFrame::current && QueryFrame::current->native_false_logged < 12 &&
                    animation::detailed_animation_trace() && QueryFrame::current->first_false.empty())
                    QueryFrame::current->first_false = condition_diagnostic(*condition, "observed false native leaf; may be an OR arm");
                return result;
            }
            scope->reject(condition_diagnostic(*condition, "unsupported preview condition"));
            return false;
        }

        float numeric_thunk(void const* numeric, RE::TESObjectREFR* source)
        {
            std::string variable_name;
            int numeric_type = -1;
            if (animation::behavior_graph::candidate_window_active() && numeric)
            {
                // C-G4-A3: log the raw numeric type for every armed hit — type 3 is the graph
                // variable accessor; anything else is another value source (the empty names
                // of the A2 run are ambiguous without this).
                numeric_type = read_at<std::int32_t>(numeric, Numeric_Type_Offset);
                if (numeric_type == 3)
                {
                    // Same MSVC std::string layout the projection path reads (verified in the
                    // Nexus DLL/PDB); only fetched while the window is armed.
                    variable_name = *reinterpret_cast<std::string const*>(
                        static_cast<std::uint8_t const*>(numeric) + Graph_Name_Offset);
                }
            }
            note_oar_context_hit(animation::behavior_graph::OarHitSite::e_numeric, source, numeric, nullptr,
                variable_name, numeric_type);
            ScopedEvaluation* const scope = ScopedEvaluation::current();
            const Frame* const frame = Frame::current;
            if (!scope || !frame || source != frame->m_source || !scope->matches(frame->m_source, frame->m_clip) ||
                read_at<std::int32_t>(numeric, Numeric_Type_Offset) != 3)
                return s_numeric(numeric, source);

            // MSVC 14.44 std::string layout and both offsets verified in the Nexus DLL/PDB.
            static_assert(sizeof(std::string) == 0x20);
            const auto& name = *reinterpret_cast<std::string const*>(
                static_cast<std::uint8_t const*>(numeric) + Graph_Name_Offset);
            const auto found = scope->state().graph_variables.find(name);
            if (found == scope->state().graph_variables.end())
            {
                // A projection supplies only the variables it overrides; everything else stays the
                // engine's value (an audited query is answered against its complete preview table).
                if (scope->mode() == ScopeMode::kProjected)
                    return s_numeric(numeric, source);
                scope->reject(fmt::format("unmapped numeric graph variable: {}", name));
                return 0.0f;
            }
            const float value = found->second;
            // Same differential as the predicate path: the engine's own read of this variable is
            // what OAR would have decided on without the projection.
            bool differs = false;
            if (scope->mode() == ScopeMode::kProjected)
            {
                UnprojectedEvaluation original;
                differs = s_numeric(numeric, source) != value;
            }
            scope->note_override(name, differs);
            switch (read_at<std::int32_t>(numeric, Graph_Type_Offset))
            {
            case 0: return value;
            case 1:
                if (static_cast<double>(value) >= std::numeric_limits<std::int32_t>::min() &&
                    static_cast<double>(value) <= std::numeric_limits<std::int32_t>::max())
                    return static_cast<float>(static_cast<std::int32_t>(value));
                break;
            case 2: return value != 0.0f ? 1.0f : 0.0f;
            default: break;
            }
            scope->reject("invalid numeric graph variable type/value");
            return 0.0f;
        }

        bool audit(Condition const& condition, ScopedEvaluation& scope, RE::TESObjectREFR* source, unsigned depth = 0)
        {
            if (depth > 64)
            {
                scope.reject("preview condition nesting exceeds 64");
                return false;
            }
            if (condition.IsDisabled())
                return true;
            const RE::BSString provider = condition.GetRequiredPluginName();
            if (provider.c_str() && *provider.c_str())
            {
                const std::string_view reason = ied_rejection(condition, scope, source);
                if (!reason.empty())
                    scope.reject(condition_diagnostic(condition, reason));
                return reason.empty();
            }
            RE::BSString storage;
            const auto name = condition_name(condition, storage);
            if (!standing_predicate(name, scope.state()) && !standing_value(name) &&
                name != "HasGraphVariable" && name != "IsMovementDirection" && name != "IsCombatState" &&
                !(name == "Random" && QueryFrame::current) && !forwards_source(name))
            {
                scope.reject(condition_diagnostic(condition, "unsupported preview condition"));
                return false;
            }
            for (std::uint32_t i = 0; i < condition.GetNumComponents(); ++i)
            {
                auto* const item = condition.GetComponent(i);
                // A kPreset component is OAR's own named-preset expansion (ConditionPresetComponent
                // derives from IMultiConditionComponent and ForEachCondition walks the expanded
                // conditions), so its children are audited like any multi condition; a kCustom
                // component is third-party data the preview cannot vouch for.
                if (item && (item->GetType() == ComponentType::kMulti || item->GetType() == ComponentType::kPreset))
                {
                    auto* const multi = static_cast<::Conditions::IMultiConditionComponent*>(item);
                    multi->ForEachCondition([&](std::unique_ptr<Condition>& child)
                    {
                        if (!child)
                            scope.reject("null condition in preview tree");
                        return child && audit(*child, scope, source, depth + 1)
                            ? RE::BSVisit::BSVisitControl::kContinue : RE::BSVisit::BSVisitControl::kStop;
                    });
                    if (!scope.supported())
                        return false;
                }
                else if (item && item->GetType() == ComponentType::kCustom)
                {
                    scope.reject(condition_diagnostic(condition, "custom condition component requires an explicit preview adapter"));
                    return false;
                }
            }
            return true;
        }

        std::string native_string(void const* object, std::size_t offset)
        {
            auto const* value = reinterpret_cast<std::string const*>(static_cast<std::uint8_t const*>(object) + offset);
            if (!readable(value, sizeof(*value)) || value->size() > 4096 || !readable(value->data(), value->size()))
                return {};
            return *value;
        }

        // The project folder is the first path component under the OAR animation root; it is what
        // identifies "which pack" a rejected candidate belongs to. Diagnostics only.
        std::string replacement_project(std::string_view path)
        {
            constexpr std::string_view marker = "openanimationreplacer\\";
            std::string lowered(path);
            std::ranges::transform(lowered, lowered.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            const std::size_t at = lowered.rfind(marker);
            if (at == std::string::npos)
                return "other";
            const std::size_t start = at + marker.size();
            if (start >= path.size())
                return "other";
            const std::size_t end = path.find('\\', start);
            return std::string(path.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start));
        }

        std::optional<AnimationDescriptor> describe(void const* replacement, std::uint64_t key, std::size_t name_count)
        {
            if (!readable(replacement, 0xD0)) return std::nullopt;
            AnimationDescriptor descriptor;
            descriptor.path = native_string(replacement, Replacement_Path_Offset);
            descriptor.replacement_key = reinterpret_cast<std::uint64_t>(replacement);
            descriptor.reevaluate_on_loop = s_replace_on_loop(replacement);
            descriptor.interruptible = s_interruptible(replacement);
            // Null ActiveClip and checkWithinSequence=false are audited for both binaries.
            descriptor.interrupt_blend = s_blend_time(replacement, nullptr, 0, false, false);
            descriptor.loop_blend = s_blend_time(replacement, nullptr, 1, false, false);
            if (!std::isfinite(descriptor.interrupt_blend) || descriptor.interrupt_blend < 0.0f ||
                !std::isfinite(descriptor.loop_blend) || descriptor.loop_blend < 0.0f) return std::nullopt;
            const std::uint8_t tag = read_at<std::uint8_t>(replacement, Replacement_Tag_Offset);
            if (tag == 0)
            {
                void* unused_variant = nullptr;
                descriptor.variants.reset();

                descriptor.replacement_key = reinterpret_cast<std::uint64_t>(replacement);
                descriptor.reevaluate_on_loop = s_replace_on_loop(replacement);
                descriptor.index = s_get_index(replacement, unused_variant);
                if (descriptor.index >= name_count || descriptor.path.empty()) return std::nullopt;
                return descriptor;
            }
            if (tag != 1)
                return std::nullopt;
            static_assert(sizeof(std::shared_mutex) == 8);
            auto* mutex = reinterpret_cast<std::shared_mutex*>(
                const_cast<std::uint8_t*>(static_cast<std::uint8_t const*>(replacement)) + Variant_Lock_Offset);
            const std::shared_lock lock(*mutex);
            const std::uint8_t mode = read_at<std::uint8_t>(replacement, 0x78);
            if (mode > 1)
                return std::nullopt;
            const auto active = native_vector<void*>(replacement, 0x30);
            const auto sequence = native_vector<void*>(replacement, 0x48);
            const auto random = native_vector<void*>(replacement, 0x60);
            const auto cumulative = native_vector<float>(replacement, 0x80);
            if (active.empty())
                return std::nullopt;
            const auto entries = [&](std::span<void* const> variants)
            {
                std::vector<VariantEntry> result;
                for (void const* variant : variants)
                {
                    if (!readable(variant, 0x2A))
                    {
                        result.clear();
                        break;
                    }
                    const std::uint16_t index = read_at<std::uint16_t>(variant, 0);
                    const std::string filename = native_string(variant, Variant_Filename_Offset);
                    if (index >= name_count || filename.empty()) { result.clear(); break; }
                    result.push_back({ index, read_at<std::uint8_t>(variant, 0x29) != 0,
                        descriptor.path + "\\" + filename });
                }
                return result;
            };
            VariantOptions options;
            options.sequence = entries(mode == 1 ? active : sequence);
            const std::vector<VariantEntry> random_entries = entries(random);
            if (options.sequence.size() != (mode == 1 ? active.size() : sequence.size()) ||
                random_entries.size() != random.size())
                return std::nullopt;
            for (VariantEntry const& variant : random_entries)
            {
                options.random.push_back(variant.index);
                options.random_paths.push_back(variant.path);
            }
            options.cumulative.assign(cumulative.begin(), cumulative.end());
            options.sequential = mode == 1;
            options.blend_between = read_at<std::uint8_t>(replacement, 0x20) != 0;
            options.reset_on_loop = read_at<std::uint8_t>(replacement, 0x21) != 0;
            options.share_history = read_at<std::uint8_t>(replacement, 0x22) != 0;
            void const* const submod = s_parent_submod(replacement);
            void const* const mod = submod ? s_parent_mod(submod) : nullptr;
            const std::uint32_t data_scope = read_at<std::uint32_t>(replacement, 0x98);
            switch (data_scope)
            {
            case 1: options.key = { DataScope::e_local, key, reinterpret_cast<std::uint64_t>(mod) }; break;
            case 2: options.key = { DataScope::e_submod, reinterpret_cast<std::uint64_t>(submod) }; break;
            case 4: options.key = { DataScope::e_replacer_mod, reinterpret_cast<std::uint64_t>(mod) }; break;
            default: return std::nullopt;
            }
            if (!submod || !mod)
                return std::nullopt;
            if (!readable(active.front(), 2)) return std::nullopt;
            descriptor.index = read_at<std::uint16_t>(active.front(), 0);
            if (descriptor.index >= name_count || descriptor.path.empty()) return std::nullopt;
            descriptor.variants = std::move(options);
            return descriptor;
        }

        bool evaluate_set_thunk(void const* set, RE::TESObjectREFR* source, RE::hkbClipGenerator* clip,
            void* submod, bool trace)
        {
            note_oar_context_hit(animation::behavior_graph::OarHitSite::e_evaluate_set, source, set, clip);
            QueryFrame* const query = QueryFrame::current;
            ScopedEvaluation* const outer = ScopedEvaluation::current();
            if (!query || !outer || !outer->matches(source, clip))
                return s_evaluate_set(set, source, clip, submod, trace);
            ScopedEvaluation candidate(source, clip, outer->state(), ScopeMode::kAudited);
            bool result = true;
            {
                // ConditionSet starts with MSVC shared_mutex, then vector<unique_ptr<ICondition>>.
                // Both builds' EvaluateAll lock that mutex and walk +8/+16; verified in the DLLs.
                const std::shared_lock lock(*const_cast<std::shared_mutex*>(
                    static_cast<std::shared_mutex const*>(set)));
                const auto entries = native_vector<Condition*>(set, Condition_Entries_Offset);
                if (entries.empty() && read_at<std::uintptr_t>(set, 8) != read_at<std::uintptr_t>(set, 16))
                {
                    candidate.reject("condition-set entries are unreadable");
                    result = false;
                }
                for (Condition const* condition : entries)
                {
                    if (!condition || !audit(*condition, candidate, source))
                    {
                        result = false;
                        break;
                    }
                }
                if (result)
                {
                    Frame frame(source, clip);
                    for (Condition const* condition : entries)
                    {
                        if (!condition->Evaluate(source, clip, submod))
                        {
                            result = false;
                            if (animation::detailed_animation_trace() && outer == &query->scope &&
                                query->native_false_logged < 12 && query->root_false.empty())
                                query->root_false = fmt::format("{} negated={} result=false scope=root-top-level",
                                    condition_diagnostic(*condition, "actual first false"), condition->IsNegated());
                            break;
                        }
                    }
                }
            }
            outer->absorb(candidate);
            if (!candidate.supported())
            {
                query->reject(candidate.diagnostic());
                // Nested AND/TARGET/PLAYER sets may sit below a negation or OR. Their unsupported
                // reads must veto the enclosing candidate, while the query may try the next one.
                if (outer != &query->scope)
                    outer->reject(candidate.diagnostic());
            }
            return result && candidate.supported();
        }

        bool evaluate_replacement_thunk(void const* replacement, RE::TESObjectREFR* source,
            RE::hkbClipGenerator* clip)
        {
            note_oar_context_hit(animation::behavior_graph::OarHitSite::e_evaluate_replacement, source, replacement, clip);
            QueryFrame* const query = QueryFrame::current;
            ScopedEvaluation* const scope = ScopedEvaluation::current();
            if (!query || !scope || !scope->matches(source, clip))
                return s_evaluate_replacement(replacement, source, clip);
            query->candidate_rejection.clear();
            query->root_false.clear();
            query->first_false.clear();
            query->candidate_movement_seen = false;
            query->candidate_movement_answered = false;
            const auto rejected = [&](std::string_view reason, bool unsupported)
            {
                if (animation::detailed_animation_trace())
                {
                    // One detail line per DISTINCT (project folder, cause), not per candidate. A
                    // pack whose whole replacement set shares one condition (RaySense's cover
                    // animations share RaySense_Obstacle) used to consume every slot before a
                    // later folder such as "Smooth Moveset - Axe/Axe Non-combat Equip Base" was
                    // reached. The project folder stays in the signature because "which pack lost
                    // and why" is the question, and two packs can fail the same condition. The
                    // total counters still count every rejection so the summary stays truthful.
                    const std::string path = native_string(replacement, Replacement_Path_Offset);
                    std::string const signature = replacement_project(path) + "|" + (unsupported
                        ? (query->candidate_rejection.empty() ? std::string(reason) : query->candidate_rejection)
                        : (query->root_false.empty() ? std::string(reason) : query->root_false));
                    const bool novel = std::ranges::find(query->rejection_signatures, signature) == query->rejection_signatures.end();
                    const bool log = novel && query->rejection_signatures.size() < 48;
                    if (unsupported) ++query->candidate_rejections; else ++query->native_false_rejections;
                    if (log)
                    {
                        query->rejection_signatures.push_back(signature);
                        if (unsupported) ++query->candidate_logged; else ++query->native_false_logged;
                        logger::info("OAR QUERY actor={:08x} request={} clip-key={:016x} base={} rejection={} rejected-candidate='{}' reason='{}' root-false='{}' first-false='{}' movement-seen={} movement-answered={}",
                            source->GetFormID(), query->diagnostic_request, query->key, query->output.base_index,
                            unsupported ? "unsupported-or-metadata" : "native-false",
                            path, reason,
                            unsupported ? "not-a-native-false" : query->root_false.empty() ? "unobserved; native eligibility/other cause unknown" : query->root_false,
                            query->first_false, query->candidate_movement_seen ? "yes" : "no", query->candidate_movement_answered ? "yes" : "no");
                    }
                }
                return false;
            };
            if (!s_evaluate_replacement(replacement, source, clip))
                return rejected(query->candidate_rejection.empty() ? std::string_view("native conditions or eligibility returned false") : std::string_view(query->candidate_rejection),
                    !query->candidate_rejection.empty());
            // OAR's AnimationReplacements still holds its read lock here. Copy the chosen index
            // before returning to its loop; no ReplacementAnimation/Variant pointer escapes.
            const std::optional<AnimationDescriptor> descriptor = describe(replacement, query->key, query->name_count);
            if (!descriptor || descriptor->index == 0xFFFF || descriptor->path.empty())
            {
                query->reject("replacement metadata unavailable");
                return rejected("replacement metadata unavailable", true);
            }
            query->output.name = descriptor->path;
            query->output.variants = descriptor->variants;
            query->output.replacement_key = descriptor->replacement_key;
            query->output.reevaluate_on_loop = descriptor->reevaluate_on_loop;
            query->output.interruptible = descriptor->interruptible;
            query->output.interrupt_blend = descriptor->interrupt_blend;
            query->output.loop_blend = descriptor->loop_blend;
            query->selected = replacement;
            query->index = descriptor->index;
            return true;
        }

        bool verify_image(HMODULE module, BinaryProfile const& profile)
        {
            auto const* const base = reinterpret_cast<std::uint8_t const*>(module);
            auto const* const dos = reinterpret_cast<IMAGE_DOS_HEADER const*>(base);
            if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew < 0 || dos->e_lfanew > 0x1000)
                return false;
            auto const* const nt = reinterpret_cast<IMAGE_NT_HEADERS64 const*>(base + dos->e_lfanew);
            if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
                nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
                nt->FileHeader.TimeDateStamp != profile.timestamp ||
                nt->OptionalHeader.SizeOfImage != profile.image_size)
                return false;
            const auto& directory = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG];
            if (directory.Size < sizeof(IMAGE_DEBUG_DIRECTORY) || directory.Size > 4096 ||
                directory.VirtualAddress > profile.image_size - directory.Size)
                return false;
            auto const* const entries = reinterpret_cast<IMAGE_DEBUG_DIRECTORY const*>(base + directory.VirtualAddress);
            for (std::size_t i = 0; i < directory.Size / sizeof(IMAGE_DEBUG_DIRECTORY); ++i)
            {
                auto const& entry = entries[i];
                if (entry.Type != IMAGE_DEBUG_TYPE_CODEVIEW || entry.SizeOfData < 24 ||
                    entry.SizeOfData > profile.image_size ||
                    entry.AddressOfRawData > profile.image_size - entry.SizeOfData)
                    continue;
                auto const* const record = base + entry.AddressOfRawData;
                if (std::memcmp(record, "RSDS", 4) == 0 && matches(profile, nt->FileHeader.TimeDateStamp,
                    nt->OptionalHeader.SizeOfImage, { record + 4, 16 }, read_at<std::uint32_t>(record, 20),
                    { base + profile.evaluate_rva, profile.evaluate_prefix.size() },
                    { base + profile.numeric_rva, profile.numeric_prefix.size() }))
                    return true;
            }
            return false;
        }
    }

    bool query_supported() { return s_query_ready.load(std::memory_order_acquire); }

    void install_ied_placement()
    {
        if (s_ied_equipped_placement) return;
        const auto provider = ied_provider_version();
        if (!provider || *provider != Ied_Provider_Version || !query_supported())
        {
            logger::info("OAR IED historical placement unavailable phase=data-loaded reason={} provider={:08X}",
                !provider ? "provider-missing" : *provider != Ied_Provider_Version ?
                    "provider-version-mismatch" : "query-unavailable", provider.value_or(0));
            return;
        }
        logger::info("OAR IED placement adapter available: three native placement/shield predicates, current source equipment/configuration; native registration unverified");
        LONG result = NO_ERROR;
        const auto reason = install_ied_placement_hook(result);
        if (reason.empty())
            logger::info("OAR IED historical placement available phase=data-loaded");
        else
            logger::info("OAR IED historical placement unavailable phase=data-loaded reason={} error={}", reason, result);
    }

    IedWeaponPlacements capture_ied_placements(RE::Actor& source, std::array<std::uint32_t, 2> const& hands)
    {
        IedWeaponPlacements placements{};
        if (!s_ied_equipped_placement) return placements;
        for (std::size_t slot = 0; slot < placements.size(); ++slot)
        {
            const bool left = slot == 1;
            RE::TESForm const* const item = source.GetEquippedObject(left);
            if (!item || item->GetFormID() != hands[slot] || !item->Is(RE::FormType::Weapon))
                continue;
            const std::uint8_t placement = s_ied_equipped_placement(s_ied_interface, &source, left);
            if (source.GetEquippedObject(left) == item)
                placements[slot] = { hands[slot], placement };
        }
        return placements;
    }

    RE::hkbCharacterStringData* character_strings(RE::hkbCharacter const& character)
    {
        if (!readable(&character, Character_Setup_Offset + sizeof(void*)))
            return nullptr;
        void const* const setup = read_at<void*>(std::addressof(character), Character_Setup_Offset);
        if (!readable(setup, Setup_Data_Offset + sizeof(void*)))
            return nullptr;
        void const* const data = read_at<void*>(setup, Setup_Data_Offset);
        if (!readable(data, Character_String_Data_Offset + sizeof(void*)))
            return nullptr;
        auto* const strings = read_at<RE::hkbCharacterStringData*>(data, Character_String_Data_Offset);
        return readable(strings, sizeof(*strings)) ? strings : nullptr;
    }

    namespace
    {
        struct ReadyAnimationTable
        {
            RE::hkbCharacterStringData* owner;
            std::span<RE::hkStringPtr const> names;
        };

        std::optional<ReadyAnimationTable> ready_animation_table(RE::hkbCharacter& character)
        {
            RE::hkbCharacterStringData* const strings = character_strings(character);
            if (!strings || !character.behaviorGraph) return std::nullopt;
            const auto& names = strings->animationNames;
            const std::size_t count = static_cast<std::size_t>(names.size());
            RE::hkbAnimationBindingSet const* bindings = character.animationBindingSet.get();
            if (!bindings) bindings = character.setup->animationBindingSet.get();
            // OAR extends names before LoadClips builds bindings. A published graph whose
            // binding set covers the table is observed only on the serialized UI update.
            if (names.size() <= 0 || names.size() > 65535 || !readable(bindings, sizeof(*bindings)) ||
                bindings->bindings.size() < names.size() || !readable(names.data(), count * sizeof(RE::hkStringPtr)))
                return std::nullopt;
            return ReadyAnimationTable{ strings, { names.data(), count } };
        }

        BaseAnimationProject const& prepare_bases(ReadyAnimationTable const& table, std::string_view stage,
            std::span<std::string_view const> candidates = {})
        {
            const std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();
            const BaseAnimationCache::Preparation prepared = QuerySession::projects().prepare(
                { table.owner, table.names.data(), table.names.size() }, [&](std::size_t i)
                {
                    // Published hkStringPtr storage stays borrowed for this synchronous pass only.
                    char const* const text = table.names[i].c_str();
                    return text ? std::string_view(text) : std::string_view{};
                }, candidates);
            BaseAnimationProject const& project = *prepared.project;
            if (prepared.initialized)
                logger::info("OAR bases stage={} project={} table={} requested={} resolved={} missing={} elapsed_ms={:.3f}",
                    stage, static_cast<void const*>(table.owner), table.names.size(), project.requested(), project.resolved(),
                    project.requested() - project.resolved(),
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count());
            return project;
        }
    }

    bool prepare_base_animations(RE::hkbCharacter& character, std::string_view stage)
    {
        const std::optional<ReadyAnimationTable> table = ready_animation_table(character);
        if (!table) return false;
        (void)prepare_bases(*table, stage);
        return true;
    }

    std::optional<BaseAnimation> base_animation(RE::hkbCharacter& character,
        std::span<std::string_view const> candidates)
    {
        const std::optional<ReadyAnimationTable> table = ready_animation_table(character);
        return table ? prepare_bases(*table, "menu-fallback", candidates).find(candidates) : std::nullopt;
    }

    std::string animation_binding_name(RE::hkbCharacter& character, std::uint16_t index)
    {
        RE::hkbCharacterStringData* const strings = character_strings(character);
        if (!strings) return {};
        const auto& names = strings->animationNames;
        if (names.size() <= 0 || names.size() > 65535 || !names.data()) return {};
        return BaseAnimationCache::binding_name(static_cast<std::size_t>(names.size()), index, [&](std::size_t i)
        {
            RE::hkStringPtr const* const entry = names.data() + i;
            return readable(entry, sizeof(*entry)) ? asset_name(*entry) : std::string{};
        });
    }

    AnimationSelection query_animation(RE::TESObjectREFR& source, RE::hkbCharacter& character,
        std::span<std::string_view const> bases, PreviewState state, QuerySession& session,
        QueryRequest const& request)
    {
        AnimationSelection result;
        bool movement_seen = false;
        bool movement_answered = false;
        const auto report_movement = [&]
        {
            if (animation::detailed_animation_trace())
                logger::info("OAR COND actor={:08x} request={} clip-key={:016x} base={} movement-seen={} movement-answered={}",
                    source.GetFormID(), request.diagnostic_request, result.clip_key, result.base_index,
                    movement_seen ? "yes" : "no", movement_answered ? "yes" : "no");
        };
        for (auto const& [name, value] : state.graph_variables)
        {
            (void)name;
            if (!std::isfinite(value))
            {
                result.diagnostic = "preview graph values must be finite";
                report_movement();
                return result;
            }
        }
        RE::hkbCharacterStringData* const wanted = character_strings(character);
        if (!wanted)
        {
            result.diagnostic = "character string data unavailable";
            report_movement();
            return result;
        }
        const auto decide = [&](void const* project)
        {
            const std::optional<ReadyAnimationTable> table = ready_animation_table(character);
            if (!table)
            {
                result.diagnostic = "animation name table unavailable";
                return;
            }
            const std::size_t name_count = table->names.size();
            const std::optional<BaseAnimation> base = prepare_bases(*table, "menu-fallback", bases).find(bases);
            if (!base)
            {
                result.diagnostic = "standing base animation not present in this project";
                return;
            }
            result.found = true;
            result.base_index = base->index;
            result.index = base->index;
            result.name = base->name;
            result.base_name = result.name;
            result.binding_name = result.name;
            size_t clip_key = Amazing_Hash;
            clip_key = hash_combine(clip_key, wanted);
            clip_key = hash_combine(clip_key, base->index);
            result.clip_key = hash_combine(clip_key, request.channel);
            if (!project || !query_supported())
                return;
            PreviewClip preview;
            preview.initialize(base->index, result.name, true);
            ScopedEvaluation scope(&source, preview.get(), state, ScopeMode::kAudited);
            QueryFrame frame(scope, session, result, result.clip_key, name_count, request.diagnostic_request);
            if (void* const replacements = s_get_replacements(project, base->index))
            {
                void* const selected = s_evaluate_replacements(replacements, &source, preview.get());
                if (selected && selected == frame.selected && frame.index < name_count)
                {
                    result.index = frame.index;
                    result.binding_name = asset_name(table->names[frame.index]);
                    result.replaced = true;
                }
                else
                {
                    result.replacement_key = 0;
                    result.variants.reset();
                    result.reevaluate_on_loop = true;
                    result.interruptible = false;
                    result.interrupt_blend = 0.0f;
                    result.loop_blend = 0.0f;
                }
            }
            result.evaluated = scope.evaluated();
            result.overrides = scope.overrides();
            if (animation::detailed_animation_trace() && (frame.candidate_rejections > frame.candidate_logged || frame.native_false_rejections > frame.native_false_logged))
                logger::info("OAR QUERY actor={:08x} request={} clip-key={:016x} base={} further-unsupported-or-metadata={} further-native-false={}",
                    source.GetFormID(), request.diagnostic_request, result.clip_key, result.base_index,
                    frame.candidate_rejections > frame.candidate_logged ? frame.candidate_rejections - frame.candidate_logged : 0,
                    frame.native_false_rejections > frame.native_false_logged ? frame.native_false_rejections - frame.native_false_logged : 0);
            movement_seen = frame.movement_seen;
            movement_answered = frame.movement_answered;
        };
        if (query_supported())
        {
            bool visited = false;
            std::function<void(RE::hkbCharacterStringData*, void*)> visit =
                [&](RE::hkbCharacterStringData* strings, void* project)
                {
                    if (!visited && strings == wanted)
                    {
                        visited = true;
                        decide(project);
                    }
                };
            if (void const* singleton = s_get_singleton())
                s_for_each_project_data(singleton, visit);
            if (!visited)
                decide(nullptr);
        }
        else
        {
            decide(nullptr);
        }
        report_movement();
        return result;
    }

    std::string world_clip_report(RE::hkbCharacter& character)
    {
        RE::hkbBehaviorGraph* const behavior = character.behaviorGraph.get();
        if (!behavior) return {};
        RE::NodeList* const active = behavior->activeNodes;
        if (!active || !readable(active, sizeof(*active)) || active->size() == 0 || active->size() > 4096 ||
            !readable(active->data(), active->size() * sizeof(RE::hkbNodeInfo))) return {};
        std::string report;
        for (std::size_t i = 0; i < active->size(); ++i)
        {
            RE::hkbNode* const node = active->data()[i].nodeClone;
            if (!node || !readable(node, 0x48)) continue;
            if (*reinterpret_cast<std::uintptr_t const*>(node) != RE::hkbClipGenerator::VTABLE[0].address()) continue;
            auto* const clip = reinterpret_cast<RE::hkbClipGenerator*>(node);
            char const* const original = clip->animationName.c_str();
            const std::string bound = animation_binding_name(character, clip->animationBindingIndex);
            OAR_API::Animations::ReplacementAnimationInfo info;
            if (s_animations) info = s_animations->GetCurrentReplacementAnimationInfo(clip);
            const auto text = [](RE::BSString const& value) { return value.c_str() ? value.c_str() : ""; };
            const bool replaced = *text(info.animationPath) != '\0';
            report += fmt::format("{}|original='{}' index={} bound='{}' oar-api={} oar-result={} oar-path='{}' oar-project='{}' oar-variant='{}' oar-submod='{}' oar-mod='{}' t={:.2f}",
                report.empty() ? "" : " ", original && *original ? original : "<missing>", clip->animationBindingIndex,
                bound.empty() ? "<unavailable>" : bound, s_animations ? "available" : "unavailable",
                replaced ? "replacement" : s_animations ? "empty-unknown" : "unavailable-unknown", text(info.animationPath), text(info.projectName),
                text(info.variantFilename), text(info.subModName), text(info.modName), clip->localTime);
            if (animation::detailed_animation_trace())
                report += fmt::format(" node='{}' mode={} flags=0x{:02x} speed={:.4f} at-end={}",
                    clip->name.c_str() ? clip->name.c_str() : "<missing>", static_cast<int>(clip->mode.get()),
                    clip->flags, clip->playbackSpeed, clip->atEnd);
        }
        return report;
    }

    bool install_hooks()
    {
        if (hooks_ready())
            return true;
        HMODULE const module = GetModuleHandleW(L"OpenAnimationReplacer.dll");
        const SKSE::PluginInfo* const info = SKSE::GetPluginInfo("OpenAnimationReplacer");
        if (!module || !info)
        {
            logger::info("OAR hooks unavailable: Open Animation Replacer is not loaded");
            return false;
        }
        BinaryProfile const* const profile = [&]() -> BinaryProfile const*
        {
            for (auto const& candidate : Profiles)
            {
                if (info->version == REL::Version(candidate.version).pack() && verify_image(module, candidate))
                    return &candidate;
            }
            return nullptr;
        }();
        if (!profile)
        {
            logger::error("OAR hooks refused: no verified profile matches this DLL/PDB identity, entry bytes "
                          "and plugin version {}.{}.{}.{}",
                (info->version >> 24) & 0xFF, (info->version >> 16) & 0xFF,
                (info->version >> 4) & 0xFFF, info->version & 0xF);
            return false;
        }
        const auto base = reinterpret_cast<std::uintptr_t>(module);
        s_evaluate = reinterpret_cast<Evaluate>(base + profile->evaluate_rva);
        s_numeric = reinterpret_cast<NumericValue>(base + profile->numeric_rva);
        const auto image = std::span<std::uint8_t const>(reinterpret_cast<std::uint8_t const*>(module), profile->image_size);
        const bool query_verified = matches_query(profile->query, image);
        if (query_verified)
        {
            const auto address = [&](QueryFunction function)
            {
                return base + profile->query.entries[static_cast<std::size_t>(function)].rva;
            };
            s_get_singleton = reinterpret_cast<GetSingleton>(address(QueryFunction::e_singleton));
            s_for_each_project_data = reinterpret_cast<ForEachProjectData>(address(QueryFunction::e_projects));
            s_get_replacements = reinterpret_cast<GetReplacements>(address(QueryFunction::e_replacements));
            s_evaluate_replacements = reinterpret_cast<EvaluateReplacements>(address(QueryFunction::e_evaluate));
            s_get_index = reinterpret_cast<GetIndex>(address(QueryFunction::e_index));
            s_evaluate_set = reinterpret_cast<EvaluateSet>(address(QueryFunction::e_conditions));
            s_evaluate_replacement = reinterpret_cast<EvaluateReplacement>(address(QueryFunction::e_replacement_condition));
            s_parent_submod = reinterpret_cast<Parent>(address(QueryFunction::e_parent_submod));
            s_interruptible = reinterpret_cast<ReplaceOnLoop>(address(QueryFunction::e_interruptible));
            s_blend_time = reinterpret_cast<BlendTime>(address(QueryFunction::e_blend_time));
            s_parent_mod = reinterpret_cast<Parent>(address(QueryFunction::e_parent_mod));
            s_replace_on_loop = reinterpret_cast<ReplaceOnLoop>(address(QueryFunction::e_replace_on_loop));
        }
        LONG result = DetourTransactionBegin();
        if (result != NO_ERROR)
        {
            s_evaluate = nullptr;
            s_numeric = nullptr;
            logger::error("OAR hook transaction begin failed ({})", result);
            return false;
        }
        result = DetourUpdateThread(GetCurrentThread());
        if (result == NO_ERROR)
            result = DetourAttach(reinterpret_cast<PVOID*>(&s_evaluate), reinterpret_cast<PVOID>(&evaluate_thunk));
        if (result == NO_ERROR)
            result = DetourAttach(reinterpret_cast<PVOID*>(&s_numeric), reinterpret_cast<PVOID>(&numeric_thunk));
        if (result == NO_ERROR && query_verified)
            result = DetourAttach(reinterpret_cast<PVOID*>(&s_evaluate_set), reinterpret_cast<PVOID>(&evaluate_set_thunk));
        if (result == NO_ERROR && query_verified)
            result = DetourAttach(reinterpret_cast<PVOID*>(&s_evaluate_replacement), reinterpret_cast<PVOID>(&evaluate_replacement_thunk));
        if (result != NO_ERROR)
            DetourTransactionAbort();
        else
            result = DetourTransactionCommit();
        if (result != NO_ERROR)
        {
            s_evaluate = nullptr;
            s_numeric = nullptr;
            logger::error("OAR hook transaction failed ({})", result);
            return false;
        }
        const auto request_animations = reinterpret_cast<OAR_API::Animations::_RequestPluginAPI_Animations>(
            GetProcAddress(module, "RequestPluginAPI_Animations"));
        if (request_animations)
            s_animations = request_animations(OAR_API::Animations::InterfaceVersion::V1, Plugin::Plugin_Name.data(), Plugin::Plugin_Version);
        logger::info("OAR Animations V1 mapping API {}", s_animations ? "available" : "unavailable; world replacement identity remains unknown");
        s_ready.store(true, std::memory_order_release);
        s_query_ready.store(query_verified, std::memory_order_release);
        logger::info("OAR {}.{}.{} hooks installed: ConditionBase::Evaluate + NumericValue::GetValue; preview scopes only; active query {}",
            profile->version[0], profile->version[1], profile->version[2],
            query_supported() ? "available" : "unavailable for this build");
        return true;
    }

    bool hooks_ready() { return s_ready.load(std::memory_order_acquire); }

    ClipReplacementInfo current_clip_replacement(RE::hkbClipGenerator const* clip) noexcept
    {
        ClipReplacementInfo result;
        if (!clip || !s_animations)
            return result;
        const OAR_API::Animations::ReplacementAnimationInfo info =
            s_animations->GetCurrentReplacementAnimationInfo(const_cast<RE::hkbClipGenerator*>(clip));
        const auto copy_string = [](RE::BSString const& value) -> std::string
        {
            char const* const text = value.c_str();
            return text ? std::string(text) : std::string{};
        };
        result.api_available = true;
        result.path = copy_string(info.animationPath);
        result.project = copy_string(info.projectName);
        result.variant = copy_string(info.variantFilename);
        result.submod = copy_string(info.subModName);
        result.mod = copy_string(info.modName);
        result.has_replacement = !result.path.empty();
        return result;
    }

    void current_clip_replacement_fields(RE::hkbClipGenerator const* clip, std::string& path,
        std::string& variant, std::string& mod) noexcept
    {
        path.clear();
        variant.clear();
        mod.clear();
        if (!clip || !s_animations)
            return;
        const OAR_API::Animations::ReplacementAnimationInfo info =
            s_animations->GetCurrentReplacementAnimationInfo(const_cast<RE::hkbClipGenerator*>(clip));
        const auto copy_string = [](RE::BSString const& value, std::string& out)
        {
            char const* const text = value.c_str();
            out.assign(text ? text : "");
        };
        copy_string(info.animationPath, path);
        copy_string(info.variantFilename, variant);
        copy_string(info.modName, mod);
    }

    EvaluationResult evaluate_condition(Condition const& condition, RE::TESObjectREFR& source,
        RE::hkbClipGenerator& preview_clip, PreviewState const& state, void* parent_submod)
    {
        if (!hooks_ready())
            return { false, false, 0, "verified OAR hooks are not installed" };
        for (auto const& [name, value] : state.graph_variables)
        {
            (void)name;
            if (!std::isfinite(value))
                return { false, false, 0, "preview graph values must be finite" };
        }
        ScopedEvaluation scope(&source, &preview_clip, state);
        Frame frame(&source, &preview_clip);
        const bool matched = audit(condition, scope, &source) && condition.Evaluate(&source, &preview_clip, parent_submod);
        return { matched && scope.supported(), scope.supported(), scope.overrides(), scope.diagnostic() };
    }
}
PLUGIN_NAMESPACE_END
