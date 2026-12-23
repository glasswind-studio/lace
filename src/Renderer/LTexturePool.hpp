#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <webgpu/webgpu_cpp.h>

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

class LTexturePool {
public:
    void init_builtin_icons(const wgpu::Device& device, const wgpu::Queue& queue,
                            const wgpu::Sampler& sampler, const wgpu::BindGroupLayout& imageLayout,
                            const wgpu::Buffer& imageBuffer, size_t imageBufferBytes);
    void shutdown();

    bool upload_font_atlas(const wgpu::Device& device, const wgpu::Queue& queue,
                           const uint8_t* pixels, uint32_t width, uint32_t height,
                           bool& outRecreated);
    bool upload_font_atlas_region(const wgpu::Device& device, const wgpu::Queue& queue,
                                  const uint8_t* pixels, uint32_t atlasW, uint32_t atlasH,
                                  uint32_t x, uint32_t y, uint32_t w, uint32_t h,
                                  bool& outRecreated);

    uint32_t load_image_file(const wgpu::Device& device, const wgpu::Queue& queue,
                             const wgpu::Sampler&         sampler,
                             const wgpu::BindGroupLayout& imageLayout,
                             const wgpu::Buffer& imageBuffer, size_t imageBufferBytes,
                             const std::string& path);
    uint32_t create_rgba(const wgpu::Device& device, const wgpu::Queue& queue,
                         const wgpu::Sampler& sampler, const wgpu::BindGroupLayout& imageLayout,
                         const wgpu::Buffer& imageBuffer, size_t imageBufferBytes,
                         const uint8_t* rgba, uint32_t width, uint32_t height);

    void rebuild_image_bind_groups(const wgpu::Device& device, const wgpu::Sampler& sampler,
                                   const wgpu::BindGroupLayout& imageLayout,
                                   const wgpu::Buffer& imageBuffer, size_t imageBufferBytes);

    bool            texture_size(uint32_t textureId, uint32_t& outW, uint32_t& outH) const noexcept;
    wgpu::BindGroup find_bind_group(uint32_t textureId) const noexcept;

    const wgpu::TextureView& atlas_view() const noexcept { return m_atlasView; }

    uint32_t checkmark_id() const noexcept { return m_uCheckmarkTexId; }

    uint32_t chevron_id() const noexcept { return m_uChevronTexId; }

    static wgpu::BindGroup make_textured_bind_group(const wgpu::Device&          device,
                                                    const wgpu::Sampler&         sampler,
                                                    const wgpu::BindGroupLayout& layout,
                                                    const wgpu::Buffer&          buffer,
                                                    size_t                       bufferBytes,
                                                    const wgpu::TextureView&     view);

private:
    static void s_write_texture_2d(const wgpu::Queue& queue, const wgpu::Texture& texture,
                                   const uint8_t* srcPixels, uint32_t srcRowBytes, uint32_t destX,
                                   uint32_t destY, uint32_t w, uint32_t h, uint32_t bytesPerPixel);

    wgpu::Texture                             m_atlasTexture    = nullptr;
    wgpu::TextureView                         m_atlasView       = nullptr;
    uint32_t                                  m_uAtlasW         = 0;
    uint32_t                                  m_uAtlasH         = 0;
    uint32_t                                  m_uNextTexId      = 1;
    uint32_t                                  m_uCheckmarkTexId = 0;
    uint32_t                                  m_uChevronTexId   = 0;
    std::unordered_map<uint32_t, LTexture>    m_textures;
    std::unordered_map<std::string, uint32_t> m_imagePathCache;
};
