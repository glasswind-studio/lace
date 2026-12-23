#pragma once

#include <Core/LArena.hpp>
#include <Core/Theme.hpp>
#include <Layout/LElement.hpp>
#include <Layout/LLayout.hpp>
#include <Renderer/LFont.hpp>
#include <Renderer/LRenderer.hpp>
#include <Window/LInput.hpp>
#include <Window/LWindow.hpp>

#include <chrono>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

struct SScrollState {
    float fCurrentX = 0.0f;
    float fCurrentY = 0.0f;
    float fTargetX  = 0.0f;
    float fTargetY  = 0.0f;
    float fContentW = 0.0f;
    float fContentH = 0.0f;
    float fViewW    = 0.0f;
    float fViewH    = 0.0f;
};

struct SAnimState {
    float         fFrom     = 0.0f;
    float         fTo       = 0.0f;
    float         fCurrent  = 0.0f;
    float         fVelocity = 0.0f;
    float         fElapsed  = 0.0f;
    float         fDuration = 0.2f;
    EEasing       eEasing   = EEasing::EaseOut;
    SSpringConfig spring    = {};
    bool          bSpring   = false;
    bool          bActive   = false;
};

struct SColorAnimState {
    SColor  from      = {};
    SColor  to        = {};
    SColor  current   = {};
    float   fElapsed  = 0.0f;
    float   fDuration = 0.16f;
    EEasing eEasing   = EEasing::EaseOut;
    bool    bActive   = false;
};

/**
 * @brief Top-level application coordinator owning the window, renderer, input, layout, font,
 *        frame arena, animations, theme, and event-driven 3-phase UI loop.
 */
class LApp {
public:
    LApp() = default;

    ~LApp();

    LApp(const LApp&)            = delete;
    LApp& operator=(const LApp&) = delete;

    /**
     * @brief Initializes the window, GPU renderer, font atlas, and input hooks.
     * @param config Window creation parameters.
     * @param fontPath Optional explicit TrueType font path; empty uses system discovery.
     * @return True on success.
     */
    bool init(const SWindowConfig& config, const std::string& fontPath = "");

    void shutdown();

    void notify();

    /**
     * @brief Runs the event-driven frame loop (Layout -> Prepaint -> Paint) until window close.
     * @param renderRoot Callback returning the ephemeral root element tree for each frame.
     */
    void run(std::function<LDiv()> renderRoot);

    const LTheme& theme() const noexcept { return m_theme; }

    /**
     * @brief Replaces the active theme and schedules a redraw.
     * @param newTheme Theme palette and metrics to apply.
     */
    void set_theme(const LTheme& newTheme) {
        m_theme = newTheme;
        notify();
    }

    void toggle_theme() { set_theme(m_theme.bDark ? LTheme::light() : LTheme::dark()); }

    float zoom() const noexcept { return m_fZoom; }

    /**
     * @brief Sets the UI zoom factor, rescaling layout, input coordinates, and glyph DPI.
     * @param zoomFactor Requested zoom multiplier (clamped to [0.5, 2.5] in 0.05 increments).
     */
    void set_zoom(float zoomFactor);

    void zoom_in() { set_zoom(m_fZoom + 0.1f); }

    void zoom_out() { set_zoom(m_fZoom - 0.1f); }

    void reset_zoom() { set_zoom(1.0f); }

    /**
     * @brief Evaluates or retargets a timed scalar tween animation.
     * @param id Stable animation identifier.
     * @param target Desired destination value.
     * @param durationSec Tween duration in seconds.
     * @param easing Easing curve to apply.
     * @return Current interpolated scalar value.
     */
    float animate(uint64_t id, float target, float durationSec = 0.18f,
                  EEasing easing = EEasing::EaseOut);

    /**
     * @brief Evaluates or retargets a damped spring scalar animation.
     * @param id Stable animation identifier.
     * @param target Desired destination value.
     * @param config Spring stiffness and damping constants.
     * @return Current simulated scalar value.
     */
    float animate_spring(uint64_t id, float target, SSpringConfig config = {});

    /**
     * @brief Evaluates or retargets a timed RGBA color transition.
     * @param id Stable animation identifier.
     * @param target Desired destination color.
     * @param durationSec Transition duration in seconds.
     * @param easing Easing curve to apply.
     * @return Current interpolated RGBA color.
     */
    SColor animate_color(uint64_t id, SColor target, float durationSec = 0.16f,
                         EEasing easing = EEasing::EaseOut);

    bool has_active_animations() const noexcept;

    float delta_time() const noexcept { return m_fDeltaTime; }

    double elapsed_time() const noexcept;

    /**
     * @brief Schedules a timed wakeup of the idle event loop (e.g. for caret blinking).
     * @param delaySec Desired wakeup delay in seconds from now.
     */
    void request_wakeup(double delaySec) noexcept;

    /**
     * @brief Retrieves or creates persistent scroll state for a scrollable container.
     * @param id Stable element identifier.
     * @return Mutable reference to the container's scroll state.
     */
    SScrollState& scroll_state(uint64_t id);

    /**
     * @brief Applies an incremental smooth-scroll delta to a scrollable container.
     * @param id Stable element identifier.
     * @param dx Horizontal scroll delta in logical pixels.
     * @param dy Vertical scroll delta in logical pixels.
     */
    void scroll_by(uint64_t id, float dx, float dy);

    /**
     * @brief Immediately jumps a scrollable container to an exact offset without smoothing.
     * @param id Stable element identifier.
     * @param x Horizontal scroll offset in logical pixels.
     * @param y Vertical scroll offset in logical pixels.
     */
    void set_scroll(uint64_t id, float x, float y);

    /**
     * @brief Loads an image file from disk into a GPU texture handle.
     * @param path Filesystem path to an image supported by stb_image.
     * @return Non-zero texture ID on success, or 0 on failure.
     */
    uint32_t load_image(const std::string& path) { return m_renderer.load_image_file(path); }

    /**
     * @brief Uploads raw 8-bit RGBA pixels into a GPU texture handle.
     * @param rgba Pointer to tightly packed RGBA8 pixel data.
     * @param w Texture width in pixels.
     * @param h Texture height in pixels.
     * @return Non-zero texture ID on success, or 0 on failure.
     */
    uint32_t create_texture_rgba(const uint8_t* rgba, uint32_t w, uint32_t h) {
        return m_renderer.create_texture_rgba(rgba, w, h);
    }

    uint32_t checkmark_texture() const noexcept { return m_renderer.checkmark_texture(); }

    uint32_t chevron_texture() const noexcept { return m_renderer.chevron_texture(); }

    /**
     * @brief Registers a callback invoked when files are dragged and dropped onto the window.
     * @param callback Handler receiving dropped file paths.
     */
    void on_drop(std::function<void(const std::vector<std::string>&)> callback) {
        m_input.m_fnOnDrop = std::move(callback);
    }

    /**
     * @brief Registers a global callback invoked when Escape is pressed and unhandled.
     * @param callback Escape handler.
     */
    void on_escape(std::function<void()> callback) { m_fnOnEscape = std::move(callback); }

    LWindow& window() noexcept { return m_window; }

    LRenderer& renderer() noexcept { return m_renderer; }

    LLayout& layout() noexcept { return m_layout; }

    LInput& input() noexcept { return m_input; }

    LFont& font() noexcept { return m_font; }

    /**
     * @brief Populates transformed, clipped input hitboxes for a laid-out element tree.
     * @param root Root element of the laid-out frame tree.
     */
    void prepaint(const SElement* root);

private:
    void step_animations(float dt);
    void apply_scroll_offsets(SElement* element);
    void record_scroll_metrics(const SElement* element);
    void prepaint_tree(const SElement* element, SClipStack& clipStack, int32_t& currentLayer,
                       int32_t& zOrder, uint64_t& nextId, float scale, float tx, float ty);
    void paint_tree(const SElement* element, SClipStack& clipStack, int32_t& currentLayer,
                    float parentOpacity, float scale, float tx, float ty);

    LWindow   m_window;
    LRenderer m_renderer;
    LLayout   m_layout;
    LInput    m_input;
    LFont     m_font;
    LArena    m_frameArena;
    SScene    m_scene;
    LTheme    m_theme = LTheme::dark();

    std::unordered_map<uint64_t, SScrollState>    m_scrolls;
    std::unordered_map<uint64_t, SAnimState>      m_anims;
    std::unordered_map<uint64_t, SColorAnimState> m_colorAnims;
    std::function<void()>                         m_fnOnEscape;
    std::chrono::steady_clock::time_point         m_startTime = std::chrono::steady_clock::now();
    double                                        m_dNextWakeupSec = -1.0;
    float                                         m_fZoom          = 1.0f;
    float                                         m_fDeltaTime     = 0.0f;
    bool                                          m_bDirty         = true;
};

inline LApp* g_pApp = nullptr;
