#include "animation/oar/query.h"

#include "animation/oar/binary_profile.h"
#include "animation/oar/condition_api.h"
#include "animation/oar_api.h"
#include "animation/preview_clip.h"
#include "animation/settings.h"

#include "RE/B/BGSKeywordForm.h"
#include "RE/H/hkbAnimationBindingSet.h"
#include "RE/H/hkbBehaviorGraph.h"
#include "RE/H/hkbCharacter.h"
#include "RE/H/hkbCharacterSetup.h"
#include "RE/H/hkbCharacterStringData.h"
#include "RE/H/hkbClipGenerator.h"
#include "RE/S/SpellItem.h"
#include "RE/T/TESForm.h"
#include "RE/T/TESObjectWEAP.h"

#include <Windows.h>
#include <detours/detours.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <limits>
#include <shared_mutex>
#include <string>
#include <string_view>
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
    using GetSingleton = void* (*)();
    using ForEachProjectData = void (*)(void const*, std::function<void(RE::hkbCharacterStringData*, void*)> const&);
    using GetReplacements = void* (*)(void const*, std::uint16_t);
    using EvaluateReplacements = void* (*)(void const*, RE::TESObjectREFR*, RE::hkbClipGenerator*);
    using GetIndex = std::uint16_t (*)(void const*, void*&);
    using EvaluateSet = bool (*)(void const*, RE::TESObjectREFR*, RE::hkbClipGenerator*, void*, bool);
    using EvaluateReplacement = bool (*)(void const*, RE::TESObjectREFR*, RE::hkbClipGenerator*);
    using Parent = void const* (*)(void const*);
    using ReplaceOnLoop = bool (*)(void const*);
    using BlendTime = float (*)(void const*, void*, std::int32_t, bool, bool);

    Evaluate s_evaluate = nullptr;
    NumericValue s_numeric = nullptr;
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
    BlendTime s_blend_time = nullptr;
    std::atomic_bool s_ready{ false };
    std::atomic_bool s_query_ready{ false };

    template <class T>
    T read_at(void const* object, std::size_t offset)
    {
        T value{};
        std::memcpy(&value, static_cast<std::uint8_t const*>(object) + offset, sizeof(value));
        return value;
    }

    bool readable(void const* object, std::size_t size)
    {
        if (!object || size > 16 * 1024 * 1024) return false;
        std::uintptr_t cursor = reinterpret_cast<std::uintptr_t>(object);
        if (cursor > std::numeric_limits<std::uintptr_t>::max() - size) return false;
        const std::uintptr_t end = cursor + size;
        while (cursor < end)
        {
            MEMORY_BASIC_INFORMATION info{};
            if (!VirtualQuery(reinterpret_cast<void const*>(cursor), &info, sizeof(info)) ||
                info.State != MEM_COMMIT || (info.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0)
                return false;
            const std::uintptr_t next = reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
            if (next <= cursor) return false;
            cursor = std::min(next, end);
        }
        return true;
    }

    template <class T>
    std::span<T const> native_vector(void const* object, std::size_t offset)
    {
        const std::uintptr_t first = read_at<std::uintptr_t>(object, offset);
        const std::uintptr_t last = read_at<std::uintptr_t>(object, offset + sizeof(void*));
        if (last < first || (last - first) % sizeof(T) != 0 || (last - first) / sizeof(T) > 65535)
            return {};
        if (first == last) return {};
        if (!readable(reinterpret_cast<void const*>(first), last - first)) return {};
        return { reinterpret_cast<T const*>(first), (last - first) / sizeof(T) };
    }

    std::string asset_name(RE::hkStringPtr const& name)
    {
        std::string result;
        char const* text = name.c_str();
        std::size_t verified = 0;
        for (std::size_t index = 0; text && index < 1024; ++index)
        {
            if (index >= verified)
            {
                if (readable(text + index, 64))
                    verified = index + 64;
                else if (readable(text + index, 1))
                    verified = index + 1;
                else
                    return {};
            }
            if (text[index] == '\0') return result;
            result.push_back(text[index]);
        }
        return {};
    }

    std::string bs_string(RE::BSString const& value)
    {
        char const* text = value.c_str();
        return text ? std::string(text) : std::string{};
    }

    std::string_view condition_name(Condition const& condition, RE::BSString& storage)
    {
        storage = condition.GetName();
        return storage.c_str() ? storage.c_str() : "";
    }

    std::string condition_diagnostic(Condition const& condition, std::string_view reason)
    {
        RE::BSString storage;
        const std::string_view name = condition_name(condition, storage);
        const std::string provider = bs_string(condition.GetRequiredPluginName());
        const std::string argument = bs_string(condition.GetArgument());
        std::string result = "provider='";
        result += provider.empty() ? "core" : provider;
        result += "' condition='";
        result += name;
        result += "'";
        if (!argument.empty())
        {
            result += " argument='";
            result += argument;
            result += "'";
        }
        result += ": ";
        result += reason;
        return result;
    }

    template <class T>
    T* component(Condition const& condition)
    {
        for (std::uint32_t index = 0; index < condition.GetNumComponents(); ++index)
        {
            auto* item = condition.GetComponent(index);
            if (item && item->GetType() == T::CONDITION_COMPONENT_TYPE)
                return static_cast<T*>(item);
        }
        return nullptr;
    }

    template <class T>
    T const* named_component(Condition const& condition, std::string_view wanted)
    {
        for (std::uint32_t index = 0; index < condition.GetNumComponents(); ++index)
        {
            auto const* item = condition.GetComponent(index);
            if (!item || item->GetType() != T::CONDITION_COMPONENT_TYPE) continue;
            const RE::BSString name = item->GetName();
            if (name.c_str() && wanted == name.c_str()) return static_cast<T const*>(item);
        }
        return nullptr;
    }

    class ScopedEvaluation
    {
    public:
        ScopedEvaluation(RE::TESObjectREFR* source, RE::hkbClipGenerator* clip, PreviewState const& state,
            QuerySession& session)
            : m_source(source), m_clip(clip), m_state(state), m_session(session),
              m_previous(std::exchange(s_current, this)) {}
        ~ScopedEvaluation() { s_current = m_previous; }
        ScopedEvaluation(ScopedEvaluation const&) = delete;
        ScopedEvaluation& operator=(ScopedEvaluation const&) = delete;

        [[nodiscard]] static ScopedEvaluation* current() { return s_current; }
        [[nodiscard]] bool matches(RE::TESObjectREFR* source, RE::hkbClipGenerator* clip) const
        {
            return m_source && source == m_source && (!m_clip || clip == m_clip);
        }
        [[nodiscard]] PreviewState const& state() const { return m_state; }
        [[nodiscard]] QuerySession& session() const { return m_session; }
        [[nodiscard]] bool supported() const { return m_diagnostic.empty(); }
        [[nodiscard]] std::string const& diagnostic() const { return m_diagnostic; }
        [[nodiscard]] std::uint32_t evaluated() const { return m_evaluated; }
        [[nodiscard]] std::uint32_t overrides() const { return m_overrides; }
        void absorb(ScopedEvaluation const& child)
        {
            m_evaluated += child.m_evaluated;
            m_overrides += child.m_overrides;
        }
        void note_evaluated() { ++m_evaluated; }
        void note_override() { ++m_overrides; }
        void reject(std::string reason)
        {
            if (m_diagnostic.empty()) m_diagnostic = std::move(reason);
        }

    private:
        inline static thread_local ScopedEvaluation* s_current = nullptr;
        RE::TESObjectREFR* m_source = nullptr;
        RE::hkbClipGenerator* m_clip = nullptr;
        PreviewState const& m_state;
        QuerySession& m_session;
        ScopedEvaluation* m_previous = nullptr;
        std::string m_diagnostic;
        std::uint32_t m_evaluated = 0;
        std::uint32_t m_overrides = 0;
    };

    struct QueryFrame
    {
        QueryFrame(ScopedEvaluation& scope, QuerySession& session, AnimationSelection& selection,
            std::uint64_t clip_key, std::size_t count, std::uint64_t diagnostics)
            : m_scope(scope), session(session), output(selection), key(clip_key), name_count(count),
              diagnostic_request(diagnostics), previous(std::exchange(current, this)) {}
        ~QueryFrame() { current = previous; }

        ScopedEvaluation& m_scope;
        QuerySession& session;
        AnimationSelection& output;
        std::uint64_t key = 0;
        std::size_t name_count = 0;
        std::uint64_t diagnostic_request = 0;
        void const* selected = nullptr;
        std::uint16_t index = 0xFFFF;
        std::size_t rejection_count = 0;
        std::string rejection;
        QueryFrame* previous = nullptr;
        inline static thread_local QueryFrame* current = nullptr;
    };

    struct Frame
    {
        Frame(RE::TESObjectREFR* source, RE::hkbClipGenerator* clip)
            : m_source(source), m_clip(clip), previous(std::exchange(current, this)) {}
        ~Frame() { current = previous; }
        inline static thread_local Frame* current = nullptr;
        RE::TESObjectREFR* m_source = nullptr;
        RE::hkbClipGenerator* m_clip = nullptr;
        Frame* previous = nullptr;
    };

    std::optional<bool> compare(Condition const& condition, float value, RE::TESObjectREFR* source,
        ScopedEvaluation& scope)
    {
        auto const* comparison = component<::Conditions::IComparisonConditionComponent>(condition);
        auto const* numeric = component<::Conditions::INumericConditionComponent>(condition);
        if (!comparison || !numeric)
        {
            scope.reject("condition component layout mismatch");
            return std::nullopt;
        }
        return comparison->GetComparisonResult(value, numeric->GetNumericValue(source));
    }

    bool validate_idle_time_condition(Condition const& condition, ScopedEvaluation& scope)
    {
        auto const* comparison =
            named_component<::Conditions::IComparisonConditionComponent>(condition, "Comparison");
        auto const* numeric =
            named_component<::Conditions::INumericConditionComponent>(condition, "Numeric value");
        auto const* state = named_component<::Conditions::IConditionStateComponent>(condition, "State");
        if (!comparison || !numeric || !state)
        {
            scope.reject("IdleTime condition component layout mismatch");
            return false;
        }
        if (state->GetStateDataScope() != ::Conditions::StateDataScope::kReference ||
            (state->GetAllowedDataScopes() & ::Conditions::StateDataScope::kReference) ==
                ::Conditions::StateDataScope::kNone)
        {
            scope.reject("IdleTime condition state layout mismatch");
            return false;
        }
        if (!preview_idle_time(scope.state()))
        {
            scope.reject("IdleTime requires PreviewState.idle_seconds with finite non-negative seconds");
            return false;
        }
        return true;
    }

    std::optional<bool> idle_time_condition(Condition const& condition, RE::TESObjectREFR* source,
        ScopedEvaluation& scope)
    {
        if (!validate_idle_time_condition(condition, scope)) return std::nullopt;
        auto const* comparison =
            named_component<::Conditions::IComparisonConditionComponent>(condition, "Comparison");
        auto const* numeric =
            named_component<::Conditions::INumericConditionComponent>(condition, "Numeric value");
        const float threshold = numeric->GetNumericValue(source);
        const std::optional<bool> result =
            compare_preview_idle_time(scope.state(), threshold, comparison->GetComparisonOperator());
        if (!result)
            scope.reject("IdleTime threshold or comparison operator is invalid");
        return result;
    }

    std::optional<bool> random_condition(Condition const& condition, RE::TESObjectREFR* source,
        void* submod, ScopedEvaluation& scope)
    {
        QueryFrame* const query = QueryFrame::current;
        auto const* state = component<::Conditions::IConditionStateComponent>(condition);
        auto const* minimum = named_component<::Conditions::INumericConditionComponent>(condition, "Minimum random value");
        auto const* maximum = named_component<::Conditions::INumericConditionComponent>(condition, "Maximum random value");
        auto const* value = named_component<::Conditions::INumericConditionComponent>(condition, "Numeric value");
        auto const* comparison = component<::Conditions::IComparisonConditionComponent>(condition);
        if (!query || !state || !minimum || !maximum || !value || !comparison)
        {
            scope.reject("random condition requires the verified component layout");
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
            local ? query->key : reinterpret_cast<std::uint64_t>(submod), 0 };
        const auto random = query->session.conditions.random(key, reinterpret_cast<std::uint64_t>(&condition),
            query->key, state->ShouldResetOnLoopOrEcho(), minimum->GetNumericValue(source), maximum->GetNumericValue(source));
        const float requested = value->GetNumericValue(source);
        if (!random || !std::isfinite(requested))
        {
            scope.reject("random condition has invalid numeric bounds/value");
            return false;
        }
        return comparison->GetComparisonResult(*random, requested);
    }

    int equipped_type(RE::TESForm const* form)
    {
        if (!form) return 0;
        if (RE::TESObjectWEAP const* weapon = form->As<RE::TESObjectWEAP>())
        {
            const int type = static_cast<int>(weapon->GetWeaponType());
            if (type < 0 || type > 9) return -1;
            return weapon->GetWeaponType() == RE::WEAPON_TYPE::kTwoHandAxe &&
                weapon->HasKeywordString("WeapTypeWarhammer") ? 10 : type;
        }
        if (form->IsArmor()) return 11;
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
        if (form->Is(RE::FormType::Scroll)) return 17;
        return form->Is(RE::FormType::Light) ? 18 : -1;
    }

    std::optional<bool> equipment_condition(Condition const& condition, std::string_view name,
        RE::TESObjectREFR* source, ScopedEvaluation& scope)
    {
        const auto& hand_override = scope.state().hand_override;
        if (!hand_override) return std::nullopt;
        if (is_unsupported_equipment_override_condition(name))
        {
            scope.reject("equipment instance state cannot be evaluated with right-hand override");
            return false;
        }
        if (!is_equipment_override_condition(name)) return std::nullopt;
        const auto* hand = component<::Conditions::IBoolConditionComponent>(condition);
        if (!hand)
        {
            scope.reject("equipment hand component unavailable");
            return false;
        }
        const std::uint32_t id = (*hand_override)[hand->GetBoolValue() ? 1 : 0];
        RE::TESForm const* const form = id ? RE::TESForm::LookupByID(id) : nullptr;
        if (id && !form)
        {
            scope.reject("equipment override form no longer available");
            return false;
        }
        if (name == "IsEquipped")
        {
            const auto* expected = component<::Conditions::IFormConditionComponent>(condition);
            const RE::TESForm* const expected_form =
                expected && expected->GetTESFormValue() ? expected->GetTESFormValue() : nullptr;
            return expected && expected->IsValid() &&
                equipment_form_matches(id, expected_form ? expected_form->GetFormID() : 0);
        }
        if (name == "IsEquippedHasKeyword")
        {
            const auto* keyword = component<::Conditions::IKeywordConditionComponent>(condition);
            RE::BGSKeywordForm const* const keywords = form ? form->As<RE::BGSKeywordForm>() : nullptr;
            return keyword && keywords && keyword->HasKeyword(keywords);
        }
        const auto* numeric = component<::Conditions::INumericConditionComponent>(condition);
        if (!numeric)
        {
            scope.reject("equipment type component unavailable");
            return false;
        }
        const std::optional<bool> matched =
            equipment_type_matches(equipped_type(form), numeric->GetNumericValue(source));
        if (!matched)
            scope.reject("invalid equipment type value");
        return matched.value_or(false);
    }

    bool evaluate_thunk(Condition const* condition, RE::TESObjectREFR* source,
        RE::hkbClipGenerator* clip, void* submod)
    {
        ScopedEvaluation* const scope = ScopedEvaluation::current();
        if (!scope || !condition || !scope->matches(source, clip))
            return s_evaluate(condition, source, clip, submod);
        Frame frame(source, clip);
        scope->note_evaluated();
        if (condition->IsDisabled()) return true;

        const RE::BSString provider = condition->GetRequiredPluginName();
        if (provider.c_str() && *provider.c_str())
        {
            scope->reject(condition_diagnostic(*condition,
                "third-party condition requires an explicit preview adapter"));
            return false;
        }

        RE::BSString storage;
        const std::string_view name = condition_name(*condition, storage);
        std::optional<bool> value;
        if (name == "Random" && QueryFrame::current)
            value = random_condition(*condition, source, submod, *scope);
        else if (name == "IdleTime")
        {
            value = idle_time_condition(*condition, source, *scope);
            if (!value) return false;
        }
        if (!value) value = equipment_condition(*condition, name, source, *scope);
        if (!value) value = standing_predicate(name, scope->state());
        if (!value)
        {
            if (const auto number = standing_value(name))
            {
                value = compare(*condition, *number, source, *scope);
            }
            else if (name == "IsCombatState" || name == "IsMovementDirection")
            {
                auto const* numeric = component<::Conditions::INumericConditionComponent>(*condition);
                if (!numeric)
                {
                    scope->reject("state/direction component layout mismatch");
                }
                else
                {
                    const float requested = numeric->GetNumericValue(source);
                    value = name == "IsMovementDirection" ? standing_movement_direction(requested) :
                        std::trunc(requested) == 0.0f;
                }
            }
            else if (name == "HasGraphVariable")
            {
                auto const* text = component<::Conditions::ITextConditionComponent>(*condition);
                if (!text)
                {
                    scope->reject("graph-variable component layout mismatch");
                }
                else
                {
                    const RE::BSString variable = text->GetTextValue();
                    value = scope->state().graph_variables.contains(variable.c_str() ? variable.c_str() : "");
                }
            }
        }
        if (value)
        {
            scope->note_override();
            return finish_predicate(*value, false, condition->IsNegated());
        }
        if (forwards_source(name))
            return s_evaluate(condition, source, clip, submod);
        scope->reject(condition_diagnostic(*condition, "unsupported preview condition"));
        return false;
    }

    float numeric_thunk(void const* numeric, RE::TESObjectREFR* source)
    {
        if (!numeric) return 0.0f;
        ScopedEvaluation* const scope = ScopedEvaluation::current();
        Frame const* const frame = Frame::current;
        if (!scope || !frame || source != frame->m_source || !scope->matches(frame->m_source, frame->m_clip) ||
            read_at<std::int32_t>(numeric, Numeric_Type_Offset) != 3)
            return s_numeric(numeric, source);

        static_assert(sizeof(std::string) == 0x20);
        auto const& name = *reinterpret_cast<std::string const*>(
            static_cast<std::uint8_t const*>(numeric) + Graph_Name_Offset);
        const auto found = scope->state().graph_variables.find(name);
        if (found == scope->state().graph_variables.end())
        {
            scope->reject("unmapped numeric graph variable: " + name);
            return 0.0f;
        }
        const float value = found->second;
        scope->note_override();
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
        if (condition.IsDisabled()) return true;
        const RE::BSString provider = condition.GetRequiredPluginName();
        if (provider.c_str() && *provider.c_str())
        {
            scope.reject(condition_diagnostic(condition,
                "third-party condition requires an explicit preview adapter"));
            return false;
        }
        RE::BSString storage;
        const std::string_view name = condition_name(condition, storage);
        if (name == "IdleTime" && !validate_idle_time_condition(condition, scope)) return false;
        if (scope.state().hand_override && is_unsupported_equipment_override_condition(name))
        {
            scope.reject(condition_diagnostic(condition,
                "equipment instance state cannot be evaluated with right-hand override"));
            return false;
        }
        if (!standing_predicate(name, scope.state()) && !standing_value(name) &&
            name != "HasGraphVariable" && name != "IsMovementDirection" && name != "IsCombatState" &&
            name != "Random" && name != "IdleTime" && !forwards_source(name))
        {
            scope.reject(condition_diagnostic(condition, "unsupported preview condition"));
            return false;
        }
        for (std::uint32_t index = 0; index < condition.GetNumComponents(); ++index)
        {
            auto* item = condition.GetComponent(index);
            if (item && (item->GetType() == ComponentType::kMulti || item->GetType() == ComponentType::kPreset))
            {
                auto* multi = static_cast<::Conditions::IMultiConditionComponent*>(item);
                multi->ForEachCondition([&](std::unique_ptr<Condition>& child)
                {
                    if (!child) scope.reject("null condition in preview tree");
                    return child && audit(*child, scope, source, depth + 1) ?
                        RE::BSVisit::BSVisitControl::kContinue : RE::BSVisit::BSVisitControl::kStop;
                });
                if (!scope.supported()) return false;
            }
            else if (item && item->GetType() == ComponentType::kCustom)
            {
                scope.reject(condition_diagnostic(condition,
                    "custom condition component requires an explicit preview adapter"));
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

    struct AnimationDescriptor
    {
        std::uint16_t index = 0xFFFF;
        std::string path;
        std::string binding_name;
        std::uint64_t replacement_key = 0;
        bool reevaluate_on_loop = true;
        bool interruptible = false;
        float interrupt_blend = 0.0f;
        float loop_blend = 0.0f;
        std::optional<VariantOptions> variants;
    };

    std::optional<AnimationDescriptor> describe(void const* replacement, std::uint64_t key, std::size_t name_count)
    {
        if (!readable(replacement, 0xD0)) return std::nullopt;
        AnimationDescriptor descriptor;
        descriptor.path = native_string(replacement, Replacement_Path_Offset);
        descriptor.replacement_key = reinterpret_cast<std::uint64_t>(replacement);
        descriptor.reevaluate_on_loop = s_replace_on_loop(replacement);
        descriptor.interruptible = s_interruptible(replacement);
        descriptor.interrupt_blend = s_blend_time(replacement, nullptr, 0, false, false);
        descriptor.loop_blend = s_blend_time(replacement, nullptr, 1, false, false);
        if (!std::isfinite(descriptor.interrupt_blend) || descriptor.interrupt_blend < 0.0f ||
            !std::isfinite(descriptor.loop_blend) || descriptor.loop_blend < 0.0f)
            return std::nullopt;
        const std::uint8_t tag = read_at<std::uint8_t>(replacement, Replacement_Tag_Offset);
        if (tag == 0)
        {
            void* unused_variant = nullptr;
            descriptor.index = s_get_index(replacement, unused_variant);
            if (descriptor.index >= name_count || descriptor.path.empty()) return std::nullopt;
            return descriptor;
        }
        if (tag != 1) return std::nullopt;
        static_assert(sizeof(std::shared_mutex) == 8);
        auto* mutex = reinterpret_cast<std::shared_mutex*>(
            const_cast<std::uint8_t*>(static_cast<std::uint8_t const*>(replacement)) + Variant_Lock_Offset);
        const std::shared_lock lock(*mutex);
        const std::uint8_t mode = read_at<std::uint8_t>(replacement, 0x78);
        if (mode > 1) return std::nullopt;
        const auto active = native_vector<void*>(replacement, 0x30);
        const auto sequence = native_vector<void*>(replacement, 0x48);
        const auto random = native_vector<void*>(replacement, 0x60);
        const auto cumulative = native_vector<float>(replacement, 0x80);
        if (active.empty()) return std::nullopt;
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
                if (index >= name_count || filename.empty())
                {
                    result.clear();
                    break;
                }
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
        case 2: options.key = { DataScope::e_submod, reinterpret_cast<std::uint64_t>(submod), 0 }; break;
        case 4: options.key = { DataScope::e_replacer_mod, reinterpret_cast<std::uint64_t>(mod), 0 }; break;
        default: return std::nullopt;
        }
        if (!submod || !mod || !readable(active.front(), 2)) return std::nullopt;
        descriptor.index = read_at<std::uint16_t>(active.front(), 0);
        if (descriptor.index >= name_count || descriptor.path.empty()) return std::nullopt;
        descriptor.variants = std::move(options);
        return descriptor;
    }

    bool evaluate_set_thunk(void const* set, RE::TESObjectREFR* source, RE::hkbClipGenerator* clip,
        void* submod, bool trace)
    {
        QueryFrame* const query = QueryFrame::current;
        ScopedEvaluation* const outer = ScopedEvaluation::current();
        if (!query || !outer || !outer->matches(source, clip))
            return s_evaluate_set(set, source, clip, submod, trace);
        ScopedEvaluation candidate(source, clip, outer->state(), query->session);
        bool result = true;
        {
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
                        break;
                    }
                }
            }
        }
        outer->absorb(candidate);
        if (!candidate.supported())
        {
            outer->reject(candidate.diagnostic());
            query->rejection = candidate.diagnostic();
        }
        return result && candidate.supported();
    }

    bool evaluate_replacement_thunk(void const* replacement, RE::TESObjectREFR* source,
        RE::hkbClipGenerator* clip)
    {
        QueryFrame* const query = QueryFrame::current;
        ScopedEvaluation* const scope = ScopedEvaluation::current();
        if (!query || !scope || !scope->matches(source, clip))
            return s_evaluate_replacement(replacement, source, clip);
        if (!s_evaluate_replacement(replacement, source, clip))
        {
            ++query->rejection_count;
            return false;
        }
        const std::optional<AnimationDescriptor> descriptor = describe(replacement, query->key, query->name_count);
        if (!descriptor || descriptor->index == 0xFFFF || descriptor->path.empty())
        {
            query->rejection = "replacement metadata unavailable";
            ++query->rejection_count;
            return false;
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
        auto const* base = reinterpret_cast<std::uint8_t const*>(module);
        auto const* dos = reinterpret_cast<IMAGE_DOS_HEADER const*>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew < 0 || dos->e_lfanew > 0x1000)
            return false;
        auto const* nt = reinterpret_cast<IMAGE_NT_HEADERS64 const*>(base + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE || nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
            nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
            nt->FileHeader.TimeDateStamp != profile.timestamp ||
            nt->OptionalHeader.SizeOfImage != profile.image_size)
            return false;
        const auto& directory = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG];
        if (directory.Size < sizeof(IMAGE_DEBUG_DIRECTORY) || directory.Size > 4096 ||
            directory.VirtualAddress > profile.image_size - directory.Size)
            return false;
        auto const* entries = reinterpret_cast<IMAGE_DEBUG_DIRECTORY const*>(base + directory.VirtualAddress);
        for (std::size_t index = 0; index < directory.Size / sizeof(IMAGE_DEBUG_DIRECTORY); ++index)
        {
            auto const& entry = entries[index];
            if (entry.Type != IMAGE_DEBUG_TYPE_CODEVIEW || entry.SizeOfData < 24 ||
                entry.SizeOfData > profile.image_size ||
                entry.AddressOfRawData > profile.image_size - entry.SizeOfData)
                continue;
            auto const* record = base + entry.AddressOfRawData;
            if (std::memcmp(record, "RSDS", 4) == 0 && matches(profile, nt->FileHeader.TimeDateStamp,
                nt->OptionalHeader.SizeOfImage, { record + 4, 16 }, read_at<std::uint32_t>(record, 20),
                { base + profile.evaluate_rva, profile.evaluate_prefix.size() },
                { base + profile.numeric_rva, profile.numeric_prefix.size() }))
                return true;
        }
        return false;
    }

    struct ReadyAnimationTable
    {
        RE::hkbCharacterStringData* owner = nullptr;
        std::span<RE::hkStringPtr const> names;
    };

    RE::hkbCharacterStringData* character_strings(RE::hkbCharacter const& character)
    {
        if (!readable(std::addressof(character), Character_Setup_Offset + sizeof(void*))) return nullptr;
        void const* setup = read_at<void*>(std::addressof(character), Character_Setup_Offset);
        if (!readable(setup, Setup_Data_Offset + sizeof(void*))) return nullptr;
        void const* data = read_at<void*>(setup, Setup_Data_Offset);
        if (!readable(data, Character_String_Data_Offset + sizeof(void*))) return nullptr;
        auto* strings = read_at<RE::hkbCharacterStringData*>(data, Character_String_Data_Offset);
        return readable(strings, sizeof(*strings)) ? strings : nullptr;
    }

    std::optional<ReadyAnimationTable> ready_animation_table(RE::hkbCharacter& character)
    {
        if (!character.setup || !character.behaviorGraph) return std::nullopt;
        auto* strings = character_strings(character);
        if (!strings) return std::nullopt;
        const auto& names = strings->animationNames;
        const std::size_t count = static_cast<std::size_t>(names.size());
        auto const* bindings = character.animationBindingSet.get();
        if (!bindings) bindings = character.setup->animationBindingSet.get();
        if (names.size() <= 0 || names.size() > 65535 || !readable(bindings, sizeof(*bindings)) ||
            bindings->bindings.size() < names.size() || !readable(names.data(), count * sizeof(RE::hkStringPtr)))
            return std::nullopt;
        return ReadyAnimationTable{ strings, { names.data(), count } };
    }

    BaseAnimationProject const& prepare_bases(ReadyAnimationTable const& table,
        std::span<std::string_view const> candidates)
    {
        const BaseAnimationCache::Preparation prepared = QuerySession::projects().prepare(
            { table.owner, table.names.data(), table.names.size() }, [&](std::size_t index)
            {
                char const* text = table.names[index].c_str();
                return text ? std::string_view(text) : std::string_view{};
            }, candidates);
        return *prepared.project;
    }
}

bool query_supported() { return s_query_ready.load(std::memory_order_acquire); }
bool hooks_ready() { return s_ready.load(std::memory_order_acquire); }

void invalidate()
{
    QuerySession::invalidate_projects();
}

std::optional<BaseAnimation> base_animation(RE::hkbCharacter& character,
    std::span<std::string_view const> candidates)
{
    const std::optional<ReadyAnimationTable> table = ready_animation_table(character);
    return table ? prepare_bases(*table, candidates).find(candidates) : std::nullopt;
}

std::string animation_binding_name(RE::hkbCharacter& character, std::uint16_t index)
{
    const std::optional<ReadyAnimationTable> table = ready_animation_table(character);
    if (!table) return {};
    return BaseAnimationCache::binding_name(table->names.size(), index, [&](std::size_t position)
    {
        return asset_name(table->names[position]);
    });
}

AnimationSelection query_animation(RE::TESObjectREFR& source, RE::hkbCharacter& character,
    std::span<std::string_view const> bases, PreviewState state, QuerySession& session,
    QueryRequest const& request)
{
    AnimationSelection result;
    for (auto const& [name, value] : state.graph_variables)
    {
        (void)name;
        if (!std::isfinite(value))
        {
            result.diagnostic = "preview graph values must be finite";
            return result;
        }
    }
    const std::optional<ReadyAnimationTable> table = ready_animation_table(character);
    if (!table)
    {
        result.diagnostic = "animation name table unavailable";
        return result;
    }
    const std::optional<BaseAnimation> base = prepare_bases(*table, bases).find(bases);
    if (!base)
    {
        result.diagnostic = "base animation not present in this project";
        return result;
    }
    result.found = true;
    result.base_index = base->index;
    result.index = base->index;
    result.name = base->name;
    result.base_name = result.name;
    result.binding_name = result.name;
    std::size_t clip_key = std::hash<void const*>{}(table->owner);
    clip_key ^= std::hash<std::uint16_t>{}(base->index) + 0x9e3779b9 + (clip_key << 6) + (clip_key >> 2);
    clip_key ^= std::hash<std::uint32_t>{}(request.channel) + 0x9e3779b9 + (clip_key << 6) + (clip_key >> 2);
    result.clip_key = clip_key;
    if (!query_supported()) return result;

    bool visited = false;
    const auto decide = [&](void const* project)
    {
        if (!project) return;
        animation::PreviewClip preview;
        preview.initialize(base->index, result.name, true);
        ScopedEvaluation scope(&source, preview.get(), state, session);
        QueryFrame frame(scope, session, result, result.clip_key, table->names.size(), request.diagnostic_request);
        if (void* const replacements = s_get_replacements(project, base->index))
        {
            void* const selected = s_evaluate_replacements(replacements, &source, preview.get());
            if (selected && selected == frame.selected && frame.index < table->names.size())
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
                result.diagnostic = frame.rejection;
            }
        }
        result.evaluated = scope.evaluated();
        result.overrides = scope.overrides();
    };
    const auto visit = [&](RE::hkbCharacterStringData* strings, void* project)
    {
        if (!visited && strings == table->owner)
        {
            visited = true;
            decide(project);
        }
    };
    if (void const* singleton = s_get_singleton())
        s_for_each_project_data(singleton, visit);
    if (!visited) result.diagnostic = "project data unavailable";
    return result;
}

bool install_hooks()
{
    if (hooks_ready()) return true;
    HMODULE module = GetModuleHandleW(L"OpenAnimationReplacer.dll");
    SKSE::PluginInfo const* info = SKSE::GetPluginInfo("OpenAnimationReplacer");
    if (!module || !info)
    {
        logger::info("OAR query unavailable: Open Animation Replacer is not loaded");
        return false;
    }
    BinaryProfile const* profile = nullptr;
    for (auto const& candidate : Profiles)
    {
        if (info->version == REL::Version(candidate.version).pack() && verify_image(module, candidate))
        {
            profile = &candidate;
            break;
        }
    }
    if (!profile)
    {
        logger::error("OAR query refused: no verified binary profile for plugin version {}.{}.{}.{}",
            (info->version >> 24) & 0xFF, (info->version >> 16) & 0xFF,
            (info->version >> 4) & 0xFFF, info->version & 0xF);
        return false;
    }
    const auto base = reinterpret_cast<std::uintptr_t>(module);
    s_evaluate = reinterpret_cast<Evaluate>(base + profile->evaluate_rva);
    s_numeric = reinterpret_cast<NumericValue>(base + profile->numeric_rva);
    const auto image = std::span<std::uint8_t const>(
        reinterpret_cast<std::uint8_t const*>(module), profile->image_size);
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
        s_parent_mod = reinterpret_cast<Parent>(address(QueryFunction::e_parent_mod));
        s_replace_on_loop = reinterpret_cast<ReplaceOnLoop>(address(QueryFunction::e_replace_on_loop));
        s_interruptible = reinterpret_cast<ReplaceOnLoop>(address(QueryFunction::e_interruptible));
        s_blend_time = reinterpret_cast<BlendTime>(address(QueryFunction::e_blend_time));
    }

    LONG result = DetourTransactionBegin();
    if (result == NO_ERROR) result = DetourUpdateThread(GetCurrentThread());
    if (result == NO_ERROR)
        result = DetourAttach(reinterpret_cast<PVOID*>(&s_evaluate), reinterpret_cast<PVOID>(&evaluate_thunk));
    if (result == NO_ERROR)
        result = DetourAttach(reinterpret_cast<PVOID*>(&s_numeric), reinterpret_cast<PVOID>(&numeric_thunk));
    if (result == NO_ERROR && query_verified)
        result = DetourAttach(reinterpret_cast<PVOID*>(&s_evaluate_set), reinterpret_cast<PVOID>(&evaluate_set_thunk));
    if (result == NO_ERROR && query_verified)
        result = DetourAttach(reinterpret_cast<PVOID*>(&s_evaluate_replacement),
            reinterpret_cast<PVOID>(&evaluate_replacement_thunk));
    if (result != NO_ERROR)
        DetourTransactionAbort();
    else
        result = DetourTransactionCommit();
    if (result != NO_ERROR)
    {
        s_evaluate = nullptr;
        s_numeric = nullptr;
        logger::error("OAR query hook transaction failed ({})", result);
        return false;
    }
    s_ready.store(true, std::memory_order_release);
    s_query_ready.store(query_verified, std::memory_order_release);
    logger::info("OAR {}.{}.{} query hooks installed: condition bridge={} replacement query={}",
        profile->version[0], profile->version[1], profile->version[2], "available",
        query_verified ? "available" : "unavailable");
    return true;
}
}
PLUGIN_NAMESPACE_END
