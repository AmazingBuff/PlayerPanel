//
// Created by AmazingBuff on 2026/10/15.
//

#pragma once

#include "RE/R/RendererShadowState.h"
#include <algorithm>
#include <iterator>

PLUGIN_NAMESPACE_BEGIN

class FigurePipelineState
{
public:
    explicit FigurePipelineState(RE::BSGraphics::RendererShadowState::FLAT_RUNTIME_DATA& state) :
        m_ref_state(state), m_saved_state(state) {}

    ~FigurePipelineState()
    {
        // Restore the engine's material cache in sync with D3D11StateCapture.
        // Otherwise SetPSTexture can skip a rebind because it still sees the panel texture.
        std::ranges::copy(m_saved_state.PSTexture, m_ref_state.PSTexture);
        std::ranges::copy(m_saved_state.PSTextureAddressMode, m_ref_state.PSTextureAddressMode);
        std::ranges::copy(m_saved_state.PSTextureFilterMode, m_ref_state.PSTextureFilterMode);
        m_ref_state.PSResourceModifiedBits = m_saved_state.PSResourceModifiedBits;
        m_ref_state.PSSamplerModifiedBits = m_saved_state.PSSamplerModifiedBits;
        m_ref_state.currentVertexShader = m_saved_state.currentVertexShader;
        m_ref_state.currentPixelShader = m_saved_state.currentPixelShader;
        m_ref_state.vertexDesc = m_saved_state.vertexDesc;
        m_ref_state.topology = m_saved_state.topology;
        m_ref_state.viewPort = m_saved_state.viewPort;
        m_ref_state.depthStencilDepthMode = m_saved_state.depthStencilDepthMode;
        m_ref_state.depthStencilDepthModePrevious = m_saved_state.depthStencilDepthModePrevious;
        m_ref_state.depthStencilStencilMode = m_saved_state.depthStencilStencilMode;
        m_ref_state.stencilRef = m_saved_state.stencilRef;
        m_ref_state.rasterStateCullMode = m_saved_state.rasterStateCullMode;
        m_ref_state.alphaBlendMode = m_saved_state.alphaBlendMode;
        m_ref_state.alphaBlendAlphaToCoverage = m_saved_state.alphaBlendAlphaToCoverage;
        m_ref_state.alphaBlendWriteMode = m_saved_state.alphaBlendWriteMode;
        m_ref_state.alphaBlendModeExtra = m_saved_state.alphaBlendModeExtra;
        m_ref_state.alphaTestEnabled = m_saved_state.alphaTestEnabled;
        m_ref_state.alphaTestRef = m_saved_state.alphaTestRef;
        m_ref_state.stateUpdateFlags |= m_saved_state.stateUpdateFlags;
        invalidate_material_state();
        m_ref_state.stateUpdateFlags.set(RE::BSGraphics::ShaderFlags::DIRTY_RENDERTARGET);
    }

    FigurePipelineState(FigurePipelineState const&) = delete;
    FigurePipelineState& operator=(FigurePipelineState const&) = delete;

    void prepare(REX::W32::D3D11_VIEWPORT const& viewport, bool alpha_blend, bool alpha_test, bool two_sided,
        std::uint8_t alpha_threshold)
    {
        m_ref_state.viewPort = viewport;
        m_ref_state.depthStencilDepthMode = alpha_blend ? RE::BSGraphics::DepthStencilDepthMode::kTest :
            RE::BSGraphics::DepthStencilDepthMode::kTestWrite;
        m_ref_state.depthStencilStencilMode = RE::BSGraphics::DEPTH_STENCIL_STENCIL_MODE_DISABLED;
        m_ref_state.stencilRef = 0;
        m_ref_state.rasterStateCullMode = two_sided ? RE::BSGraphics::RASTER_STATE_CULL_MODE_NONE :
            RE::BSGraphics::RASTER_STATE_CULL_MODE_BACK;
        m_ref_state.alphaBlendMode = 0;
        m_ref_state.alphaBlendAlphaToCoverage = 0;
        m_ref_state.alphaBlendWriteMode = 1;
        m_ref_state.alphaBlendModeExtra = 0;
        m_ref_state.alphaTestEnabled = alpha_test;
        // Use the mesh cutout threshold even when a shader reuses its previous setup.
        m_ref_state.alphaTestRef = alpha_test ? static_cast<float>(alpha_threshold) / 255.0f : 0.0f;
        invalidate_material_state();
        m_ref_state.stateUpdateFlags.reset(RE::BSGraphics::ShaderFlags::DIRTY_RENDERTARGET);
    }

private:
    void invalidate_material_state()
    {
        m_ref_state.stateUpdateFlags.set(
            RE::BSGraphics::ShaderFlags::DIRTY_VIEWPORT,
            RE::BSGraphics::ShaderFlags::DIRTY_DEPTH_MODE,
            RE::BSGraphics::ShaderFlags::DIRTY_DEPTH_STENCILREF_MODE,
            RE::BSGraphics::ShaderFlags::DIRTY_RASTER_CULL_MODE,
            RE::BSGraphics::ShaderFlags::DIRTY_ALPHA_BLEND,
            RE::BSGraphics::ShaderFlags::DIRTY_ALPHA_TEST_REF,
            RE::BSGraphics::ShaderFlags::DIRTY_ALPHA_ENABLE_TEST);
    }

    // The outer D3D capture restores device bindings. This scope restores the corresponding engine
    // cache and forces its alpha-reference buffer to be uploaded again on the next native draw.
    RE::BSGraphics::RendererShadowState::FLAT_RUNTIME_DATA& m_ref_state;
    RE::BSGraphics::RendererShadowState::FLAT_RUNTIME_DATA const m_saved_state;
};

PLUGIN_NAMESPACE_END
