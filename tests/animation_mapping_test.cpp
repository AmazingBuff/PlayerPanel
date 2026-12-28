#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/track_mapping.h"
#include <cassert>

void oversized_tracks_clamp_at_the_skeleton_like_the_engine()
{
    using test_plugin::resolve_animation_tracks;
    const auto compact = resolve_animation_tracks({}, 99, 116);
    assert(compact.size() == 99 && compact.back().track == 98 && compact.back().bone == 98);
    assert(resolve_animation_tracks({}, 116, 116).size() == 116);
    // The engine maps an empty table identity with the track count as the loop bound (audit25)
    // and the visible world clamps at the skeleton: keep the prefix, drop the overflow.
    const auto clamped_bow = resolve_animation_tracks({}, 242, 116);
    assert(clamped_bow.size() == 116 && clamped_bow.back().track == 115 && clamped_bow.back().bone == 115);
    assert(resolve_animation_tracks({}, 156, 116).size() == 116);

    std::vector<std::int16_t> table(242, -1);
    table[1] = 2;
    table[241] = 38;
    const auto indexed = resolve_animation_tracks(table, 242, 116);
    assert(indexed.size() == 2 && indexed[0].track == 1 && indexed[0].bone == 2 &&
        indexed[1].track == 241 && indexed[1].bone == 38);
}

int main() { oversized_tracks_clamp_at_the_skeleton_like_the_engine(); }
