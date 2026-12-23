#pragma once

#include <cstdint>
#include <webgpu/webgpu_cpp.h>

class LBlurPass {
public:
    void init(const wgpu::Device& device);
    void shutdown();

    void ensure_targets(const wgpu::Device& device, const wgpu::Sampler& sampler,
                        const wgpu::BindGroupLayout& postBindLayout,
                        wgpu::TextureFormat surfaceFormat, uint32_t targetW, uint32_t targetH);
    void update_params(const wgpu::Queue& queue, uint32_t targetW, uint32_t targetH,
                       float maxRadius, float dpiScale);
    void run_blur(wgpu::CommandEncoder& encoder, const wgpu::RenderPipeline& blurStepPipeline,
                  const wgpu::BindGroup& emptyBindGroup) const;
    void blit_to_surface(wgpu::CommandEncoder& encoder, const wgpu::TextureView& targetView,
                         const wgpu::RenderPipeline& blitPipeline,
                         const wgpu::BindGroup&      emptyBindGroup) const;

    const wgpu::TextureView& scene_view() const noexcept { return m_sceneView; }

    const wgpu::BindGroup& blur_read_group() const noexcept { return m_blurBgReadB; }

private:
    static wgpu::BindGroup s_make_post_bind_group(const wgpu::Device&          device,
                                                  const wgpu::Sampler&         sampler,
                                                  const wgpu::BindGroupLayout& layout,
                                                  const wgpu::Buffer&          params,
                                                  const wgpu::TextureView&     view);

    wgpu::Buffer      m_blurParamBufs[4] = {};
    wgpu::Texture     m_sceneTex         = nullptr;
    wgpu::TextureView m_sceneView        = nullptr;
    wgpu::Texture     m_blurHalfTex      = nullptr;
    wgpu::TextureView m_blurHalfView     = nullptr;
    wgpu::Texture     m_blurTexA         = nullptr;
    wgpu::TextureView m_blurViewA        = nullptr;
    wgpu::Texture     m_blurTexB         = nullptr;
    wgpu::TextureView m_blurViewB        = nullptr;
    wgpu::BindGroup   m_blurBgPass[4]    = {};
    wgpu::BindGroup   m_blurBgReadB      = nullptr;
    wgpu::BindGroup   m_blitBgScene      = nullptr;
    uint32_t          m_uPostW           = 0;
    uint32_t          m_uPostH           = 0;
};
