#include <Renderer/LRenderer.hpp>
#include <Window/LWindow.hpp>
#include <embedded_shaders.hpp>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <vector>
#include <webgpu/webgpu_cpp.h>

namespace {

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

const char* device_lost_reason_str(wgpu::DeviceLostReason reason) noexcept {
    switch (reason) {
    case wgpu::DeviceLostReason::Destroyed:
        return "Destroyed";
    case wgpu::DeviceLostReason::CallbackCancelled:
        return "CallbackCancelled";
    case wgpu::DeviceLostReason::FailedCreation:
        return "FailedCreation";
    default:
        return "Unknown";
    }
}

} // namespace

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
                               size_t elementBytes, size_t minCapacity, const char* label) {
        if (requiredCount <= capacity && buffer) return false;

        size_t nextCapacity = capacity ? capacity : minCapacity;
        while (nextCapacity < requiredCount)
            nextCapacity *= 2;
        capacity = nextCapacity;

        wgpu::BufferDescriptor bufferDesc = {};
        bufferDesc.label                  = label;
        bufferDesc.size                   = capacity * elementBytes;
        bufferDesc.usage                  = wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst;
        buffer                            = device.CreateBuffer(&bufferDesc);
        return true;
    }

    void write_texture_2d(const wgpu::Texture& texture, const uint8_t* srcPixels,
                          uint32_t srcRowBytes, uint32_t destX, uint32_t destY, uint32_t w,
                          uint32_t h, uint32_t bytesPerPixel) {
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

    wgpu::BindGroup make_textured_bind_group(const wgpu::BindGroupLayout& layout,
                                             const wgpu::Buffer& buffer, size_t bufferBytes,
                                             const wgpu::TextureView& view) {
        wgpu::BindGroupEntry entries[3] = {};
        entries[0].binding              = 0;
        entries[0].buffer               = buffer;
        entries[0].size                 = bufferBytes;
        entries[1].binding              = 1;
        entries[1].textureView          = view;
        entries[2].binding              = 2;
        entries[2].sampler              = linearSampler;

        wgpu::BindGroupDescriptor bindGroupDesc = {};
        bindGroupDesc.layout                    = layout;
        bindGroupDesc.entryCount                = 3;
        bindGroupDesc.entries                   = entries;
        return device.CreateBindGroup(&bindGroupDesc);
    }

    void rebuild_quad_bind_group() {
        wgpu::BindGroupEntry entries[2] = {};
        entries[0].binding              = 0;
        entries[0].buffer               = globalsBuffer;
        entries[0].size                 = sizeof(SGlobalsUniform);
        entries[1].binding              = 1;
        entries[1].buffer               = quadBuffer;
        entries[1].size                 = uQuadCapacity * sizeof(SQuadInstance);

        wgpu::BindGroupDescriptor bindGroupDesc = {};
        bindGroupDesc.layout                    = quadBindLayout;
        bindGroupDesc.entryCount                = 2;
        bindGroupDesc.entries                   = entries;
        quadBindGroup                           = device.CreateBindGroup(&bindGroupDesc);
    }

    void rebuild_glyph_bind_group() {
        if (!glyphBuffer || !atlasView || !linearSampler) return;

        glyphBindGroup = make_textured_bind_group(
            glyphBindLayout, glyphBuffer, uGlyphCapacity * sizeof(SGlyphInstance), atlasView);
    }

    void rebuild_image_bind_groups() {
        if (!imageBuffer || !linearSampler) return;

        for (auto& [id, texture] : textures) {
            texture.bindGrp =
                make_textured_bind_group(imageBindLayout, imageBuffer,
                                         uImageCapacity * sizeof(SImageInstance), texture.view);
        }
    }

    wgpu::BindGroup make_post_bind_group(const wgpu::Buffer&      params,
                                         const wgpu::TextureView& view) {
        wgpu::BindGroupEntry entries[3] = {};
        entries[0].binding              = 0;
        entries[0].buffer               = params;
        entries[0].size                 = sizeof(SBlurUniform);
        entries[1].binding              = 1;
        entries[1].textureView          = view;
        entries[2].binding              = 2;
        entries[2].sampler              = linearSampler;

        wgpu::BindGroupDescriptor bindGroupDesc = {};
        bindGroupDesc.layout                    = postBindLayout;
        bindGroupDesc.entryCount                = 3;
        bindGroupDesc.entries                   = entries;
        return device.CreateBindGroup(&bindGroupDesc);
    }

    void ensure_post_targets(uint32_t targetW, uint32_t targetH) {
        if (targetW == 0 || targetH == 0) return;
        if (sceneTex && uPostW == targetW && uPostH == targetH) return;

        uPostW          = targetW;
        uPostH          = targetH;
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

        sceneTex     = make_rt("scene_offscreen", targetW, targetH);
        sceneView    = sceneTex.CreateView();
        blurHalfTex  = make_rt("blur_half", halfW, halfH);
        blurHalfView = blurHalfTex.CreateView();
        blurTexA     = make_rt("blur_quarter_a", quartW, quartH);
        blurViewA    = blurTexA.CreateView();
        blurTexB     = make_rt("blur_quarter_b", quartW, quartH);
        blurViewB    = blurTexB.CreateView();

        blurBgPass[0] = make_post_bind_group(blurParamBufs[0], sceneView);
        blurBgPass[1] = make_post_bind_group(blurParamBufs[1], blurHalfView);
        blurBgPass[2] = make_post_bind_group(blurParamBufs[2], blurViewA);
        blurBgPass[3] = make_post_bind_group(blurParamBufs[3], blurViewB);
        blurBgReadB   = make_post_bind_group(blurParamBufs[0], blurViewA);
        blitBgScene   = make_post_bind_group(blurParamBufs[0], sceneView);
    }

    void run_blur_passes(wgpu::CommandEncoder& encoder) {
        const wgpu::TextureView* targets[4] = {&blurHalfView, &blurViewA, &blurViewB, &blurViewA};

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
            pass.SetBindGroup(3, blurBgPass[i]);
            pass.Draw(4, 1, 0, 0);
            pass.End();
        }
    }

    void configure_surface(uint32_t w, uint32_t h) {
        uWidth  = w;
        uHeight = h;
        if (w == 0 || h == 0) return;

        wgpu::SurfaceConfiguration config = {};
        config.device                     = device;
        config.format                     = surfaceFormat;
        config.usage                      = wgpu::TextureUsage::RenderAttachment;
        config.width                      = w;
        config.height                     = h;
        config.presentMode                = presentMode;
        config.alphaMode                  = wgpu::CompositeAlphaMode::Auto;
        surface.Configure(&config);
    }

    void encode_scene_pass(wgpu::CommandEncoder& encoder, const wgpu::TextureView& view,
                           uint32_t targetW, uint32_t targetH, SScene& scene, float logicalW,
                           float logicalH, float dpiScale, SColor clearColor) {
        scene.finalize_batches();

        SGlobalsUniform globals = {{logicalW, logicalH}, dpiScale, 0.0f};
        queue.WriteBuffer(globalsBuffer, 0, &globals, sizeof(globals));

        if (!scene.quads.empty()) {
            if (ensure_storage_buffer(quadBuffer, uQuadCapacity, scene.quads.size(),
                                      sizeof(SQuadInstance), 256, "quad_instances")) {
                rebuild_quad_bind_group();
            }
            queue.WriteBuffer(quadBuffer, 0, scene.quads.data(),
                              scene.quads.size() * sizeof(SQuadInstance));
        }

        if (!scene.glyphs.empty() && glyphBindGroup) {
            if (ensure_storage_buffer(glyphBuffer, uGlyphCapacity, scene.glyphs.size(),
                                      sizeof(SGlyphInstance), 512, "glyph_instances")) {
                rebuild_glyph_bind_group();
            }
            queue.WriteBuffer(glyphBuffer, 0, scene.glyphs.data(),
                              scene.glyphs.size() * sizeof(SGlyphInstance));
        }

        if (!scene.images.empty()) {
            if (ensure_storage_buffer(imageBuffer, uImageCapacity, scene.images.size(),
                                      sizeof(SImageInstance), 64, "image_instances")) {
                rebuild_image_bind_groups();
            }
            queue.WriteBuffer(imageBuffer, 0, scene.images.data(),
                              scene.images.size() * sizeof(SImageInstance));
        }

        bool useBlur = scene.has_backdrop_blur() && targetW > 0 && targetH > 0;
        if (useBlur) {
            ensure_post_targets(targetW, targetH);

            float maxRadius = 8.0f;
            for (const SDrawBatch& batch : scene.batches) {
                if (batch.eKind != EBatchKind::BlurQuad) continue;
                for (uint32_t i = 0; i < batch.uCount; ++i) {
                    maxRadius = std::max(maxRadius, scene.quads[batch.uFirst + i].backdrop_radius);
                }
            }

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
                queue.WriteBuffer(blurParamBufs[i], 0, &params[i], sizeof(SBlurUniform));
            }
        }

        const wgpu::TextureView& activeView = useBlur ? sceneView : view;
        auto                     open_pass  = [&](bool shouldClear) {
            wgpu::RenderPassColorAttachment colorAttachment = {};
            colorAttachment.view                            = activeView;
            colorAttachment.loadOp     = shouldClear ? wgpu::LoadOp::Clear : wgpu::LoadOp::Load;
            colorAttachment.storeOp    = wgpu::StoreOp::Store;
            colorAttachment.clearValue = {clearColor.r, clearColor.g, clearColor.b, clearColor.a};

            wgpu::RenderPassDescriptor passDesc = {};
            passDesc.colorAttachmentCount       = 1;
            passDesc.colorAttachments           = &colorAttachment;

            wgpu::RenderPassEncoder pass = encoder.BeginRenderPass(&passDesc);
            pass.SetBindGroup(0, quadBindGroup);
            return pass;
        };

        wgpu::RenderPassEncoder pass = open_pass(true);

        for (const SDrawBatch& batch : scene.batches) {
            if (batch.eKind == EBatchKind::Quad) {
                pass.SetPipeline(quadPipeline);
                pass.Draw(4, batch.uCount, 0, batch.uFirst);
            } else if (batch.eKind == EBatchKind::BlurQuad && useBlur) {
                pass.End();
                run_blur_passes(encoder);
                pass = open_pass(false);
                pass.SetPipeline(blurQuadPipeline);
                pass.SetBindGroup(1, emptyBindGroup);
                pass.SetBindGroup(2, emptyBindGroup);
                pass.SetBindGroup(3, blurBgReadB);
                pass.Draw(4, batch.uCount, 0, batch.uFirst);
            } else if (batch.eKind == EBatchKind::Glyph && glyphBindGroup) {
                pass.SetPipeline(glyphPipeline);
                pass.SetBindGroup(1, glyphBindGroup);
                pass.Draw(4, batch.uCount, 0, batch.uFirst);
            } else if (batch.eKind == EBatchKind::Image) {
                auto it = textures.find(batch.uTexId);
                if (it != textures.end() && it->second.bindGrp) {
                    pass.SetPipeline(imagePipeline);
                    if (glyphBindGroup) pass.SetBindGroup(1, glyphBindGroup);
                    pass.SetBindGroup(2, it->second.bindGrp);
                    pass.Draw(4, batch.uCount, 0, batch.uFirst);
                }
            }
        }

        pass.End();

        if (useBlur) {
            wgpu::RenderPassColorAttachment blitAtt = {};
            blitAtt.view                            = view;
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
            blitPass.SetBindGroup(3, blitBgScene);
            blitPass.Draw(4, 1, 0, 0);
            blitPass.End();
        }
    }
};

LRenderer::LRenderer() : m_pImpl(std::make_unique<SImpl>()) {}

LRenderer::~LRenderer() {
    shutdown();
}

LRenderer::LRenderer(LRenderer&&) noexcept            = default;
LRenderer& LRenderer::operator=(LRenderer&&) noexcept = default;

bool LRenderer::init(const LWindow& window) {
    SImpl& impl = *m_pImpl;

    wgpu::InstanceDescriptor instanceDesc = {};
    impl.instance                         = wgpu::CreateInstance(&instanceDesc);
    if (!impl.instance) {
        std::fprintf(stderr, "[Renderer] Failed to create wgpu::Instance\n");
        return false;
    }

    impl.surface = window.create_surface(impl.instance);
    if (!impl.surface) {
        std::fprintf(stderr, "[Renderer] Failed to create wgpu::Surface\n");
        return false;
    }

    wgpu::RequestAdapterOptions adapterOptions = {};
    adapterOptions.compatibleSurface           = impl.surface;
    adapterOptions.powerPreference             = wgpu::PowerPreference::HighPerformance;

    bool requestDone = false;
    impl.instance.RequestAdapter(
        &adapterOptions, wgpu::CallbackMode::AllowProcessEvents,
        [&](wgpu::RequestAdapterStatus status, wgpu::Adapter adapter, wgpu::StringView message) {
            if (status == wgpu::RequestAdapterStatus::Success)
                impl.adapter = std::move(adapter);
            else
                std::fprintf(stderr, "[Renderer] RequestAdapter failed: %.*s\n",
                             static_cast<int>(message.length), message.data);
            requestDone = true;
        });

    while (!requestDone)
        impl.instance.ProcessEvents();
    if (!impl.adapter) return false;

    wgpu::DeviceDescriptor deviceDesc = {};
    deviceDesc.label                  = "Lace Device";
    deviceDesc.SetDeviceLostCallback(
        wgpu::CallbackMode::AllowSpontaneous,
        [&impl](const wgpu::Device&, wgpu::DeviceLostReason reason, wgpu::StringView message) {
            if (reason != wgpu::DeviceLostReason::Destroyed) {
                impl.bDeviceLost = true;
                std::fprintf(stderr, "[WebGPU] DeviceLost (%s): %.*s\n",
                             device_lost_reason_str(reason), static_cast<int>(message.length),
                             message.data);
            }
        });
    deviceDesc.SetUncapturedErrorCallback([](const wgpu::Device&, wgpu::ErrorType type,
                                             wgpu::StringView message) {
        std::fprintf(stderr, "[WebGPU] UncapturedError (%u): %.*s\n", static_cast<uint32_t>(type),
                     static_cast<int>(message.length), message.data);
    });

    requestDone = false;
    impl.adapter.RequestDevice(
        &deviceDesc, wgpu::CallbackMode::AllowProcessEvents,
        [&](wgpu::RequestDeviceStatus status, wgpu::Device device, wgpu::StringView message) {
            if (status == wgpu::RequestDeviceStatus::Success)
                impl.device = std::move(device);
            else
                std::fprintf(stderr, "[Renderer] RequestDevice failed: %.*s\n",
                             static_cast<int>(message.length), message.data);
            requestDone = true;
        });

    while (!requestDone)
        impl.instance.ProcessEvents();
    if (!impl.device) return false;
    impl.queue = impl.device.GetQueue();

    wgpu::SurfaceCapabilities caps = {};
    impl.surface.GetCapabilities(impl.adapter, &caps);
    if (caps.formatCount > 0) {
        impl.surfaceFormat = caps.formats[0];

        for (size_t i = 0; i < caps.formatCount; ++i) {
            if (caps.formats[i] == wgpu::TextureFormat::BGRA8Unorm ||
                caps.formats[i] == wgpu::TextureFormat::RGBA8Unorm) {
                impl.surfaceFormat = caps.formats[i];
                break;
            }
        }
    }

    impl.presentMode = wgpu::PresentMode::Fifo;
    for (size_t i = 0; i < caps.presentModeCount; ++i) {
        if (caps.presentModes[i] == wgpu::PresentMode::Mailbox) {
            impl.presentMode = wgpu::PresentMode::Mailbox;
            break;
        }
        if (caps.presentModes[i] == wgpu::PresentMode::Immediate) {
            impl.presentMode = wgpu::PresentMode::Immediate;
        }
    }

    if (!window.is_minimized()) {
        impl.configure_surface(window.physical_width(), window.physical_height());
    }

    wgpu::ShaderSourceWGSL wgslSource       = {};
    wgslSource.code                         = {kUiSdfWgsl.data(), kUiSdfWgsl.size()};
    wgpu::ShaderModuleDescriptor shaderDesc = {};
    shaderDesc.nextInChain                  = &wgslSource;
    shaderDesc.label                        = "ui_sdf_embedded";
    wgpu::ShaderModule shader               = impl.device.CreateShaderModule(&shaderDesc);
    if (!shader) {
        std::fprintf(stderr, "[Renderer] Failed to compile embedded ui_sdf.wgsl\n");
        return false;
    }

    const auto kVertexFragment = wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Fragment;
    wgpu::BindGroupLayoutEntry group0Entries[2] = {};
    group0Entries[0].binding                    = 0;
    group0Entries[0].visibility                 = kVertexFragment;
    group0Entries[0].buffer.type                = wgpu::BufferBindingType::Uniform;
    group0Entries[1].binding                    = 1;
    group0Entries[1].visibility                 = kVertexFragment;
    group0Entries[1].buffer.type                = wgpu::BufferBindingType::ReadOnlyStorage;

    wgpu::BindGroupLayoutDescriptor group0Desc = {};
    group0Desc.entryCount                      = 2;
    group0Desc.entries                         = group0Entries;
    impl.quadBindLayout                        = impl.device.CreateBindGroupLayout(&group0Desc);

    wgpu::BindGroupLayoutEntry texturedEntries[3] = {};
    texturedEntries[0].binding                    = 0;
    texturedEntries[0].visibility                 = kVertexFragment;
    texturedEntries[0].buffer.type                = wgpu::BufferBindingType::ReadOnlyStorage;
    texturedEntries[1].binding                    = 1;
    texturedEntries[1].visibility                 = wgpu::ShaderStage::Fragment;
    texturedEntries[1].texture.sampleType         = wgpu::TextureSampleType::Float;
    texturedEntries[1].texture.viewDimension      = wgpu::TextureViewDimension::e2D;
    texturedEntries[2].binding                    = 2;
    texturedEntries[2].visibility                 = wgpu::ShaderStage::Fragment;
    texturedEntries[2].sampler.type               = wgpu::SamplerBindingType::Filtering;

    wgpu::BindGroupLayoutDescriptor texturedGroupDesc = {};
    texturedGroupDesc.entryCount                      = 3;
    texturedGroupDesc.entries                         = texturedEntries;
    impl.glyphBindLayout = impl.device.CreateBindGroupLayout(&texturedGroupDesc);
    impl.imageBindLayout = impl.device.CreateBindGroupLayout(&texturedGroupDesc);

    wgpu::BindGroupLayoutDescriptor emptyLayoutDesc = {};
    emptyLayoutDesc.entryCount                      = 0;
    emptyLayoutDesc.entries                         = nullptr;
    impl.emptyBindLayout = impl.device.CreateBindGroupLayout(&emptyLayoutDesc);

    wgpu::BindGroupDescriptor emptyGroupDesc = {};
    emptyGroupDesc.layout                    = impl.emptyBindLayout;
    emptyGroupDesc.entryCount                = 0;
    emptyGroupDesc.entries                   = nullptr;
    impl.emptyBindGroup                      = impl.device.CreateBindGroup(&emptyGroupDesc);

    wgpu::BindGroupLayoutEntry postEntries[3] = {};
    postEntries[0].binding                    = 0;
    postEntries[0].visibility                 = wgpu::ShaderStage::Fragment;
    postEntries[0].buffer.type                = wgpu::BufferBindingType::Uniform;
    postEntries[1].binding                    = 1;
    postEntries[1].visibility                 = wgpu::ShaderStage::Fragment;
    postEntries[1].texture.sampleType         = wgpu::TextureSampleType::Float;
    postEntries[1].texture.viewDimension      = wgpu::TextureViewDimension::e2D;
    postEntries[2].binding                    = 2;
    postEntries[2].visibility                 = wgpu::ShaderStage::Fragment;
    postEntries[2].sampler.type               = wgpu::SamplerBindingType::Filtering;

    wgpu::BindGroupLayoutDescriptor postGroupDesc = {};
    postGroupDesc.entryCount                      = 3;
    postGroupDesc.entries                         = postEntries;
    impl.postBindLayout = impl.device.CreateBindGroupLayout(&postGroupDesc);

    wgpu::BlendState blend = {};
    blend.color            = {wgpu::BlendOperation::Add, wgpu::BlendFactor::One,
                              wgpu::BlendFactor::OneMinusSrcAlpha};
    blend.alpha            = blend.color;

    wgpu::ColorTargetState colorTarget = {};
    colorTarget.format                 = impl.surfaceFormat;
    colorTarget.blend                  = &blend;
    colorTarget.writeMask              = wgpu::ColorWriteMask::All;

    wgpu::ColorTargetState opaqueTarget = {};
    opaqueTarget.format                 = impl.surfaceFormat;
    opaqueTarget.blend                  = nullptr;
    opaqueTarget.writeMask              = wgpu::ColorWriteMask::All;

    wgpu::BindGroupLayout layouts[3]         = {impl.quadBindLayout, impl.glyphBindLayout,
                                                impl.imageBindLayout};
    wgpu::BindGroupLayout blurQuadLayouts[4] = {impl.quadBindLayout, impl.emptyBindLayout,
                                                impl.emptyBindLayout, impl.postBindLayout};
    wgpu::BindGroupLayout postOnlyLayouts[4] = {impl.emptyBindLayout, impl.emptyBindLayout,
                                                impl.emptyBindLayout, impl.postBindLayout};

    auto create_pipeline = [&](const char* label, const char* vertexEntry,
                               const char* fragmentEntry, const wgpu::BindGroupLayout* bgl,
                               size_t layoutCount, const wgpu::ColorTargetState& target) {
        wgpu::PipelineLayoutDescriptor layoutDesc = {};
        layoutDesc.bindGroupLayoutCount           = layoutCount;
        layoutDesc.bindGroupLayouts               = bgl;

        wgpu::FragmentState fragment = {};
        fragment.module              = shader;
        fragment.entryPoint          = fragmentEntry;
        fragment.targetCount         = 1;
        fragment.targets             = &target;

        wgpu::RenderPipelineDescriptor pipelineDesc = {};
        pipelineDesc.label                          = label;
        pipelineDesc.layout                         = impl.device.CreatePipelineLayout(&layoutDesc);
        pipelineDesc.vertex.module                  = shader;
        pipelineDesc.vertex.entryPoint              = vertexEntry;
        pipelineDesc.primitive.topology             = wgpu::PrimitiveTopology::TriangleStrip;
        pipelineDesc.fragment                       = &fragment;
        return impl.device.CreateRenderPipeline(&pipelineDesc);
    };

    impl.quadPipeline =
        create_pipeline("ui_sdf_pipeline", "vs_main", "fs_main", layouts, 1, colorTarget);
    impl.glyphPipeline =
        create_pipeline("ui_glyph_pipeline", "vs_glyph", "fs_glyph", layouts, 2, colorTarget);
    impl.imagePipeline =
        create_pipeline("ui_image_pipeline", "vs_image", "fs_image", layouts, 3, colorTarget);
    impl.blurQuadPipeline = create_pipeline("ui_blur_quad_pipeline", "vs_main", "fs_blur_quad",
                                            blurQuadLayouts, 4, colorTarget);
    impl.blurStepPipeline = create_pipeline("ui_blur_step_pipeline", "vs_fullscreen",
                                            "fs_blur_step", postOnlyLayouts, 4, opaqueTarget);
    impl.blitPipeline     = create_pipeline("ui_blit_pipeline", "vs_fullscreen", "fs_blit",
                                            postOnlyLayouts, 4, opaqueTarget);
    if (!impl.quadPipeline || !impl.glyphPipeline || !impl.imagePipeline ||
        !impl.blurQuadPipeline || !impl.blurStepPipeline || !impl.blitPipeline) {
        return false;
    }

    wgpu::BufferDescriptor uniformDesc = {};
    uniformDesc.label                  = "globals_uniform";
    uniformDesc.size                   = sizeof(SGlobalsUniform);
    uniformDesc.usage                  = wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst;
    impl.globalsBuffer                 = impl.device.CreateBuffer(&uniformDesc);

    for (int i = 0; i < 4; ++i) {
        wgpu::BufferDescriptor blurBufDesc = {};
        blurBufDesc.label                  = "blur_params";
        blurBufDesc.size                   = sizeof(SBlurUniform);
        blurBufDesc.usage     = wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst;
        impl.blurParamBufs[i] = impl.device.CreateBuffer(&blurBufDesc);
    }

    wgpu::SamplerDescriptor samplerDesc = {};
    samplerDesc.magFilter               = wgpu::FilterMode::Linear;
    samplerDesc.minFilter               = wgpu::FilterMode::Linear;
    samplerDesc.addressModeU            = wgpu::AddressMode::ClampToEdge;
    samplerDesc.addressModeV            = wgpu::AddressMode::ClampToEdge;
    impl.linearSampler                  = impl.device.CreateSampler(&samplerDesc);

    if (impl.ensure_storage_buffer(impl.quadBuffer, impl.uQuadCapacity, 256, sizeof(SQuadInstance),
                                   256, "quad_instances")) {
        impl.rebuild_quad_bind_group();
    }
    if (impl.ensure_storage_buffer(impl.glyphBuffer, impl.uGlyphCapacity, 512,
                                   sizeof(SGlyphInstance), 512, "glyph_instances")) {
        impl.rebuild_glyph_bind_group();
    }
    if (impl.ensure_storage_buffer(impl.imageBuffer, impl.uImageCapacity, 64,
                                   sizeof(SImageInstance), 64, "image_instances")) {
        impl.rebuild_image_bind_groups();
    }

    uint8_t placeholderAtlas = 0;
    upload_font_atlas(&placeholderAtlas, 1, 1);

    auto checkmarkPixels = rasterize_checkmark_rgba(64);
    impl.uCheckmarkTexId = create_texture_rgba(checkmarkPixels.data(), 64, 64);

    auto chevronPixels = rasterize_chevron_rgba(64);
    impl.uChevronTexId = create_texture_rgba(chevronPixels.data(), 64, 64);

    g_pRenderer = this;
    return true;
}

void LRenderer::shutdown() {
    if (g_pRenderer == this) g_pRenderer = nullptr;
    if (!m_pImpl) return;

    SImpl& impl = *m_pImpl;
    impl.textures.clear();
    impl.imagePathCache.clear();
    impl.uCheckmarkTexId = 0;
    impl.uChevronTexId   = 0;
    impl.quadPipeline = impl.glyphPipeline = impl.imagePipeline = nullptr;
    impl.blurQuadPipeline = impl.blurStepPipeline = impl.blitPipeline = nullptr;
    impl.quadBindLayout = impl.glyphBindLayout = impl.imageBindLayout = nullptr;
    impl.emptyBindLayout = impl.postBindLayout = nullptr;
    impl.quadBindGroup = impl.glyphBindGroup = impl.emptyBindGroup = nullptr;
    impl.blurBgReadB = impl.blitBgScene = nullptr;
    for (int i = 0; i < 4; ++i) {
        impl.blurBgPass[i]    = nullptr;
        impl.blurParamBufs[i] = nullptr;
    }
    impl.sceneView = impl.blurHalfView = impl.blurViewA = impl.blurViewB = nullptr;
    impl.sceneTex = impl.blurHalfTex = impl.blurTexA = impl.blurTexB = nullptr;
    impl.uPostW = impl.uPostH = 0;
    impl.globalsBuffer = impl.quadBuffer = impl.glyphBuffer = impl.imageBuffer = nullptr;
    impl.atlasView                                                             = nullptr;
    impl.atlasTexture                                                          = nullptr;
    impl.linearSampler                                                         = nullptr;
    impl.uQuadCapacity = impl.uGlyphCapacity = impl.uImageCapacity = 0;
    impl.uAtlasW = impl.uAtlasH = 0;

    if (impl.surface) impl.surface.Unconfigure();

    impl.queue    = nullptr;
    impl.device   = nullptr;
    impl.adapter  = nullptr;
    impl.surface  = nullptr;
    impl.instance = nullptr;
}

void LRenderer::resize(uint32_t physicalW, uint32_t physicalH) {
    if (!m_pImpl) return;
    if (physicalW == m_pImpl->uWidth && physicalH == m_pImpl->uHeight) return;

    m_pImpl->configure_surface(physicalW, physicalH);
}

bool LRenderer::upload_font_atlas(const uint8_t* pixels, uint32_t width, uint32_t height) {
    if (!m_pImpl || !m_pImpl->device || !pixels || width == 0 || height == 0) return false;

    SImpl& impl = *m_pImpl;

    if (!impl.atlasTexture || impl.uAtlasW != width || impl.uAtlasH != height) {
        wgpu::TextureDescriptor textureDesc = {};
        textureDesc.label                   = "font_atlas";
        textureDesc.size                    = {width, height, 1};
        textureDesc.format                  = wgpu::TextureFormat::R8Unorm;
        textureDesc.usage = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
        impl.atlasTexture = impl.device.CreateTexture(&textureDesc);
        impl.atlasView    = impl.atlasTexture.CreateView();
        impl.uAtlasW      = width;
        impl.uAtlasH      = height;
        impl.rebuild_glyph_bind_group();
    }

    impl.write_texture_2d(impl.atlasTexture, pixels, width, 0, 0, width, height, 1);
    return true;
}

bool LRenderer::upload_font_atlas_region(const uint8_t* pixels, uint32_t atlasW, uint32_t atlasH,
                                         uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    if (!m_pImpl || !m_pImpl->device || !pixels || w == 0 || h == 0) return false;

    SImpl& impl = *m_pImpl;

    if (!impl.atlasTexture || impl.uAtlasW != atlasW || impl.uAtlasH != atlasH) {
        return upload_font_atlas(pixels, atlasW, atlasH);
    }

    impl.write_texture_2d(impl.atlasTexture, pixels, atlasW, x, y, w, h, 1);
    return true;
}

uint32_t LRenderer::load_image_file(const std::string& path) {
    if (!m_pImpl) return 0;
    if (auto it = m_pImpl->imagePathCache.find(path); it != m_pImpl->imagePathCache.end()) {
        return it->second;
    }

    int      width = 0, height = 0, channels = 0;
    uint8_t* pixels = stbi_load(path.c_str(), &width, &height, &channels, 4);
    if (!pixels || width <= 0 || height <= 0) {
        std::fprintf(stderr, "[Renderer] stbi_load failed for %s\n", path.c_str());
        if (pixels) stbi_image_free(pixels);
        return 0;
    }

    uint32_t id =
        create_texture_rgba(pixels, static_cast<uint32_t>(width), static_cast<uint32_t>(height));
    stbi_image_free(pixels);
    if (id != 0) m_pImpl->imagePathCache[path] = id;
    return id;
}

uint32_t LRenderer::create_texture_rgba(const uint8_t* rgba, uint32_t width, uint32_t height) {
    if (!m_pImpl || !m_pImpl->device || !rgba || width == 0 || height == 0) return 0;

    SImpl& impl = *m_pImpl;

    wgpu::TextureDescriptor textureDesc = {};
    textureDesc.label                   = "ui_image";
    textureDesc.size                    = {width, height, 1};
    textureDesc.format                  = wgpu::TextureFormat::RGBA8Unorm;
    textureDesc.usage            = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
    wgpu::Texture     gpuTexture = impl.device.CreateTexture(&textureDesc);
    wgpu::TextureView view       = gpuTexture.CreateView();
    impl.write_texture_2d(gpuTexture, rgba, width * 4u, 0, 0, width, height, 4);

    uint32_t        id        = impl.uNextTexId++;
    wgpu::BindGroup bindGroup = impl.make_textured_bind_group(
        impl.imageBindLayout, impl.imageBuffer, impl.uImageCapacity * sizeof(SImageInstance), view);

    LTexture entry;
    entry.uId     = id;
    entry.uWidth  = width;
    entry.uHeight = height;
    entry.texture = std::move(gpuTexture);
    entry.view    = std::move(view);
    entry.bindGrp = std::move(bindGroup);
    impl.textures.emplace(id, std::move(entry));
    return id;
}

bool LRenderer::texture_size(uint32_t textureId, uint32_t& outW, uint32_t& outH) const noexcept {
    if (!m_pImpl) return false;

    auto it = m_pImpl->textures.find(textureId);
    if (it == m_pImpl->textures.end()) return false;

    outW = it->second.uWidth;
    outH = it->second.uHeight;
    return true;
}

uint32_t LRenderer::checkmark_texture() const noexcept {
    return m_pImpl ? m_pImpl->uCheckmarkTexId : 0;
}

uint32_t LRenderer::chevron_texture() const noexcept {
    return m_pImpl ? m_pImpl->uChevronTexId : 0;
}

uint32_t LRenderer::surface_width() const noexcept {
    return m_pImpl ? m_pImpl->uWidth : 0;
}

uint32_t LRenderer::surface_height() const noexcept {
    return m_pImpl ? m_pImpl->uHeight : 0;
}

bool LRenderer::device_lost() const noexcept {
    return !m_pImpl || m_pImpl->bDeviceLost;
}

bool LRenderer::render_scene(SScene& scene, float logicalW, float logicalH, float dpiScale,
                             SColor clearColor) {
    if (!m_pImpl) return false;

    SImpl& impl = *m_pImpl;
    if (impl.bDeviceLost || impl.uWidth == 0 || impl.uHeight == 0 || logicalW <= 0.0f ||
        logicalH <= 0.0f) {
        return false;
    }

    wgpu::SurfaceTexture surfaceTexture = {};
    impl.surface.GetCurrentTexture(&surfaceTexture);
    if (surfaceTexture.status != wgpu::SurfaceGetCurrentTextureStatus::SuccessOptimal &&
        surfaceTexture.status != wgpu::SurfaceGetCurrentTextureStatus::SuccessSuboptimal) {
        if (surfaceTexture.status == wgpu::SurfaceGetCurrentTextureStatus::Outdated ||
            surfaceTexture.status == wgpu::SurfaceGetCurrentTextureStatus::Lost) {
            impl.configure_surface(impl.uWidth, impl.uHeight);
        }
        return false;
    }

    wgpu::CommandEncoder encoder = impl.device.CreateCommandEncoder();
    impl.encode_scene_pass(encoder, surfaceTexture.texture.CreateView(), impl.uWidth, impl.uHeight,
                           scene, logicalW, logicalH, dpiScale, clearColor);

    wgpu::CommandBuffer commands = encoder.Finish();
    impl.queue.Submit(1, &commands);
    impl.surface.Present();
    impl.instance.ProcessEvents();
    return true;
}

bool LRenderer::render_to_png(SScene& scene, float logicalW, float logicalH, float dpiScale,
                              SColor clearColor, const std::string& path) {
    if (!m_pImpl || !m_pImpl->device || m_pImpl->bDeviceLost || logicalW <= 0.0f ||
        logicalH <= 0.0f) {
        return false;
    }

    SImpl&   impl      = *m_pImpl;
    uint32_t physicalW = std::max(1u, static_cast<uint32_t>(std::round(logicalW * dpiScale)));
    uint32_t physicalH = std::max(1u, static_cast<uint32_t>(std::round(logicalH * dpiScale)));

    wgpu::TextureDescriptor textureDesc = {};
    textureDesc.size                    = {physicalW, physicalH, 1};
    textureDesc.format                  = impl.surfaceFormat;
    textureDesc.usage       = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc;
    wgpu::Texture offscreen = impl.device.CreateTexture(&textureDesc);

    uint32_t               rowBytes   = ((physicalW * 4u) + 255u) & ~255u;
    uint64_t               bufferSize = static_cast<uint64_t>(rowBytes) * physicalH;
    wgpu::BufferDescriptor bufferDesc = {};
    bufferDesc.size                   = bufferSize;
    bufferDesc.usage                  = wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::MapRead;
    wgpu::Buffer readback             = impl.device.CreateBuffer(&bufferDesc);

    wgpu::CommandEncoder encoder = impl.device.CreateCommandEncoder();
    impl.encode_scene_pass(encoder, offscreen.CreateView(), physicalW, physicalH, scene, logicalW,
                           logicalH, dpiScale, clearColor);

    wgpu::TexelCopyTextureInfo copySrc = {};
    copySrc.texture                    = offscreen;
    wgpu::TexelCopyBufferInfo copyDst  = {};
    copyDst.buffer                     = readback;
    copyDst.layout.bytesPerRow         = rowBytes;
    copyDst.layout.rowsPerImage        = physicalH;
    wgpu::Extent3D extent              = {physicalW, physicalH, 1};
    encoder.CopyTextureToBuffer(&copySrc, &copyDst, &extent);

    wgpu::CommandBuffer commands = encoder.Finish();
    impl.queue.Submit(1, &commands);

    bool mapped = false;
    bool mapOk  = false;
    readback.MapAsync(wgpu::MapMode::Read, 0, bufferSize, wgpu::CallbackMode::AllowProcessEvents,
                      [&](wgpu::MapAsyncStatus status, wgpu::StringView) {
                          mapOk  = (status == wgpu::MapAsyncStatus::Success);
                          mapped = true;
                      });

    while (!mapped)
        impl.instance.ProcessEvents();
    if (!mapOk) return false;

    const auto* mappedPixels =
        static_cast<const uint8_t*>(readback.GetConstMappedRange(0, bufferSize));
    std::vector<uint8_t> rgba(static_cast<size_t>(physicalW) * physicalH * 4u);
    bool                 isBgra = (impl.surfaceFormat == wgpu::TextureFormat::BGRA8Unorm ||
                                   impl.surfaceFormat == wgpu::TextureFormat::BGRA8UnormSrgb);

    for (uint32_t y = 0; y < physicalH; ++y) {
        const uint8_t* srcRow = mappedPixels + static_cast<size_t>(y) * rowBytes;
        uint8_t*       dstRow = rgba.data() + static_cast<size_t>(y) * physicalW * 4u;

        for (uint32_t x = 0; x < physicalW; ++x) {
            dstRow[x * 4 + 0] = srcRow[x * 4 + (isBgra ? 2 : 0)];
            dstRow[x * 4 + 1] = srcRow[x * 4 + 1];
            dstRow[x * 4 + 2] = srcRow[x * 4 + (isBgra ? 0 : 2)];
            dstRow[x * 4 + 3] = 255;
        }
    }

    readback.Unmap();

    return stbi_write_png(path.c_str(), static_cast<int>(physicalW), static_cast<int>(physicalH), 4,
                          rgba.data(), static_cast<int>(physicalW * 4u)) != 0;
}
