#include <Core/LApp.hpp>
#include <Widgets/ScrollView.hpp>

#include <algorithm>

namespace {

const LTheme& active_theme() {
    static const LTheme s_kFallback = LTheme::dark();
    return g_pApp ? g_pApp->theme() : s_kFallback;
}

SColor animate_color(uint64_t id, SColor target, float durationSec = 0.14f) {
    return g_pApp ? g_pApp->animate_color(id, target, durationSec, EEasing::EaseOut) : target;
}

void apply_view_height(LDiv& container, float viewHeight) noexcept {
    if (viewHeight < 0.0f)
        container.flex_grow(1.0f).flex_shrink(1.0f).min_h(80.0f);
    else
        container.h(viewHeight);
}

LDiv make_scrollbar(uint64_t scrollId, float viewH, float contentH, float scrollY) {
    const LTheme& theme = active_theme();
    uint64_t      barId = scrollId ^ 0x5C80LLU;
    bool          isHot = g_pInput && (g_pInput->is_hovered(barId) || g_pInput->is_pressed(barId));

    float trackH    = std::max(0.0f, viewH - 12.0f);
    float maxScroll = std::max(0.0f, contentH - viewH);
    float thumbH =
        std::clamp((viewH / std::max(1.0f, contentH)) * trackH, std::min(28.0f, trackH), trackH);
    float thumbY =
        maxScroll > 0.0f ? std::clamp(scrollY / maxScroll, 0.0f, 1.0f) * (trackH - thumbH) : 0.0f;

    SColor thumbColor = animate_color(
        barId ^ 0x5B00u, theme.mutedForeground.with_alpha(isHot ? 0.65f : 0.28f), 0.12f);

    return div()
        .id(barId)
        .absolute()
        .top(6.0f)
        .bottom(6.0f)
        .right(4.0f)
        .w(6.0f)
        .cursor(ECursorShape::ResizeNS)
        .on_hover([](bool) {
            if (g_pApp) g_pApp->notify();
        })
        .on_drag([scrollId, barId, maxScroll, thumbH](float, float mouseY, bool isDragging) {
            if (!isDragging || !g_pApp || !g_pInput) return;

            if (const SHitbox* hitbox = g_pInput->find_by_id(barId);
                hitbox && hitbox->bounds.h > thumbH) {
                float fraction = std::clamp((mouseY - hitbox->bounds.y - thumbH * 0.5f) /
                                                (hitbox->bounds.h - thumbH),
                                            0.0f, 1.0f);
                g_pApp->set_scroll(scrollId, 0.0f, fraction * maxScroll);
            }
        })
        .child(div()
                   .absolute()
                   .left(0.0f)
                   .top(thumbY)
                   .w(6.0f)
                   .h(thumbH)
                   .rounded(theme.radiusFull)
                   .bg(thumbColor));
}

} // namespace

LDiv make_scroll_shell(uint64_t id, float viewHeight, float effectiveView, float contentHeight,
                       float scrollY, LDiv viewport) {
    const LTheme& theme = active_theme();

    apply_view_height(viewport, viewHeight);

    LDiv wrapper = div()
                       .flex_col()
                       .rounded(theme.radiusMd)
                       .bg(theme.card)
                       .border(1.0f, theme.border)
                       .clip()
                       .child(viewport);

    apply_view_height(wrapper, viewHeight);

    if (contentHeight > effectiveView + 1.0f) {
        wrapper.child(make_scrollbar(id, effectiveView, contentHeight, scrollY));
    }

    return wrapper;
}

LDiv scroll_view(std::string_view id, float viewHeight, LDiv content) {
    uint64_t elementId     = fnv1a_hash(id);
    float    effectiveView = viewHeight < 0.0f ? 360.0f : viewHeight;
    float    contentHeight = effectiveView;
    float    scrollY       = 0.0f;

    if (g_pApp) {
        const SScrollState& scroll = g_pApp->scroll_state(elementId);
        contentHeight              = scroll.fContentH;
        scrollY                    = scroll.fCurrentY;
        if (viewHeight < 0.0f && scroll.fViewH > 1.0f) effectiveView = scroll.fViewH;
    }

    LDiv viewport = div().id(elementId).flex_col().overflow_scroll_y().child(content);

    return make_scroll_shell(elementId, viewHeight, effectiveView, contentHeight, scrollY,
                             viewport);
}
