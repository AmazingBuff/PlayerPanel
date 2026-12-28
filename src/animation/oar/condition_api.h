#pragma once

#include "animation/oar/comparison.h"

#include <cstdint>
#include <functional>
#include <memory>

namespace Components
{
    enum class ActorValueType : int
    {
        kActorValue,
        kBase,
        kMax,
        kPercentage
    };

    enum class GraphVariableType : int
    {
        kFloat,
        kInt,
        kBool
    };
}

class IStateData
{
public:
    virtual ~IStateData() = default;
    virtual bool Update([[maybe_unused]] float a_deltaTime) { return false; }
    virtual void OnLoopOrEcho([[maybe_unused]] RE::hkbClipGenerator* a_clipGenerator,
        [[maybe_unused]] bool a_bIsEcho) {}
    virtual bool ShouldResetOnLoopOrEcho([[maybe_unused]] RE::hkbClipGenerator* a_clipGenerator,
        [[maybe_unused]] bool a_bIsEcho) const { return false; }
};

namespace Conditions
{
    class ICondition;
    class IConditionComponent;
    class ConditionSet;

    using ConditionFactory = ICondition* (*)();
    using ConditionComponentFactory = IConditionComponent* (*)(ICondition const*, char const*, char const*);
    using ConditionStateDataFactory = IStateData* (*)();

    enum class ConditionComponentType : std::uint8_t
    {
        kMulti,
        kForm,
        kNumeric,
        kNiPoint3,
        kKeyword,
        kText,
        kBool,
        kComparison,
        kState,
        kCustom,
        kPreset
    };

    enum class ConditionAPIVersion : std::uint8_t
    {
        kOld_Normal = 0,
        kOld_Custom = 1,
        kOld_Preset = 2,
        V3 = 3,
        V4 = 4,
        Latest = V4
    };

    enum class ConditionType : std::uint8_t
    {
        kNormal = 0,
        kCustom = 1,
        kPreset = 2
    };

    enum class StateDataScope : int
    {
        kNone = 0,
        kLocal = 1 << 0,
        kSubMod = 1 << 1,
        kReplacerMod = 1 << 2,
        kReference = 1 << 3
    };

    inline StateDataScope operator|(StateDataScope first, StateDataScope second)
    {
        return static_cast<StateDataScope>(static_cast<int>(first) | static_cast<int>(second));
    }

    inline StateDataScope operator&(StateDataScope first, StateDataScope second)
    {
        return static_cast<StateDataScope>(static_cast<int>(first) & static_cast<int>(second));
    }

    enum class EssentialState : std::uint8_t
    {
        kEssential,
        kNonEssential_True,
        kNonEssential_False
    };

    class ICondition
    {
    public:
        virtual ~ICondition() = default;
        [[nodiscard]] virtual bool Evaluate(RE::TESObjectREFR* refr, RE::hkbClipGenerator* clip, void* submod) const = 0;
        virtual void Initialize(void* value) = 0;
        virtual void InitializeLegacy([[maybe_unused]] char const* argument) {}
        virtual void Serialize(void* value, void* allocator, ICondition* outer = nullptr) = 0;
        virtual void PreInitialize() {}
        virtual void PostInitialize() {}
        [[nodiscard]] virtual RE::BSString GetArgument() const = 0;
        [[nodiscard]] virtual RE::BSString GetCurrent(RE::TESObjectREFR* refr) const = 0;
        [[nodiscard]] virtual RE::BSString GetName() const = 0;
        [[nodiscard]] virtual RE::BSString GetDescription() const = 0;
        [[nodiscard]] virtual REL::Version GetRequiredVersion() const = 0;
        [[nodiscard]] virtual RE::BSString GetRequiredPluginName() const = 0;
        [[nodiscard]] virtual RE::BSString GetRequiredPluginAuthor() const = 0;
        [[nodiscard]] virtual bool IsDisabled() const = 0;
        virtual void SetDisabled(bool disabled) = 0;
        [[nodiscard]] virtual bool IsNegated() const = 0;
        virtual void SetNegated(bool negated) = 0;
        [[nodiscard]] virtual bool IsValid() const { return true; }
        [[nodiscard]] virtual std::uint32_t GetNumComponents() const = 0;
        [[nodiscard]] virtual IConditionComponent* GetComponent(std::uint32_t index) const = 0;
    };

    class IConditionComponent
    {
    public:
        virtual ~IConditionComponent() = default;
        virtual void InitializeComponent(void* value) = 0;
        virtual void SerializeComponent(void* value, void* allocator) = 0;
        virtual void PostInitialize() {}
        virtual bool DisplayInUI(bool editable, float first_column_width_percent) = 0;
        [[nodiscard]] virtual ConditionComponentType GetType() const = 0;
        [[nodiscard]] virtual RE::BSString GetArgument() const = 0;
        [[nodiscard]] virtual RE::BSString GetName() const = 0;
        [[nodiscard]] virtual RE::BSString GetDescription() const = 0;
        [[nodiscard]] virtual RE::BSString GetDefaultDescription() const = 0;
        [[nodiscard]] virtual bool IsValid() const = 0;
    };

    class IMultiConditionComponent : public IConditionComponent
    {
    public:
        inline static constexpr auto CONDITION_COMPONENT_TYPE = ConditionComponentType::kMulti;
        [[nodiscard]] ConditionComponentType GetType() const override = 0;
        [[nodiscard]] RE::BSString GetDefaultDescription() const override = 0;
        [[nodiscard]] virtual ConditionSet* GetConditions() const = 0;
        [[nodiscard]] virtual bool EvaluateAll(RE::TESObjectREFR* refr, RE::hkbClipGenerator* clip, void* submod) const = 0;
        [[nodiscard]] virtual bool EvaluateAny(RE::TESObjectREFR* refr, RE::hkbClipGenerator* clip, void* submod) const = 0;
        virtual RE::BSVisit::BSVisitControl ForEachCondition(
            std::function<RE::BSVisit::BSVisitControl(std::unique_ptr<ICondition>&)> const& function) const = 0;
        [[nodiscard]] virtual bool GetShouldDrawEvaluateResultForChildConditions() const = 0;
        virtual void SetShouldDrawEvaluateResultForChildConditions(bool draw) = 0;
    };

    class IFormConditionComponent : public IConditionComponent
    {
    public:
        inline static constexpr auto CONDITION_COMPONENT_TYPE = ConditionComponentType::kForm;
        [[nodiscard]] ConditionComponentType GetType() const override = 0;
        [[nodiscard]] RE::BSString GetDefaultDescription() const override = 0;
        [[nodiscard]] virtual RE::TESForm* GetTESFormValue() const = 0;
        virtual void SetTESFormValue(RE::TESForm* form) = 0;
    };

    class INumericConditionComponent : public IConditionComponent
    {
    public:
        inline static constexpr auto CONDITION_COMPONENT_TYPE = ConditionComponentType::kNumeric;
        [[nodiscard]] ConditionComponentType GetType() const override = 0;
        [[nodiscard]] RE::BSString GetDefaultDescription() const override = 0;
        [[nodiscard]] virtual float GetNumericValue(RE::TESObjectREFR* refr) const = 0;
        virtual void SetStaticValue(float value) = 0;
        virtual void SetGlobalVariable(RE::TESGlobal* global) = 0;
        virtual void SetActorValue(RE::ActorValue actor_value, Components::ActorValueType value_type) = 0;
        virtual void SetGraphVariable(char const* name, Components::GraphVariableType value_type) = 0;
    };

    class IKeywordConditionComponent : public IConditionComponent
    {
    public:
        inline static constexpr auto CONDITION_COMPONENT_TYPE = ConditionComponentType::kKeyword;
        [[nodiscard]] ConditionComponentType GetType() const override = 0;
        [[nodiscard]] RE::BSString GetDefaultDescription() const override = 0;
        [[nodiscard]] virtual bool HasKeyword(RE::BGSKeywordForm const* form) const = 0;
        virtual void SetKeyword(RE::BGSKeyword* keyword) = 0;
        virtual void SetLiteral(char const* literal) = 0;
    };

    class ITextConditionComponent : public IConditionComponent
    {
    public:
        inline static constexpr auto CONDITION_COMPONENT_TYPE = ConditionComponentType::kText;
        [[nodiscard]] ConditionComponentType GetType() const override = 0;
        [[nodiscard]] RE::BSString GetDefaultDescription() const override = 0;
        [[nodiscard]] virtual RE::BSString GetTextValue() const = 0;
        virtual void SetTextValue(char const* text) = 0;
        virtual void SetAllowSpaces(bool allow_spaces) = 0;
    };

    class IBoolConditionComponent : public IConditionComponent
    {
    public:
        inline static constexpr auto CONDITION_COMPONENT_TYPE = ConditionComponentType::kBool;
        [[nodiscard]] ConditionComponentType GetType() const override = 0;
        [[nodiscard]] RE::BSString GetDefaultDescription() const override = 0;
        [[nodiscard]] virtual bool GetBoolValue() const = 0;
        virtual void SetBoolValue(bool value) = 0;
    };

    class IComparisonConditionComponent : public IConditionComponent
    {
    public:
        inline static constexpr auto CONDITION_COMPONENT_TYPE = ConditionComponentType::kComparison;
        [[nodiscard]] ConditionComponentType GetType() const override = 0;
        [[nodiscard]] RE::BSString GetDefaultDescription() const override = 0;
        [[nodiscard]] virtual bool GetComparisonResult(float first, float second) const = 0;
        [[nodiscard]] virtual ComparisonOperator GetComparisonOperator() const = 0;
        virtual void SetComparisonOperator(ComparisonOperator comparison) = 0;
        [[nodiscard]] virtual RE::BSString GetComparisonOperatorFullName() const = 0;
    };

    class IConditionStateComponent : public IConditionComponent
    {
    public:
        inline static constexpr auto CONDITION_COMPONENT_TYPE = ConditionComponentType::kState;
        [[nodiscard]] ConditionComponentType GetType() const override = 0;
        [[nodiscard]] RE::BSString GetDefaultDescription() const override = 0;
        [[nodiscard]] virtual StateDataScope GetAllowedDataScopes() const = 0;
        virtual void SetAllowedDataScopes(StateDataScope scopes) = 0;
        [[nodiscard]] virtual StateDataScope GetStateDataScope() const = 0;
        virtual void SetStateDataScope(StateDataScope scope) = 0;
        [[nodiscard]] virtual bool CanResetOnLoopOrEcho() const = 0;
        virtual void SetCanResetOnLoopOrEcho(bool can_reset) = 0;
        [[nodiscard]] virtual bool ShouldResetOnLoopOrEcho() const = 0;
        virtual void SetShouldResetOnLoopOrEcho(bool should_reset) = 0;
        [[nodiscard]] virtual IStateData* CreateStateData(ConditionStateDataFactory factory) = 0;
        [[nodiscard]] virtual IStateData* GetStateData(RE::TESObjectREFR* refr, RE::hkbClipGenerator* clip,
            void* submod) const = 0;
        [[nodiscard]] virtual IStateData* AddStateData(IStateData* state_data, RE::TESObjectREFR* refr,
            RE::hkbClipGenerator* clip, void* submod) = 0;
    };
}
