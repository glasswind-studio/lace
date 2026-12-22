#include <Core/LApp.hpp>
#include <Widgets/Switch.hpp>

#include <algorithm>
#include <string>

namespace {

const LTheme& active_theme() {
    static const LTheme s_kFallback = LTheme::dark();
    return g_pApp ? g_pApp->theme() : s_kFallback;
}

SColor animate_color(uint64_t id, SColor target, float durationSec = 0.14f) {
    return g_pApp ? g_pApp->animate_color(id, target, durationSec, EEasing::EaseOut) : target;
}

} // namespace

LDiv toggle_switch(std::string_view id, std::string_view label, bool& isOn,
                   std::function<void(bool)> onChange, bool disabled) {
    const LTheme& theme        = active_theme();
    uint64_t      elementId    = fnv1a_hash(id);
    bool          hasFocusRing = !disabled && g_pInput && g_pInput->is_focus_visible(elementId);

    float progress = g_pApp
                         ? std::clamp(g_pApp->animate_spring(elementId ^ 0xA11Au,
                                                             isOn ? 1.0f : 0.0f, {400.0f, 30.0f}),
                                      0.0f, 1.0f)
                         : (isOn ? 1.0f : 0.0f);

    SColor offTrack = theme.bDark ? theme.input : SColor::hex(0xE4E4E7);
    SColor trackBg  = animate_color(elementId ^ 0xA200u, isOn ? theme.primary : offTrack, 0.14f);
    SColor thumbBg  = isOn ? theme.primaryForeground : theme.background;

    LDiv track = div()
                     .w(40.0f)
                     .h(22.0f)
                     .flex_shrink(0.0f)
                     .rounded(theme.radiusFull)
                     .bg(trackBg)
                     .focus_ring(hasFocusRing ? theme.ringWidth : 0.0f, theme.ring, 2.0f)
                     .child(div()
                                .absolute()
                                .left(2.0f + progress * 18.0f)
                                .top(2.0f)
                                .w(18.0f)
                                .h(18.0f)
                                .rounded(theme.radiusFull)
                                .bg(thumbBg));

    LDiv container = div()
                         .id(elementId)
                         .flex_row()
                         .align_center()
                         .gap(8.0f)
                         .opacity(disabled ? 0.50f : 1.0f)
                         .cursor(disabled ? ECursorShape::Arrow : ECursorShape::PointingHand)
                         .focusable(!disabled)
                         .child(track);

    if (!label.empty()) {
        container.child(text(std::string(label)).size(theme.fontMd).color(theme.foreground));
    }

    if (!disabled) {
        container.on_click([&isOn, callback = std::move(onChange)]() {
            isOn = !isOn;
            if (callback) callback(isOn);
            if (g_pApp) g_pApp->notify();
        });
    }

    return container;
}
