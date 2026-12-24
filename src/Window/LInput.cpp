#include <Window/LInput.hpp>
#include <Window/LWindow.hpp>

#if !defined(LACE_BACKEND_STUB)
#include <GLFW/glfw3.h>
#endif
#include <chrono>
#include <cmath>
#include <utility>

#if !defined(LACE_BACKEND_STUB)
namespace {

EKey translate_key(int glfwKey) noexcept {
    switch (glfwKey) {
    case GLFW_KEY_SPACE:
        return EKey::Space;
    case GLFW_KEY_MINUS:
        return EKey::Minus;
    case GLFW_KEY_0:
        return EKey::Zero;
    case GLFW_KEY_EQUAL:
        return EKey::Equal;
    case GLFW_KEY_A:
        return EKey::A;
    case GLFW_KEY_C:
        return EKey::C;
    case GLFW_KEY_V:
        return EKey::V;
    case GLFW_KEY_X:
        return EKey::X;
    case GLFW_KEY_ESCAPE:
        return EKey::Escape;
    case GLFW_KEY_ENTER:
        return EKey::Enter;
    case GLFW_KEY_TAB:
        return EKey::Tab;
    case GLFW_KEY_BACKSPACE:
        return EKey::Backspace;
    case GLFW_KEY_DELETE:
        return EKey::Delete;
    case GLFW_KEY_RIGHT:
        return EKey::Right;
    case GLFW_KEY_LEFT:
        return EKey::Left;
    case GLFW_KEY_DOWN:
        return EKey::Down;
    case GLFW_KEY_UP:
        return EKey::Up;
    case GLFW_KEY_HOME:
        return EKey::Home;
    case GLFW_KEY_END:
        return EKey::End;
    case GLFW_KEY_KP_0:
        return EKey::Kp0;
    case GLFW_KEY_KP_SUBTRACT:
        return EKey::KpSubtract;
    case GLFW_KEY_KP_ADD:
        return EKey::KpAdd;
    default:
        return EKey::Unknown;
    }
}

EKeyAction translate_action(int action) noexcept {
    if (action == GLFW_PRESS) return EKeyAction::Press;
    if (action == GLFW_REPEAT) return EKeyAction::Repeat;
    return EKeyAction::Release;
}

EKeyMod translate_mods(int mods) noexcept {
    EKeyMod result = EKeyMod::None;

    if ((mods & GLFW_MOD_SHIFT) != 0) result = result | EKeyMod::Shift;
    if ((mods & GLFW_MOD_CONTROL) != 0) result = result | EKeyMod::Ctrl;
    if ((mods & GLFW_MOD_ALT) != 0) result = result | EKeyMod::Alt;
    if ((mods & GLFW_MOD_SUPER) != 0) result = result | EKeyMod::Super;

    return result;
}

} // namespace
#endif

void LInput::attach(LWindow* window) {
    m_pWindow = window;
#if !defined(LACE_BACKEND_STUB)
    if (!window || !window->handle()) return;

    GLFWwindow* handle = window->handle();

    glfwSetCursorPosCallback(handle, s_cursor_pos_cb);
    glfwSetMouseButtonCallback(handle, s_mouse_button_cb);
    glfwSetScrollCallback(handle, s_scroll_cb);
    glfwSetKeyCallback(handle, s_key_cb);
    glfwSetCharCallback(handle, s_char_cb);
    glfwSetDropCallback(handle, s_drop_cb);
#endif
}

void LInput::clear_hitboxes() {
    m_hitboxes.clear();
}

void LInput::register_hitbox(SHitbox hitbox) {
    m_hitboxes.push_back(std::move(hitbox));
}

const SHitbox* LInput::hit_test(float x, float y, bool requireScrollable) const noexcept {
    const SHitbox* bestHit = nullptr;

    for (const SHitbox& hitbox : m_hitboxes) {
        if (requireScrollable && !hitbox.bScrollable) continue;
        if (!hitbox.bounds.contains(x, y)) continue;

        if (!bestHit || hitbox.iZLayer > bestHit->iZLayer ||
            (hitbox.iZLayer == bestHit->iZLayer && hitbox.iZOrder >= bestHit->iZOrder)) {
            bestHit = &hitbox;
        }
    }

    return bestHit;
}

const SHitbox* LInput::find_by_id(uint64_t id) const noexcept {
    if (id == 0) return nullptr;

    for (const SHitbox& hitbox : m_hitboxes) {
        if (hitbox.uId == id) return &hitbox;
    }

    return nullptr;
}

void LInput::update_cursor(ECursorShape shape) {
    if (shape == m_eCursor) return;

    m_eCursor = shape;
    ++m_uCursorChangeCount;

    if (m_pWindow) m_pWindow->set_cursor(shape);
}

void LInput::on_mouse_leave() {
    m_fMouseX = -1.0f;
    m_fMouseY = -1.0f;
    update_hover();
}

void LInput::reconcile_hover() {
    const int32_t minLayer = min_focus_layer();
    if (m_uPressedId != 0) {
        const SHitbox* pressed = find_by_id(m_uPressedId);
        if (!pressed || (pressed->iZLayer < minLayer && !pressed->bDismissOnEscape)) {
            m_uPressedId = 0;
        }
    }
    if (m_uFocusedId != 0) {
        const SHitbox* focusedHit = find_by_id(m_uFocusedId);
        if (!focusedHit || !focusedHit->bFocusable || focusedHit->iZLayer < minLayer) {
            m_uFocusedId     = 0;
            m_bKeyboardFocus = false;
        }
    }

    update_hover();
}

void LInput::on_mouse_move(float x, float y) {
    m_fMouseX = x;
    m_fMouseY = y;

    if (m_uPressedId != 0) {
        if (const SHitbox* dragTarget = find_by_id(m_uPressedId);
            dragTarget && dragTarget->fnOnDrag) {
            dragTarget->fnOnDrag(x, y, true);
        }
    }

    update_hover();
}

void LInput::update_hover() {
    const SHitbox* hit =
        m_fMouseX < 0.0f || m_fMouseY < 0.0f ? nullptr : hit_test(m_fMouseX, m_fMouseY);
    update_cursor(hit ? hit->eCursor : ECursorShape::Arrow);

    uint64_t nextHoveredId = hit ? hit->uId : 0;
    if (nextHoveredId != m_uHoveredId) {
        uint64_t previousId = m_uHoveredId;
        m_uHoveredId        = nextHoveredId;

        if (const SHitbox* previousHit = find_by_id(previousId);
            previousHit && previousHit->fnOnHover) {
            previousHit->fnOnHover(false);
        }
        if (const SHitbox* next = find_by_id(nextHoveredId); next && next->fnOnHover) {
            next->fnOnHover(true);
        }
    }
}

void LInput::on_mouse_button(EMouseButton button, EKeyAction action, EKeyMod mods) {
    if (button != EMouseButton::Left) return;

    m_bShiftHeld = has_mod(mods, EKeyMod::Shift);

    if (action == EKeyAction::Press) {
        const SHitbox* hit = hit_test(m_fMouseX, m_fMouseY);
        using Clock        = std::chrono::steady_clock;
        double nowSec      = std::chrono::duration<double>(Clock::now().time_since_epoch()).count();
        bool   isRapid     = (nowSec - m_dLastClickTime) < 0.35 &&
                             std::fabs(m_fMouseX - m_fLastClickX) < 6.0f &&
                             std::fabs(m_fMouseY - m_fLastClickY) < 6.0f;

        m_iClickCount    = isRapid ? ((m_iClickCount % 3) + 1) : 1;
        m_dLastClickTime = nowSec;
        m_fLastClickX    = m_fMouseX;
        m_fLastClickY    = m_fMouseY;

        m_uPressedId     = hit ? hit->uId : 0;
        m_bKeyboardFocus = false;
        m_uFocusedId     = (hit && hit->bFocusable) ? hit->uId : 0;

        if (hit && hit->fnOnDrag) {
            m_bDragJustStarted = true;
            hit->fnOnDrag(m_fMouseX, m_fMouseY, true);
            m_bDragJustStarted = false;
        }
    } else if (action == EKeyAction::Release) {
        if (m_uPressedId != 0) {
            if (const SHitbox* dragTarget = find_by_id(m_uPressedId);
                dragTarget && dragTarget->fnOnDrag) {
                dragTarget->fnOnDrag(m_fMouseX, m_fMouseY, false);
            }
        }

        const SHitbox* hit = hit_test(m_fMouseX, m_fMouseY);
        if (hit && hit->uId == m_uPressedId && hit->fnOnClick) hit->fnOnClick();
        m_uPressedId = 0;
    }

    if (m_pWindow && m_pWindow->m_fnOnDirty) m_pWindow->m_fnOnDirty();
}

void LInput::on_scroll(float dx, float dy) {
    const SHitbox* topHit       = hit_test(m_fMouseX, m_fMouseY, false);
    const SHitbox* scrollTarget = hit_test(m_fMouseX, m_fMouseY, true);
    if (!scrollTarget || !scrollTarget->fnOnScroll) return;
    if (topHit && scrollTarget->iZLayer < topHit->iZLayer) return;

    scrollTarget->fnOnScroll(dx, dy);
}

int32_t LInput::min_focus_layer() const noexcept {
    int32_t layer = 0;

    for (const SHitbox& hitbox : m_hitboxes) {
        if (hitbox.iZLayer >= 100 && hitbox.iZLayer > layer) {
            layer = hitbox.iZLayer;
        }
    }

    return layer;
}

void LInput::cycle_focus(bool reverse) {
    const int32_t minFocusLayer = min_focus_layer();

    std::vector<uint64_t> focusableIds;

    for (const SHitbox& hitbox : m_hitboxes) {
        if (hitbox.bFocusable && hitbox.iZLayer >= minFocusLayer)
            focusableIds.push_back(hitbox.uId);
    }

    if (focusableIds.empty()) return;

    size_t currentIndex = focusableIds.size();

    for (size_t i = 0; i < focusableIds.size(); ++i) {
        if (focusableIds[i] == m_uFocusedId) {
            currentIndex = i;
            break;
        }
    }

    if (currentIndex == focusableIds.size())
        m_uFocusedId = reverse ? focusableIds.back() : focusableIds.front();
    else if (reverse)
        m_uFocusedId = focusableIds[(currentIndex + focusableIds.size() - 1) % focusableIds.size()];
    else
        m_uFocusedId = focusableIds[(currentIndex + 1) % focusableIds.size()];
}

void LInput::on_key(const SKeyEvent& event) {
    if (event.eAction == EKeyAction::Press || event.eAction == EKeyAction::Repeat) {
        if (event.eKey == EKey::Tab) {
            m_bKeyboardFocus = true;
            cycle_focus(event.has_shift());
            if (m_fnOnGlobalKey) m_fnOnGlobalKey(event);
            return;
        }
    }

    bool          handled  = false;
    const int32_t minLayer = min_focus_layer();
    if (const SHitbox* focusedHit = find_by_id(m_uFocusedId);
        focusedHit && focusedHit->iZLayer >= minLayer) {
        if (focusedHit->fnOnKey) handled = focusedHit->fnOnKey(event);
        if (!handled && event.eAction == EKeyAction::Press &&
            (event.eKey == EKey::Enter || event.eKey == EKey::Space) && focusedHit->fnOnClick) {
            focusedHit->fnOnClick();
            handled = true;
        }
    }

    if (!handled && event.eKey == EKey::Escape && event.eAction == EKeyAction::Press) {
        const SHitbox* backdrop = nullptr;
        for (const SHitbox& hit : m_hitboxes) {
            if (hit.bDismissOnEscape && hit.fnOnClick &&
                (!backdrop || hit.iZLayer >= backdrop->iZLayer)) {
                backdrop = &hit;
            }
        }
        if (backdrop) {
            backdrop->fnOnClick();
            return;
        }
    }

    if (!handled && m_fnOnGlobalKey) m_fnOnGlobalKey(event);
}

void LInput::on_char(uint32_t codepoint) {
    const int32_t minLayer = min_focus_layer();
    if (const SHitbox* focusedHit = find_by_id(m_uFocusedId);
        focusedHit && focusedHit->iZLayer >= minLayer && focusedHit->fnOnChar) {
        focusedHit->fnOnChar(codepoint);
    }
}

void LInput::on_drop(std::vector<std::string> files) {
    m_droppedFiles = std::move(files);
    if (m_fnOnDrop) m_fnOnDrop(m_droppedFiles);
}

std::string LInput::get_clipboard() const {
    if (m_pWindow && m_pWindow->handle()) return m_pWindow->get_clipboard();
    return m_strFallbackClipboard;
}

void LInput::set_clipboard(std::string_view text) {
    m_strFallbackClipboard = std::string(text);
    if (m_pWindow && m_pWindow->handle()) m_pWindow->set_clipboard(text);
}

#if !defined(LACE_BACKEND_STUB)
void LInput::s_cursor_pos_cb(GLFWwindow*, double x, double y) {
    if (g_pInput) {
        g_pInput->on_mouse_move(static_cast<float>(x) / g_pInput->m_fZoom,
                                static_cast<float>(y) / g_pInput->m_fZoom);
    }
}

void LInput::s_mouse_button_cb(GLFWwindow*, int button, int action, int mods) {
    if (g_pInput && button == GLFW_MOUSE_BUTTON_LEFT) {
        g_pInput->on_mouse_button(EMouseButton::Left, translate_action(action),
                                  translate_mods(mods));
    }
}

void LInput::s_scroll_cb(GLFWwindow*, double dx, double dy) {
    if (g_pInput) g_pInput->on_scroll(static_cast<float>(dx), static_cast<float>(dy));
}

void LInput::s_key_cb(GLFWwindow*, int key, int scancode, int action, int mods) {
    if (g_pInput) {
        g_pInput->on_key(
            {translate_key(key), scancode, translate_action(action), translate_mods(mods)});
    }
}

void LInput::s_char_cb(GLFWwindow*, unsigned int codepoint) {
    if (g_pInput) g_pInput->on_char(static_cast<uint32_t>(codepoint));
}

void LInput::s_drop_cb(GLFWwindow*, int count, const char** paths) {
    if (!g_pInput || count <= 0 || !paths) return;

    std::vector<std::string> files;
    files.reserve(static_cast<size_t>(count));

    for (int i = 0; i < count; ++i) {
        if (paths[i]) files.emplace_back(paths[i]);
    }

    g_pInput->on_drop(std::move(files));
}
#else
void LInput::s_cursor_pos_cb(GLFWwindow*, double, double) {}
void LInput::s_mouse_button_cb(GLFWwindow*, int, int, int) {}
void LInput::s_scroll_cb(GLFWwindow*, double, double) {}
void LInput::s_key_cb(GLFWwindow*, int, int, int, int) {}
void LInput::s_char_cb(GLFWwindow*, unsigned int) {}
void LInput::s_drop_cb(GLFWwindow*, int, const char**) {}
#endif
