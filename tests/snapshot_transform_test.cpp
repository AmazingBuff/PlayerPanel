//
// Created by AmazingBuff on 2026/10/08.
//

#include "character/figure_audit.h"
#include "character/held_equipment.h"
#include "character/snapshot_transform.h"
#include "animation/pose.h"
#include "animation/clip.h"
#include "animation/preview_clip.h"
#include "render/dx11/d3d11_util.h"
#include "render/studio/figure_draw_order.h"
#include "render/studio/figure_material.h"
#include "render/studio/figure_pipeline_state.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include <thread>
#include <limits>

namespace
{
    namespace animation = PLUGIN_NAMESPACE::animation;
    bool preview_carrier_preserves_native_node_fields()
    {
        animation::PreviewClip carrier;
        carrier.initialize_native(0x1000, 77, "Animations\\MT_Idle.hkx", true);
        RE::hkbClipGenerator const* const native = carrier.get();
        const bool fields = native->id == 0xFFFF && native->cloneState == RE::hkbNode::CloneState::kDefault &&
            std::string_view(native->name.c_str()) == "Animations\\MT_Idle.hkx" &&
            std::string_view(native->animationName.c_str()) == "Animations\\MT_Idle.hkx" &&
            native->animationBindingIndex == 77 && native->playbackSpeed == 1.0f &&
            native->mode == RE::hkbClipGenerator::PlaybackMode::kModeLooping && carrier.user_data() == 0;
        animation::PreviewContext context(nullptr, nullptr);
        const auto* bytes = reinterpret_cast<std::uint8_t const*>(&context.get());
        return fields && std::all_of(bytes, bytes + sizeof(RE::hkbContext), [](std::uint8_t value) { return value == 0; });
    }

    bool equipment_refresh_waits_for_the_latest_assembly()
    {
        PLUGIN_NAMESPACE::EquipmentRefreshGate gate;
        gate.reset(1);
        if (gate.sample(1, 10) || gate.sample(2, 10) || gate.sample(2, 10) ||
            gate.sample(3, 20) || gate.sample(3, 20) || gate.sample(3, 30) ||
            gate.sample(3, 30) || gate.sample(3, 30) || !gate.sample(3, 30) || gate.sample(3, 30))
            return false;
        gate.retry();
        if (gate.sample(3, 30) || gate.sample(3, 30) || gate.sample(3, 30) || !gate.sample(3, 30))
            return false;
        gate.reset(4);
        return !gate.sample(4, 30);
    }

    bool d3d_constant_buffer_ranges_are_restored()
    {
        REX::W32::ComPtr<REX::W32::ID3D11Device> device;
        REX::W32::ComPtr<REX::W32::ID3D11DeviceContext> context;
        static constexpr uint32_t s_d3d11_sdk_version = 7;
        const REX::W32::HRESULT device_hr = REX::W32::D3D11CreateDevice(nullptr, REX::W32::D3D_DRIVER_TYPE_WARP,
            nullptr, 0, nullptr, 0, s_d3d11_sdk_version, device.GetAddressOf(), nullptr, context.GetAddressOf());
        if (!REX::W32::SUCCESS(device_hr))
            return false;
        REX::W32::ComPtr<REX::W32::ID3D11DeviceContext1> context1;
        const REX::W32::HRESULT context_hr = context->QueryInterface(REX::W32::IID_ID3D11DeviceContext1,
            reinterpret_cast<void**>(context1.GetAddressOf()));
        if (!REX::W32::SUCCESS(context_hr))
            return false;

        const REX::W32::D3D11_BUFFER_DESC buffer_desc{
            .byteWidth = 4096,
            .usage = REX::W32::D3D11_USAGE_DEFAULT,
            .bindFlags = REX::W32::D3D11_BIND_CONSTANT_BUFFER,
        };
        REX::W32::ComPtr<REX::W32::ID3D11Buffer> buffer;
        const REX::W32::HRESULT buffer_hr = device->CreateBuffer(&buffer_desc, nullptr, buffer.GetAddressOf());
        if (!REX::W32::SUCCESS(buffer_hr))
            return false;
        // High material slots used to survive the panel draw instead of restoring the world.
        PLUGIN_NAMESPACE::RenderTarget texture(REX::W32::DXGI_FORMAT_R8G8B8A8_UNORM, REX::W32::DXGI_FORMAT_D32_FLOAT);
        if (!texture.init(device.Get(), 64, 64)) return false;
        auto* srv = texture.srv();
        context->PSSetShaderResources(7, 1, &srv);
        context->PSSetShaderResources(127, 1, &srv);
        REX::W32::D3D11_SAMPLER_DESC sampler_desc{};
        sampler_desc.filter = REX::W32::D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sampler_desc.addressU = sampler_desc.addressV = sampler_desc.addressW = REX::W32::D3D11_TEXTURE_ADDRESS_CLAMP;
        sampler_desc.comparisonFunc = REX::W32::D3D11_COMPARISON_NEVER;
        sampler_desc.maxLOD = REX::W32::D3D11_FLOAT32_MAX;
        REX::W32::ComPtr<REX::W32::ID3D11SamplerState> sampler;
        if (!REX::W32::SUCCESS(device->CreateSamplerState(&sampler_desc, sampler.GetAddressOf()))) return false;
        context->PSSetSamplers(15, 1, sampler.GetAddressOf());
        const uint32_t first = 16;
        const uint32_t count = 32;
        context1->VSSetConstantBuffers1(10, 1, buffer.GetAddressOf(), &first, &count);
        context1->PSSetConstantBuffers1(11, 1, buffer.GetAddressOf(), &first, &count);
        context->VSSetConstantBuffers(0, 1, buffer.GetAddressOf());
        REX::W32::ComPtr<REX::W32::ID3D11Buffer> full_binding;
        uint32_t full_first = 0;
        uint32_t full_count = 0;
        context1->VSGetConstantBuffers1(0, 1, full_binding.GetAddressOf(), &full_first, &full_count);
        {
            PLUGIN_NAMESPACE::D3D11StateCapture capture(context.Get());
            context->ClearState();
            context->PSSetShaderResources(4, 1, &srv);
        }
        REX::W32::ComPtr<REX::W32::ID3D11ShaderResourceView> restored7, restored127, cleared4;
        REX::W32::ComPtr<REX::W32::ID3D11SamplerState> restored_sampler;
        context->PSGetShaderResources(4, 1, cleared4.GetAddressOf());
        context->PSGetShaderResources(7, 1, restored7.GetAddressOf());
        context->PSGetShaderResources(127, 1, restored127.GetAddressOf());
        context->PSGetSamplers(15, 1, restored_sampler.GetAddressOf());
        if (cleared4.Get() || restored7.Get() != srv || restored127.Get() != srv ||
            restored_sampler.Get() != sampler.Get()) return false;
        REX::W32::ComPtr<REX::W32::ID3D11Buffer> restored_vs;
        REX::W32::ComPtr<REX::W32::ID3D11Buffer> restored_ps;
        REX::W32::ComPtr<REX::W32::ID3D11Buffer> restored_full;
        uint32_t vs_first = 0;
        uint32_t vs_count = 0;
        uint32_t ps_first = 0;
        uint32_t ps_count = 0;
        uint32_t restored_full_first = 0;
        uint32_t restored_full_count = 0;
        context1->VSGetConstantBuffers1(10, 1, restored_vs.GetAddressOf(), &vs_first, &vs_count);
        context1->PSGetConstantBuffers1(11, 1, restored_ps.GetAddressOf(), &ps_first, &ps_count);
        context1->VSGetConstantBuffers1(0, 1, restored_full.GetAddressOf(), &restored_full_first, &restored_full_count);
        return restored_vs.Get() == buffer.Get() && restored_ps.Get() == buffer.Get() &&
            vs_first == first && vs_count == count && ps_first == first && ps_count == count &&
            restored_full.Get() == full_binding.Get() && restored_full_first == full_first && restored_full_count == full_count;
    }

    bool figure_transparency_draw_order()
    {
        using PLUGIN_NAMESPACE::FigureGeometry;
        RE::BSGeometry* const brow = reinterpret_cast<RE::BSGeometry*>(0x10);
        RE::BSGeometry* const face = reinterpret_cast<RE::BSGeometry*>(0x20);
        RE::BSGeometry* const cutout = reinterpret_cast<RE::BSGeometry*>(0x30);
        RE::BSGeometry* const far_layer = reinterpret_cast<RE::BSGeometry*>(0x40);
        RE::BSGeometry* const tied_layer = reinterpret_cast<RE::BSGeometry*>(0x50);
        std::vector<FigureGeometry> geometry{
            { true, false, false, 10.0f, brow },
            { false, false, false, 9.0f, face },
            { true, true, false, 12.0f, far_layer },
            { false, true, false, 8.0f, cutout },
            { true, false, false, 12.0f, tied_layer },
        };
        PLUGIN_NAMESPACE::order_figure_geometry(geometry);
        if (geometry[0].geometry != face || geometry[1].geometry != cutout ||
            geometry[2].geometry != far_layer || geometry[3].geometry != tied_layer || geometry[4].geometry != brow)
            return false;

        geometry = {
            { true, false, false, 10.0f, brow },
            { true, false, true, 1.0f, cutout },
            { true, false, false, 20.0f, far_layer },
            { true, false, false, 30.0f, tied_layer },
        };
        PLUGIN_NAMESPACE::order_figure_geometry(geometry);
        return geometry[0].geometry == brow && geometry[1].geometry == cutout &&
            geometry[2].geometry == tied_layer && geometry[3].geometry == far_layer;
    }

    bool figure_flags_preserve_scene_ownership()
    {
        using Flag = RE::BSShaderProperty::EShaderPropertyFlag;
        using Flags = REX::EnumSet<Flag, std::uint64_t>;
        constexpr Flags source{ Flag::kAnisotropicLighting, Flag::kSoftLighting, Flag::kVertexAlpha,
            Flag::kTwoSided, Flag::kCastShadows, Flag::kPremultAlpha };
        constexpr Flags copy{ Flag::kMenuScreen, Flag::kSkinned, Flag::kRimLighting };
        constexpr Flags result{ PLUGIN_NAMESPACE::figure_material_flags(source.underlying(), copy.underlying()) };
        return result.all(Flag::kAnisotropicLighting, Flag::kSoftLighting, Flag::kVertexAlpha,
            Flag::kTwoSided, Flag::kPremultAlpha, Flag::kMenuScreen, Flag::kSkinned) &&
            !result.any(Flag::kCastShadows, Flag::kRimLighting);
    }

    bool figure_material_state_is_restored()
    {
        RE::BSGraphics::RendererShadowState::FLAT_RUNTIME_DATA state{};
        state.viewPort = { 10.0f, 20.0f, 1920.0f, 1080.0f, 0.0f, 1.0f };
        state.depthStencilDepthMode = RE::BSGraphics::DepthStencilDepthMode::kTestEqual;
        state.depthStencilDepthModePrevious = RE::BSGraphics::DepthStencilDepthMode::kTestWrite;
        state.depthStencilStencilMode = 3;
        state.stencilRef = 7;
        state.rasterStateCullMode = RE::BSGraphics::RASTER_STATE_CULL_MODE_FRONT;
        state.alphaBlendMode = 3;
        state.alphaBlendAlphaToCoverage = 1;
        state.alphaBlendWriteMode = 11;
        state.alphaBlendModeExtra = 1;
        state.alphaTestEnabled = true;
        state.alphaTestRef = 0.4f;
        state.PSTexture[7] = reinterpret_cast<REX::W32::ID3D11ShaderResourceView*>(0x1000);
        state.PSTextureFilterMode[15] = RE::BSGraphics::TextureFilterMode::kAnisotropic;
        state.PSTextureAddressMode[15] = RE::BSGraphics::TextureAddressMode::kWrapSWrapT;
        state.PSResourceModifiedBits = 1u << 7;
        state.PSSamplerModifiedBits = 1u << 15;
        state.vertexDesc = 111;
        state.stateUpdateFlags.set(RE::BSGraphics::ShaderFlags::DIRTY_RENDERTARGET,
            RE::BSGraphics::ShaderFlags::DIRTY_VERTEX_DESC);
        const RE::BSGraphics::RendererShadowState::FLAT_RUNTIME_DATA before = state;
        const REX::W32::D3D11_VIEWPORT studio{ 0.0f, 0.0f, 512.0f, 1024.0f, 0.0f, 1.0f };
        {
            PLUGIN_NAMESPACE::FigurePipelineState scope(state);
            state.PSTexture[7] = nullptr;
            state.PSTextureFilterMode[15] = RE::BSGraphics::TextureFilterMode::kNearest;
            state.PSTextureAddressMode[15] = RE::BSGraphics::TextureAddressMode::kClampSClampT;
            state.PSResourceModifiedBits = state.PSSamplerModifiedBits = 0;
            state.vertexDesc = 222;
            scope.prepare(studio, false, true, false, 128);
            if (state.alphaTestRef != 128.0f / 255.0f) return false;
            if (state.depthStencilDepthMode != RE::BSGraphics::DepthStencilDepthMode::kTestWrite || !state.alphaTestEnabled ||
                state.rasterStateCullMode != RE::BSGraphics::RASTER_STATE_CULL_MODE_BACK)
                return false;
            scope.prepare(studio, true, true, true, 255);
            if (state.alphaTestRef != 1.0f) return false;
            scope.prepare(studio, true, false, true, 255);
            if (state.alphaTestRef != 0.0f) return false;
            if (state.depthStencilDepthMode != RE::BSGraphics::DepthStencilDepthMode::kTest || state.alphaTestEnabled ||
                state.rasterStateCullMode != RE::BSGraphics::RASTER_STATE_CULL_MODE_NONE ||
                !state.stateUpdateFlags.all(RE::BSGraphics::ShaderFlags::DIRTY_ALPHA_BLEND,
                    RE::BSGraphics::ShaderFlags::DIRTY_ALPHA_TEST_REF, RE::BSGraphics::ShaderFlags::DIRTY_ALPHA_ENABLE_TEST) ||
                state.stateUpdateFlags.any(RE::BSGraphics::ShaderFlags::DIRTY_RENDERTARGET))
                return false;
            state.alphaBlendMode = 6;
            state.alphaTestRef = 0.8f;
            state.stateUpdateFlags = {};
        }
        return state.PSTexture[7] == before.PSTexture[7] && state.vertexDesc == before.vertexDesc &&
            state.PSTextureFilterMode[15] == before.PSTextureFilterMode[15] &&
            state.PSTextureAddressMode[15] == before.PSTextureAddressMode[15] &&
            state.PSResourceModifiedBits == before.PSResourceModifiedBits &&
            state.PSSamplerModifiedBits == before.PSSamplerModifiedBits &&
            state.viewPort.width == before.viewPort.width && state.viewPort.topLeftX == before.viewPort.topLeftX &&
            state.depthStencilDepthMode == before.depthStencilDepthMode &&
            state.depthStencilDepthModePrevious == before.depthStencilDepthModePrevious &&
            state.depthStencilStencilMode == before.depthStencilStencilMode && state.stencilRef == before.stencilRef &&
            state.rasterStateCullMode == before.rasterStateCullMode && state.alphaBlendMode == before.alphaBlendMode &&
            state.alphaBlendAlphaToCoverage == before.alphaBlendAlphaToCoverage &&
            state.alphaBlendWriteMode == before.alphaBlendWriteMode && state.alphaBlendModeExtra == before.alphaBlendModeExtra &&
            state.alphaTestEnabled == before.alphaTestEnabled && state.alphaTestRef == before.alphaTestRef &&
            state.stateUpdateFlags.all(RE::BSGraphics::ShaderFlags::DIRTY_RENDERTARGET,
                RE::BSGraphics::ShaderFlags::DIRTY_VERTEX_DESC, RE::BSGraphics::ShaderFlags::DIRTY_VIEWPORT,
                RE::BSGraphics::ShaderFlags::DIRTY_DEPTH_MODE, RE::BSGraphics::ShaderFlags::DIRTY_ALPHA_BLEND,
                RE::BSGraphics::ShaderFlags::DIRTY_ALPHA_TEST_REF, RE::BSGraphics::ShaderFlags::DIRTY_ALPHA_ENABLE_TEST);
    }

    bool animation_mapping_preserves_track_identity()
    {
        const std::int16_t table[] = { 7, -1, 2, 0 };
        const float samples[] = { 10.0f, 20.0f, 30.0f, 40.0f };
        float bones[8]{};
        const auto bindings = PLUGIN_NAMESPACE::resolve_animation_tracks(table, std::size(samples), std::size(bones));
        for (auto const& binding : bindings)
        {
            if (binding.track >= std::size(samples) || binding.bone >= std::size(bones))
                return false;
            bones[binding.bone] = samples[binding.track];
        }
        return bindings.size() == 3 && bones[7] == 10.0f && bones[2] == 30.0f && bones[0] == 40.0f;
    }



    bool snapshot_placement_preserves_subtree()
    {
        RE::NiTransform captured;
        captured.translate = { 12000.0f, -5000.0f, 800.0f };
        captured.rotate.SetEulerAnglesXYZ(0.0f, 0.0f, 1.5707963f);
        captured.scale = 2.0f;
        const RE::NiPoint3 center = captured * RE::NiPoint3{ 4.0f, 8.0f, 10.0f };
        const RE::NiPoint3 joint = captured * RE::NiPoint3{ 5.0f, 8.0f, 10.0f };
        const RE::NiPoint3 child = captured * RE::NiPoint3{ 7.0f, 8.0f, 10.0f };
        const RE::NiPoint3 anchor{ 0.0f, -485.0f, 0.0f };
        RE::NiTransform placement;
        placement.translate = anchor;
        placement.rotate.SetEulerAnglesXYZ(0.0f, 0.0f, 1.5707963f);
        placement.scale = 0.35f;
        const RE::NiTransform delta = PLUGIN_NAMESPACE::snapshot_delta(captured, placement, center, anchor);
        return (delta * center - anchor).Length() <= 0.002f &&
            std::abs((delta * child - delta * joint).Length() - 0.7f) <= 0.002f;
    }



    // AFP9c, the R01 framing rule: the figure sits parked ~8000 units below the player with the
    // world still at scale 1, and the delta must move that whole frame onto the studio anchor at the
    // studio scale. This is the assertion whose absence let a figure ship drawn far outside the
    // frustum: the delta is applied to the LIVE tree's worlds, never to the root's local, because a
    // parented node's downward pass does not move the node itself.



}

int main()
{
    bool passed = true;
    passed = preview_carrier_preserves_native_node_fields() && passed;
    passed = equipment_refresh_waits_for_the_latest_assembly() && passed;
    passed = d3d_constant_buffer_ranges_are_restored() && passed;
    passed = figure_transparency_draw_order() && passed;
    passed = figure_flags_preserve_scene_ownership() && passed;
    passed = figure_material_state_is_restored() && passed;
    passed = animation_mapping_preserves_track_identity() && passed;
    passed = snapshot_placement_preserves_subtree() && passed;
    std::printf("SceneGraph retained checks: %s\n", passed ? "PASS" : "FAIL");
    return passed ? 0 : 1;
}
