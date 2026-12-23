#pragma once

#include <Renderer/LRenderer.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
#include <webgpu/webgpu_cpp.h>

struct alignas(16) SGlobalsUniform {
    float viewport[2];
    float dpi_scale;
    float _pad;
};

struct alignas(16) SBlurUniform {
    float dir[2];
    float _pad[2];
};

struct LTexture {
    uint32_t          uId     = 0;
    uint32_t          uWidth  = 0;
    uint32_t          uHeight = 0;
    wgpu::Texture     texture = nullptr;
    wgpu::TextureView view    = nullptr;
    wgpu::BindGroup   bindGrp = nullptr;

    LTexture()                               = default;
    ~LTexture()                              = default;
    LTexture(const LTexture&)                = delete;
    LTexture& operator=(const LTexture&)     = delete;
    LTexture(LTexture&&) noexcept            = default;
    LTexture& operator=(LTexture&&) noexcept = default;
};

struct LRenderer::SImpl {
    wgpu::Instance      instance      = nullptr;
    wgpu::Surface       surface       = nullptr;
    wgpu::Adapter       adapter       = nullptr;
    wgpu::Device        device        = nullptr;
    wgpu::Queue         queue         = nullptr;
    wgpu::TextureFormat surfaceFormat = wgpu::TextureFormat::BGRA8Unorm;
    wgpu::PresentMode   presentMode   = wgpu::PresentMode::Fifo;
    uint32_t            uWidth        = 0;
    uint32_t            uHeight       = 0;
    bool                bDeviceLost   = false;

    wgpu::RenderPipeline  quadPipeline   = nullptr;
    wgpu::BindGroupLayout quadBindLayout = nullptr;
    wgpu::BindGroup       quadBindGroup  = nullptr;
    wgpu::Buffer          globalsBuffer  = nullptr;
    wgpu::Buffer          quadBuffer     = nullptr;
    size_t                uQuadCapacity  = 0;

    wgpu::RenderPipeline  glyphPipeline   = nullptr;
    wgpu::BindGroupLayout glyphBindLayout = nullptr;
    wgpu::BindGroup       glyphBindGroup  = nullptr;
    wgpu::Buffer          glyphBuffer     = nullptr;
    wgpu::Texture         atlasTexture    = nullptr;
    wgpu::TextureView     atlasView       = nullptr;
    wgpu::Sampler         linearSampler   = nullptr;
    uint32_t              uAtlasW         = 0;
    uint32_t              uAtlasH         = 0;
    size_t                uGlyphCapacity  = 0;

    wgpu::RenderPipeline                      imagePipeline   = nullptr;
    wgpu::BindGroupLayout                     imageBindLayout = nullptr;
    wgpu::Buffer                              imageBuffer     = nullptr;
    size_t                                    uImageCapacity  = 0;
    uint32_t                                  uNextTexId      = 1;
    uint32_t                                  uCheckmarkTexId = 0;
    uint32_t                                  uChevronTexId   = 0;
    std::unordered_map<uint32_t, LTexture>    textures;
    std::unordered_map<std::string, uint32_t> imagePathCache;

    wgpu::BindGroupLayout emptyBindLayout  = nullptr;
    wgpu::BindGroup       emptyBindGroup   = nullptr;
    wgpu::BindGroupLayout postBindLayout   = nullptr;
    wgpu::RenderPipeline  blurQuadPipeline = nullptr;
    wgpu::RenderPipeline  blurStepPipeline = nullptr;
    wgpu::RenderPipeline  blitPipeline     = nullptr;
    wgpu::Buffer          blurParamBufs[4] = {};
    wgpu::Texture         sceneTex         = nullptr;
    wgpu::TextureView     sceneView        = nullptr;
    wgpu::Texture         blurHalfTex      = nullptr;
    wgpu::TextureView     blurHalfView     = nullptr;
    wgpu::Texture         blurTexA         = nullptr;
    wgpu::TextureView     blurViewA        = nullptr;
    wgpu::Texture         blurTexB         = nullptr;
    wgpu::TextureView     blurViewB        = nullptr;
    wgpu::BindGroup       blurBgPass[4]    = {};
    wgpu::BindGroup       blurBgReadB      = nullptr;
    wgpu::BindGroup       blitBgScene      = nullptr;
    uint32_t              uPostW           = 0;
    uint32_t              uPostH           = 0;

    bool ensure_storage_buffer(wgpu::Buffer& buffer, size_t& capacity, size_t requiredCount,
                               size_t elementBytes, size_t minCapacity, const char* label);
    void write_texture_2d(const wgpu::Texture& texture, const uint8_t* srcPixels,
                          uint32_t srcRowBytes, uint32_t destX, uint32_t destY, uint32_t w,
                          uint32_t h, uint32_t bytesPerPixel);
    wgpu::BindGroup make_textured_bind_group(const wgpu::BindGroupLayout& layout,
                                             const wgpu::Buffer& buffer, size_t bufferBytes,
                                             const wgpu::TextureView& view);
    void            rebuild_quad_bind_group();
    void            rebuild_glyph_bind_group();
    void            rebuild_image_bind_groups();
    wgpu::BindGroup make_post_bind_group(const wgpu::Buffer&      params,
                                         const wgpu::TextureView& view);
    void            ensure_post_targets(uint32_t targetW, uint32_t targetH);
    void            run_blur_passes(wgpu::CommandEncoder& encoder);
    void            configure_surface(uint32_t w, uint32_t h);
    void            encode_scene_pass(wgpu::CommandEncoder& encoder, const wgpu::TextureView& view,
                                      uint32_t targetW, uint32_t targetH, SScene& scene,
                                      float logicalW, float logicalH, float dpiScale,
                                      SColor clearColor);
};

std::vector<uint8_t> rasterize_checkmark_rgba(uint32_t size);
std::vector<uint8_t> rasterize_chevron_rgba(uint32_t size);
