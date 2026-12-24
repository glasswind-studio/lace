#pragma once

#include <Core/Types.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

struct GLFWwindow;
class LWindow;

/** @brief Interactive hit-test region registered during Prepaint for mouse, scroll, and focus
 * routing. */
struct SHitbox {
    uint64_t     uId         = 0;
    SBox         bounds      = {};
    int32_t      iZOrder     = 0;
    int32_t      iZLayer     = 0;
    ECursorShape eCursor     = ECursorShape::Arrow;
    bool         bFocusable  = false;
    bool         bScrollable = false;

    std::function<void()>                   fnOnClick;
    std::function<void(bool)>               fnOnHover;
    std::function<void(float, float)>       fnOnScroll;
    std::function<bool(const SKeyEvent&)>   fnOnKey;
    std::function<void(uint32_t)>           fnOnChar;
    std::function<void(float, float, bool)> fnOnDrag;
    bool                                    bDismissOnEscape = false;
};

/**
 * @brief Central input dispatcher handling hit-testing, hover/press/focus state,
 *        multi-click detection, wheel scrolling, clipboard access, and file drops.
 */
class LInput {
public:
    /**
     * @brief Attaches platform input callbacks to the given window.
     * @param window Non-owning pointer to the active window.
     */
    void attach(LWindow* window);

    void clear_hitboxes();

    /**
     * @brief Appends an interactive hitbox for the current frame.
     * @param hitbox Clipped hitbox entry to register.
     */
    void register_hitbox(SHitbox hitbox);

    /**
     * @brief Updates pointer coordinates, dispatches active drags, and transitions hover state.
     * @param x Logical pointer X coordinate (zoom-adjusted).
     * @param y Logical pointer Y coordinate (zoom-adjusted).
     */
    void on_mouse_move(float x, float y);

    void on_mouse_leave();

    void reconcile_hover();

    /**
     * @brief Handles mouse press and release transitions, focus acquisition, and click dispatch.
     * @param button Mouse button identifier.
     * @param action Press or release action.
     * @param mods Active keyboard modifier mask.
     */
    void on_mouse_button(EMouseButton button, EKeyAction action, EKeyMod mods = EKeyMod::None);

    /**
     * @brief Dispatches scroll deltas to the topmost scrollable hitbox under the cursor.
     * @param dx Horizontal scroll delta.
     * @param dy Vertical scroll delta.
     */
    void on_scroll(float dx, float dy);

    /**
     * @brief Dispatches keyboard events to Tab traversal, the focused widget, or global handlers.
     * @param event Normalized keyboard event.
     */
    void on_key(const SKeyEvent& event);

    /**
     * @brief Dispatches a decoded Unicode codepoint to the focused widget.
     * @param codepoint Unicode scalar value.
     */
    void on_char(uint32_t codepoint);

    /**
     * @brief Stores dropped filesystem paths and notifies m_fnOnDrop.
     * @param files Dropped file paths.
     */
    void on_drop(std::vector<std::string> files);

    void set_focus(uint64_t id) noexcept { m_uFocusedId = id; }

    void set_zoom(float zoomFactor) noexcept {
        float zoom = zoomFactor > 0.1f ? zoomFactor : 1.0f;
        if (m_fMouseX >= 0.0f) m_fMouseX *= m_fZoom / zoom;
        if (m_fMouseY >= 0.0f) m_fMouseY *= m_fZoom / zoom;
        m_fZoom = zoom;
    }

    bool is_hovered(uint64_t id) const noexcept { return id != 0 && m_uHoveredId == id; }

    bool is_focused(uint64_t id) const noexcept { return id != 0 && m_uFocusedId == id; }

    bool is_focus_visible(uint64_t id) const noexcept {
        return id != 0 && m_bKeyboardFocus && m_uFocusedId == id;
    }

    bool is_pressed(uint64_t id) const noexcept { return id != 0 && m_uPressedId == id; }

    std::string get_clipboard() const;

    /**
     * @brief Stores text in the OS clipboard and in-memory fallback.
     * @param text UTF-8 text to store.
     */
    void set_clipboard(std::string_view text);

    float mouse_x() const noexcept { return m_fMouseX; }

    float mouse_y() const noexcept { return m_fMouseY; }

    uint64_t hovered_id() const noexcept { return m_uHoveredId; }

    uint64_t focused_id() const noexcept { return m_uFocusedId; }

    bool drag_just_started() const noexcept { return m_bDragJustStarted; }

    bool shift_held() const noexcept { return m_bShiftHeld; }

    int click_count() const noexcept { return m_iClickCount; }

    ECursorShape cursor_shape() const noexcept { return m_eCursor; }

    uint32_t cursor_change_count() const noexcept { return m_uCursorChangeCount; }

    const std::vector<std::string>& last_dropped_files() const noexcept { return m_droppedFiles; }

    const std::vector<SHitbox>& hitboxes() const noexcept { return m_hitboxes; }

    /**
     * @brief Looks up a registered hitbox by element ID.
     * @param id Element identifier to locate.
     * @return Pointer to the matching hitbox, or nullptr if not present this frame.
     */
    const SHitbox* find_by_id(uint64_t id) const noexcept;

    std::function<void(const std::vector<std::string>&)> m_fnOnDrop;
    std::function<void(const SKeyEvent&)>                m_fnOnGlobalKey;

private:
    const SHitbox* hit_test(float x, float y, bool requireScrollable = false) const noexcept;
    int32_t        min_focus_layer() const noexcept;
    void           cycle_focus(bool reverse);
    void           update_cursor(ECursorShape shape);
    void           update_hover();

    static void s_cursor_pos_cb(GLFWwindow* window, double x, double y);
    static void s_mouse_button_cb(GLFWwindow* window, int button, int action, int mods);
    static void s_scroll_cb(GLFWwindow* window, double dx, double dy);
    static void s_key_cb(GLFWwindow* window, int key, int scancode, int action, int mods);
    static void s_char_cb(GLFWwindow* window, unsigned int codepoint);
    static void s_drop_cb(GLFWwindow* window, int count, const char** paths);

    LWindow*                 m_pWindow = nullptr;
    std::vector<SHitbox>     m_hitboxes;
    std::vector<std::string> m_droppedFiles;
    std::string              m_strFallbackClipboard;
    float                    m_fMouseX            = -1.0f;
    float                    m_fMouseY            = -1.0f;
    float                    m_fZoom              = 1.0f;
    uint64_t                 m_uHoveredId         = 0;
    uint64_t                 m_uPressedId         = 0;
    uint64_t                 m_uFocusedId         = 0;
    bool                     m_bKeyboardFocus     = false;
    bool                     m_bDragJustStarted   = false;
    bool                     m_bShiftHeld         = false;
    int                      m_iClickCount        = 1;
    double                   m_dLastClickTime     = -10.0;
    float                    m_fLastClickX        = -100.0f;
    float                    m_fLastClickY        = -100.0f;
    ECursorShape             m_eCursor            = ECursorShape::Arrow;
    uint32_t                 m_uCursorChangeCount = 0;
};

inline LInput* g_pInput = nullptr;
