#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/behavior_graph/b3b4_policy.h"
#include "animation/behavior_graph/probe_liveness_policy.h"

#ifdef _WIN32
#include <Windows.h>
#endif
#include <array>
#include <cassert>
#include <cmath>
#include <cstring>
#include <limits>
#include <vector>

#ifdef NDEBUG
#error This test requires assertions.
#endif

using namespace test_plugin::animation::behavior_graph;

namespace
{
    constexpr float kEpsilon = 1.0e-6f;

    bool nearly_equal(float a_left, float a_right, float a_epsilon = kEpsilon)
    {
        return std::fabs(a_left - a_right) <= a_epsilon;
    }

    void mix_matches_endpoints_and_midpoint()
    {
        ProbeVec4 const a{ 1.0f, 2.0f, 3.0f, 0.0f };
        ProbeVec4 const b{ 5.0f, 6.0f, 7.0f, 0.0f };
        ProbeVec4 const at_zero = probe_mix_trans(a, b, 0.0f);
        assert(nearly_equal(at_zero.x, 1.0f) && nearly_equal(at_zero.y, 2.0f) && nearly_equal(at_zero.z, 3.0f));
        ProbeVec4 const at_one = probe_mix_trans(a, b, 1.0f);
        assert(nearly_equal(at_one.x, 5.0f) && nearly_equal(at_one.y, 6.0f) && nearly_equal(at_one.z, 7.0f));
        ProbeVec4 const half = probe_mix_trans(a, b, 0.5f);
        assert(nearly_equal(half.x, 3.0f) && nearly_equal(half.y, 4.0f) && nearly_equal(half.z, 5.0f));
    }

    void rot_mix_normalises_and_handles_sign()
    {
        // Two unit quaternions with a positive dot: the nlerp result must stay unit length.
        ProbeVec4 const a{ 1.0f, 0.0f, 0.0f, 0.0f };
        ProbeVec4 const b{ 0.0f, 1.0f, 0.0f, 0.0f };
        ProbeVec4 const mixed = probe_mix_rot(a, b, 0.5f);
        float const length = std::sqrt(probe_dot4(mixed, mixed));
        assert(nearly_equal(length, 1.0f, 2.0e-6f));

        // Negative dot: B is negated first, so the same pair must land on the same direction as A.
        ProbeVec4 const opposite{ -1.0f, 0.0f, 0.0f, 0.0f };
        ProbeVec4 const corrected = probe_mix_rot(a, opposite, 0.5f);
        assert(nearly_equal(corrected.x, 1.0f, 2.0e-6f));
        assert(nearly_equal(corrected.y, 0.0f) && nearly_equal(corrected.z, 0.0f) && nearly_equal(corrected.w, 0.0f));

        // Zero-length convention: 64112 writes the zero vector when the mixed length is zero.
        ProbeVec4 const zero{ 0.0f, 0.0f, 0.0f, 0.0f };
        ProbeVec4 const degenerate = probe_mix_rot(zero, zero, 0.5f);
        assert(degenerate.x == 0.0f && degenerate.y == 0.0f && degenerate.z == 0.0f
            && degenerate.w == 0.0f);
    }

    void tolerance_passes_when_either_bound_holds()
    {
        // Absolute bound: within 2e-6 always passes regardless of magnitude.
        assert(probe_mix_delta(1.0f, 1.0f + 1.0e-6f) == 0.0f);
        assert(probe_mix_delta(0.0001f, 0.0001f + 1.0e-6f) == 0.0f);
        // Relative bound: 1e-5 of the magnitude, which is what the v82 samples needed
        // (3.2e-6 on 0.074, 7.6e-6 on a near-zero component pass via the absolute bound).
        assert(probe_mix_delta(0.5f, 0.5f + 3.0e-6f) == 0.0f);      // rel 6e-6 < 1e-5
        // ...but 3.2e-6 on 0.074 is relative 4.3e-5, which exceeds BOTH bounds and must still be
        // reported: the v82 samples are failures by the pre-registered criterion, not noise to
        // absorb by widening it.
        assert(probe_mix_delta(0.074f, 0.074f + 3.2e-6f) > 0.0f);
        // A genuine writer must still be caught: 1% of a component is far outside both bounds.
        assert(probe_mix_delta(0.5f, 0.505f) > 0.0f);
        assert(probe_mix_delta(2.0f, 2.02f) > 0.0f);
        // Large components stay covered by the relative bound only.
        assert(probe_mix_delta(200.0f, 200.0f + 1.5e-3f) == 0.0f);
        assert(probe_mix_delta(200.0f, 200.0f + 3.0e-3f) > 0.0f);
    }

    void tally_counts_failures_and_keeps_four_samples()
    {
        ProbeMixTally tally{};
        tally.add_frame(116);
        assert(tally.frames == 1 && tally.tracks == 116);
        for (std::uint32_t i = 0; i < 6; ++i)
            assert(!tally.add_component(i, 0, 1.0f, 1.0f + 0.001f * static_cast<float>(i + 1)));
        assert(tally.failed == 6);
        assert(tally.sample_count == ProbeMixTally::Max_Samples);
        assert(tally.max_delta >= 0.006f - 1.0e-6f);
        assert(!tally.clean());
        // A passing component does not touch the counters.
        ProbeMixTally const clean_before = tally;
        (void)clean_before;
        assert(tally.add_component(7, 1, 2.0f, 2.0f));
        assert(tally.failed == 6);
        tally.reset();
        assert(tally.frames == 0 && tally.tracks == 0 && tally.failed == 0 && tally.sample_count == 0);
        assert(tally.clean());
    }

    void non_finite_is_a_failure()
    {
        ProbeMixTally tally{};
        assert(!tally.add_component(0, 0, std::numeric_limits<float>::quiet_NaN(), 1.0f));
        assert(tally.non_finite);
        assert(!tally.clean());
    }

    // ---- per-track comparison against a hand-built track --------------------------------

    struct Track
    {
        std::array<std::byte, 0x30> bytes{};

        void set_trans(float a_x, float a_y, float a_z)
        {
            std::memcpy(bytes.data() + 0x00, &a_x, sizeof(a_x));
            std::memcpy(bytes.data() + 0x04, &a_y, sizeof(a_y));
            std::memcpy(bytes.data() + 0x08, &a_z, sizeof(a_z));
        }

        void set_rot(float a_x, float a_y, float a_z, float a_w)
        {
            std::memcpy(bytes.data() + 0x10, &a_x, sizeof(a_x));
            std::memcpy(bytes.data() + 0x14, &a_y, sizeof(a_y));
            std::memcpy(bytes.data() + 0x18, &a_z, sizeof(a_z));
            std::memcpy(bytes.data() + 0x1c, &a_w, sizeof(a_w));
        }
    };

    void compare_track_accepts_the_explicit_identity()
    {
        // Values derived by hand from the 64112 formula with w = 0.25:
        //   trans = (1-0.25)*(1,2,3) + 0.25*(5,6,7)          = (2, 3, 4)
        //   rot   = normalize(0.75*(1,0,0,0) + 0.25*(0,1,0,0)) = (0.948683, 0.316228, 0, 0)
        Track slot1{};
        Track slot0{};
        Track pose{};
        slot1.set_trans(1.0f, 2.0f, 3.0f);
        slot0.set_trans(5.0f, 6.0f, 7.0f);
        slot1.set_rot(1.0f, 0.0f, 0.0f, 0.0f);
        slot0.set_rot(0.0f, 1.0f, 0.0f, 0.0f);
        pose.set_trans(2.0f, 3.0f, 4.0f);
        pose.set_rot(0.94868326f, 0.31622776f, 0.0f, 0.0f);

        ProbeMixTally clean{};
        assert(probe_compare_track(pose.bytes.data(), slot1.bytes.data(), slot0.bytes.data(), 0.25f, 0,
            clean) == 0);
        assert(clean.clean());

        // Corrupt rotation w only: exactly one component fails, on channel 7.
        pose.set_rot(0.94868326f, 0.31622776f, 0.0f, 0.01f);
        ProbeMixTally dirty{};
        std::uint32_t const failed = probe_compare_track(pose.bytes.data(), slot1.bytes.data(),
            slot0.bytes.data(), 0.25f, 0, dirty);
        assert(failed == 1);
        assert(dirty.failed == 1);
        assert(dirty.sample_count == 1);
        assert(dirty.samples[0].track == 0);
        assert(dirty.samples[0].channel == 7);

        // Corrupt one translation component: exactly one failure, on channel 1.
        Track pose_x{};
        pose_x.set_trans(2.0f, 3.5f, 4.0f);
        pose_x.set_rot(0.94868326f, 0.31622776f, 0.0f, 0.0f);
        ProbeMixTally trans_dirty{};
        assert(probe_compare_track(pose_x.bytes.data(), slot1.bytes.data(), slot0.bytes.data(), 0.25f, 0,
            trans_dirty) == 1);
        assert(trans_dirty.samples[0].channel == 1);
    }
    void track_count_only_caps_by_participating_slots()
    {
        // Fallback (w = 1): slot1 is inactive, so its zero count must not force n to zero. The v73
        // run read slot0=116, slot1=0, w=1.0 on all 276 frames and therefore compared nothing.
        assert(probe_mix_track_count(116, 1.0f, 116, 0) == 116);
        // w = 0: slot0 is inactive and slot1 caps instead.
        assert(probe_mix_track_count(116, 0.0f, 0, 116) == 116);
        // A genuine two-slot blend is capped by both slots.
        assert(probe_mix_track_count(116, 0.5f, 116, 0) == 0);
        assert(probe_mix_track_count(116, 0.5f, 50, 116) == 50);
        // The clamped count still caps when the slots are larger.
        assert(probe_mix_track_count(50, 0.5f, 116, 116) == 50);
        // Branch classification: only a strict interior weight blends two slots.
        assert(probe_mix_mode(1.0f) == ProbeMixMode::e_fallback);
        assert(probe_mix_mode(0.0f) == ProbeMixMode::e_fallback);
        assert(probe_mix_mode(0.5f) == ProbeMixMode::e_main);
    }
    void failure_attribution_prefers_the_matching_slot()
    {
        ProbeMixTally tally{};
        tally.classify_failure(5.0f, 5.0f, 1.0f);   // actual equals slot0
        assert(tally.near_slot0 == 1 && tally.near_slot1 == 0 && tally.near_neither == 0);
        tally.classify_failure(1.0f, 5.0f, 1.0f);   // actual equals slot1
        assert(tally.near_slot1 == 1);
        tally.classify_failure(3.0f, 5.0f, 1.0f);   // closer to neither
        assert(tally.near_neither == 1);
        tally.reset();
        assert(tally.near_slot0 == 0 && tally.near_slot1 == 0 && tally.near_neither == 0);
        assert(tally.fail_frames == 0 && tally.fail_frames_ik == 0 && tally.ik_ready_frames == 0);
    }
    void real_ik_gate_requires_all_four_conditions()
    {
        assert(probe_ik_gate_open(116, 1, 1, true));
        assert(!probe_ik_gate_open(0, 1, 1, true));
        assert(!probe_ik_gate_open(116, 0, 1, true));
        assert(!probe_ik_gate_open(116, 1, 0, true));
        assert(!probe_ik_gate_open(116, 1, 1, false));
        // The payload-overwrite gate used by v75/v76 is a different object entirely; the four
        // inputs above are the ones 63581 actually reads before calling 58423.
        assert(!probe_ik_gate_open(116, 0, 1, true));
    }
    void foot_related_bone_names_are_matched_case_insensitively()
    {
        assert(probe_bone_is_foot_related("NPC L Foot [LFoot]"));
        assert(probe_bone_is_foot_related("NPC R Calf [RClf]"));
        assert(probe_bone_is_foot_related("Thigh"));
        assert(probe_bone_is_foot_related("toe"));
        assert(probe_bone_is_foot_related("NPC L Leg [LLeg]"));
        assert(!probe_bone_is_foot_related("NPC Head [Head]"));
        assert(!probe_bone_is_foot_related("NPC L Hand [LHnd]"));
        assert(!probe_bone_is_foot_related("Weapon"));
        assert(!probe_bone_is_foot_related(""));
        assert(!probe_bone_is_foot_related(nullptr));
    }

    void bone_attribution_splits_foot_cloth_and_unexplained()
    {
        char const* names[] = { "NPC L Foot [LFoot]", "SkirtRBone01", "NPC L Hand [LHnd]" };
        ProbeMixTally tally{};
        tally.classify_bone(0, names, 3);   // foot chain
        assert(tally.fail_foot == 1 && tally.fail_cloth == 0 && tally.fail_unexplained == 0);
        tally.classify_bone(1, names, 3);   // cloth chain: known post-process, not refuting
        assert(tally.fail_cloth == 1 && tally.fail_unexplained == 0);
        tally.classify_bone(2, names, 3);   // hand: refuting
        assert(tally.fail_unexplained == 1);
        assert(tally.unexplained_bone_count == 1);
        assert(std::strcmp(tally.unexplained_bones[0].name.data(), "NPC L Hand [LHnd]") == 0);
        assert(tally.unexplained_bones[0].count == 1);
        // The same unexplained bone aggregates instead of taking a second slot.
        tally.classify_bone(2, names, 3);
        assert(tally.fail_unexplained == 2);
        assert(tally.unexplained_bone_count == 1);
        assert(tally.unexplained_bones[0].count == 2);
        // An out-of-range track has no name and takes no slot.
        tally.classify_bone(9, names, 3);
        assert(tally.fail_unexplained == 3);
        assert(tally.unexplained_bone_count == 1);
        tally.reset();
        assert(tally.fail_foot == 0 && tally.fail_cloth == 0 && tally.fail_unexplained == 0);
        assert(tally.unexplained_bone_count == 0);
    }
    void slot_view_rejects_missing_or_implausible_pointers()
    {
        assert(!probe_slot_view(nullptr, Probe_Mix_Slot0_Container_Offset).valid);
        alignas(void*) std::array<std::byte, Probe_Mix_Slot0_Container_Offset + sizeof(void*)> graph{};
        assert(!probe_slot_view(graph.data(), Probe_Mix_Slot0_Container_Offset).valid);
        // A container pointer to a slot whose track offset points into its own storage.
        constexpr std::int32_t gate = 3;
        constexpr std::uint16_t count = 7;
        constexpr std::int16_t track_offset = 0x40;
        alignas(16) std::array<std::byte, track_offset + count * Probe_Mix_Track_Stride> slot{};
        std::memcpy(slot.data() + 4, &gate, sizeof(gate));
        std::memcpy(slot.data() + 0x32, &count, sizeof(count));
        std::memcpy(slot.data() + 0x34, &track_offset, sizeof(track_offset));
        void const* slot_ptr = slot.data();
        void const* container = &slot_ptr;
        std::memcpy(graph.data() + Probe_Mix_Slot0_Container_Offset, &container, sizeof(container));
        ProbeSlotView const view = probe_slot_view(graph.data(), Probe_Mix_Slot0_Container_Offset);
        assert(view.valid);
        assert(view.count == 7);
        assert(view.tracks == slot.data() + 0x40);
    }
}

namespace
{
    constexpr std::size_t kTracks = 4;

    struct alignas(16) OutBlock
    {
        // Word +0x32 count, word +0x34 signed track offset; dword +4 is the >2 gate.
        std::array<std::byte, 0x40> head{};
        std::array<std::byte, kTracks * 0x30> tracks{};

        OutBlock()
        {
            std::int32_t const gate = 3;
            std::uint16_t const count = kTracks;
            std::int16_t const offset = static_cast<std::int16_t>(0x40);
            std::memcpy(head.data() + 4, &gate, sizeof(gate));
            std::memcpy(head.data() + 0x32, &count, sizeof(count));
            std::memcpy(head.data() + 0x34, &offset, sizeof(offset));
        }

    };
    static_assert(offsetof(OutBlock, tracks) == 0x40);

    void in_flight_pairs_entry_and_return_by_thread()
    {
        ProbeFootikInFlight ledger;
        ProbeFootikInFlight::Entry entry{};
        entry.out = reinterpret_cast<void const*>(0x1000);
        entry.tracks = kTracks;
        entry.tsc = 1;
        assert(ledger.on_entry(11, entry) == ProbeFootikInFlight::Outcome::e_stored);
        assert(ledger.in_flight() == 1);
        ProbeFootikInFlight::Entry out{};
        assert(!ledger.on_return(99, out));
        assert(ledger.on_return(11, out));
        assert(out.out == entry.out && out.tracks == kTracks);
        assert(ledger.in_flight() == 0);
        // Re-entry overwrites and counts.
        (void)ledger.on_entry(11, entry);
        assert(ledger.on_entry(11, entry) == ProbeFootikInFlight::Outcome::e_overwritten);
        assert(ledger.overwritten() == 1);
        ledger.reset();
        assert(ledger.in_flight() == 0 && ledger.overwritten() == 0);
    }

    void out_block_reader_maps_tracks_and_honours_the_gate()
    {
        OutBlock block;
        for (std::uint32_t i = 0; i < kTracks; ++i)
        {
            for (std::uint32_t c = 0; c < 3; ++c)
            {
                float const v = 0.1f + static_cast<float>(i) + c * 0.01f;
                std::memcpy(block.tracks.data() + i * 0x30 + c * sizeof(float), &v, sizeof(v));
            }
            for (std::uint32_t c = 0; c < 4; ++c)
            {
                float const v = 1.0f + static_cast<float>(i) + c * 0.01f;
                std::memcpy(block.tracks.data() + i * 0x30 + sizeof(ProbeVec4) + c * sizeof(float),
                    &v, sizeof(v));
            }
        }
        std::array<ProbeVec4, kTracks * 2> snap{};
        std::uint16_t count = 0;
        void const* slot_ptr = block.head.data();
        assert(probe_read_footik_out(&slot_ptr, snap.data(), kTracks, count));
        assert(count == kTracks);
        assert(snap[0].x == 0.1f);
        // snap layout: [track*2] = trans, [track*2+1] = rot. snap[1] is track 0's rot,
        // snap[3] is track 1's rot; track 1's trans lives in snap[2].
        assert(snap[2].z == 0.1f + 1.0f + 0.02f);
        assert(snap[3].w == 1.0f + 1.0f + 0.03f);
        // A closed gate (count<=2) reports zero tracks without failing.
        std::memcpy(block.head.data() + 4, "\002", 1);
        std::memcpy(block.head.data() + 5, "\0", 1);
        std::memcpy(block.head.data() + 6, "\0", 1);
        std::memcpy(block.head.data() + 7, "\0", 1);
        void const* slot_ptr2 = block.head.data();
        assert(probe_read_footik_out(&slot_ptr2, snap.data(), kTracks, count));
        assert(count == 0);
    }

    void rewrite_comparison_finds_a_single_changed_component()
    {
        std::array<ProbeVec4, kTracks * 2> a{};
        std::array<ProbeVec4, kTracks * 2> b{};
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            a[i] = { 1.0f, 2.0f, 3.0f, 4.0f };
            b[i] = a[i];
        }
        // One component beyond both bounds: 1% of 2.0 is 0.02.
        b[3].y = 2.02f;
        std::uint32_t rewritten = 0;
        float worst = 0.0f;
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            float const ea[4] = { a[i].x, a[i].y, a[i].z, a[i].w };
            float const eb[4] = { b[i].x, b[i].y, b[i].z, b[i].w };
            for (std::uint8_t c = 0; c < 4; ++c)
            {
                float const delta = probe_mix_delta(ea[c], eb[c]);
                if (delta != 0.0f)
                {
                    ++rewritten;
                    if (delta > worst)
                        worst = delta;
                }
            }
        }
        assert(rewritten == 1);
        // 0.5f + 0.015f quantises, so compare with the same tolerance shape as the product.
        assert(worst > 0.019f && worst < 0.021f);
    }
}

namespace
{
    void fill(ProbeVec4* a_tracks, float a_seed)
    {
        for (std::size_t i = 0; i < kTracks * 2; ++i)
        {
            float const value = a_seed + static_cast<float>(i) * 0.01f;
            a_tracks[i] = { value, value + 0.1f, value + 0.2f, value + 0.3f };
        }
    }

    void ledger_stores_one_return_per_thread_and_matches_behavior()
    {
        ProbeB3B4Ledger ledger;
        std::array<ProbeVec4, kTracks * 2> snap{};
        fill(snap.data(), 1.0f);
        void const* const out = reinterpret_cast<void const*>(0x1000);
        void const* const graph = reinterpret_cast<void const*>(0x2000);
        assert(ledger.on_return(7, out, graph, kTracks, snap.data())
            == ProbeB3B4Ledger::Outcome::e_stored);
        assert(ledger.match(7, graph) != nullptr);
        assert(ledger.match(7, reinterpret_cast<void const*>(0x3000)) == nullptr);
        assert(ledger.match(8, graph) == nullptr);
        // A second return on the same thread overwrites and counts.
        assert(ledger.on_return(7, out, graph, kTracks, snap.data())
            == ProbeB3B4Ledger::Outcome::e_overwritten);
        ledger.reset();
        assert(ledger.match(7, graph) == nullptr);
        assert(ledger.overwritten() == 0);
    }

    void tally_splits_phases_and_keeps_samples()
    {
        ProbeB3B4Tally tally;
        std::array<ProbeVec4, kTracks * 2> expected{};
        std::array<ProbeVec4, kTracks * 2> actual{};
        fill(expected.data(), 1.0f);
        fill(actual.data(), 1.0f);
        assert(tally.compare(0, kTracks, expected.data(), 2, actual.data(), 2) == 0);
        assert(tally.b3_checked == 1 && tally.b3_equal == 1 && tally.b3_failed == 0);
        assert(tally.b4_checked == 0);
        // One component beyond both bounds: vec 1's y is 1.11, so 2.02 is a 0.91 drift.
        actual[1].y = 2.02f;
        assert(tally.compare(1, kTracks, expected.data(), 2, actual.data(), 2) == 1);
        assert(tally.b4_checked == 1 && tally.b4_failed == 1);
        assert(tally.sample_count == 1);
        assert(tally.samples[0].track == 0 && tally.samples[0].channel == Probe_Mix_Channel_Rot_X + 1);
        assert(tally.b4_max_delta > 0.90f && tally.b4_max_delta < 0.92f);
        tally.reset();
        assert(tally.b3_checked == 0 && tally.b4_checked == 0 && tally.sample_count == 0);
    }

    void tally_flags_non_finite()
    {
        ProbeB3B4Tally tally;
        std::array<ProbeVec4, 2> expected{};
        std::array<ProbeVec4, 2> actual{};
        // fill() writes kTracks*2 entries; these two-entry arrays are filled manually so the
        // compare below reads exactly what was written, never past the end.
        for (std::size_t i = 0; i < expected.size(); ++i)
        {
            float const v = 1.0f + static_cast<float>(i) * 0.01f;
            expected[i] = { v, v + 0.1f, v + 0.2f, v + 0.3f };
            actual[i] = expected[i];
        }
        actual[0].z = std::numeric_limits<float>::quiet_NaN();
        (void)tally.compare(0, 1, expected.data(), 2, actual.data(), 2);
        assert(tally.non_finite);
        assert(tally.b3_failed == 1);
    }

    // v97c regression: poseLocal is hkQsTransform (translation, rotation, scale per track) while
    // the 58423 out snapshot stores only translation and rotation. Comparing pose at stride 2 read
    // the previous track's scale (1,1,1), producing the systematic 0/1 sample pattern.
    void pose_stride_three_matches_two_vec4_snapshot()
    {
        std::array<ProbeVec4, kTracks * 2> snapshot{};
        std::array<ProbeVec4, kTracks * 3> pose{};
        for (std::uint32_t t = 0; t < kTracks; ++t)
        {
            ProbeVec4 const trans{ static_cast<float>(t), 0.0f, 0.0f, 0.0f };
            ProbeVec4 const rot{ 0.0f, 0.0f, 0.0f, 1.0f };
            snapshot[t * 2] = trans;
            snapshot[t * 2 + 1] = rot;
            pose[t * 3] = trans;
            pose[t * 3 + 1] = rot;
            pose[t * 3 + 2] = { 1.0f, 1.0f, 1.0f, 0.0f };  // scale: must be ignored
        }
        ProbeB3B4Tally tally;
        assert(tally.compare(1, kTracks, snapshot.data(), 2, pose.data(), 3) == 0);
        assert(tally.b4_checked == 1 && tally.b4_equal == 1 && tally.b4_failed == 0);
        // The old stride-2 read of the same pose fails on every track after the first.
        ProbeB3B4Tally wrong;
        assert(wrong.compare(1, kTracks, snapshot.data(), 2, pose.data(), 2) != 0);
        assert(wrong.b4_failed == 1);
    }

    void context_behavior_reads_plus_8()
    {
        alignas(16) std::array<std::byte, 0x50> ctx{};
        void const* const graph = reinterpret_cast<void const*>(0x40000);
        std::memcpy(ctx.data() + 0x00, &graph, sizeof(graph));
        assert(probe_b3b4_context_character(ctx.data()) == graph);
        assert(probe_b3b4_context_character(nullptr) == nullptr);
        // An implausible character pointer is reported absent, never dereferenced.
        void const* const bad = reinterpret_cast<void const*>(0x20);
        std::memcpy(ctx.data() + 0x00, &bad, sizeof(bad));
        assert(probe_b3b4_context_character(ctx.data()) == nullptr);
    }

#ifdef _WIN32
    void* g_thunk[4] = { nullptr, nullptr, nullptr, nullptr };

    void footik_recorder(void* a, void* b, void* c, std::uint32_t d) noexcept
    {
        g_thunk[0] = a;
        g_thunk[1] = b;
        g_thunk[2] = c;
        g_thunk[3] = reinterpret_cast<void*>(static_cast<std::uintptr_t>(d));
    }

    // The v97/v97a runs never reached B3/B4 because 58423's entry thunk forwarded only rcx and
    // the return address, so `a_ctx` was garbage. Execute the production bytes to prove all four
    // original argument slots reach the recorder before ever deploying again.
    void footik_thunk_forwards_four_arguments()
    {
        auto* const ret = static_cast<std::uint8_t*>(
            VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        assert(ret != nullptr);
        *ret = 0xC3;
        FlushInstructionCache(GetCurrentProcess(), ret, 1);
        auto* const code = static_cast<std::uint8_t*>(
            VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
        assert(code != nullptr);
        (void)encode_detour_footik_thunk(code, reinterpret_cast<std::uintptr_t>(&footik_recorder),
            reinterpret_cast<std::uintptr_t>(ret));
        FlushInstructionCache(GetCurrentProcess(), code, 4096);
        using quad_fn = void (*)(void*, void*, void*, std::uint32_t);
        void* const driver = reinterpret_cast<void*>(0x11110000);
        void* const ctx = reinterpret_cast<void*>(0x22220000);
        void* const out = reinterpret_cast<void*>(0x33330000);
        reinterpret_cast<quad_fn>(code)(driver, ctx, out, 7);
        assert(g_thunk[0] == driver);
        assert(g_thunk[1] == ctx);
        assert(g_thunk[2] == out);
        assert(g_thunk[3] == reinterpret_cast<void*>(7));
        (void)VirtualFree(code, 0, MEM_RELEASE);
        (void)VirtualFree(ret, 0, MEM_RELEASE);
    }
#endif
}

int main()
{
    mix_matches_endpoints_and_midpoint();
    rot_mix_normalises_and_handles_sign();
    tolerance_passes_when_either_bound_holds();
    tally_counts_failures_and_keeps_four_samples();
    non_finite_is_a_failure();
    compare_track_accepts_the_explicit_identity();
    track_count_only_caps_by_participating_slots();
    failure_attribution_prefers_the_matching_slot();
    real_ik_gate_requires_all_four_conditions();
    foot_related_bone_names_are_matched_case_insensitively();
    bone_attribution_splits_foot_cloth_and_unexplained();
    slot_view_rejects_missing_or_implausible_pointers();
    in_flight_pairs_entry_and_return_by_thread();
    out_block_reader_maps_tracks_and_honours_the_gate();
    rewrite_comparison_finds_a_single_changed_component();
    ledger_stores_one_return_per_thread_and_matches_behavior();
    tally_splits_phases_and_keeps_samples();
    tally_flags_non_finite();
    pose_stride_three_matches_two_vec4_snapshot();
    context_behavior_reads_plus_8();
#ifdef _WIN32
    footik_thunk_forwards_four_arguments();
#endif
}
