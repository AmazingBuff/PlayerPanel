//
// C-3B-WREF v1: engine-free tests for world_ref_probe_policy.h.
//
#define PLUGIN_NAMESPACE_BEGIN namespace test_plugin {
#define PLUGIN_NAMESPACE_END }
#include "animation/behavior_graph/world_ref_probe_policy.h"

#include <cassert>
#include <cstdio>
#include <string>

namespace
{
    namespace policy = test_plugin::animation::behavior_graph::world_ref_probe_policy;

    void test_norm_base()
    {
        assert(policy::norm_base("Animations/1HM_Unequip.hkx") == "animations\\1hm_unequip.hkx");
        assert(policy::norm_base("animations\\1hm_unequip.hkx") == "animations\\1hm_unequip.hkx");
        assert(policy::norm_base(".\\Animations\\1HM_Unequip.hkx") == "animations\\1hm_unequip.hkx");
        assert(policy::norm_base("1hm_unequip.hkx") == "animations\\1hm_unequip.hkx");
        assert(policy::norm_base("") == "");
        const char* inputs[] = {
            "Animations/1HM_Unequip.hkx", "animations\\sub\\Test.hkx", ".\\animations/x.hkx", "X.hkx"
        };
        for (const char* in : inputs)
        {
            const std::string once = policy::norm_base(in);
            assert(policy::norm_base(once) == once);
        }
    }

    void test_transition_candidate()
    {
        assert(policy::is_transition_candidate("Animations\\1HM_Unequip.hkx", 0));
        assert(policy::is_transition_candidate("Animations\\1HM_Equip.hkx", 0));
        assert(!policy::is_transition_candidate("Animations\\MT_Idle.HKX", 1));
        assert(!policy::is_transition_candidate("Animations\\1HM_Idle.hkx", 1));
        assert(!policy::is_transition_candidate("Animations\\MLh_Idle.hkx", 1));
        assert(!policy::is_transition_candidate("Animations\\2HM_Idle.hkx", 1));
        assert(!policy::is_transition_candidate("Animations\\Idle.hkx", 1));
        assert(!policy::is_transition_candidate("Animations\\SCAR_1HM_Ready_Dummy0.hkx", 1));
        assert(!policy::is_transition_candidate("Animations\\mt_idle_variant.hkx", 0));
        assert(!policy::is_transition_candidate("", 0));
    }

    void test_clean_log_field()
    {
        assert(policy::clean_log_field("Animations\\1HM_Unequip.hkx") == "Animations\\1HM_Unequip.hkx");
        assert(policy::clean_log_field("a'b\nc\\d") == "abc\\d");
        assert(policy::clean_log_field("Semi;Colon (1) [x]") == "Semi;Colon (1) [x]");
    }
}

int main()
{
    test_norm_base();
    test_transition_candidate();
    test_clean_log_field();
    std::printf("world ref probe policy: 3 case groups passed\n");
    return 0;
}
