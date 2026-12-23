#include "LRendererImpl.hpp"

#include <Window/LWindow.hpp>
#include <embedded_shaders.hpp>

#include <cstdio>
#include <utility>

namespace {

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

bool LRenderer::SImpl::ensure_storage_buffer(wgpu::Buffer& buffer, size_t& capacity,
                                             size_t requiredCount, size_t elementBytes,
                                             size_t minCapacity, const char* label) {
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

wgpu::BindGroup LRenderer::SImpl::make_textured_bind_group(const wgpu::BindGroupLayout& layout,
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
    entries[2].sampler              = linearSampler;

    wgpu::BindGroupDescriptor bindGroupDesc = {};
    bindGroupDesc.layout                    = layout;
    bindGroupDesc.entryCount                = 3;
    bindGroupDesc.entries                   = entries;
    return device.CreateBindGroup(&bindGroupDesc);
}

void LRenderer::SImpl::rebuild_quad_bind_group() {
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

void LRenderer::SImpl::rebuild_glyph_bind_group() {
    if (!glyphBuffer || !atlasView || !linearSampler) return;

    glyphBindGroup = make_textured_bind_group(
        glyphBindLayout, glyphBuffer, uGlyphCapacity * sizeof(SGlyphInstance), atlasView);
}

void LRenderer::SImpl::rebuild_image_bind_groups() {
    if (!imageBuffer || !linearSampler) return;

    for (auto& [id, texture] : textures) {
        texture.bindGrp = make_textured_bind_group(
            imageBindLayout, imageBuffer, uImageCapacity * sizeof(SImageInstance), texture.view);
    }
}

void LRenderer::SImpl::configure_surface(uint32_t w, uint32_t h) {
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

uint32_t LRenderer::surface_width() const noexcept {
    return m_pImpl ? m_pImpl->uWidth : 0;
}

uint32_t LRenderer::surface_height() const noexcept {
    return m_pImpl ? m_pImpl->uHeight : 0;
}

bool LRenderer::device_lost() const noexcept {
    return !m_pImpl || m_pImpl->bDeviceLost;
}
