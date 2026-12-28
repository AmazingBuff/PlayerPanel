#include "animation/settings.h"
#include <SimpleIni.h>

PLUGIN_NAMESPACE_BEGIN
namespace animation
{
    namespace
    {
        bool show_ied = false;
        bool trace = false;
    }

    void load_settings()
    {
        CSimpleIniA ini;
        ini.SetUnicode();
        (void)ini.LoadFile("Data/SKSE/Plugins/CharacterPanel.ini");
        show_ied = ini.GetBoolValue("Compatibility", "ShowIEDDisplays", false);
        trace = ini.GetBoolValue("Diagnostics", "DetailedAnimationTrace", false);
        logger::info("MT_Idle ShowIEDDisplays={} DetailedAnimationTrace={}", show_ied, trace);
    }

    bool show_ied_displays() { return show_ied; }
    bool detailed_animation_trace() { return trace; }
}
PLUGIN_NAMESPACE_END
