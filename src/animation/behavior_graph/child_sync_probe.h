//
// Created by AmazingBuff on 2026/12/04.
//
#pragma once

#include <cstdint>

namespace RE
{
    class hkbBehaviorGraph;
}

PLUGIN_NAMESPACE_BEGIN
namespace animation::behavior_graph
{
    // v170: does the engine's parent->child variable sync reach weapequip inside the
    // projection's own three-update window?
    //
    // The projection writes the master graph's iRightHandType slot (var[35]). The equip
    // selector that picks Mac_Equip lives inside weapequip.hkx, whose own table has the same
    // name at var[12]. The two graphs share no explicit mapping in the hkx (the reference
    // generator carries only a behavior name), so the runtime must pair them by name and copy
    // the value across. Whether that copy happens before the selector reads var[12] is the one
    // thing no static read could settle.
    //
    // The hook sits on hkbBehaviorReferenceGenerator::UpdateSync (slot 0x19, RVA 0xACCE90) -
    // the routine that was observed loading [rcx+0x50] (the child graph pointer) and forwarding
    // into it. It records the parent slot, the child slot and both values at every sync, so a
    // run can show whether child var[12] already held 4 by the time the equip branch evaluated.
    //
    // Read-only: the hook compares and formats, never writes a graph, and forwards immediately.
    void install_child_sync_probe();

    [[nodiscard]] bool child_sync_probe_active();

    struct ChildSyncCounters
    {
        std::uint32_t syncs{ 0 };
        std::uint32_t named{ 0 };
        std::uint32_t dropped{ 0 };
    };
    [[nodiscard]] ChildSyncCounters child_sync_probe_counters();
    void reset_child_sync_probe_counters();

    // v172: read the child graph's own value for the watched words at a point the caller
    // chooses, instead of waiting for UpdateSync. The projection calls this immediately before
    // and after it dispatches WeapEquip, which answers the question the sync hook could not:
    // does the equip selector's own table already hold the value the projection wrote, or does
    // it still point at the source graph's array?
    //
    // `a_root` is the graph whose generator tree is walked to find the first
    // hkbBehaviorReferenceGenerator. Nothing is written and no reference is retained.
    void sample_child_values(RE::hkbBehaviorGraph const& a_root, const char* a_tag);

    // v177: the decisive read for "the projection writes one array, the selector reads another".
    //
    // v173/v174 sampled the child only before dispatch and after the first update, and both
    // instants found it unactivated (no value set at all), so they could not answer which array
    // the equip selector reads. This version reports all three candidate tables at one instant -
    // the private graph, the WeapEquip child graph, and the engine's source graph - together with
    // the raw array data pointers and the behavior-data identity. "Child shares the source array"
    // is then decided by pointer equality instead of inferred from cloneState.
    //
    // Read-only: compares and formats only, never writes a graph.
    void sample_input_tables(RE::hkbBehaviorGraph const& a_private, RE::hkbBehaviorGraph const& a_source,
        const char* a_tag);

    // v179: the clone gate census. Every consumer of a node's runtime instance tests
    // hkbNode::cloneState for kClone(2) first:
    //   0xAD64C1  cmpb $0x2,0x42(%rbx)   ; active-node builder picks clone vs template
    //   0xAB402A  cmpb $0x2,0x42(%rdx)   ; clone lookup returns the input node when not kClone
    //   0xACCE90  cmp byte [rax+42h],2   ; UpdateSync skips the copy when not kClone
    //   0xAB4261  movzbl 0x42 / sub 2 / cmp 1 ; 60079 frees only {kClone,kShareable}
    // A kDefault(0) node therefore never gets an instance, a value table, or a sync.
    //
    // This reports the distribution across the whole active set: how many entries carry each
    // cloneState and how many have nodeClone == nodeTemplate. One line, no per-node spam, so a
    // run can tell "the equip reference is special" from "the private graph never clones".
    //
    // With a_rewrite_index >= 0 and a_rewrite_state >= 0 the entry's cloneState byte is replaced
    // for the caller's next activation attempt and restored before this function returns, so the
    // experiment cannot outlive the call. The caller decides whether to run it at all.
    struct CloneGateCensus
    {
        std::int32_t total{ 0 };
        std::int32_t shared_instance{ 0 };  // nodeClone == nodeTemplate
        std::int32_t distinct_clone{ 0 };   // nodeClone != nodeTemplate: a separate object exists
        std::int32_t clone_null{ 0 };       // nodeClone == nullptr
        // Both sides are counted: the running instance is nodeClone, but the engine decides via
        // nodeTemplate's byte. v179 only read nodeTemplate, which cannot tell "the tree clones but
        // the template stays kTemplate" from "the tree never clones".
        std::int32_t template_states[4]{ 0, 0, 0, 0 };
        std::int32_t clone_states[4]{ 0, 0, 0, 0 };
        std::int32_t rewritten{ -1 };  // index actually rewritten, or -1
    };

    void census_clone_gate(RE::hkbBehaviorGraph const& a_private, RE::hkbBehaviorGraph const& a_source,
        const char* a_tag, std::int32_t a_rewrite_index = -1, std::int32_t a_rewrite_state = -1);

    // v181: the controlled comparison. Every behavior-reference generator in the private graph's
    // active set is listed with the child graph it resolves to and whether that child owns a value
    // table. WeapEquipBFR's child reports none; if MT_BehaviorBFR's child reports words, the
    // difference is in how each file got loaded, not in the BFR mechanism itself.
    //
    // Read-only: names, pointers and counts only.
    void log_reference_children(RE::hkbBehaviorGraph const& a_graph, const char* a_tag);

    // v183: which object the variable binding actually reads.
    //
    // 0xAE5080 applies a binding through nodeInfo->nodeClone (+0x58) as an hkbBehaviorGraph:
    // it returns early unless nodeClone->+0x88 (data) is non-null, then reads
    // nodeClone->+0xD8 (variableValueSet). The BFR's own +0x50 child is a different pointer, so
    // measuring the child (v181) does not answer what the selector sees. This prints the whole
    // chain for one named node in both the private and the source graph.
    //
    // Read-only; the clone pointer is only dereferenced after its vtable proves it is a graph.
    void log_selector_addressing(RE::hkbBehaviorGraph const& a_private, RE::hkbBehaviorGraph const& a_source,
        char const* a_name, char const* a_tag);

    // v185: which value table the binding actually reads at update time.
    //
    // 0xAE5080 was re-read with its real argument roles: rcx is the bindable, rdx is the
    // hkbContext, so its prologue is
    //   140ae50ac  mov (%rdx),%rbx          ; rbx = context->character
    //   140ae50b6  mov 0x58(%rbx),%r14      ; r14 = character->behaviorGraph  (hkbCharacter +0x58)
    //   140ae50ba  cmp %rdi,0x88(%r14)      ; graph->data must be non-null
    //   140ae50c1  je  skip                 ; otherwise the binding is dropped
    //   140ae50cb  mov 0xd8(%r14),%rax      ; graph->variableValueSet = the table read
    // So a binding reads the table of context->character->behaviorGraph, not the node's own
    // graph and not the BFR child. This reports that object beside the two graphs the projection
    // already tracks, so "which table did the selector see" becomes a pointer comparison.
    void log_context_table(RE::hkbContext const& a_context, RE::hkbBehaviorGraph const& a_private,
        RE::hkbBehaviorGraph const& a_source, char const* a_tag);

    // v186: whether the selector's binding is actually attached and is a get.
    //
    // v185 settled the table question: context->character->behaviorGraph is the private graph,
    // its word array is present, and iRightHandType reads 4. So the binding channel is right and
    // the value is right, yet the member stays 0. The remaining link is the bindable itself:
    // hkbBindable::variableBindingSet (+0x10) must be non-null, must carry a binding for
    // var[12], and that binding's bindingMode must be kGet (0) for the value to flow into
    // selectedGeneratorIndex.
    //
    // Read-only: counts, indices and modes only; nothing is written.
    void log_selector_binding(RE::hkbBehaviorGraph const& a_graph, char const* a_name, char const* a_tag);

    // v187: the world-side answer.
    //
    // Every probe so far measured the projection. The one fact still missing is which selector
    // the running world graph actually drives when the player equips: v184 showed
    // WeapRightReplace_ForceEquipMSG (var[12] -> index 4 = Mac_Equip) is absent from both active
    // sets, and MacEquipMSG turned out to be driven by iLeftHandType (var[13]), so it cannot
    // select the mace at all. This walks the world graph's active set and prints every manual
    // selector with its bound variable and current member value, which names the real path.
    //
    // Read-only.
    void log_world_selectors(RE::hkbBehaviorGraph const& a_graph, char const* a_actor_tag);
}
PLUGIN_NAMESPACE_END
