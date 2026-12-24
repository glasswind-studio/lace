#include <Window/LWindow.hpp>

#include <GLFW/glfw3.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <webgpu/webgpu_cpp.h>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#define GLFW_EXPOSE_NATIVE_WIN32
#elif defined(__APPLE__)
#define GLFW_EXPOSE_NATIVE_COCOA
#include <objc/message.h>
#include <objc/runtime.h>
#else
#ifdef LACE_HAS_X11
#define GLFW_EXPOSE_NATIVE_X11
#endif
#ifdef LACE_HAS_WAYLAND
#define GLFW_EXPOSE_NATIVE_WAYLAND
#endif
#endif
#include <GLFW/glfw3native.h>

namespace wgpu::glfw {

Surface CreateSurfaceForWindow(const Instance& instance, GLFWwindow* window) {
    SurfaceDescriptor desc = {};

#if defined(_WIN32)
    SurfaceSourceWindowsHWND source = {};
    source.hinstance                = GetModuleHandle(nullptr);
    source.hwnd                     = glfwGetWin32Window(window);
    desc.nextInChain                = &source;
    return instance.CreateSurface(&desc);
#elif defined(__APPLE__)
    id nsWindow    = glfwGetCocoaWindow(window);
    id contentView = ((id (*)(id, SEL))objc_msgSend)(nsWindow, sel_registerName("contentView"));
    ((void (*)(id, SEL, bool))objc_msgSend)(contentView, sel_registerName("setWantsLayer:"), true);
    Class metalClass = objc_getClass("CAMetalLayer");
    id    layer      = ((id (*)(Class, SEL))objc_msgSend)(metalClass, sel_registerName("layer"));
    ((void (*)(id, SEL, id))objc_msgSend)(contentView, sel_registerName("setLayer:"), layer);
    SurfaceSourceMetalLayer source = {};
    source.layer                   = layer;
    desc.nextInChain               = &source;
    return instance.CreateSurface(&desc);
#else
    int platform = glfwGetPlatform();
#ifdef LACE_HAS_WAYLAND
    if (platform == GLFW_PLATFORM_WAYLAND) {
        SurfaceSourceWaylandSurface source = {};
        source.display                     = glfwGetWaylandDisplay();
        source.surface                     = glfwGetWaylandWindow(window);
        desc.nextInChain                   = &source;
        return instance.CreateSurface(&desc);
    }
#endif
#ifdef LACE_HAS_X11
    if (platform == GLFW_PLATFORM_X11) {
        SurfaceSourceXlibWindow source = {};
        source.display                 = glfwGetX11Display();
        source.window                  = static_cast<uint64_t>(glfwGetX11Window(window));
        desc.nextInChain               = &source;
        return instance.CreateSurface(&desc);
    }
#endif
    std::fprintf(stderr, "[Window] Unsupported GLFW platform %d\n", platform);
    return nullptr;
#endif
}

} // namespace wgpu::glfw

namespace {

struct SCursorDeleter {
    void operator()(GLFWcursor* cursor) const noexcept {
        if (cursor) glfwDestroyCursor(cursor);
    }
};

struct SWindowDeleter {
    void operator()(GLFWwindow* window) const noexcept {
        if (window) glfwDestroyWindow(window);
    }
};

} // namespace

struct LWindow::SImpl {
    std::unique_ptr<GLFWwindow, SWindowDeleter>                pHandle;
    std::array<std::unique_ptr<GLFWcursor, SCursorDeleter>, 5> cursors;
    bool                                                       bGlfwInit      = false;
    uint32_t                                                   uWidth         = 0;
    uint32_t                                                   uHeight        = 0;
    uint32_t                                                   uFbWidth       = 0;
    uint32_t                                                   uFbHeight      = 0;
    uint32_t                                                   uPendingWidth  = 0;
    uint32_t                                                   uPendingHeight = 0;
    float                                                      fDpiScale      = 1.0f;
    bool                                                       bNeedsResize   = false;
    bool                                                       bMinimized     = false;
    ECursorShape                                               activeCursor   = ECursorShape::Arrow;
    bool                                                       bCursorSynced  = false;
    uint32_t                                                   uCursorApplyCount = 0;
};

LWindow::LWindow() : m_pImpl(std::make_unique<SImpl>()) {}

LWindow::~LWindow() {
    shutdown();
}

LWindow::LWindow(LWindow&& other) noexcept {
    *this = std::move(other);
}

LWindow& LWindow::operator=(LWindow&& other) noexcept {
    if (this == &other) return *this;
    if (!other.handle()) shutdown();

    m_pImpl           = std::move(other.m_pImpl);
    m_fnOnDirty       = std::move(other.m_fnOnDirty);
    m_fnOnCursorEnter = std::move(other.m_fnOnCursorEnter);
    if (handle()) glfwSetWindowUserPointer(handle(), this);
    return *this;
}

bool LWindow::init(const SWindowConfig& config) {
    if (!m_pImpl) return false;
    glfwSetErrorCallback([](int code, const char* message) {
#ifdef GLFW_CURSOR_UNAVAILABLE
        if (code == GLFW_CURSOR_UNAVAILABLE) return;
#endif
        std::fprintf(stderr, "[GLFW] Error %d: %s\n", code, message);
    });

    if (!glfwInit()) {
        std::fprintf(stderr, "[Window] glfwInit failed\n");
        return false;
    }
    m_pImpl->bGlfwInit = true;

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

    m_pImpl->pHandle.reset(glfwCreateWindow(static_cast<int>(config.uWidth),
                                            static_cast<int>(config.uHeight),
                                            config.strTitle.c_str(), nullptr, nullptr));
    if (!m_pImpl->pHandle) {
        std::fprintf(stderr, "[Window] glfwCreateWindow failed\n");
        shutdown();
        return false;
    }

    GLFWwindow* handle = m_pImpl->pHandle.get();
    glfwSetWindowSizeLimits(handle, static_cast<int>(config.uMinWidth),
                            static_cast<int>(config.uMinHeight), GLFW_DONT_CARE, GLFW_DONT_CARE);

    glfwSetWindowUserPointer(handle, this);
    glfwSetFramebufferSizeCallback(handle, s_framebuffer_size_cb);
    glfwSetWindowContentScaleCallback(handle, s_content_scale_cb);
    glfwSetWindowRefreshCallback(handle, s_refresh_cb);
    glfwSetWindowIconifyCallback(handle, s_iconify_cb);
    glfwSetCursorEnterCallback(handle, s_cursor_enter_cb);

    m_pImpl->cursors[static_cast<size_t>(ECursorShape::Arrow)].reset();
    m_pImpl->cursors[static_cast<size_t>(ECursorShape::IBeam)].reset(
        glfwCreateStandardCursor(GLFW_IBEAM_CURSOR));
    m_pImpl->cursors[static_cast<size_t>(ECursorShape::PointingHand)].reset(
        glfwCreateStandardCursor(GLFW_HAND_CURSOR));
#ifdef GLFW_RESIZE_EW_CURSOR
    m_pImpl->cursors[static_cast<size_t>(ECursorShape::ResizeEW)].reset(
        glfwCreateStandardCursor(GLFW_RESIZE_EW_CURSOR));
    m_pImpl->cursors[static_cast<size_t>(ECursorShape::ResizeNS)].reset(
        glfwCreateStandardCursor(GLFW_RESIZE_NS_CURSOR));
#else
    m_pImpl->cursors[static_cast<size_t>(ECursorShape::ResizeEW)].reset(
        glfwCreateStandardCursor(GLFW_HRESIZE_CURSOR));
    m_pImpl->cursors[static_cast<size_t>(ECursorShape::ResizeNS)].reset(
        glfwCreateStandardCursor(GLFW_VRESIZE_CURSOR));
#endif

    force_sync_cursor(ECursorShape::Arrow);
    update_metrics();
    return true;
}

void LWindow::shutdown() {
    if (!m_pImpl) return;

    for (auto& cursor : m_pImpl->cursors) {
        cursor.reset();
    }

    m_pImpl->pHandle.reset();

    if (m_pImpl->bGlfwInit) {
        m_pImpl->bGlfwInit = false;
        glfwTerminate();
    }
}

wgpu::Surface LWindow::create_surface(const wgpu::Instance& instance) const {
    if (!handle() || !instance) return nullptr;
    return wgpu::glfw::CreateSurfaceForWindow(instance, handle());
}

bool LWindow::should_close() const noexcept {
    return !m_pImpl || !m_pImpl->pHandle || glfwWindowShouldClose(m_pImpl->pHandle.get()) != 0;
}

bool LWindow::is_minimized() const noexcept {
    return m_pImpl && m_pImpl->bMinimized;
}

void LWindow::wait_events() const {
    glfwWaitEvents();
}

void LWindow::wait_events_timeout(double timeoutSec) const {
    glfwWaitEventsTimeout(timeoutSec);
}

void LWindow::poll_events() const {
    glfwPollEvents();
}

void LWindow::post_empty_event() const {
    if (handle()) glfwPostEmptyEvent();
}

void LWindow::set_cursor(ECursorShape shape) {
    if (!m_pImpl) return;
    if (m_pImpl->bCursorSynced && shape == m_pImpl->activeCursor) return;

    m_pImpl->activeCursor  = shape;
    m_pImpl->bCursorSynced = true;
    ++m_pImpl->uCursorApplyCount;

    if (m_pImpl->pHandle) {
        GLFWcursor* cursor = (shape == ECursorShape::Arrow)
                                 ? nullptr
                                 : m_pImpl->cursors[static_cast<size_t>(shape)].get();

        glfwSetCursor(m_pImpl->pHandle.get(), cursor);
    }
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
    if (!m_pImpl || !m_pImpl->pHandle) return {};

    const char* rawText = glfwGetClipboardString(m_pImpl->pHandle.get());

    return rawText ? std::string(rawText) : std::string{};
}

void LWindow::set_clipboard(std::string_view text) const {
    if (!m_pImpl || !m_pImpl->pHandle) return;

    std::string nullTerminated(text);

    glfwSetClipboardString(m_pImpl->pHandle.get(), nullTerminated.c_str());
}

GLFWwindow* LWindow::handle() const noexcept {
    return m_pImpl ? m_pImpl->pHandle.get() : nullptr;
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

bool LWindow::consume_resize(uint32_t& outPhysicalW, uint32_t& outPhysicalH) {
    if (!m_pImpl || !m_pImpl->bNeedsResize) return false;

    m_pImpl->bNeedsResize = false;
    update_metrics();

    outPhysicalW = m_pImpl->uPendingWidth > 0 ? m_pImpl->uPendingWidth : m_pImpl->uFbWidth;
    outPhysicalH = m_pImpl->uPendingHeight > 0 ? m_pImpl->uPendingHeight : m_pImpl->uFbHeight;
    m_pImpl->uPendingWidth  = 0;
    m_pImpl->uPendingHeight = 0;

    return true;
}

void LWindow::update_metrics() {
    if (!m_pImpl || !m_pImpl->pHandle) return;

    GLFWwindow* handle = m_pImpl->pHandle.get();
    int         winW = 0, winH = 0, fbW = 0, fbH = 0;
    float       scaleX = 1.0f, scaleY = 1.0f;

    glfwGetWindowSize(handle, &winW, &winH);
    glfwGetFramebufferSize(handle, &fbW, &fbH);
    glfwGetWindowContentScale(handle, &scaleX, &scaleY);

    m_pImpl->fDpiScale  = (scaleX > 0.0f) ? scaleX : 1.0f;
    m_pImpl->bMinimized = (fbW <= 0 || fbH <= 0 || winW <= 0 || winH <= 0 ||
                           glfwGetWindowAttrib(handle, GLFW_ICONIFIED) != 0);

    if (m_pImpl->bMinimized) {
        m_pImpl->uFbWidth  = 0;
        m_pImpl->uFbHeight = 0;
        return;
    }

    m_pImpl->uWidth    = static_cast<uint32_t>(winW);
    m_pImpl->uHeight   = static_cast<uint32_t>(winH);
    m_pImpl->uFbWidth  = static_cast<uint32_t>(fbW);
    m_pImpl->uFbHeight = static_cast<uint32_t>(fbH);
}

void LWindow::s_framebuffer_size_cb(GLFWwindow* window, int width, int height) {
    auto* self = static_cast<LWindow*>(glfwGetWindowUserPointer(window));
    if (!self || !self->m_pImpl) return;

    self->m_pImpl->uPendingWidth  = static_cast<uint32_t>(std::max(0, width));
    self->m_pImpl->uPendingHeight = static_cast<uint32_t>(std::max(0, height));
    self->m_pImpl->bMinimized     = (width <= 0 || height <= 0);
    self->m_pImpl->bNeedsResize   = true;

    if (self->m_fnOnDirty) self->m_fnOnDirty();
}

void LWindow::s_content_scale_cb(GLFWwindow* window, float, float) {
    auto* self = static_cast<LWindow*>(glfwGetWindowUserPointer(window));
    if (!self || !self->m_pImpl) return;

    self->m_pImpl->bNeedsResize = true;

    if (self->m_fnOnDirty) self->m_fnOnDirty();
}

void LWindow::s_refresh_cb(GLFWwindow* window) {
    auto* self = static_cast<LWindow*>(glfwGetWindowUserPointer(window));
    if (self && self->m_fnOnDirty) self->m_fnOnDirty();
}

void LWindow::s_iconify_cb(GLFWwindow* window, int iconified) {
    auto* self = static_cast<LWindow*>(glfwGetWindowUserPointer(window));
    if (!self || !self->m_pImpl) return;

    self->m_pImpl->bMinimized = (iconified != 0);

    if (!self->m_pImpl->bMinimized) {
        self->m_pImpl->bNeedsResize = true;
        if (self->m_fnOnDirty) self->m_fnOnDirty();
    }
}

void LWindow::s_cursor_enter_cb(GLFWwindow* window, int entered) {
    auto* self = static_cast<LWindow*>(glfwGetWindowUserPointer(window));
    if (!self) return;

    self->force_sync_cursor(ECursorShape::Arrow);

    if (self->m_fnOnCursorEnter) self->m_fnOnCursorEnter(entered != 0);
}
