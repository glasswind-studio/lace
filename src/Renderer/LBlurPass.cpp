#include "LBlurPass.hpp"

#include <algorithm>

namespace {

struct alignas(16) SBlurUniform {
    float dir[2];
    float _pad[2];
};

} // namespace

void LBlurPass::init(const wgpu::Device& device) {
    for (int i = 0; i < 4; ++i) {
        wgpu::BufferDescriptor blurBufDesc = {};
        blurBufDesc.label                  = "blur_params";
        blurBufDesc.size                   = sizeof(SBlurUniform);
        blurBufDesc.usage     = wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst;
        m_blurParamBufs[i]    = device.CreateBuffer(&blurBufDesc);
    }
}

void LBlurPass::shutdown() {
    m_blurBgReadB = m_blitBgScene = nullptr;
    for (int i = 0; i < 4; ++i) {
        m_blurBgPass[i]    = nullptr;
        m_blurParamBufs[i] = nullptr;
    }
    m_sceneView = m_blurHalfView = m_blurViewA = m_blurViewB = nullptr;
    m_sceneTex = m_blurHalfTex = m_blurTexA = m_blurTexB = nullptr;
    m_uPostW = m_uPostH = 0;
}

wgpu::BindGroup LBlurPass::s_make_post_bind_group(const wgpu::Device&          device,
                                                  const wgpu::Sampler&         sampler,
                                                  const wgpu::BindGroupLayout& layout,
                                                  const wgpu::Buffer&          params,
                                                  const wgpu::TextureView&     view) {
    wgpu::BindGroupEntry entries[3] = {};
    entries[0].binding              = 0;
    entries[0].buffer               = params;
    entries[0].size                 = sizeof(SBlurUniform);
    entries[1].binding              = 1;
    entries[1].textureView          = view;
    entries[2].binding              = 2;
    entries[2].sampler              = sampler;

    wgpu::BindGroupDescriptor bindGroupDesc = {};
    bindGroupDesc.layout                    = layout;
    bindGroupDesc.entryCount                = 3;
    bindGroupDesc.entries                   = entries;
    return device.CreateBindGroup(&bindGroupDesc);
}

void LBlurPass::ensure_targets(const wgpu::Device& device, const wgpu::Sampler& sampler,
                               const wgpu::BindGroupLayout& postBindLayout,
                               wgpu::TextureFormat surfaceFormat, uint32_t targetW,
                               uint32_t targetH) {
    if (targetW == 0 || targetH == 0) return;
    if (m_sceneTex && m_uPostW == targetW && m_uPostH == targetH) return;

    m_uPostW        = targetW;
    m_uPostH        = targetH;
    uint32_t halfW  = std::max(1u, targetW / 2u);
    uint32_t halfH  = std::max(1u, targetH / 2u);
    uint32_t quartW = std::max(1u, targetW / 4u);
    uint32_t quartH = std::max(1u, targetH / 4u);
    auto     usage  = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding;

    auto make_rt = [&](const char* label, uint32_t w, uint32_t h) {
        wgpu::TextureDescriptor desc = {};
        desc.label                   = label;
        desc.size                    = {w, h, 1};
        desc.format                  = surfaceFormat;
        desc.usage                   = usage;
        return device.CreateTexture(&desc);
    };

    m_sceneTex     = make_rt("scene_offscreen", targetW, targetH);
    m_sceneView    = m_sceneTex.CreateView();
    m_blurHalfTex  = make_rt("blur_half", halfW, halfH);
    m_blurHalfView = m_blurHalfTex.CreateView();
    m_blurTexA     = make_rt("blur_quarter_a", quartW, quartH);
    m_blurViewA    = m_blurTexA.CreateView();
    m_blurTexB     = make_rt("blur_quarter_b", quartW, quartH);
    m_blurViewB    = m_blurTexB.CreateView();

    m_blurBgPass[0] =
        s_make_post_bind_group(device, sampler, postBindLayout, m_blurParamBufs[0], m_sceneView);
    m_blurBgPass[1] =
        s_make_post_bind_group(device, sampler, postBindLayout, m_blurParamBufs[1], m_blurHalfView);
    m_blurBgPass[2] =
        s_make_post_bind_group(device, sampler, postBindLayout, m_blurParamBufs[2], m_blurViewA);
    m_blurBgPass[3] =
        s_make_post_bind_group(device, sampler, postBindLayout, m_blurParamBufs[3], m_blurViewB);
    m_blurBgReadB =
        s_make_post_bind_group(device, sampler, postBindLayout, m_blurParamBufs[0], m_blurViewA);
    m_blitBgScene =
        s_make_post_bind_group(device, sampler, postBindLayout, m_blurParamBufs[0], m_sceneView);
}

void LBlurPass::update_params(const wgpu::Queue& queue, uint32_t targetW, uint32_t targetH,
                              float maxRadius, float dpiScale) {
    float fullW  = static_cast<float>(targetW);
    float halfH  = static_cast<float>(std::max(1u, targetH / 2u));
    float quartW = static_cast<float>(std::max(1u, targetW / 4u));
    float quartH = static_cast<float>(std::max(1u, targetH / 4u));
    float scale  = std::clamp((maxRadius / 10.0f) * dpiScale * 0.75f, 0.55f, 1.35f);

    SBlurUniform params[4] = {
        {{1.0f / fullW, 0.0f}, {0.0f, 0.0f}},
        {{0.0f, 1.0f / halfH}, {0.0f, 0.0f}},
        {{scale / quartW, 0.0f}, {0.0f, 0.0f}},
        {{0.0f, scale / quartH}, {0.0f, 0.0f}},
    };
    for (int i = 0; i < 4; ++i) {
        queue.WriteBuffer(m_blurParamBufs[i], 0, &params[i], sizeof(SBlurUniform));
    }
}

void LBlurPass::run_blur(wgpu::CommandEncoder& encoder, const wgpu::RenderPipeline& blurStepPipeline,
                         const wgpu::BindGroup& emptyBindGroup) const {
    const wgpu::TextureView* targets[4] = {&m_blurHalfView, &m_blurViewA, &m_blurViewB,
                                           &m_blurViewA};

    for (int i = 0; i < 4; ++i) {
        wgpu::RenderPassColorAttachment att = {};
        att.view                            = *targets[i];
        att.loadOp                          = wgpu::LoadOp::Clear;
        att.storeOp                         = wgpu::StoreOp::Store;

        wgpu::RenderPassDescriptor desc = {};
        desc.colorAttachmentCount       = 1;
        desc.colorAttachments           = &att;

        wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&desc);
        pass.SetPipeline(blurStepPipeline);
        pass.SetBindGroup(0, emptyBindGroup);
        pass.SetBindGroup(1, emptyBindGroup);
        pass.SetBindGroup(2, emptyBindGroup);
        pass.SetBindGroup(3, m_blurBgPass[i]);
        pass.Draw(4, 1, 0, 0);
        pass.End();
    }
}

void LBlurPass::blit_to_surface(wgpu::CommandEncoder& encoder, const wgpu::TextureView& targetView,
                                const wgpu::RenderPipeline& blitPipeline,
                                const wgpu::BindGroup&      emptyBindGroup) const {
    wgpu::RenderPassColorAttachment blitAtt = {};
    blitAtt.view                            = targetView;
    blitAtt.loadOp                          = wgpu::LoadOp::Clear;
    blitAtt.storeOp                         = wgpu::StoreOp::Store;

    wgpu::RenderPassDescriptor blitDesc = {};
    blitDesc.colorAttachmentCount       = 1;
    blitDesc.colorAttachments           = &blitAtt;

    wgpu::RenderPassEncoder blitPass = encoder.BeginRenderPass(&blitDesc);
    blitPass.SetPipeline(blitPipeline);
    blitPass.SetBindGroup(0, emptyBindGroup);
    blitPass.SetBindGroup(1, emptyBindGroup);
    blitPass.SetBindGroup(2, emptyBindGroup);
    blitPass.SetBindGroup(3, m_blitBgScene);
    blitPass.Draw(4, 1, 0, 0);
    blitPass.End();
}
