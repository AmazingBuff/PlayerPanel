//
// Created by AmazingBuff on 2026/10/22.
//
#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/mapping_report.h"
#include "animation/track_mapping.h"
#include "animation/oar/base_animation_cache.h"

#include <cassert>
#include <iostream>
#include <vector>

void accepted_alias_changes_publish_and_identical_loops_coalesce()
{
    test_plugin::animation::MappingPublication publication;
    test_plugin::animation::AcceptedMapping accepted{
        "Animations\\TOR_Idle.hkx", "pack-a\\idle.hkx", "deduplicated\\idle.hkx", 10, 40000, 40000, 0, 1, true
    };
    assert(publication.accept(1, accepted));
    assert(!publication.accept(1, accepted));
    accepted.logical = "pack-b\\idle.hkx";
    accepted.variant_position = 1;
    assert(publication.accept(1, accepted));
    assert(!publication.accept(1, accepted));
    assert(publication.accept(2, accepted));
}

void indexed_binding_lookup_reads_only_the_selected_name()
{
    std::vector<std::string> names(50000);
    names[40000] = "OpenAnimationReplacer\\torch\\idle.hkx";
    std::size_t reads = 0;
    const std::string bound = test_plugin::oar::BaseAnimationCache::binding_name(names.size(), 40000, [&](std::size_t index)
    {
        ++reads;
        assert(index == 40000);
        return std::string_view(names[index]);
    });
    assert(bound == names[40000] && reads == 1);
}

void oversized_tracks_require_an_explicit_mapping()
{
    using test_plugin::resolve_animation_tracks;
    const auto compact = resolve_animation_tracks({}, 99, 116);
    assert(compact.size() == 99 && compact.back().track == 98 && compact.back().bone == 98);
    assert(resolve_animation_tracks({}, 116, 116).size() == 116);
    assert(resolve_animation_tracks({}, 242, 116).empty());
    assert(resolve_animation_tracks({}, 156, 116).empty());

    std::vector<std::int16_t> table(242, -1);
    table[1] = 2;
    table[241] = 38;
    const auto indexed = resolve_animation_tracks(table, 242, 116);
    assert(indexed.size() == 2 && indexed[0].track == 1 && indexed[0].bone == 2 &&
        indexed[1].track == 241 && indexed[1].bone == 38);
}

void scale_section_overflow_salvages_the_transform_prefix()
{
    using test_plugin::resolve_unmapped_overflow_tracks;
    using test_plugin::TrackComponentMask;
    const auto dynamic = std::uint8_t{ 0xF0 };
    const auto scale_only = TrackComponentMask{ 0, 0, dynamic };

    // The measured Gunslicer shapes: 97 leading transform tracks, then the per-component scale
    // section (bow 242 total, axe 156 total) against a 116-bone skeleton.
    std::vector<TrackComponentMask> bow(97, TrackComponentMask{ 0, dynamic, 0 });
    bow.insert(bow.end(), 145, scale_only);
    const auto salvaged_bow = resolve_unmapped_overflow_tracks(bow, 116);
    assert(salvaged_bow && salvaged_bow->size() == 97);
    assert(salvaged_bow->front().track == 0 && salvaged_bow->front().bone == 0);
    assert(salvaged_bow->back().track == 96 && salvaged_bow->back().bone == 96);

    std::vector<TrackComponentMask> axe(97, TrackComponentMask{ 0, dynamic, 0 });
    axe.insert(axe.end(), 59, scale_only);
    assert(resolve_unmapped_overflow_tracks(axe, 116)->size() == 97);

    // A transform track past the skeleton (or a hole in the prefix) is an unknown layout:
    // keep the caller's unmapped-track-overflow fallback instead of guessing.
    std::vector<TrackComponentMask> past_bones(117, TrackComponentMask{ 0, dynamic, 0 });
    assert(!resolve_unmapped_overflow_tracks(past_bones, 116));
    std::vector<TrackComponentMask> hole = bow;
    hole[150] = TrackComponentMask{ 0, dynamic, 0 };
    assert(!resolve_unmapped_overflow_tracks(hole, 116));
    std::vector<TrackComponentMask> all_scale(242, scale_only);
    assert(!resolve_unmapped_overflow_tracks(all_scale, 116));

    // A prefix exactly filling the skeleton stays representable.
    std::vector<TrackComponentMask> exact(116, TrackComponentMask{ 0, dynamic, 0 });
    assert(resolve_unmapped_overflow_tracks(exact, 116)->size() == 116);
}

int main()
{
    accepted_alias_changes_publish_and_identical_loops_coalesce();
    indexed_binding_lookup_reads_only_the_selected_name();
    oversized_tracks_require_an_explicit_mapping();
    scale_section_overflow_salvages_the_transform_prefix();
    std::cout << "4 animation mapping cases passed (engine-free boundary)\n";
}
