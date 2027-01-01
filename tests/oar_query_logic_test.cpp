#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/oar/base_cache.h"
#include "animation/oar/binary_profile.h"
#include "animation/oar/policy.h"
#include "animation/oar/selection.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using namespace test_plugin;

namespace
{
    std::vector<std::uint8_t> synthetic_query_image(oar::QueryProfile const& profile)
    {
        std::size_t size = 0;
        for (auto const& entry : profile.entries)
            size = std::max(size, entry.rva + entry.prefix.size());
        std::vector<std::uint8_t> image(size, 0xCC);
        for (auto const& entry : profile.entries)
            std::memcpy(image.data() + entry.rva, entry.prefix.data(), entry.prefix.size());
        return image;
    }
}

void binary_profiles_require_an_exact_identity_and_prefixes()
{
    assert(oar::Profiles.size() == 2);
    for (auto const& profile : oar::Profiles)
    {
        auto const guid = profile.pdb_guid;
        assert(oar::matches(profile, profile.timestamp, profile.image_size, guid, profile.pdb_age,
            profile.evaluate_prefix, profile.numeric_prefix));
        assert(!oar::matches(profile, profile.timestamp + 1, profile.image_size, guid, profile.pdb_age,
            profile.evaluate_prefix, profile.numeric_prefix));
        assert(!oar::matches(profile, profile.timestamp, profile.image_size + 1, guid, profile.pdb_age,
            profile.evaluate_prefix, profile.numeric_prefix));
        assert(!oar::matches(profile, profile.timestamp, profile.image_size, guid, profile.pdb_age + 1,
            profile.evaluate_prefix, profile.numeric_prefix));

        auto changed_guid = guid;
        changed_guid[7] ^= 0x80;
        assert(!oar::matches(profile, profile.timestamp, profile.image_size, changed_guid, profile.pdb_age,
            profile.evaluate_prefix, profile.numeric_prefix));

        auto changed_evaluate = profile.evaluate_prefix;
        changed_evaluate.back() ^= 0x01;
        assert(!oar::matches(profile, profile.timestamp, profile.image_size, guid, profile.pdb_age,
            changed_evaluate, profile.numeric_prefix));

        auto changed_numeric = profile.numeric_prefix;
        changed_numeric.front() ^= 0x01;
        assert(!oar::matches(profile, profile.timestamp, profile.image_size, guid, profile.pdb_age,
            profile.evaluate_prefix, changed_numeric));

        assert(!oar::matches(profile, profile.timestamp, profile.image_size, guid, profile.pdb_age,
            std::span{ profile.evaluate_prefix }.first(profile.evaluate_prefix.size() - 1),
            profile.numeric_prefix));
    }
}

void query_profiles_match_every_entry_and_reject_corruption()
{
    for (auto const& profile : oar::Profiles)
    {
        const auto& query = profile.query;
        const auto image = synthetic_query_image(query);
        assert(oar::matches_query(query, image));

        for (std::size_t index = 0; index < query.entries.size(); ++index)
        {
            auto corrupted = image;
            corrupted[query.entries[index].rva + query.entries[index].prefix.size() / 2] ^= 0x01;
            assert(!oar::matches_query(query, corrupted));
        }

        std::vector<std::uint8_t> truncated(image.begin(), image.end() - 1);
        assert(!oar::matches_query(query, truncated));
        assert(!oar::matches_query(query, std::span<std::uint8_t const>{}));
    }

    assert(!oar::matches_query(oar::QueryProfile{}, {}));
}

void preview_policy_accepts_only_audited_conditions()
{
    oar::PreviewState state;
    assert(!oar::standing_predicate("IsWeaponDrawn", state).value_or(true));
    state.weapon_drawn = true;
    assert(oar::standing_predicate("IsWeaponDrawn", state).value_or(false));
    assert(oar::standing_predicate("IsSneaking", state) == std::optional<bool>{ false });
    assert(!oar::standing_predicate("IdleTime", state));
    assert(oar::standing_value("AttackState") == std::optional<float>{ 0.0f });
    assert(!oar::standing_value("IdleTime"));
    assert(oar::standing_movement_direction(0.0f));
    assert(!oar::standing_movement_direction(90.0f));

    for (std::string_view name : { "IsPlayerTeammate", "IsEquippedType", "WindAngleDifference",
             "LocationHasKeyword", "LocationCleared" })
        assert(oar::forwards_source(name));
    assert(!oar::forwards_source("IdleTime"));
    assert(!oar::forwards_source("UnknownPreviewCondition"));

    assert(oar::finish_predicate(true, false, false));
    assert(!oar::finish_predicate(true, false, true));
    assert(oar::finish_predicate(false, true, true));
}

void torch_preview_overrides_the_right_hand_as_empty()
{
    oar::PreviewState state;
    state.weapon_drawn = false;
    state.hand_override = oar::right_empty_hand_override(0x1234);
    assert(state.hand_override);
    assert((*state.hand_override)[0] == 0);
    assert((*state.hand_override)[1] == 0x1234);
    assert(!oar::standing_predicate("IsWeaponDrawn", state).value_or(true));

    for (std::string_view name : { "IsEquipped", "IsEquippedType", "IsEquippedHasKeyword" })
        assert(oar::is_equipment_override_condition(name));
    for (std::string_view name : { "IsEquippedHasEnchantment", "IsEquippedHasEnchantmentWithKeyword",
             "HasBoundWeaponEquipped" })
        assert(oar::is_unsupported_equipment_override_condition(name));
    assert(!oar::is_equipment_override_condition("IsEquippedPower"));
    assert(!oar::is_unsupported_equipment_override_condition("IsEquipped"));

    assert(oar::equipment_type_matches(0, 0.0f) == std::optional<bool>{ true });
    assert(oar::equipment_type_matches(0, 18.0f) == std::optional<bool>{ false });
    assert(oar::equipment_type_matches(18, 18.0f) == std::optional<bool>{ true });
    assert(oar::equipment_type_matches(18, 0.0f) == std::optional<bool>{ false });
    assert(!oar::equipment_type_matches(0, 128.0f));
    assert(!oar::equipment_type_matches(0, -129.0f));
    assert(!oar::equipment_type_matches(0, std::numeric_limits<float>::infinity()));
    assert(!oar::equipment_form_matches(0, 0));
    assert(!oar::equipment_form_matches(0, 0x1234));
    assert(oar::equipment_form_matches(0x1234, 0x1234));
    assert(!oar::equipment_form_matches(0x1234, 0x5678));
}

void idle_time_preview_is_explicit_threshold_exact_and_loop_persistent()
{
    using Conditions::ComparisonOperator;
    oar::PreviewState state;
    assert(!oar::preview_idle_time(state));
    assert(!oar::compare_preview_idle_time(state, 5.0f, ComparisonOperator::kLessEqual));

    assert(oar::set_preview_idle_seconds(state, 0.0f));
    assert(oar::preview_idle_time(state) == std::optional<float>{ 0.0f });
    assert(oar::compare_preview_idle_time(state, -1.0f, ComparisonOperator::kGreaterEqual) ==
        std::optional<bool>{ true });
    assert(oar::compare_preview_idle_time(state, 0.0f, ComparisonOperator::kEqual) ==
        std::optional<bool>{ true });

    assert(oar::set_preview_idle_seconds(state, 5.0f));
    assert(oar::compare_preview_idle_time(state, 5.0f, ComparisonOperator::kLessEqual) ==
        std::optional<bool>{ true });
    assert(oar::compare_preview_idle_time(state, 5.0f, ComparisonOperator::kLess) ==
        std::optional<bool>{ false });
    assert(oar::compare_preview_idle_time(state, 5.0f, ComparisonOperator::kGreaterEqual) ==
        std::optional<bool>{ true });
    assert(oar::compare_preview_idle_time(state, 5.0f, ComparisonOperator::kGreater) ==
        std::optional<bool>{ false });

    assert(oar::set_preview_idle_seconds(state, 30.0f));
    assert(oar::compare_preview_idle_time(state, 30.0f, ComparisonOperator::kGreaterEqual) ==
        std::optional<bool>{ true });
    assert(oar::compare_preview_idle_time(state, 30.0f, ComparisonOperator::kGreater) ==
        std::optional<bool>{ false });
    assert(oar::compare_preview_idle_time(state, 30.001f, ComparisonOperator::kGreaterEqual) ==
        std::optional<bool>{ false });

    assert(oar::set_preview_idle_seconds(state, 7.8f));
    assert(oar::compare_preview_idle_time(state, 7.8f, ComparisonOperator::kGreaterEqual) ==
        std::optional<bool>{ true });
    assert(oar::compare_preview_idle_time(state, 7.8f, ComparisonOperator::kLess) ==
        std::optional<bool>{ false });

    assert(oar::set_preview_idle_seconds(state, 10.0f));
    assert(oar::compare_preview_idle_time(state, 10.0f, ComparisonOperator::kEqual) ==
        std::optional<bool>{ true });
    assert(oar::compare_preview_idle_time(state, 10.0f, ComparisonOperator::kNotEqual) ==
        std::optional<bool>{ false });
    assert(oar::compare_preview_idle_time(state, 11.0f, ComparisonOperator::kNotEqual) ==
        std::optional<bool>{ true });
    assert(oar::compare_preview_idle_time(state, 9.0f, ComparisonOperator::kGreater) ==
        std::optional<bool>{ true });
    assert(oar::compare_preview_idle_time(state, 10.0f, ComparisonOperator::kGreater) ==
        std::optional<bool>{ false });
    assert(oar::compare_preview_idle_time(state, 11.0f, ComparisonOperator::kLess) ==
        std::optional<bool>{ true });
    assert(oar::compare_preview_idle_time(state, 10.0f, ComparisonOperator::kLessEqual) ==
        std::optional<bool>{ true });

    assert(oar::set_preview_idle_seconds(state, 31.0f));
    assert(oar::compare_preview_idle_time(state, 30.0f, ComparisonOperator::kGreaterEqual) ==
        std::optional<bool>{ true });
    assert(oar::preview_idle_time(state) == std::optional<float>{ 31.0f });
    oar::PreviewState loop_state = state;
    assert(oar::compare_preview_idle_time(loop_state, 30.0f, ComparisonOperator::kGreaterEqual) ==
        std::optional<bool>{ true });
    assert(oar::compare_preview_idle_time(loop_state, 5.0f, ComparisonOperator::kLessEqual) ==
        std::optional<bool>{ false });
    assert(oar::preview_idle_time(loop_state) == std::optional<float>{ 31.0f });
    assert(!oar::compare_preview_idle_time(state, 30.0f, ComparisonOperator::kInvalid));

    oar::reset_preview_idle_seconds(state);
    assert(oar::preview_idle_time(state) == std::optional<float>{ 0.0f });
    assert(oar::compare_preview_idle_time(state, 0.0f, ComparisonOperator::kEqual) ==
        std::optional<bool>{ true });
    assert(oar::compare_preview_idle_time(state, 30.0f, ComparisonOperator::kGreaterEqual) ==
        std::optional<bool>{ false });

    oar::clear_preview_idle_seconds(state);
    assert(!oar::preview_idle_time(state));
    assert(!oar::compare_preview_idle_time(state, 30.0f, ComparisonOperator::kGreaterEqual));

    assert(oar::set_preview_idle_seconds(state, 12.0f));
    assert(!oar::set_preview_idle_seconds(state, -0.01f));
    assert(!oar::preview_idle_time(state));
    assert(oar::set_preview_idle_seconds(state, 12.0f));
    assert(!oar::set_preview_idle_seconds(state, std::numeric_limits<float>::quiet_NaN()));
    assert(!oar::preview_idle_time(state));
    assert(oar::set_preview_idle_seconds(state, 12.0f));
    assert(!oar::set_preview_idle_seconds(state, std::numeric_limits<float>::infinity()));
    assert(!oar::preview_idle_time(state));
    assert(!oar::compare_preview_idle_time(state, std::numeric_limits<float>::quiet_NaN(),
        ComparisonOperator::kEqual));

    state.idle_seconds = -1.0f;
    assert(!oar::preview_idle_time(state));
    state.idle_seconds = std::numeric_limits<float>::infinity();
    assert(!oar::compare_preview_idle_time(state, 0.0f, ComparisonOperator::kGreaterEqual));
}

void selection_state_resets_shared_scopes_at_the_looping_clip()
{
    oar::SelectionState state(42);
    oar::VariantOptions random;
    random.key = { oar::DataScope::e_replacer_mod, 0x900, 0 };
    for (std::uint16_t index = 0; index < 20; ++index)
    {
        random.random.push_back(static_cast<std::uint16_t>(100 + index));
        random.random_paths.push_back("variant-" + std::to_string(index));
        random.cumulative.push_back(static_cast<float>(index + 1) / 20.0f);
    }
    random.reset_on_loop = true;

    const auto first = state.variant(random, 100);
    assert(first);
    state.commit(random, *first, 100);
    const auto second = state.variant(random, 200);
    assert(second && second->index == first->index);
    state.commit(random, *second, 200);

    const auto baseline = state.variant(random, 200);
    assert(baseline && baseline->index == first->index);
    state.loop(999);
    const auto inactive_loop = state.variant(random, 200);
    assert(inactive_loop && inactive_loop->index == baseline->index);

    state.loop(200);
    const auto secondary_loop = state.variant(random, 200);
    assert(secondary_loop && secondary_loop->index == baseline->index);

    state.loop(100);
    const auto leader_reset = state.variant(random, 200);
    assert(leader_reset && leader_reset->index != baseline->index);

    state.deactivate(100);
    state.loop(100);
    const auto expired_leader = state.variant(random, 200);
    assert(expired_leader && expired_leader->index == leader_reset->index);
    state.loop(200);
    const auto promoted_leader = state.variant(random, 200);
    assert(promoted_leader && promoted_leader->index != leader_reset->index);

    oar::SelectionState submod_state(43);
    random.key = { oar::DataScope::e_submod, 0x901, 0 };
    const auto submod_first = submod_state.variant(random, 300);
    assert(submod_first);
    submod_state.commit(random, *submod_first, 300);
    submod_state.commit(random, *submod_first, 400);
    submod_state.loop(400);
    const auto submod_secondary = submod_state.variant(random, 400);
    assert(submod_secondary && submod_secondary->index == submod_first->index);
    submod_state.loop(300);
    const auto submod_leader = submod_state.variant(random, 400);
    assert(submod_leader && submod_leader->index != submod_first->index);

    oar::SelectionState local_state(44);
    random.key = { oar::DataScope::e_local, 0x902, 0 };
    const auto local_first = local_state.variant(random, 0x902);
    assert(local_first);
    local_state.commit(random, *local_first, 0x902);
    local_state.loop(0x902);
    const auto local_reset = local_state.variant(random, 0x902);
    assert(local_reset && local_reset->index != local_first->index);

    oar::SelectionState condition_state(17);
    const oar::StateKey condition_key{ oar::DataScope::e_submod, 77, 0 };
    const auto condition_first = condition_state.random(condition_key, 9, 10, true, 0.0f, 1.0f);
    const auto condition_second = condition_state.random(condition_key, 9, 20, true, 0.0f, 1.0f);
    assert(condition_first && condition_second && *condition_first == *condition_second);
    condition_state.loop(20);
    const auto condition_reset = condition_state.random(condition_key, 9, 20, true, 0.0f, 1.0f);
    assert(condition_reset && *condition_reset != *condition_first);
}

void selection_state_commits_once_variants_only_when_accepted()
{
    oar::SelectionState state(42);
    oar::VariantOptions sequence;
    sequence.key = { oar::DataScope::e_local, 0xA00, 0 };
    sequence.sequential = true;
    sequence.reset_on_loop = false;
    sequence.sequence = {
        { 10, true, "a" },
        { 20, true, "b" },
    };

    const auto proposed = state.variant(sequence, 0xA01);
    const auto queried_again = state.variant(sequence, 0xA01);
    assert(proposed && queried_again && proposed->index == 10 && queried_again->index == 10);
    state.commit(sequence, *proposed, 0xA01);
    const auto next = state.variant(sequence, 0xA01);
    assert(next && next->index == 20);
    state.commit(sequence, *next, 0xA01);
    const auto wrapped = state.variant(sequence, 0xA01);
    assert(wrapped && wrapped->index == 10);

    oar::VariantOptions dwell;
    dwell.key = { oar::DataScope::e_replacer_mod, 0xB00, 0 };
    dwell.sequential = true;
    dwell.reset_on_loop = false;
    dwell.sequence = {
        { 30, false, "entry" },
        { 40, true, "once" },
    };
    const auto entry = state.variant(dwell, 0xB01);
    assert(entry && entry->index == 30);
    state.commit(dwell, *entry, 0xB01);
    const auto once = state.variant(dwell, 0xB01);
    assert(once && once->index == 40);
    state.commit(dwell, *once, 0xB01);
    const auto dwelled = state.variant(dwell, 0xB01);
    assert(dwelled && dwelled->index == 30);
}

void inactive_variant_member_expires_cursor_but_keeps_played_history()
{
    oar::SelectionState state(45);
    oar::VariantOptions sequence;
    sequence.key = { oar::DataScope::e_submod, 0xC00, 0 };
    sequence.sequential = true;
    sequence.reset_on_loop = false;
    sequence.sequence = {
        { 10, true, "once" },
        { 20, false, "loop" },
        { 30, false, "tail" },
    };

    const auto once = state.variant(sequence, 0xC01);
    assert(once && once->index == 10);
    state.commit(sequence, *once, 0xC01);
    const auto loop = state.variant(sequence, 0xC01);
    assert(loop && loop->index == 20);
    state.commit(sequence, *loop, 0xC01);

    state.deactivate(0xC01);
    const auto after_expiry = state.variant(sequence, 0xC01);
    assert(after_expiry && after_expiry->index == 20);
}

void base_animation_project_prefers_exact_and_honours_gender_fallback()
{
    int identity_owner = 0;
    int identity_data = 0;
    const oar::AnimationTableIdentity identity{ &identity_owner, &identity_data, 4 };
    const std::array<std::string_view, 4> names{
        "OpenAnimationReplacer\\Pack\\MT_Idle.hkx",
        "Animations\\Female\\MT_Idle.hkx",
        "Animations\\MT_Idle.hkx",
        "Animations\\1hm_idle.hkx",
    };
    const std::array<std::string_view, 2> candidates{
        "Animations\\MT_Idle.hkx",
        "Animations\\1hm_idle.hkx",
    };
    oar::BaseAnimationProject project(identity, candidates);
    project.resolve([&](std::size_t index) { return names[index]; });
    const auto exact = project.find(candidates);
    assert(exact && exact->index == 2 && exact->name == "Animations\\MT_Idle.hkx");
    const auto one_handed = project.find(std::array<std::string_view, 1>{ "animations/1HM_IDLE.HKX" });
    assert(one_handed && one_handed->index == 3);

    const std::array<std::string_view, 3> fallback_names{
        "OpenAnimationReplacer\\Pack\\TOR_Idle.hkx",
        "Animations\\Female\\TOR_Idle.hkx",
        "Animations\\Male\\MT_Idle.hkx",
    };
    const std::array<std::string_view, 2> fallback_candidates{
        "Animations\\TOR_Idle.hkx",
        "Animations\\MT_Idle.hkx",
    };
    oar::BaseAnimationProject fallback_project({ &identity_owner, &identity_data, 3 }, fallback_candidates);
    fallback_project.resolve([&](std::size_t index) { return fallback_names[index]; });
    const auto tor = fallback_project.find(std::array<std::string_view, 1>{ "Animations\\TOR_Idle.hkx" });
    assert(tor && tor->index == 1 && tor->name == "Animations\\Female\\TOR_Idle.hkx");
    const auto mt = fallback_project.find(std::array<std::string_view, 1>{ "Animations\\MT_Idle.hkx" });
    assert(mt && mt->index == 2 && mt->name == "Animations\\Male\\MT_Idle.hkx");
}

int main()
{
    binary_profiles_require_an_exact_identity_and_prefixes();
    query_profiles_match_every_entry_and_reject_corruption();
    preview_policy_accepts_only_audited_conditions();
    torch_preview_overrides_the_right_hand_as_empty();
    idle_time_preview_is_explicit_threshold_exact_and_loop_persistent();
    selection_state_resets_shared_scopes_at_the_looping_clip();
    selection_state_commits_once_variants_only_when_accepted();
    inactive_variant_member_expires_cursor_but_keeps_played_history();
    base_animation_project_prefers_exact_and_honours_gender_fallback();
    std::cout << "oar_query_logic_test: ok\n";
    return 0;
}
