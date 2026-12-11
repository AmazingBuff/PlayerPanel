//
// Created by AmazingBuff on 2026/12/11.
//
#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "character/ied_displays.h"

#include <cassert>
#include <cstdio>

#ifdef NDEBUG
#error This test requires assertions.
#endif

namespace
{
    void recognizes_ied_items_at_their_display_mount()
    {
        using test_plugin::is_ied_display_node;
        assert(is_ied_display_node("OBJECT R WeaponSword", "OBJECT WEAPON [00012EB7]"));
        assert(is_ied_display_node("OBJECT P ShieldBack", "OBJECT SHIELD [00012EB6/000135D7]"));
        assert(is_ied_display_node("OBJECT P ShieldBack", "OBJECT SHIELD [00012EB6]"));
        assert(is_ied_display_node("OBJECT P CUSTOM", "OBJECT ARMOR [FE001ABC/fe001abc]"));
        assert(is_ied_display_node("OBJECT P CUSTOM", "OBJECT GROUP [00000014]"));
        assert(is_ied_display_node("OBJECT P CUSTOM", "OBJECT LIGHT [00043324]"));
        assert(is_ied_display_node("OBJECT P QUIVER", "OBJECT AMMO [0001397D]"));
        assert(is_ied_display_node("OBJECT R NPC Pelvis", "OBJECT MISC [0000000F]"));
    }

    void leaves_equipped_nodes_and_similar_names_out_of_the_display_mask()
    {
        using test_plugin::is_ied_display_node;
        assert(!is_ied_display_node("WEAPON", "OBJECT WEAPON [00012EB7]"));
        assert(!is_ied_display_node("CME WeaponSword", "OBJECT WEAPON [00012EB7]"));
        assert(!is_ied_display_node("OBJECT R ", "OBJECT WEAPON [00012EB7]"));
        assert(!is_ied_display_node("OBJECT P CUSTOM", "OBJECT ROOT"));
        assert(!is_ied_display_node("OBJECT P CUSTOM", "OBJECT WEAPON [00012EBG]"));
        assert(!is_ied_display_node("OBJECT P CUSTOM", "OBJECT WEAPON [00012EB7/000135D7]"));
        assert(!is_ied_display_node("OBJECT GROUP [00000014]", "OBJECT WEAPON [00012EB7]"));
    }

    void refreshes_after_a_display_change_settles_and_retries_until_captured()
    {
        test_plugin::IedDisplayRefresh refresh;
        assert(!refresh.observe(1));
        assert(!refresh.observe(1));
        refresh.captured(0);
        assert(!refresh.observe(0));
        assert(!refresh.observe(1));
        assert(!refresh.observe(2));
        assert(refresh.observe(2));
        assert(refresh.observe(2));
        refresh.captured(2);
        assert(!refresh.observe(2));
        assert(!refresh.observe(0));
        assert(!refresh.observe(2));
        assert(!refresh.observe(0));
        assert(refresh.observe(0));
        refresh.captured(0);
        assert(!refresh.observe(0));
    }
}

int main()
{
    recognizes_ied_items_at_their_display_mount();
    leaves_equipped_nodes_and_similar_names_out_of_the_display_mask();
    refreshes_after_a_display_change_settles_and_retries_until_captured();
    std::puts("3 IED display policy cases passed (engine-free)");
}
