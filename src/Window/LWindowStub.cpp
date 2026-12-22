#include <Window/LWindow.hpp>

#include <memory>
#include <string>

struct LWindow::SImpl {
    uint32_t     uWidth            = 0;
    uint32_t     uHeight           = 0;
    uint32_t     uFbWidth          = 0;
    uint32_t     uFbHeight         = 0;
    float        fDpiScale         = 1.0f;
    bool         bMinimized        = false;
    bool         bClosed           = true;
    ECursorShape activeCursor      = ECursorShape::Arrow;
    bool         bCursorSynced     = false;
    uint32_t     uCursorApplyCount = 0;
    std::string  strClipboard;
};

LWindow::LWindow() : m_pImpl(std::make_unique<SImpl>()) {}

LWindow::~LWindow() {
    shutdown();
}

LWindow::LWindow(LWindow&&) noexcept            = default;
LWindow& LWindow::operator=(LWindow&&) noexcept = default;

bool LWindow::init(const SWindowConfig& config) {
    if (!m_pImpl) return false;

    m_pImpl->uWidth     = config.uWidth;
    m_pImpl->uHeight    = config.uHeight;
    m_pImpl->uFbWidth   = config.uWidth;
    m_pImpl->uFbHeight  = config.uHeight;
    m_pImpl->fDpiScale  = 1.0f;
    m_pImpl->bMinimized = false;
    m_pImpl->bClosed    = false;

    force_sync_cursor(ECursorShape::Arrow);
    return true;
}

void LWindow::shutdown() {
    if (!m_pImpl) return;

    m_pImpl->bClosed = true;
}

bool LWindow::should_close() const noexcept {
    return !m_pImpl || m_pImpl->bClosed;
}

bool LWindow::is_minimized() const noexcept {
    return m_pImpl && m_pImpl->bMinimized;
}

void LWindow::wait_events() const {}

void LWindow::wait_events_timeout(double) const {}

void LWindow::poll_events() const {}

void LWindow::post_empty_event() const {}

void LWindow::set_cursor(ECursorShape shape) {
    if (!m_pImpl) return;
    if (m_pImpl->bCursorSynced && shape == m_pImpl->activeCursor) return;

    m_pImpl->activeCursor  = shape;
    m_pImpl->bCursorSynced = true;
    ++m_pImpl->uCursorApplyCount;
}

void LWindow::force_sync_cursor(ECursorShape shape) {
    if (!m_pImpl) return;

    m_pImpl->bCursorSynced = false;
    set_cursor(shape);
}

ECursorShape LWindow::active_cursor() const noexcept {
    return m_pImpl ? m_pImpl->activeCursor : ECursorShape::Arrow;
}

uint32_t LWindow::cursor_apply_count() const noexcept {
    return m_pImpl ? m_pImpl->uCursorApplyCount : 0;
}

std::string LWindow::get_clipboard() const {
    return m_pImpl ? m_pImpl->strClipboard : std::string{};
}

void LWindow::set_clipboard(std::string_view text) const {
    if (!m_pImpl) return;

    m_pImpl->strClipboard = std::string(text);
}

GLFWwindow* LWindow::handle() const noexcept {
    return nullptr;
}

uint32_t LWindow::logical_width() const noexcept {
    return m_pImpl ? m_pImpl->uWidth : 0;
}

uint32_t LWindow::logical_height() const noexcept {
    return m_pImpl ? m_pImpl->uHeight : 0;
}

uint32_t LWindow::physical_width() const noexcept {
    return m_pImpl ? m_pImpl->uFbWidth : 0;
}

uint32_t LWindow::physical_height() const noexcept {
    return m_pImpl ? m_pImpl->uFbHeight : 0;
}

float LWindow::dpi_scale() const noexcept {
    return m_pImpl ? m_pImpl->fDpiScale : 1.0f;
}

bool LWindow::consume_resize(uint32_t&, uint32_t&) {
    return false;
}

void LWindow::update_metrics() {}

void LWindow::s_framebuffer_size_cb(GLFWwindow*, int, int) {}

void LWindow::s_content_scale_cb(GLFWwindow*, float, float) {}

void LWindow::s_refresh_cb(GLFWwindow*) {}

void LWindow::s_iconify_cb(GLFWwindow*, int) {}

void LWindow::s_cursor_enter_cb(GLFWwindow*, int) {}
