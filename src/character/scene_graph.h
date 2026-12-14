//
// Created by AmazingBuff on 2026/10/19.
//
#pragma once
#include "animation/controller.h"
#include "animation/dac/session.h"
#include "animation/pose.h"
#include "character/held_equipment.h"
#include "character/ied_displays.h"
#include "render/dx11/d3d11_util.h"
#include "render/dx11/common_states.h"
#include <chrono>
PLUGIN_NAMESPACE_BEGIN
struct PreviewFrame
{
    bool paused;
    bool open;
    bool opening;
    bool closing;
    bool usable;
};

// C-G6 v1: exception-E2 ledger value — the process-wide parked-graph total the
// SCOPY PARK rows report. Read-only; the vector itself stays parked for process
// lifetime (intentional retention, no native release).
[[nodiscard]] std::size_t parked_graph_total() noexcept;
class SceneGraph
{
public:
    enum class Command : std::uint8_t { e_none, e_capture, e_toggle_draw };
    explicit SceneGraph(RE::Actor& source);
    ~SceneGraph();
    void request(Command command);
    [[nodiscard]] bool update(PreviewFrame const& frame, std::uint64_t revision);
    bool draw(RE::UI3DSceneManager const* ui3d, CommonStates const& states, RenderTarget const& render_target);
    [[nodiscard]] RE::FormID source_id() const { return m_source_id; }
private:
    struct MonitorState
    {
        RE::ActorHandle source;
        animation::SourceObservation observed;
        std::uint64_t equipment_revision = 0;
        std::uint64_t request_generation = 0;
        std::uint64_t source_graph_generation = 0;
        std::uint64_t animation_source_generation = 0;
        RE::NiAVObject* source_root = nullptr;
        void const* source_graph = nullptr;
        std::string dirty_reason;
        EquipmentRefreshGate refresh;
        IedDisplayRefresh ied_displays;
        std::chrono::steady_clock::time_point next_ied_sample{};
        bool capture_pending = true;
        bool session_active = false;
        bool draw_enabled = true;
    };
    bool update_source_graph(RE::Actor& source);
    void observe_source(RE::Actor& source);
    void schedule_animation(RE::Actor& source, std::uint64_t revision, std::string reason);
    void close_session();
    void update_monitor(RE::Actor& source, std::uint64_t revision, bool paused, bool open, bool opening, bool closing, bool usable);
    bool capture_due(RE::Actor& source, std::uint64_t revision, bool manual);
    void capture_result(bool accepted, bool opening);
    void toggle_draw();
    [[nodiscard]] RE::NiPointer<RE::NiAVObject> capture_graph(RE::Actor& source);
    void retire_graph(RE::NiPointer<RE::NiAVObject> graph);
    void replace_graph(RE::NiPointer<RE::NiAVObject> graph);
    void pose();
    void calibrate_from_posed_bound();
    bool update_held_weapons();
    void apply_weapon_mount(bool after_pose);
    [[nodiscard]] bool drawable() const { return m_usable && m_monitor.draw_enabled && m_graph_object && m_animation.ready(); }
    struct SnapshotNode
    {
        RE::NiAVObject* object;
        RE::NiTransform world;
        RE::NiBound bound;
    };
    MonitorState m_monitor;
    dac::Session m_dac;
    animation::AnimationController m_animation;
    RE::FormID m_source_id;
    std::uint32_t m_capture_id = 0;
    std::uint64_t m_source_snapshot_request = UINT64_MAX;
    const char* m_trace_capture_reason = "pending";
    bool m_trace_raw_placement = false;
    std::atomic<Command> m_command{ Command::e_none };
    bool m_usable = false;
    RE::NiPointer<RE::NiAVObject> m_graph_object;
    RE::NiPoint3 m_anchor;
    bool m_om_check_logged = false;
    bool m_empty_draw_reported = false;
    RE::NiTransform m_snapshot_root_world;
    RE::NiPoint3 m_snapshot_center;
    std::vector<SnapshotNode> m_snapshot_nodes;
    std::vector<RE::NiAVObject*> m_hidden_snapshot_objects;
    std::vector<HeldCopyMount> m_held_mounts;
    bool m_recentre_pending = false;
    RE::NiTransform m_calibrated_root;
};
PLUGIN_NAMESPACE_END
