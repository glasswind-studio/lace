#include <Core/LApp.hpp>
#include <Widgets/Slider.hpp>

#include <algorithm>
#include <cmath>

namespace {

const LTheme& active_theme() {
    static const LTheme s_kFallback = LTheme::dark();
    return g_pApp ? g_pApp->theme() : s_kFallback;
}

float snap_step(float raw, float minValue, float maxValue, float step) noexcept {
    float clamped = std::clamp(raw, minValue, maxValue);
    if (step <= 0.0f) return clamped;

    float snapped = minValue + std::round((clamped - minValue) / step) * step;
    return std::clamp(snapped, minValue, maxValue);
}

} // namespace

LDiv slider(std::string_view id, float& value, float minValue, float maxValue, float width,
            std::function<void(float)> onChange, float step, bool disabled) {
    if (minValue > maxValue) std::swap(minValue, maxValue);
    const LTheme& theme        = active_theme();
    uint64_t      elementId    = fnv1a_hash(id);
    bool          isHovered    = !disabled && g_pInput && g_pInput->is_hovered(elementId);
    bool          isPressed    = !disabled && g_pInput && g_pInput->is_pressed(elementId);
    bool          hasFocusRing = !disabled && g_pInput && g_pInput->is_focus_visible(elementId);

    float clamped = snap_step(value, minValue, maxValue, step);
    float normalized =
        std::clamp((clamped - minValue) / std::max(0.0001f, maxValue - minValue), 0.0f, 1.0f);
    float fillW    = normalized * width;
    float knobLeft = std::clamp(fillW - 9.0f, 0.0f, std::max(0.0f, width - 18.0f));

    LDiv track = div()
                     .id(elementId)
                     .w(width)
                     .h(24.0f)
                     .flex_shrink(0.0f)
                     .opacity(disabled ? 0.50f : 1.0f)
                     .cursor(disabled ? ECursorShape::Arrow : ECursorShape::ResizeEW)
                     .focusable(!disabled)
                     .child(div()
                                .absolute()
                                .left(0.0f)
                                .top(9.0f)
                                .w(width)
                                .h(6.0f)
                                .rounded(theme.radiusFull)
                                .bg(theme.secondary))
                     .child(div()
                                .absolute()
                                .left(0.0f)
                                .top(9.0f)
                                .w(fillW)
                                .h(6.0f)
                                .rounded(theme.radiusFull)
                                .bg(theme.primary));

    if (isHovered || isPressed || hasFocusRing) {
        track.child(div()
                        .absolute()
                        .left(knobLeft - 3.0f)
                        .top(0.0f)
                        .w(24.0f)
                        .h(24.0f)
                        .rounded(theme.radiusFull)
                        .bg(theme.ring.with_alpha(hasFocusRing ? 0.32f : 0.18f)));
    }

    track.child(div()
                    .absolute()
                    .left(knobLeft)
                    .top(3.0f)
                    .w(18.0f)
                    .h(18.0f)
                    .rounded(theme.radiusFull)
                    .bg(theme.background)
                    .border(2.0f, theme.primary));

    if (!disabled) {
        track.on_hover([](bool) {
            if (g_pApp) g_pApp->notify();
        });
        track.on_drag([&value, minValue, maxValue, step, elementId,
                       callback = std::move(onChange)](float mouseX, float, bool isDragging) {
            if (!isDragging || !g_pInput) return;

            if (const SHitbox* hitbox = g_pInput->find_by_id(elementId);
                hitbox && hitbox->bounds.w > 0.0f) {
                float fraction =
                    std::clamp((mouseX - hitbox->bounds.x) / hitbox->bounds.w, 0.0f, 1.0f);
                value = snap_step(minValue + fraction * (maxValue - minValue), minValue, maxValue,
                                  step);
                if (callback) callback(value);
                if (g_pApp) g_pApp->notify();
            }
        });
    }

    return track;
}
