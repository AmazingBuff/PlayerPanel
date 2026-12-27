//
// Created by AmazingBuff on 2026/09/28.
//

#include "character/character_manager.h"
#include "panel/panel_monitor.h"
#include "render/renderer.h"
#include "render/shader_manager.h"
#include "render/studio/light.h"
#include "input/input.h"
#include "animation/oar/hooks.h"
#include "animation/oar/clip_activate.h"
#include "animation/dac/session.h"
#include "animation/behavior_graph/g6_ledger.h"
#include "animation/behavior_graph/panel_clip_projection.h"
#include "animation/behavior_graph/pre_action_snapshot.h"
#include "animation/behavior_graph/probe_liveness.h"
#include "animation/behavior_graph/child_sync_probe.h"
#include "animation/behavior_graph/variable_write_probe.h"
#include "animation/behavior_graph/source_timeline.h"
#include "animation/behavior_graph/world_equip_probe.h"
#include "animation/settings.h"

namespace
{
    constexpr spdlog::level::level_enum Log_Level = spdlog::level::info;
    void initialize_log() noexcept
    {
        std::optional<std::filesystem::path> path = SKSE::log::log_directory();
        if (!path)
            return;

        *path /= fmt::format("{}.log"sv, Plugin::Plugin_Name);
        std::shared_ptr<spdlog::sinks::basic_file_sink_mt> sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);
        std::shared_ptr<spdlog::logger> log = std::make_shared<spdlog::logger>("global log"s, std::move(sink));

        log->set_level(Log_Level);
        log->flush_on(spdlog::level::warn);

        spdlog::set_default_logger(std::move(log));
        spdlog::flush_every(std::chrono::seconds(1));
        spdlog::set_pattern("[%Y-%m-%d %H:%M:%S.%e] [thread %t] %g(%#): [%^%l%$] %v"s);

    }

    void message_handler(SKSE::MessagingInterface::Message* message) noexcept
    {
        switch (message->type)
        {
        case SKSE::MessagingInterface::kPostPostLoad:
            (void)PLUGIN_NAMESPACE::oar::install_hooks();
            break;
        case SKSE::MessagingInterface::kDataLoaded:
            PLUGIN_NAMESPACE::animation::load_settings();
            // IED publishes its interface during PostPostLoad, possibly after our listener.
            PLUGIN_NAMESPACE::oar::install_ied_placement();
            PLUGIN_NAMESPACE::animation::behavior_graph::install_probe_liveness();
            PLUGIN_NAMESPACE::animation::behavior_graph::install_variable_write_probe();
            PLUGIN_NAMESPACE::animation::behavior_graph::install_child_sync_probe();
            if (PLUGIN_NAMESPACE::animation::panel_clip_projection_enabled())
                PLUGIN_NAMESPACE::animation::behavior_graph::panel_clip_projection::install();
            // Installed after load_settings because the key gates whether activations are
            // recorded; the detour itself is harmless and stays dormant when the key is off.
            if (PLUGIN_NAMESPACE::animation::clip_activate_watch())
            {
                std::string error;
                if (PLUGIN_NAMESPACE::oar::clip_activate::install(&error))
                    logger::info("CLIP ACTIVATE watch installed (hkbClipGenerator::Activate)");
                else
                    logger::warn("CLIP ACTIVATE watch unavailable: {}", error);
            }
            // v188 fix: after the clip watch. The first run reported clip-channel=absent because
            // this install line ran before clip_activate::install() had attached its detour, even
            // though ClipActivateWatch was on. The runtime check in sample_activations() reads
            // installed() fresh, so collection was never affected - only the startup claim was.
            PLUGIN_NAMESPACE::animation::behavior_graph::install_world_equip_probe();
            PLUGIN_NAMESPACE::dac::install();
            (void)PLUGIN_NAMESPACE::ShaderManager::instance().compile();
            PLUGIN_NAMESPACE::Renderer::install();
            PLUGIN_NAMESPACE::PanelMonitor::instance().install();
            PLUGIN_NAMESPACE::CharacterManager::instance().install();
            PLUGIN_NAMESPACE::InputManager::install();
            logger::info("SCENEGRAPH BUILD {} runtime={} backend=scene-graph animation=isolated-OAR-query hotkeys=F7-recapture-or-timeline F8-toggle",
                Plugin::Plugin_Build_Identity, REL::Module::get().version().string());

            break;
        case SKSE::MessagingInterface::kPreLoadGame:
        case SKSE::MessagingInterface::kNewGame:
            PLUGIN_NAMESPACE::animation::behavior_graph::invalidate_source_timeline();
            PLUGIN_NAMESPACE::animation::behavior_graph::invalidate_probe_liveness();
            PLUGIN_NAMESPACE::animation::behavior_graph::invalidate_pre_action_snapshot();
            PLUGIN_NAMESPACE::dac::reset_world();
            PLUGIN_NAMESPACE::CharacterManager::instance().clear_previews();
            // C-G6 v1: the save-boundary ledger row lands after the invalidation
            // chain so the offline pass reads the chain as complete.
            PLUGIN_NAMESPACE::animation::behavior_graph::log_g6_ledger(
                message->type == SKSE::MessagingInterface::kPreLoadGame ? "preload-game" : "newgame", 0, 0);

            break;
        default:
            break;
        }
    }
}

extern "C" DLLEXPORT bool SKSEPlugin_Load(SKSE::LoadInterface const* skse)
{
    REL::Module::reset();

    initialize_log();
    logger::info("{} v{}"sv, Plugin::Plugin_Name, Plugin::Plugin_Version.string());

    SKSE::Init(skse);

    SKSE::GetMessagingInterface()->RegisterListener(message_handler);

    logger::info("{} loaded"sv, Plugin::Plugin_Name);
    return true;
}

extern "C" DLLEXPORT constinit auto SKSEPlugin_Version = []{
    SKSE::PluginVersionData version;
    version.PluginVersion(Plugin::Plugin_Version);
    version.PluginName(Plugin::Plugin_Name);
    version.AuthorName(Plugin::Plugin_Author);
    version.CompatibleVersions({ SKSE::RUNTIME_SSE_1_6_1170 });
    version.MinimumRequiredXSEVersion(REL::Version(2, 2, 6, 0));
    return version;
}();

extern "C" DLLEXPORT bool SKSEPlugin_Query(SKSE::QueryInterface const*, SKSE::PluginInfo* info)
{
    info->infoVersion = SKSE::PluginInfo::kVersion;
    info->name = SKSEPlugin_Version.pluginName;
    info->version = SKSEPlugin_Version.pluginVersion;
    return true;
}
