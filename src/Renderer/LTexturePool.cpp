#include "LTexturePool.hpp"

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

namespace {

float dist_segment(float px, float py, float ax, float ay, float bx, float by) noexcept {
    float pax  = px - ax;
    float pay  = py - ay;
    float bax  = bx - ax;
    float bay  = by - ay;
    float proj = std::clamp((pax * bax + pay * bay) / (bax * bax + bay * bay), 0.0f, 1.0f);
    float dx   = pax - bax * proj;
    float dy   = pay - bay * proj;
    return std::sqrt(dx * dx + dy * dy);
}

std::vector<uint8_t> rasterize_checkmark_rgba(uint32_t size) {
    std::vector<uint8_t> pixels(static_cast<size_t>(size) * size * 4u, 255);
    float                invSize   = 1.0f / static_cast<float>(size);
    float                strokeRad = 0.095f;
    float                aaWidth   = 1.25f * invSize;

    for (uint32_t y = 0; y < size; ++y) {
        for (uint32_t x = 0; x < size; ++x) {
            float u        = (static_cast<float>(x) + 0.5f) * invSize;
            float v        = (static_cast<float>(y) + 0.5f) * invSize;
            float leg1     = dist_segment(u, v, 0.18f, 0.53f, 0.41f, 0.76f);
            float leg2     = dist_segment(u, v, 0.41f, 0.76f, 0.83f, 0.25f);
            float signedD  = std::min(leg1, leg2) - strokeRad;
            float coverage = std::clamp((aaWidth - signedD) / (2.0f * aaWidth), 0.0f, 1.0f);
            pixels[(static_cast<size_t>(y) * size + x) * 4u + 3u] =
                static_cast<uint8_t>(std::round(coverage * 255.0f));
        }
    }

    return pixels;
}

std::vector<uint8_t> rasterize_chevron_rgba(uint32_t size) {
    std::vector<uint8_t> pixels(static_cast<size_t>(size) * size * 4u, 255);
    float                invSize   = 1.0f / static_cast<float>(size);
    float                strokeRad = 0.085f;
    float                aaWidth   = 1.25f * invSize;

    for (uint32_t y = 0; y < size; ++y) {
        for (uint32_t x = 0; x < size; ++x) {
            float u        = (static_cast<float>(x) + 0.5f) * invSize;
            float v        = (static_cast<float>(y) + 0.5f) * invSize;
            float leg1     = dist_segment(u, v, 0.22f, 0.36f, 0.50f, 0.64f);
            float leg2     = dist_segment(u, v, 0.50f, 0.64f, 0.78f, 0.36f);
            float signedD  = std::min(leg1, leg2) - strokeRad;
            float coverage = std::clamp((aaWidth - signedD) / (2.0f * aaWidth), 0.0f, 1.0f);
            pixels[(static_cast<size_t>(y) * size + x) * 4u + 3u] =
                static_cast<uint8_t>(std::round(coverage * 255.0f));
        }
    }

    return pixels;
}

} // namespace

wgpu::BindGroup LTexturePool::make_textured_bind_group(const wgpu::Device&          device,
                                                       const wgpu::Sampler&         sampler,
                                                       const wgpu::BindGroupLayout& layout,
                                                       const wgpu::Buffer&          buffer,
                                                       size_t                       bufferBytes,
                                                       const wgpu::TextureView&     view) {
    wgpu::BindGroupEntry entries[3] = {};
    entries[0].binding              = 0;
    entries[0].buffer               = buffer;
    entries[0].size                 = bufferBytes;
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

void LTexturePool::s_write_texture_2d(const wgpu::Queue& queue, const wgpu::Texture& texture,
                                      const uint8_t* srcPixels, uint32_t srcRowBytes,
                                      uint32_t destX, uint32_t destY, uint32_t w, uint32_t h,
                                      uint32_t bytesPerPixel) {
    uint32_t             copyRowBytes = w * bytesPerPixel;
    uint32_t             alignedRow   = (copyRowBytes + 255u) & ~255u;
    std::vector<uint8_t> staging(static_cast<size_t>(alignedRow) * h, 0);

    for (uint32_t row = 0; row < h; ++row) {
        std::memcpy(staging.data() + static_cast<size_t>(row) * alignedRow,
                    srcPixels + static_cast<size_t>(destY + row) * srcRowBytes +
                        static_cast<size_t>(destX) * bytesPerPixel,
                    copyRowBytes);
    }

    wgpu::TexelCopyTextureInfo copyDest = {};
    copyDest.texture                    = texture;
    copyDest.origin                     = {destX, destY, 0};

    wgpu::TexelCopyBufferLayout dataLayout = {};
    dataLayout.bytesPerRow                 = alignedRow;
    dataLayout.rowsPerImage                = h;

    wgpu::Extent3D extent = {w, h, 1};
    queue.WriteTexture(&copyDest, staging.data(), staging.size(), &dataLayout, &extent);
}

void LTexturePool::init_builtin_icons(const wgpu::Device& device, const wgpu::Queue& queue,
                                      const wgpu::Sampler&         sampler,
                                      const wgpu::BindGroupLayout& imageLayout,
                                      const wgpu::Buffer& imageBuffer, size_t imageBufferBytes) {
    auto checkmarkPixels = rasterize_checkmark_rgba(64);
    m_uCheckmarkTexId    = create_rgba(device, queue, sampler, imageLayout, imageBuffer,
                                       imageBufferBytes, checkmarkPixels.data(), 64, 64);

    auto chevronPixels = rasterize_chevron_rgba(64);
    m_uChevronTexId    = create_rgba(device, queue, sampler, imageLayout, imageBuffer,
                                     imageBufferBytes, chevronPixels.data(), 64, 64);
}

void LTexturePool::shutdown() {
    m_textures.clear();
    m_imagePathCache.clear();
    m_uCheckmarkTexId = 0;
    m_uChevronTexId   = 0;
    m_atlasView       = nullptr;
    m_atlasTexture    = nullptr;
    m_uAtlasW = m_uAtlasH = 0;
}

bool LTexturePool::upload_font_atlas(const wgpu::Device& device, const wgpu::Queue& queue,
                                     const uint8_t* pixels, uint32_t width, uint32_t height,
                                     bool& outRecreated) {
    outRecreated = false;
    if (!device || !pixels || width == 0 || height == 0) return false;

    if (!m_atlasTexture || m_uAtlasW != width || m_uAtlasH != height) {
        wgpu::TextureDescriptor textureDesc = {};
        textureDesc.label                   = "font_atlas";
        textureDesc.size                    = {width, height, 1};
        textureDesc.format                  = wgpu::TextureFormat::R8Unorm;
        textureDesc.usage = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
        m_atlasTexture    = device.CreateTexture(&textureDesc);
        m_atlasView       = m_atlasTexture.CreateView();
        m_uAtlasW         = width;
        m_uAtlasH         = height;
        outRecreated      = true;
    }

    s_write_texture_2d(queue, m_atlasTexture, pixels, width, 0, 0, width, height, 1);
    return true;
}

bool LTexturePool::upload_font_atlas_region(const wgpu::Device& device, const wgpu::Queue& queue,
                                            const uint8_t* pixels, uint32_t atlasW, uint32_t atlasH,
                                            uint32_t x, uint32_t y, uint32_t w, uint32_t h,
                                            bool& outRecreated) {
    outRecreated = false;
    if (!device || !pixels || w == 0 || h == 0 || x >= atlasW || y >= atlasH || w > atlasW - x ||
        h > atlasH - y)
        return false;

    if (!m_atlasTexture || m_uAtlasW != atlasW || m_uAtlasH != atlasH) {
        return upload_font_atlas(device, queue, pixels, atlasW, atlasH, outRecreated);
    }

    s_write_texture_2d(queue, m_atlasTexture, pixels, atlasW, x, y, w, h, 1);
    return true;
}

uint32_t LTexturePool::load_image_file(const wgpu::Device& device, const wgpu::Queue& queue,
                                       const wgpu::Sampler&         sampler,
                                       const wgpu::BindGroupLayout& imageLayout,
                                       const wgpu::Buffer& imageBuffer, size_t imageBufferBytes,
                                       const std::string& path) {
    if (auto it = m_imagePathCache.find(path); it != m_imagePathCache.end()) {
        return it->second;
    }

    int      width = 0, height = 0, channels = 0;
    uint8_t* pixels = stbi_load(path.c_str(), &width, &height, &channels, 4);
    if (!pixels || width <= 0 || height <= 0) {
        std::fprintf(stderr, "[Renderer] stbi_load failed for %s\n", path.c_str());
        if (pixels) stbi_image_free(pixels);
        return 0;
    }

    uint32_t id = create_rgba(device, queue, sampler, imageLayout, imageBuffer, imageBufferBytes,
                              pixels, static_cast<uint32_t>(width), static_cast<uint32_t>(height));
    stbi_image_free(pixels);
    if (id != 0) m_imagePathCache[path] = id;
    return id;
}

uint32_t LTexturePool::create_rgba(const wgpu::Device& device, const wgpu::Queue& queue,
                                   const wgpu::Sampler&         sampler,
                                   const wgpu::BindGroupLayout& imageLayout,
                                   const wgpu::Buffer& imageBuffer, size_t imageBufferBytes,
                                   const uint8_t* rgba, uint32_t width, uint32_t height) {
    if (!device || !rgba || width == 0 || height == 0) return 0;

    wgpu::TextureDescriptor textureDesc = {};
    textureDesc.label                   = "ui_image";
    textureDesc.size                    = {width, height, 1};
    textureDesc.format                  = wgpu::TextureFormat::RGBA8Unorm;
    textureDesc.usage            = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
    wgpu::Texture     gpuTexture = device.CreateTexture(&textureDesc);
    wgpu::TextureView view       = gpuTexture.CreateView();
    s_write_texture_2d(queue, gpuTexture, rgba, width * 4u, 0, 0, width, height, 4);

    uint32_t        id        = m_uNextTexId++;
    wgpu::BindGroup bindGroup =
        make_textured_bind_group(device, sampler, imageLayout, imageBuffer, imageBufferBytes, view);

    LTexture entry;
    entry.uId     = id;
    entry.uWidth  = width;
    entry.uHeight = height;
    entry.texture = std::move(gpuTexture);
    entry.view    = std::move(view);
    entry.bindGrp = std::move(bindGroup);
    m_textures.emplace(id, std::move(entry));
    return id;
}

void LTexturePool::rebuild_image_bind_groups(const wgpu::Device&          device,
                                             const wgpu::Sampler&         sampler,
                                             const wgpu::BindGroupLayout& imageLayout,
                                             const wgpu::Buffer&          imageBuffer,
                                             size_t                       imageBufferBytes) {
    if (!imageBuffer || !sampler) return;

    for (auto& [id, texture] : m_textures) {
        texture.bindGrp = make_textured_bind_group(device, sampler, imageLayout, imageBuffer,
                                                   imageBufferBytes, texture.view);
    }
}

bool LTexturePool::texture_size(uint32_t textureId, uint32_t& outW, uint32_t& outH) const noexcept {
    auto it = m_textures.find(textureId);
    if (it == m_textures.end()) return false;

    outW = it->second.uWidth;
    outH = it->second.uHeight;
    return true;
}

wgpu::BindGroup LTexturePool::find_bind_group(uint32_t textureId) const noexcept {
    auto it = m_textures.find(textureId);
    return (it != m_textures.end()) ? it->second.bindGrp : nullptr;
}
