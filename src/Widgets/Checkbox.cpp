#include <Core/LApp.hpp>
#include <Widgets/Checkbox.hpp>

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

LDiv checkbox(std::string_view id, std::string_view label, bool& checked,
              std::function<void(bool)> onChange, bool disabled) {
    const LTheme& theme        = active_theme();
    uint64_t      elementId    = fnv1a_hash(id);
    bool          hasFocusRing = !disabled && g_pInput && g_pInput->is_focus_visible(elementId);

    float checkProgress =
        g_pApp ? std::clamp(g_pApp->animate_spring(elementId ^ 0xC4ECu, checked ? 1.0f : 0.0f,
                                                   {440.0f, 30.0f}),
                            0.0f, 1.0f)
               : (checked ? 1.0f : 0.0f);

    SColor animatedBg =
        animate_color(elementId ^ 0xC100u, checked ? theme.primary : theme.background, 0.12f);
    SColor animatedBorder =
        animate_color(elementId ^ 0xC200u, checked ? theme.primary : theme.input, 0.12f);

    LDiv indicator = div()
                         .w(18.0f)
                         .h(18.0f)
                         .flex_shrink(0.0f)
                         .rounded(4.0f)
                         .bg(animatedBg)
                         .border(1.0f, animatedBorder)
                         .focus_ring(hasFocusRing ? theme.ringWidth : 0.0f, theme.ring, 2.0f)
                         .align_center()
                         .justify_center();

    if (checkProgress > 0.02f) {
        uint32_t checkmarkTex = g_pApp ? g_pApp->checkmark_texture() : 0;
        if (checkmarkTex != 0) {
            float iconSize = 9.0f + 4.0f * checkProgress;
            indicator.child(image(checkmarkTex, iconSize, iconSize)
                                .tint(theme.primaryForeground)
                                .opacity(checkProgress));
        } else {
            indicator.child(text("\xE2\x9C\x93")
                                .bold()
                                .size(12.0f)
                                .color(theme.primaryForeground)
                                .opacity(checkProgress));
        }
    }

    LDiv row = div()
                   .id(elementId)
                   .flex_row()
                   .align_center()
                   .gap(8.0f)
                   .opacity(disabled ? 0.50f : 1.0f)
                   .cursor(disabled ? ECursorShape::Arrow : ECursorShape::PointingHand)
                   .focusable(!disabled)
                   .child(indicator)
                   .child(text(std::string(label)).size(theme.fontMd).color(theme.foreground));

    if (!disabled) {
        row.on_click([&checked, callback = std::move(onChange)]() {
            checked = !checked;
            if (callback) callback(checked);
            if (g_pApp) g_pApp->notify();
        });
    }

    return row;
}
