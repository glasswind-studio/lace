#pragma once

#include <Core/Types.hpp>

#include <cstdint>
#include <string>

class LWindow;

/**
 * @brief RAII Pimpl WebGPU renderer executing interleaved SDF quad, glyph, and image batches.
 * @note Isolates all Dawn WebGPU types behind SImpl so core and widget headers remain backend-free.
 */
class LRenderer {
public:
    LRenderer();

    ~LRenderer();

    LRenderer(const LRenderer&)            = delete;
    LRenderer& operator=(const LRenderer&) = delete;
    LRenderer(LRenderer&&) noexcept;
    LRenderer& operator=(LRenderer&&) noexcept;

    /**
     * @brief Acquires the WebGPU adapter/device, compiles embedded WGSL pipelines, and configures
     *        the swapchain surface for @p window.
     * @param window Active platform window to attach the WebGPU surface to.
     * @return True on success.
     */
    bool init(const LWindow& window);

    void shutdown();

    /**
     * @brief Reconfigures the swapchain surface to new physical framebuffer dimensions.
     * @param physicalW New framebuffer width in device pixels.
     * @param physicalH New framebuffer height in device pixels.
     */
    void resize(uint32_t physicalW, uint32_t physicalH);

    /**
     * @brief Uploads or recreates the full R8 font glyph atlas texture.
     * @param pixels Tightly packed single-channel R8 pixel buffer.
     * @param width Atlas width in pixels.
     * @param height Atlas height in pixels.
     * @return True on success.
     */
    bool upload_font_atlas(const uint8_t* pixels, uint32_t width, uint32_t height);

    /**
     * @brief Uploads a dirty rectangular sub-region of the R8 font atlas.
     * @param pixels Full atlas backing buffer.
     * @param atlasW Full atlas width in pixels.
     * @param atlasH Full atlas height in pixels.
     * @param x Dirty region left offset.
     * @param y Dirty region top offset.
     * @param w Dirty region width.
     * @param h Dirty region height.
     * @return True on success.
     */
    bool upload_font_atlas_region(const uint8_t* pixels, uint32_t atlasW, uint32_t atlasH,
                                  uint32_t x, uint32_t y, uint32_t w, uint32_t h);

    /**
     * @brief Loads and caches an image file from disk as an RGBA8 GPU texture.
     * @param path Image file path.
     * @return Non-zero texture handle on success, or 0 on failure.
     */
    uint32_t load_image_file(const std::string& path);

    /**
     * @brief Creates an RGBA8 GPU texture from in-memory pixel data.
     * @param rgba Tightly packed RGBA8 pixels.
     * @param width Texture width in pixels.
     * @param height Texture height in pixels.
     * @return Non-zero texture handle on success, or 0 on failure.
     */
    uint32_t create_texture_rgba(const uint8_t* rgba, uint32_t width, uint32_t height);

    /**
     * @brief Queries the pixel dimensions of a previously created texture handle.
     * @param textureId Handle returned by load_image_file() or create_texture_rgba().
     * @param outW Receives texture width.
     * @param outH Receives texture height.
     * @return True if @p textureId exists.
     */
    bool texture_size(uint32_t textureId, uint32_t& outW, uint32_t& outH) const noexcept;

    uint32_t checkmark_texture() const noexcept;

    uint32_t chevron_texture() const noexcept;

    /**
     * @brief Finalizes scene draw batches, uploads instance buffers, executes the render pass,
     *        and presents the swapchain frame.
     * @param scene Command buffer populated during Paint.
     * @param logicalW Logical viewport width (zoom-adjusted).
     * @param logicalH Logical viewport height (zoom-adjusted).
     * @param dpiScale Effective physical-to-logical scale factor.
     * @param clearColor Render target background clear color.
     * @return True when the frame was submitted and presented.
     */
    bool render_scene(SScene& scene, float logicalW, float logicalH, float dpiScale,
                      SColor clearColor = SColor::hex(0x09090B));

    /**
     * @brief Renders @p scene to an offscreen GPU texture and saves it as an RGBA PNG file.
     * @param scene Command buffer populated during Paint.
     * @param logicalW Logical viewport width.
     * @param logicalH Logical viewport height.
     * @param dpiScale Effective physical-to-logical scale factor.
     * @param clearColor Render target background clear color.
     * @param path Output PNG file path.
     * @return True when the PNG was written successfully.
     */
    bool render_to_png(SScene& scene, float logicalW, float logicalH, float dpiScale,
                       SColor clearColor, const std::string& path);

    uint32_t surface_width() const noexcept;

    uint32_t surface_height() const noexcept;

    bool device_lost() const noexcept;

private:
    struct SImpl;
    UP<SImpl> m_pImpl;
};

inline LRenderer* g_pRenderer = nullptr;
