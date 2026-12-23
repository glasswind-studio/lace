#include "LRendererImpl.hpp"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include <algorithm>
#include <cmath>
#include <vector>

wgpu::BindGroup LRenderer::SImpl::make_post_bind_group(const wgpu::Buffer&      params,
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

void LRenderer::SImpl::ensure_post_targets(uint32_t targetW, uint32_t targetH) {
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

void LRenderer::SImpl::run_blur_passes(wgpu::CommandEncoder& encoder) {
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

void LRenderer::SImpl::encode_scene_pass(wgpu::CommandEncoder&    encoder,
                                         const wgpu::TextureView& view, uint32_t targetW,
                                         uint32_t targetH, SScene& scene, float logicalW,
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
