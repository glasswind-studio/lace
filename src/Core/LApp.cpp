#include <Core/LApp.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>

namespace {

float eval_easing(EEasing easing, float t) noexcept {
    t = std::clamp(t, 0.0f, 1.0f);

    switch (easing) {
    case EEasing::Linear:
        return t;
    case EEasing::EaseIn:
        return t * t * t;
    case EEasing::EaseOut: {
        float inv = 1.0f - t;
        return 1.0f - inv * inv * inv;
    }
    case EEasing::EaseInOut:
        return t < 0.5f ? 4.0f * t * t * t : 1.0f - std::pow(-2.0f * t + 2.0f, 3.0f) * 0.5f;
    case EEasing::EaseOutBack: {
        constexpr float c1 = 1.70158f;
        constexpr float c3 = c1 + 1.0f;
        float           u  = t - 1.0f;
        return 1.0f + c3 * u * u * u + c1 * u * u;
    }
    }

    return t;
}

bool color_near(SColor lhs, SColor rhs) noexcept {
    return std::fabs(lhs.r - rhs.r) < 0.002f && std::fabs(lhs.g - rhs.g) < 0.002f &&
           std::fabs(lhs.b - rhs.b) < 0.002f && std::fabs(lhs.a - rhs.a) < 0.002f;
}

void clamp_scroll(SScrollState& scroll) noexcept {
    float maxX       = std::max(0.0f, scroll.fContentW - scroll.fViewW);
    float maxY       = std::max(0.0f, scroll.fContentH - scroll.fViewH);
    scroll.fTargetX  = std::clamp(scroll.fTargetX, 0.0f, maxX);
    scroll.fTargetY  = std::clamp(scroll.fTargetY, 0.0f, maxY);
    scroll.fCurrentX = std::clamp(scroll.fCurrentX, 0.0f, maxX);
    scroll.fCurrentY = std::clamp(scroll.fCurrentY, 0.0f, maxY);
}

} // namespace

LApp::~LApp() {
    shutdown();
}

bool LApp::init(const SWindowConfig& config, const std::string& fontPath) {
    if (g_pApp == this) shutdown();
    if (!m_window.init(config)) return false;
    if (!m_renderer.init(m_window)) {
        shutdown();
        return false;
    }

    m_font.set_dpi_scale(m_window.dpi_scale());
    if (m_font.init(fontPath)) {
        m_layout.set_text_measurer([this](const std::string& text, float fontSize, float lineHeight,
                                          EFontWeight weight, float maxWidth, float& w, float& h) {
            m_font.measure(text, fontSize, w, h, weight, maxWidth, lineHeight);
        });
    }

    g_pApp    = this;
    g_pLayout = &m_layout;
    g_pInput  = &m_input;

    m_window.m_fnOnDirty       = [this]() { m_bDirty = true; };
    m_window.m_fnOnCursorEnter = [this](bool entered) {
        if (!entered) {
            m_input.on_mouse_leave();
            m_bDirty = true;
        } else {
            m_input.reconcile_hover();
        }
    };

    m_input.m_fnOnGlobalKey = [this](const SKeyEvent& event) {
        if ((event.eAction == EKeyAction::Press || event.eAction == EKeyAction::Repeat) &&
            (event.has_ctrl() || event.has_super())) {
            if (event.eKey == EKey::Equal || event.eKey == EKey::KpAdd) {
                zoom_in();
                return;
            }
            if (event.eKey == EKey::Minus || event.eKey == EKey::KpSubtract) {
                zoom_out();
                return;
            }
            if (event.eKey == EKey::Zero || event.eKey == EKey::Kp0) {
                reset_zoom();
                return;
            }
        }

        if (event.eAction == EKeyAction::Press && event.eKey == EKey::Escape && m_fnOnEscape) {
            m_fnOnEscape();
        }

        m_bDirty = true;
    };

    m_input.attach(&m_window);
    m_startTime = std::chrono::steady_clock::now();
    m_bDirty    = true;
    return true;
}

void LApp::shutdown() {
    m_frameArena.reset();

    if (g_pFrameArena == &m_frameArena) g_pFrameArena = nullptr;
    if (g_pFont == &m_font) g_pFont = nullptr;
    if (g_pInput == &m_input) g_pInput = nullptr;
    if (g_pLayout == &m_layout) g_pLayout = nullptr;
    if (g_pApp == this) g_pApp = nullptr;

    m_renderer.shutdown();
    m_window.shutdown();
}

void LApp::notify() {
    m_bDirty = true;
    m_window.post_empty_event();
}

double LApp::elapsed_time() const noexcept {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - m_startTime).count();
}

void LApp::request_wakeup(double delaySec) noexcept {
    if (delaySec <= 0.0) return;

    m_dNextWakeupSec = (m_dNextWakeupSec < 0.0) ? delaySec : std::min(m_dNextWakeupSec, delaySec);
}

void LApp::set_zoom(float zoomFactor) {
    float snapped = std::round(std::clamp(zoomFactor, 0.5f, 2.5f) * 20.0f) / 20.0f;
    if (std::fabs(snapped - m_fZoom) < 0.001f) return;

    m_fZoom = snapped;
    m_input.set_zoom(m_fZoom);
    m_font.set_dpi_scale(m_window.dpi_scale() * m_fZoom);
    notify();
}

float LApp::animate(uint64_t id, float target, float durationSec, EEasing easing) {
    auto [it, inserted] = m_anims.try_emplace(id);
    SAnimState& anim    = it->second;

    if (inserted) {
        anim.fFrom = anim.fTo = anim.fCurrent = target;
        anim.fDuration                        = std::max(0.001f, durationSec);
        anim.eEasing                          = easing;
        anim.bSpring                          = false;
        anim.bActive                          = false;
        return anim.fCurrent;
    }

    if (std::fabs(anim.fTo - target) > 0.0005f || anim.bSpring) {
        anim.fFrom     = anim.fCurrent;
        anim.fTo       = target;
        anim.fElapsed  = 0.0f;
        anim.fDuration = std::max(0.001f, durationSec);
        anim.eEasing   = easing;
        anim.bSpring   = false;
        anim.bActive   = true;
    }

    return anim.fCurrent;
}

float LApp::animate_spring(uint64_t id, float target, SSpringConfig config) {
    auto [it, inserted] = m_anims.try_emplace(id);
    SAnimState& anim    = it->second;

    if (inserted) {
        anim.fFrom = anim.fTo = anim.fCurrent = target;
        anim.fVelocity                        = 0.0f;
        anim.spring                           = config;
        anim.bSpring                          = true;
        anim.bActive                          = false;
        return anim.fCurrent;
    }

    anim.spring  = config;
    anim.bSpring = true;

    if (std::fabs(anim.fTo - target) > 0.0005f) {
        anim.fTo     = target;
        anim.bActive = true;
    }

    return anim.fCurrent;
}

SColor LApp::animate_color(uint64_t id, SColor target, float durationSec, EEasing easing) {
    auto [it, inserted]    = m_colorAnims.try_emplace(id);
    SColorAnimState& color = it->second;

    if (inserted) {
        color.from = color.to = color.current = target;
        color.fDuration                       = std::max(0.001f, durationSec);
        color.eEasing                         = easing;
        color.bActive                         = false;
        return color.current;
    }

    if (!color_near(color.to, target)) {
        color.from      = color.current;
        color.to        = target;
        color.fElapsed  = 0.0f;
        color.fDuration = std::max(0.001f, durationSec);
        color.eEasing   = easing;
        color.bActive   = true;
    }

    return color.current;
}

bool LApp::has_active_animations() const noexcept {
    for (const auto& [id, anim] : m_anims) {
        if (anim.bActive) return true;
    }

    for (const auto& [id, color] : m_colorAnims) {
        if (color.bActive) return true;
    }

    for (const auto& [id, scroll] : m_scrolls) {
        if (std::fabs(scroll.fTargetX - scroll.fCurrentX) > 0.25f ||
            std::fabs(scroll.fTargetY - scroll.fCurrentY) > 0.25f) {
            return true;
        }
    }

    return false;
}

void LApp::step_animations(float dt) {
    float clampedDt = std::clamp(dt, 0.0f, 0.05f);

    for (auto& [id, anim] : m_anims) {
        if (!anim.bActive) continue;

        if (anim.bSpring) {
            constexpr int kSubSteps = 4;
            float         subDt     = clampedDt / static_cast<float>(kSubSteps);

            for (int i = 0; i < kSubSteps; ++i) {
                float force = -anim.spring.fStiffness * (anim.fCurrent - anim.fTo) -
                              anim.spring.fDamping * anim.fVelocity;
                anim.fVelocity += force * subDt;
                anim.fCurrent += anim.fVelocity * subDt;
            }

            if (std::fabs(anim.fCurrent - anim.fTo) < 0.001f && std::fabs(anim.fVelocity) < 0.01f) {
                anim.fCurrent  = anim.fTo;
                anim.fVelocity = 0.0f;
                anim.bActive   = false;
            }
        } else {
            anim.fElapsed += clampedDt;
            float progress = std::clamp(anim.fElapsed / anim.fDuration, 0.0f, 1.0f);
            anim.fCurrent =
                anim.fFrom + (anim.fTo - anim.fFrom) * eval_easing(anim.eEasing, progress);

            if (progress >= 1.0f) {
                anim.fCurrent = anim.fTo;
                anim.bActive  = false;
            }
        }

        m_bDirty = true;
    }

    for (auto& [id, color] : m_colorAnims) {
        if (!color.bActive) continue;

        color.fElapsed += clampedDt;
        float progress = std::clamp(color.fElapsed / color.fDuration, 0.0f, 1.0f);
        color.current  = SColor::lerp(color.from, color.to, eval_easing(color.eEasing, progress));

        if (progress >= 1.0f) {
            color.current = color.to;
            color.bActive = false;
        }

        m_bDirty = true;
    }

    float scrollAlpha = 1.0f - std::exp(-18.0f * clampedDt);

    for (auto& [id, scroll] : m_scrolls) {
        float dx = scroll.fTargetX - scroll.fCurrentX;
        float dy = scroll.fTargetY - scroll.fCurrentY;

        if (std::fabs(dx) > 0.25f || std::fabs(dy) > 0.25f) {
            scroll.fCurrentX += dx * scrollAlpha;
            scroll.fCurrentY += dy * scrollAlpha;

            if (std::fabs(scroll.fTargetX - scroll.fCurrentX) <= 0.25f) {
                scroll.fCurrentX = scroll.fTargetX;
            }
            if (std::fabs(scroll.fTargetY - scroll.fCurrentY) <= 0.25f) {
                scroll.fCurrentY = scroll.fTargetY;
            }

            m_bDirty = true;
        }
    }
}

SScrollState& LApp::scroll_state(uint64_t id) {
    return m_scrolls[id];
}

void LApp::scroll_by(uint64_t id, float dx, float dy) {
    SScrollState& scroll = m_scrolls[id];
    scroll.fTargetX += dx;
    scroll.fTargetY += dy;
    clamp_scroll(scroll);
    notify();
}

void LApp::set_scroll(uint64_t id, float x, float y) {
    SScrollState& scroll = m_scrolls[id];
    scroll.fCurrentX = scroll.fTargetX = x;
    scroll.fCurrentY = scroll.fTargetY = y;
    clamp_scroll(scroll);
    notify();
}

void LApp::apply_scroll_offsets(SElement* element) {
    if (!element) return;

    if ((element->style.bScrollX || element->style.bScrollY) && element->uId != 0 &&
        !element->bHasScroll) {
        const SScrollState& scroll = m_scrolls[element->uId];
        element->fScrollX          = scroll.fCurrentX;
        element->fScrollY          = scroll.fCurrentY;
    }

    for (SElement* child = element->pFirstChild; child; child = child->pNextSibling) {
        apply_scroll_offsets(child);
    }
}

void LApp::record_scroll_metrics(const SElement* element) {
    if (!element) return;

    if ((element->style.bScrollX || element->style.bScrollY) && element->uId != 0) {
        SScrollState& scroll = m_scrolls[element->uId];

        if (scroll.fViewH != element->bounds.h || scroll.fViewW != element->bounds.w ||
            (!element->bHasScroll &&
             (scroll.fContentH != element->fContentH || scroll.fContentW != element->fContentW))) {
            m_bDirty = true;
        }

        scroll.fViewW = element->bounds.w;
        scroll.fViewH = element->bounds.h;

        if (!element->bHasScroll) {
            scroll.fContentW = element->fContentW;
            scroll.fContentH = element->fContentH;
        }

        clamp_scroll(scroll);
    }

    for (const SElement* child = element->pFirstChild; child; child = child->pNextSibling) {
        record_scroll_metrics(child);
    }
}

void LApp::prepaint(const SElement* root) {
    m_input.clear_hitboxes();
    SClipStack clipStack;
    int32_t    currentLayer = 0;
    int32_t    zOrder       = 0;
    uint64_t   nextId       = 0;
    prepaint_tree(root, clipStack, currentLayer, zOrder, nextId, 1.0f, 0.0f, 0.0f);
    m_input.reconcile_hover();
}

void LApp::prepaint_tree(const SElement* element, SClipStack& clipStack, int32_t& currentLayer,
                         int32_t& zOrder, uint64_t& nextId, float scale, float tx, float ty) {
    if (!element || !element->bInteractive) return;

    ++nextId;
    ++zOrder;

    const SStyle&             style      = element->style;
    const bool                isElevated = style.iZLayer > currentLayer;
    LLayerScope               layerGuard(currentLayer, style.iZLayer);
    std::optional<LClipScope> overlayReset;
    if (isElevated) overlayReset.emplace(clipStack, SBox{}, true);

    float localScale = style.fScale;
    float cx         = element->bounds.x + element->bounds.w * 0.5f;
    float cy         = element->bounds.y + element->bounds.h * 0.5f;
    float nextScale  = scale * localScale;
    float nextTx     = scale * (cx * (1.0f - localScale) + style.fTranslateX) + tx;
    float nextTy     = scale * (cy * (1.0f - localScale) + style.fTranslateY) + ty;

    SBox drawBox = {element->bounds.x * nextScale + nextTx, element->bounds.y * nextScale + nextTy,
                    element->bounds.w * nextScale, element->bounds.h * nextScale};
    SBox hitBox  = clipStack.has_clip() ? clipStack.current().intersect_strict(drawBox) : drawBox;

    bool isScrollable  = (style.bScrollX || style.bScrollY || element->fnOnScroll != nullptr);
    bool isInteractive = (element->fnOnClick || element->fnOnHover || element->fnOnKey ||
                          element->fnOnChar || element->fnOnDrag || element->bFocusable ||
                          isScrollable || style.eCursor != ECursorShape::Arrow);

    if (isInteractive && !hitBox.empty()) {
        auto scrollHandler = element->fnOnScroll;
        if (!scrollHandler && (style.bScrollX || style.bScrollY) && element->uId != 0) {
            scrollHandler = [this, id = element->uId, scrollX = style.bScrollX,
                             scrollY = style.bScrollY](float dx, float dy) {
                scroll_by(id, scrollX ? -dx * 40.0f : 0.0f, scrollY ? -dy * 40.0f : 0.0f);
            };
        }

        m_input.register_hitbox({
            element->uId ? element->uId : nextId,
            hitBox,
            zOrder,
            currentLayer,
            style.eCursor,
            element->bFocusable,
            isScrollable,
            element->fnOnClick,
            element->fnOnHover,
            std::move(scrollHandler),
            element->fnOnKey,
            element->fnOnChar,
            element->fnOnDrag,
            element->bDismissOnEscape,
        });
    }

    std::optional<LClipScope> childClipGuard;
    if (style.bClip) childClipGuard.emplace(clipStack, drawBox, false);

    for (const SElement* child = element->pFirstChild; child; child = child->pNextSibling) {
        if (clipStack.has_clip() && clipStack.current().empty() &&
            child->style.iZLayer <= currentLayer) {
            continue;
        }
        prepaint_tree(child, clipStack, currentLayer, zOrder, nextId, nextScale, nextTx, nextTy);
    }
}

void LApp::paint_tree(const SElement* element, SClipStack& clipStack, int32_t& currentLayer,
                      float parentOpacity, float scale, float tx, float ty) {
    if (!element) return;

    const SStyle& style   = element->style;
    float         opacity = parentOpacity * std::clamp(style.fOpacity, 0.0f, 1.0f);
    if (opacity <= 0.001f) return;

    const bool                isElevated = style.iZLayer > currentLayer;
    LLayerScope               layerGuard(currentLayer, style.iZLayer);
    std::optional<LClipScope> overlayReset;
    if (isElevated) overlayReset.emplace(clipStack, SBox{}, true);

    float localScale = style.fScale;
    float cx         = element->bounds.x + element->bounds.w * 0.5f;
    float cy         = element->bounds.y + element->bounds.h * 0.5f;
    float nextScale  = scale * localScale;
    float nextTx     = scale * (cx * (1.0f - localScale) + style.fTranslateX) + tx;
    float nextTy     = scale * (cy * (1.0f - localScale) + style.fTranslateY) + ty;

    SBox effectiveClip = clipStack.has_clip() ? clipStack.current() : SBox{};
    SBox drawBox = {element->bounds.x * nextScale + nextTx, element->bounds.y * nextScale + nextTy,
                    element->bounds.w * nextScale, element->bounds.h * nextScale};

    bool hasBlur = style.fBackdropBlur > 0.01f;
    bool hasQuad = (style.bgColor.a > 0.0f || style.fBorderWidth > 0.0f ||
                    style.fShadowBlur > 0.0f || style.fRingWidth > 0.0f || hasBlur);

    if (hasQuad) {
        SQuadInstance quad = {
            {drawBox.x, drawBox.y},
            {drawBox.w, drawBox.h},
            {style.fCornerRadii[0] * nextScale, style.fCornerRadii[1] * nextScale,
             style.fCornerRadii[2] * nextScale, style.fCornerRadii[3] * nextScale},
            {style.bgColor.r, style.bgColor.g, style.bgColor.b, style.bgColor.a * opacity},
            {style.borderColor.r, style.borderColor.g, style.borderColor.b,
             style.borderColor.a * opacity},
            style.fBorderWidth * nextScale,
            style.fShadowBlur * nextScale,
            {style.fShadowOffset[0] * nextScale, style.fShadowOffset[1] * nextScale},
            {effectiveClip.x, effectiveClip.y, effectiveClip.w, effectiveClip.h},
            {style.ringColor.r, style.ringColor.g, style.ringColor.b, style.ringColor.a * opacity},
            style.fRingWidth * nextScale,
            style.fRingOffset * nextScale,
            hasBlur ? opacity : 0.0f,
            hasBlur ? style.fBackdropBlur : 0.0f,
        };

        if (hasBlur) {
            m_scene.push_blur_quad(quad, currentLayer);
        } else {
            m_scene.push_quad(quad, currentLayer);
        }
    }

    if (element->uImageTexId != 0) {
        m_scene.push_image(
            {
                {drawBox.x, drawBox.y},
                {drawBox.w, drawBox.h},
                {element->fImageUv[0], element->fImageUv[1]},
                {element->fImageUv[2], element->fImageUv[3]},
                {style.fCornerRadii[0] * nextScale, style.fCornerRadii[1] * nextScale,
                 style.fCornerRadii[2] * nextScale, style.fCornerRadii[3] * nextScale},
                {element->imageTint.r, element->imageTint.g, element->imageTint.b,
                 element->imageTint.a * opacity},
                {effectiveClip.x, effectiveClip.y, effectiveClip.w, effectiveClip.h},
            },
            element->uImageTexId, currentLayer);
    }

    if (!element->strText.empty() && m_font.loaded()) {
        SColor textColor = element->textColor.with_alpha(element->textColor.a * opacity);

        if (std::fabs(nextScale - 1.0f) < 0.0005f) {
            m_font.layout_text(element->strText, drawBox.x + style.padding.left,
                               drawBox.y + style.padding.top, element->fFontSize, textColor,
                               effectiveClip, m_scene, currentLayer, element->eFontWeight,
                               element->fWrapWidth, element->fLineHeight);
        } else {
            size_t glyphStart = m_scene.stagedGlyphs.size();
            m_font.layout_text(element->strText, element->bounds.x + style.padding.left,
                               element->bounds.y + style.padding.top, element->fFontSize, textColor,
                               effectiveClip, m_scene, currentLayer, element->eFontWeight,
                               element->fWrapWidth, element->fLineHeight);

            for (size_t i = glyphStart; i < m_scene.stagedGlyphs.size(); ++i) {
                SGlyphInstance& glyph = m_scene.stagedGlyphs[i];
                glyph.pos[0]          = glyph.pos[0] * nextScale + nextTx;
                glyph.pos[1]          = glyph.pos[1] * nextScale + nextTy;
                glyph.size[0] *= nextScale;
                glyph.size[1] *= nextScale;
            }
        }
    }

    std::optional<LClipScope> childClipGuard;
    if (style.bClip) childClipGuard.emplace(clipStack, drawBox, false);

    for (const SElement* child = element->pFirstChild; child; child = child->pNextSibling) {
        if (clipStack.has_clip() && clipStack.current().empty() &&
            child->style.iZLayer <= currentLayer) {
            continue;
        }
        paint_tree(child, clipStack, currentLayer, opacity, nextScale, nextTx, nextTy);
    }
}

void LApp::run(std::function<LDiv()> renderRoot) {
    const char* smokeFramesEnv = std::getenv("LACE_SMOKE_FRAMES");
    const char* screenshotPath = std::getenv("LACE_SCREENSHOT");
    int         maxFrames  = smokeFramesEnv ? std::atoi(smokeFramesEnv) : (screenshotPath ? 3 : 0);
    int         frameCount = 0;

    using Clock        = std::chrono::steady_clock;
    auto previousFrame = Clock::now();

    while (!m_window.should_close()) {
        auto now      = Clock::now();
        m_fDeltaTime  = std::chrono::duration<float>(now - previousFrame).count();
        previousFrame = now;

        uint32_t physicalW = 0;
        uint32_t physicalH = 0;
        bool     resized   = m_window.consume_resize(physicalW, physicalH);
        if (resized) {
            m_font.set_dpi_scale(m_window.dpi_scale() * m_fZoom);
            if (!m_window.is_minimized()) {
                m_renderer.resize(physicalW, physicalH);
                m_bDirty = true;
            }
        }

        if (!resized && has_active_animations()) step_animations(m_fDeltaTime);

        if (m_bDirty && !m_window.is_minimized()) {
            m_bDirty = false;
            m_frameArena.reset();
            g_pFrameArena = &m_frameArena;

            float effectiveScale = m_window.dpi_scale() * m_fZoom;
            float effectiveW     = static_cast<float>(m_window.logical_width()) / m_fZoom;
            float effectiveH     = static_cast<float>(m_window.logical_height()) / m_fZoom;

            m_dNextWakeupSec = -1.0;
            LDiv root        = renderRoot();
            apply_scroll_offsets(root.raw());

            m_layout.compute(root.raw(), effectiveW, effectiveH);
            record_scroll_metrics(root.raw());

            prepaint(root.raw());

            m_scene.clear();
            SClipStack clipStack;
            int32_t    currentLayer = 0;
            paint_tree(root.raw(), clipStack, currentLayer, 1.0f, 1.0f, 0.0f, 0.0f);
            m_font.sync_to_renderer(m_renderer);
            m_renderer.render_scene(m_scene, effectiveW, effectiveH, effectiveScale,
                                    m_theme.background);

            m_frameArena.reset();
            g_pFrameArena = nullptr;

            ++frameCount;
            if (maxFrames > 0 && frameCount >= maxFrames) {
                if (screenshotPath && screenshotPath[0] != '\0') {
                    m_renderer.render_to_png(m_scene, effectiveW, effectiveH, effectiveScale,
                                             m_theme.background, screenshotPath);
                }
                break;
            }
        } else if (m_window.is_minimized()) {
            m_window.wait_events();
            continue;
        }

        if (maxFrames > 0) {
            m_window.poll_events();
            m_bDirty = true;
        } else if (has_active_animations() || m_bDirty) {
            m_window.poll_events();
        } else if (m_dNextWakeupSec > 0.0) {
            m_window.wait_events_timeout(m_dNextWakeupSec);
            m_bDirty      = true;
            previousFrame = Clock::now();
        } else {
            m_window.wait_events();
            previousFrame = Clock::now();
        }
    }

    std::fprintf(
        stderr,
        "[App] Exited after %d frame(s) (%zu quads, %zu glyphs, %zu images, %zu batches).\n",
        frameCount, m_scene.quads.size(), m_scene.glyphs.size(), m_scene.images.size(),
        m_scene.batches.size());
}
