#pragma once

#include <Core/Types.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

struct GLFWwindow;

#if !defined(LACE_BACKEND_STUB)
namespace wgpu {
class Instance;
class Surface;
namespace glfw {
/**
 * @brief Creates a platform-native WebGPU surface backed by a GLFW window.
 * @param instance Active Dawn WebGPU instance.
 * @param window Native GLFW window handle.
 * @return Created WebGPU surface, or null on unsupported platforms.
 */
Surface CreateSurfaceForWindow(const Instance& instance, GLFWwindow* window);
} // namespace glfw
} // namespace wgpu
#endif

struct SWindowConfig {
    uint32_t    uWidth     = 1280;
    uint32_t    uHeight    = 720;
    uint32_t    uMinWidth  = 640;
    uint32_t    uMinHeight = 480;
    std::string strTitle   = "Lace";
};

/**
 * @brief RAII Pimpl wrapper around the native desktop window, event loop, DPI metrics,
 *        clipboard, and deduplicated system cursor handles.
 */
class LWindow {
public:
    LWindow();

    ~LWindow();

    LWindow(const LWindow&)            = delete;
    LWindow& operator=(const LWindow&) = delete;
    LWindow(LWindow&&) noexcept;
    LWindow& operator=(LWindow&&) noexcept;

    /**
     * @brief Initializes the platform backend and creates a visible desktop window.
     * @param config Requested initial size, minimum bounds, and title.
     * @return True on success.
     */
    bool init(const SWindowConfig& config);

    void shutdown();

#if !defined(LACE_BACKEND_STUB)
    /**
     * @brief Creates a WebGPU surface attached to this window.
     * @param instance Active Dawn WebGPU instance.
     * @return WebGPU surface bound to this window's native handle.
     */
    wgpu::Surface create_surface(const wgpu::Instance& instance) const;
#endif

    bool should_close() const noexcept;

    bool is_minimized() const noexcept;

    void wait_events() const;

    /**
     * @brief Blocks until an OS event arrives or @p timeoutSec elapses.
     * @param timeoutSec Maximum wait duration in seconds.
     */
    void wait_events_timeout(double timeoutSec) const;

    void poll_events() const;

    void post_empty_event() const;

    /**
     * @brief Updates the active cursor shape, skipping redundant backend calls.
     * @param shape Desired cursor shape.
     */
    void set_cursor(ECursorShape shape);

    /**
     * @brief Unconditionally reapplies the cursor shape (used on pointer re-entry).
     * @param shape Desired cursor shape.
     */
    void force_sync_cursor(ECursorShape shape);

    ECursorShape active_cursor() const noexcept;

    uint32_t cursor_apply_count() const noexcept;

    std::string get_clipboard() const;

    /**
     * @brief Writes UTF-8 text to the system clipboard.
     * @param text Text to copy.
     */
    void set_clipboard(std::string_view text) const;

    GLFWwindow* handle() const noexcept;

    uint32_t logical_width() const noexcept;

    uint32_t logical_height() const noexcept;

    uint32_t physical_width() const noexcept;

    uint32_t physical_height() const noexcept;

    float dpi_scale() const noexcept;

    /**
     * @brief Consumes any coalesced resize or DPI change pending since the previous frame.
     * @param outPhysicalW Receives the updated physical framebuffer width.
     * @param outPhysicalH Receives the updated physical framebuffer height.
     * @return True when a resize/scale event was pending and consumed.
     */
    bool consume_resize(uint32_t& outPhysicalW, uint32_t& outPhysicalH);

    std::function<void()>     m_fnOnDirty;
    std::function<void(bool)> m_fnOnCursorEnter;

private:
    struct SImpl;

    static void s_framebuffer_size_cb(GLFWwindow* window, int width, int height);
    static void s_content_scale_cb(GLFWwindow* window, float scaleX, float scaleY);
    static void s_refresh_cb(GLFWwindow* window);
    static void s_iconify_cb(GLFWwindow* window, int iconified);
    static void s_cursor_enter_cb(GLFWwindow* window, int entered);

    void update_metrics();

    UP<SImpl> m_pImpl;
};
