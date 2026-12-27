//
// Created by AmazingBuff on 2026/10/20.
//
#include "animation/settings.h"
#include "animation/native_query_policy.h"
#include <SimpleIni.h>
PLUGIN_NAMESPACE_BEGIN
namespace animation
{
namespace
{
    PanelAnimationMode g_panel_animation_mode = PanelAnimationMode::e_equipment;
    UnarmedIdle g_unarmed_idle = Default_Unarmed_Idle;
    bool g_show_ied_displays = false;
    bool g_detailed_animation_trace = false;
    bool g_behavior_graph_probe = false;
    behavior_graph::IndependentGraphMode g_independent_graph = behavior_graph::IndependentGraphMode::off;
    bool g_display_pose = false;
    bool g_display_step = false;
    bool g_display_shadow = false;
    behavior_graph::SourceTimelineMode g_source_timeline_mode = behavior_graph::SourceTimelineMode::e_off;
    std::string g_source_timeline_graph;
    bool g_source_pose_capture = false;
    bool g_source_transient_watch = false;
    bool g_source_node_trace = false;
    bool g_source_variable_write_probe = false;
    bool g_source_child_sync_probe = false;
    bool g_candidate_clone_gate_probe = false;
    bool g_candidate_variable_census = false;
    bool g_candidate_input_probe = false;
    std::string g_candidate_input_variable = "IsEquipping";
    std::int32_t g_candidate_input_value = 1;
    bool g_candidate_equip_prime = false;
    bool g_candidate_equip_prime_branch = false;
    bool g_candidate_generation_entry = false;
    bool g_candidate_unequip_probe = false;
    std::string g_candidate_unequip_event;
    bool g_oar_context_watch = false;
    bool g_observation_snapshot = false;
    bool g_clip_identity_census = false;
    bool g_equipment_state_dump = false;
    bool g_k5_full_sample = false;
    bool g_k5_layer_audit = false;
    bool g_k5_reconciliation = false;
    bool g_setup_audit = false;
    bool g_transition_state_probe = false;
    bool g_transition_subgraph_probe = false;
    bool g_transition_parent_chain_probe = false;
    bool g_clip_activate_watch = false;
    bool g_panel_clip_projection = false;
    bool g_native_query_probe = false;
    bool g_native_query_resource_probe = false;
    bool g_native_query_matrix_probe = false;
    bool g_native_query_prediction_gate_probe = false;
    bool g_native_query_prediction_probe = false;
    bool g_native_query_world_ref_probe = false;
    bool g_native_query_generic_context_probe = false;
    int g_native_query_prediction_trials = 1;
    // 2026-12-08 A/B: which value the standing-equip projection pre-writes into
    // iRightHandEquipped. The retest contract asks for one run per value with everything else
    // held constant, so the two logs differ only in this word.
    behavior_graph::panel_clip_projection::EquippedWriteMode g_panel_clip_projection_equipped =
        behavior_graph::panel_clip_projection::EquippedWriteMode::e_weapon_type;
    // v202: 63602 call shape. See panel_clip_projection_ab_policy.h for the disassembly basis.
    behavior_graph::panel_clip_projection::PipelineShellMode g_panel_clip_projection_shell =
        behavior_graph::panel_clip_projection::PipelineShellMode::e_separate;
    // v204: which PlaybackMode values the capture gate accepts. `looping` (default) takes both
    // one-shot and looping clips; the authored standing selectors mark most equip clips looping.
    behavior_graph::panel_clip_projection::CaptureModeGate g_panel_clip_projection_mode_gate =
        behavior_graph::panel_clip_projection::CaptureModeGate::e_looping;
bool g_idle_chain_probe = false;
bool g_g6_ledger = false;
bool g_domain_sync = false;
bool g_domain_dispatch = false;
bool g_world_phase_probe = false;
bool g_source_world_equip_probe = false;
    behavior_graph::ProbeLivenessMode g_sampling_liveness_mode = behavior_graph::ProbeLivenessMode::e_off;
}
void load_settings()
{
    CSimpleIniA ini;
    ini.SetUnicode();
    (void)ini.LoadFile("Data/SKSE/Plugins/CharacterPanel.ini");
    char const* const panel_mode = ini.GetValue("Animation", "PanelAnimationMode", "equipment");
    const std::optional<PanelAnimationMode> parsed_mode = parse_panel_animation_mode(panel_mode);
    g_panel_animation_mode = parsed_mode.value_or(PanelAnimationMode::e_equipment);

    char const* value = ini.GetValue("Animation", "UnarmedIdle", "non_combat_loop");
    std::optional<UnarmedIdle> parsed = parse_unarmed_idle(value);
    g_unarmed_idle = parsed.value_or(Default_Unarmed_Idle);
    g_show_ied_displays = ini.GetBoolValue("Compatibility", "ShowIEDDisplays", false);
    g_detailed_animation_trace = ini.GetBoolValue("Diagnostics", "DetailedAnimationTrace", false);
    g_behavior_graph_probe = ini.GetBoolValue("Diagnostics", "BehaviorGraphProbe", false);
    char const* experiment = ini.GetValue("Experiment", "IndependentGraph", "off");
    std::optional<behavior_graph::IndependentGraphMode> parsed_experiment = behavior_graph::parse_independent_graph(experiment);
    g_independent_graph = parsed_experiment.value_or(behavior_graph::IndependentGraphMode::off);
    g_display_pose = ini.GetBoolValue("Experiment", "DisplayPose", false);
    g_display_step = ini.GetBoolValue("Experiment", "DisplayStep", false);
    char const* const timeline = ini.GetValue("Experiment", "SourceTimeline", "off");
    std::optional<behavior_graph::SourceTimelineMode> const parsed_timeline =
        behavior_graph::parse_source_timeline(timeline ? std::string_view{ timeline } : std::string_view{});
    g_source_timeline_mode = parsed_timeline.value_or(behavior_graph::SourceTimelineMode::e_off);
    char const* const timeline_graph = ini.GetValue("Experiment", "SourceTimelineGraph", "");
    g_source_timeline_graph = timeline_graph ? timeline_graph : "";
    g_source_pose_capture = ini.GetBoolValue("Experiment", "SourcePoseCapture", false);
    g_source_transient_watch = ini.GetBoolValue("Experiment", "SourceTransientWatch", false);
    g_source_node_trace = ini.GetBoolValue("Experiment", "SourceNodeTrace", false);
    g_source_variable_write_probe = ini.GetBoolValue("Experiment", "SourceVariableWriteProbe", false);
    g_source_child_sync_probe = ini.GetBoolValue("Experiment", "SourceChildSyncProbe", false);
    g_candidate_clone_gate_probe = ini.GetBoolValue("Experiment", "CandidateCloneGateProbe", false);
    g_candidate_variable_census = ini.GetBoolValue("Experiment", "CandidateVariableCensus", false);
    g_candidate_input_probe = ini.GetBoolValue("Experiment", "CandidateInputProbe", false);
    char const* const input_variable = ini.GetValue("Experiment", "CandidateInputVariable", "IsEquipping");
    // A present but empty value means observation only; a missing key keeps the default target.
    g_candidate_input_variable = input_variable ? input_variable : "IsEquipping";
    g_candidate_input_value = static_cast<std::int32_t>(ini.GetLongValue("Experiment", "CandidateInputValue", 1));
    g_candidate_equip_prime = ini.GetBoolValue("Experiment", "CandidateEquipPrime", false);
    g_candidate_equip_prime_branch = ini.GetBoolValue("Experiment", "CandidateEquipPrimeBranch", false);
    g_candidate_generation_entry = ini.GetBoolValue("Experiment", "CandidateGenerationEntry", false);
    g_candidate_unequip_probe = ini.GetBoolValue("Experiment", "CandidateUnequipProbe", false);
    char const* const unequip_event = ini.GetValue("Experiment", "CandidateUnequipEvent", "");
    g_candidate_unequip_event = unequip_event && *unequip_event ? unequip_event : "Unequip";
    g_oar_context_watch = ini.GetBoolValue("Experiment", "OarContextWatch", false);
    g_observation_snapshot = ini.GetBoolValue("Experiment", "ObservationSnapshot", false);
    g_clip_identity_census = ini.GetBoolValue("Experiment", "ClipIdentityCensus", false);
    g_equipment_state_dump = ini.GetBoolValue("Experiment", "EquipmentStateDump", false);
    g_k5_full_sample = ini.GetBoolValue("Experiment", "K5FullSample", false);
    g_k5_layer_audit = ini.GetBoolValue("Experiment", "K5LayerAudit", false);
    g_k5_reconciliation = ini.GetBoolValue("Experiment", "K5Reconciliation", false);
    g_setup_audit = ini.GetBoolValue("Experiment", "SetupAudit", false);
    g_transition_state_probe = ini.GetBoolValue("Experiment", "TransitionStateProbe", false);
    g_transition_subgraph_probe = ini.GetBoolValue("Experiment", "TransitionSubgraphProbe", false);
    g_transition_parent_chain_probe = ini.GetBoolValue("Experiment", "TransitionParentChainProbe", false);
    g_clip_activate_watch = ini.GetBoolValue("Experiment", "ClipActivateWatch", false);
    g_panel_clip_projection = ini.GetBoolValue("Experiment", "PanelClipProjection", false);
    g_native_query_probe = ini.GetBoolValue("Experiment", "NativeQueryProbe", false);
    g_native_query_resource_probe = ini.GetBoolValue("Experiment", "NativeQueryResourceProbe", false);
    g_native_query_matrix_probe = ini.GetBoolValue("Experiment", "NativeQueryMatrixProbe", false);
    g_native_query_prediction_gate_probe = ini.GetBoolValue("Experiment", "NativeQueryPredictionGateProbe", false);
    g_native_query_prediction_probe = ini.GetBoolValue("Experiment", "NativeQueryPredictionProbe", false);
    g_native_query_world_ref_probe = ini.GetBoolValue("Experiment", "NativeQueryWorldRefProbe", false);
    g_native_query_generic_context_probe = ini.GetBoolValue("Experiment", "NativeQueryGenericContextProbe", false);
    g_native_query_prediction_trials = native_query::normalize_prediction_trials(
        static_cast<int>(ini.GetLongValue("Experiment", "NativeQueryPredictionTrials", 1)));
    char const* const projection_equipped = ini.GetValue("Experiment", "PanelClipProjectionEquipped", "weapon-type");
    std::optional<behavior_graph::panel_clip_projection::EquippedWriteMode> const parsed_projection_equipped =
        behavior_graph::panel_clip_projection::parse_equipped_write_mode(
            projection_equipped ? std::string_view{ projection_equipped } : std::string_view{});
    g_panel_clip_projection_equipped =
        parsed_projection_equipped.value_or(behavior_graph::panel_clip_projection::EquippedWriteMode::e_weapon_type);
    // v202: which call shape the projection uses for 63602 (shell, target). `shared` is the
    // shipped single object for both arguments; `separate` is the independent-graph recipe.
    char const* const projection_shell = ini.GetValue("Experiment", "PanelClipProjectionShell", "separate");
    std::optional<behavior_graph::panel_clip_projection::PipelineShellMode> const parsed_projection_shell =
        behavior_graph::panel_clip_projection::parse_pipeline_shell_mode(
            projection_shell ? std::string_view{ projection_shell } : std::string_view{});
    g_panel_clip_projection_shell =
        parsed_projection_shell.value_or(behavior_graph::panel_clip_projection::PipelineShellMode::e_separate);
    char const* const projection_mode_gate = ini.GetValue("Experiment", "PanelClipProjectionModeGate", "looping");
    std::optional<behavior_graph::panel_clip_projection::CaptureModeGate> const parsed_projection_mode_gate =
        behavior_graph::panel_clip_projection::parse_capture_mode_gate(
            projection_mode_gate ? std::string_view{ projection_mode_gate } : std::string_view{});
    g_panel_clip_projection_mode_gate =
        parsed_projection_mode_gate.value_or(behavior_graph::panel_clip_projection::CaptureModeGate::e_looping);
    g_idle_chain_probe = ini.GetBoolValue("Experiment", "IdleChainProbe", false);
    g_g6_ledger = ini.GetBoolValue("Experiment", "G6Ledger", false);
    g_domain_sync = ini.GetBoolValue("Experiment", "CandidateDomainSync", false);
    g_domain_dispatch = ini.GetBoolValue("Experiment", "CandidateDomainDispatch", false);
    g_world_phase_probe = ini.GetBoolValue("Experiment", "WorldPhaseProbe", false);
    g_source_world_equip_probe = ini.GetBoolValue("Experiment", "WorldEquipProbe", false);
    bool const shadow_requested = ini.GetBoolValue("Experiment", "DisplayShadow", false);
    g_display_shadow = shadow_requested && behavior_graph::shadow_eligible(
        g_independent_graph == behavior_graph::IndependentGraphMode::inject, g_display_step, g_display_pose,
        g_panel_animation_mode == PanelAnimationMode::e_equipment, g_clip_activate_watch, g_source_world_equip_probe);
    if (shadow_requested && !g_display_shadow)
        logger::warn("ANIMATION SHADOW disabled: requires equipment, inject, DisplayStep on and DisplayPose, ClipActivateWatch, WorldEquipProbe off");
    char const* const sampling_liveness = ini.GetValue("Experiment", "SamplingLiveness", "off");
    std::optional<behavior_graph::ProbeLivenessMode> const parsed_sampling_liveness =
        behavior_graph::parse_probe_liveness(sampling_liveness ? std::string_view{ sampling_liveness } : std::string_view{});
    g_sampling_liveness_mode = parsed_sampling_liveness.value_or(behavior_graph::ProbeLivenessMode::e_off);
    if (!parsed_mode) logger::warn("ANIMATION invalid Animation.PanelAnimationMode='{}'; using equipment", panel_mode);
    if (!parsed) logger::warn("ANIMATION invalid Animation.UnarmedIdle='{}'; using non_combat_loop", value);
    if (!parsed_experiment) logger::warn("EXPERIMENT invalid Experiment.IndependentGraph='{}'; using off", experiment);
    if (!parsed_timeline)
        logger::warn("EXPERIMENT invalid Experiment.SourceTimeline='{}'; using off (expected off|on|concurrent)",
            timeline ? timeline : "");
    if (!parsed_sampling_liveness)
        logger::warn("EXPERIMENT invalid Experiment.SamplingLiveness='{}'; using off (expected off|on|concurrent)",
            sampling_liveness ? sampling_liveness : "");
    if (!parsed_projection_equipped)
        logger::warn("EXPERIMENT invalid Experiment.PanelClipProjectionEquipped='{}'; using weapon-type "
            "(expected weapon-type|observed)", projection_equipped ? projection_equipped : "");
    logger::info("ANIMATION setting PanelAnimationMode={}",
        g_panel_animation_mode == PanelAnimationMode::e_mt_idle ? "mt_idle" : "equipment");
    logger::info("ANIMATION setting UnarmedIdle={}", g_unarmed_idle == UnarmedIdle::e_mt_idle ? "mt_idle" : "non_combat_loop");
    logger::info("COMPATIBILITY setting ShowIEDDisplays={}", g_show_ied_displays);
    logger::info("DIAGNOSTICS setting DetailedAnimationTrace={}", g_detailed_animation_trace);
    logger::info("DIAGNOSTICS setting BehaviorGraphProbe={}", g_behavior_graph_probe);
    logger::info("EXPERIMENT setting IndependentGraph={}", behavior_graph::independent_graph_name(g_independent_graph));
    logger::info("EXPERIMENT setting DisplayPose={}", g_display_pose);
    logger::info("EXPERIMENT setting DisplayStep={}", g_display_step);
    logger::info("EXPERIMENT setting DisplayShadow={}", g_display_shadow);
    logger::info("EXPERIMENT setting SourceTimeline={} transient={} node-trace={} graph='{}' pose-capture={}", behavior_graph::source_timeline_mode_name(g_source_timeline_mode),
        g_source_transient_watch, g_source_node_trace, g_source_timeline_graph, g_source_pose_capture);
    logger::info("EXPERIMENT setting SourceVariableWriteProbe={}", g_source_variable_write_probe);
    logger::info("EXPERIMENT setting SourceChildSyncProbe={}", g_source_child_sync_probe);
    logger::info("EXPERIMENT setting NativeQueryProbe={}", g_native_query_probe);
    logger::info("EXPERIMENT setting NativeQueryResourceProbe={}", g_native_query_resource_probe);
    logger::info("EXPERIMENT setting NativeQueryMatrixProbe={}", g_native_query_matrix_probe);
    logger::info("EXPERIMENT setting NativeQueryPredictionGateProbe={}", g_native_query_prediction_gate_probe);
    logger::info("EXPERIMENT setting NativeQueryPredictionProbe={}", g_native_query_prediction_probe);
    logger::info("EXPERIMENT setting NativeQueryPredictionTrials={}", g_native_query_prediction_trials);
    logger::info("EXPERIMENT setting NativeQueryWorldRefProbe={}", g_native_query_world_ref_probe);
    logger::info("EXPERIMENT setting NativeQueryGenericContextProbe={}", g_native_query_generic_context_probe);
    logger::info("EXPERIMENT setting PanelClipProjection={} equipped-write={}", g_panel_clip_projection,
        behavior_graph::panel_clip_projection::equipped_write_mode_name(g_panel_clip_projection_equipped));
    logger::info("EXPERIMENT setting PanelClipProjectionShell={}",
        behavior_graph::panel_clip_projection::pipeline_shell_mode_name(g_panel_clip_projection_shell));
    logger::info("EXPERIMENT setting PanelClipProjectionModeGate={}",
        behavior_graph::panel_clip_projection::capture_mode_gate_name(g_panel_clip_projection_mode_gate));
    logger::info("EXPERIMENT setting CandidateCloneGateProbe={}", g_candidate_clone_gate_probe);
    logger::info("EXPERIMENT setting CandidateVariableCensus={}", g_candidate_variable_census);
    logger::info("EXPERIMENT setting CandidateInputProbe={} variable='{}' value={}", g_candidate_input_probe,
        g_candidate_input_variable, g_candidate_input_value);
    logger::info("EXPERIMENT setting CandidateEquipPrime={}", g_candidate_equip_prime);
    logger::info("EXPERIMENT setting CandidateEquipPrimeBranch={}", g_candidate_equip_prime_branch);
    logger::info("EXPERIMENT setting CandidateGenerationEntry={}", g_candidate_generation_entry);
    logger::info("EXPERIMENT setting CandidateUnequipProbe={} event='{}'", g_candidate_unequip_probe,
        g_candidate_unequip_event);
    logger::info("EXPERIMENT setting OarContextWatch={}", g_oar_context_watch);
    logger::info("EXPERIMENT setting SamplingLiveness={}", behavior_graph::probe_liveness_mode_name(g_sampling_liveness_mode));
    logger::info("EXPERIMENT setting ObservationSnapshot={}", g_observation_snapshot);
    logger::info("EXPERIMENT setting ClipIdentityCensus={}", g_clip_identity_census);
    logger::info("EXPERIMENT setting EquipmentStateDump={}", g_equipment_state_dump);
    logger::info("EXPERIMENT setting K5FullSample={}", g_k5_full_sample);
    logger::info("EXPERIMENT setting K5LayerAudit={}", g_k5_layer_audit);
    logger::info("EXPERIMENT setting K5Reconciliation={}", g_k5_reconciliation);
    logger::info("EXPERIMENT setting SetupAudit={}", g_setup_audit);
    logger::info("EXPERIMENT setting TransitionStateProbe={}", g_transition_state_probe);
    logger::info("EXPERIMENT setting TransitionSubgraphProbe={}", g_transition_subgraph_probe);
    if (g_transition_parent_chain_probe)
        logger::info("EXPERIMENT setting TransitionParentChainProbe=true");
    if (g_clip_activate_watch)
        logger::info("EXPERIMENT setting ClipActivateWatch=true");
    if (g_idle_chain_probe)
        logger::info("EXPERIMENT setting IdleChainProbe=true");
    if (g_g6_ledger)
        logger::info("EXPERIMENT setting G6Ledger=true");
    if (g_domain_sync)
        logger::info("EXPERIMENT setting CandidateDomainSync=true");
    if (g_domain_dispatch)
        logger::info("EXPERIMENT setting CandidateDomainDispatch=true");
    if (g_world_phase_probe)
        logger::info("EXPERIMENT setting WorldPhaseProbe=true");
    if (g_source_world_equip_probe)
        logger::info("EXPERIMENT setting WorldEquipProbe=true");
}
PanelAnimationMode panel_animation_mode() { return g_panel_animation_mode; }
UnarmedIdle unarmed_idle_setting() { return g_unarmed_idle; }
bool show_ied_displays() { return g_show_ied_displays; }
bool g6_ledger_enabled() { return g_g6_ledger; }
bool domain_sync_enabled() { return g_domain_sync; }
bool domain_dispatch_enabled() { return g_domain_dispatch; }
bool world_phase_probe() { return g_world_phase_probe; }
bool source_world_equip_probe() { return g_source_world_equip_probe; }
bool detailed_animation_trace() { return g_detailed_animation_trace; }
bool behavior_graph_probe() { return g_behavior_graph_probe; }
bool observation_snapshot() { return g_observation_snapshot; }
bool clip_identity_census() { return g_clip_identity_census; }
bool equipment_state_dump() { return g_equipment_state_dump; }
bool k5_full_sample() { return g_k5_full_sample; }
bool k5_layer_audit() { return g_k5_layer_audit; }
bool k5_reconciliation() { return g_k5_reconciliation; }
bool setup_audit() { return g_setup_audit; }
bool transition_state_probe() { return g_transition_state_probe; }
bool transition_subgraph_probe() { return g_transition_subgraph_probe; }
bool transition_parent_chain_probe() { return g_transition_parent_chain_probe; }
bool clip_activate_watch() { return g_clip_activate_watch; }
bool panel_clip_projection_enabled() { return g_panel_clip_projection; }
bool native_query_probe() { return g_native_query_probe; }
bool native_query_resource_probe() { return g_native_query_resource_probe; }
bool native_query_matrix_probe() { return g_native_query_matrix_probe; }
bool native_query_prediction_gate_probe() { return g_native_query_prediction_gate_probe; }
bool native_query_prediction_probe() { return g_native_query_prediction_probe; }
bool native_query_world_ref_probe() { return g_native_query_world_ref_probe; }
bool native_query_generic_context_probe() { return g_native_query_generic_context_probe; }
int native_query_prediction_trials() { return g_native_query_prediction_trials; }
behavior_graph::panel_clip_projection::EquippedWriteMode panel_clip_projection_equipped()
{
    return g_panel_clip_projection_equipped;
}
behavior_graph::panel_clip_projection::PipelineShellMode panel_clip_projection_shell()
{
    return g_panel_clip_projection_shell;
}
behavior_graph::panel_clip_projection::CaptureModeGate panel_clip_projection_mode_gate()
{
    return g_panel_clip_projection_mode_gate;
}
bool idle_chain_probe() { return g_idle_chain_probe; }
behavior_graph::IndependentGraphMode independent_graph_setting() { return g_independent_graph; }
bool display_pose() { return g_display_pose; }
bool display_step() { return g_display_step; }
bool display_shadow() { return g_display_shadow; }
bool source_timeline() { return g_source_timeline_mode != behavior_graph::SourceTimelineMode::e_off; }
behavior_graph::SourceTimelineMode source_timeline_mode() { return g_source_timeline_mode; }
bool source_timeline_concurrent()
{
    return g_source_timeline_mode == behavior_graph::SourceTimelineMode::e_concurrent;
}
std::string const& source_timeline_graph() { return g_source_timeline_graph; }
bool source_pose_capture() { return g_source_pose_capture; }
bool source_transient_watch() { return g_source_transient_watch; }
bool source_node_trace() { return g_source_node_trace; }
bool source_variable_write_probe() { return g_source_variable_write_probe; }
bool source_child_sync_probe() { return g_source_child_sync_probe; }
bool candidate_clone_gate_probe() { return g_candidate_clone_gate_probe; }
bool candidate_variable_census() { return g_candidate_variable_census; }
bool candidate_input_probe() { return g_candidate_input_probe; }
std::string const& candidate_input_variable() { return g_candidate_input_variable; }
std::int32_t candidate_input_value() { return g_candidate_input_value; }
bool candidate_equip_prime() { return g_candidate_equip_prime; }
bool candidate_equip_prime_branch() { return g_candidate_equip_prime_branch; }
bool candidate_generation_entry() { return g_candidate_generation_entry; }
bool candidate_unequip_probe() { return g_candidate_unequip_probe; }
std::string const& candidate_unequip_event() { return g_candidate_unequip_event; }
bool oar_context_watch() { return g_oar_context_watch; }
bool sampling_liveness() { return g_sampling_liveness_mode != behavior_graph::ProbeLivenessMode::e_off; }
behavior_graph::ProbeLivenessMode sampling_liveness_mode() { return g_sampling_liveness_mode; }
}
PLUGIN_NAMESPACE_END
