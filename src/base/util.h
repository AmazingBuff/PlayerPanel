//
// Created by AmazingBuff on 2026/9/10.
//

#pragma once

PLUGIN_NAMESPACE_BEGIN

namespace Util
{
    [[nodiscard]] RE::TESObjectREFR* get_container_object(RE::TESObjectREFR* ref);

    [[nodiscard]] bool is_corpse_actor(RE::Actor* actor);
    [[nodiscard]] bool is_ash_pile(RE::TESObjectREFR const* ref);
    [[nodiscard]] bool is_corpse_object(RE::TESObjectREFR const* ref);
    [[nodiscard]] bool is_corpse(RE::TESObjectREFR* ref);

    // v240: on the AE 1.6.1170 multi-runtime build, Actor's static ActorState base offset
    // (SE layout) is not where the AE object stores it, so actor.IsWeaponDrawn() reads the
    // wrong words. AsActorState() resolves the runtime-correct base offset (REL::RelocateMember
    // IfNewer 1.6.629, 0xB8 -> 0xC0) and matches the 101 condition's real weapon state.
    [[nodiscard]] bool actor_weapon_drawn(RE::Actor& actor) noexcept;
    [[nodiscard]] RE::WEAPON_STATE actor_weapon_state(RE::Actor& actor) noexcept;

    // SKSE macro code of a button event: keyboard (DIK), then mouse buttons/wheel and gamepad
    // (SKSE::InputMap offsets). cfg.hotkey lives in this same space, so the trigger and the MCP
    // rebinding capture compare raw macro codes with no per-device translation.
    [[nodiscard]] uint32_t macro_key_code(RE::ButtonEvent const& event, uint32_t& out);
}
PLUGIN_NAMESPACE_END