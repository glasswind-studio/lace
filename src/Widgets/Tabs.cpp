#include <Core/LApp.hpp>
#include <Widgets/Tabs.hpp>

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

LDiv tabs(std::string_view id, std::span<const std::string_view> labels, int& activeIndex) {
    const LTheme& theme  = active_theme();
    LDiv          tabBar = div()
                               .flex_row()
                               .gap(4.0f)
                               .p(3.0f)
                               .min_h(38.0f)
                               .align_self(EAlign::Start)
                               .rounded(theme.radiusMd)
                               .bg(theme.muted);

    for (size_t i = 0; i < labels.size(); ++i) {
        int      index      = static_cast<int>(i);
        bool     isSelected = (activeIndex == index);
        uint64_t tabId = fnv1a_hash(id) ^ (static_cast<uint64_t>(i + 1) * 0x9E3779B97F4A7C15ULL);
        bool     isHovered    = g_pInput && g_pInput->is_hovered(tabId);
        bool     hasFocusRing = g_pInput && g_pInput->is_focus_visible(tabId);

        SColor hoverBg =
            theme.bDark ? theme.accent.with_alpha(0.65f) : theme.border.with_alpha(0.75f);
        SColor targetBg = isSelected ? (theme.bDark ? theme.accent : theme.background)
                                     : (isHovered ? hoverBg : SColor::transparent());
        SColor targetFg = (isSelected || isHovered) ? theme.foreground : theme.mutedForeground;

        LDiv tab = div()
                       .id(tabId)
                       .px(14.0f)
                       .h(32.0f)
                       .rounded(theme.radiusSm)
                       .bg(animate_color(tabId ^ 0x7A00u, targetBg, 0.14f))
                       .align_center()
                       .justify_center()
                       .cursor(ECursorShape::PointingHand)
                       .focusable(true)
                       .on_hover([](bool) {
                           if (g_pApp) g_pApp->notify();
                       })
                       .on_click([&activeIndex, index]() {
                           activeIndex = index;
                           if (g_pApp) g_pApp->notify();
                       })
                       .child(text(std::string(labels[i]))
                                  .size(theme.fontSm)
                                  .color(animate_color(tabId ^ 0x7B00u, targetFg, 0.14f)));

        if (hasFocusRing)
            tab.border(theme.ringWidth, theme.ring);
        else if (isSelected)
            tab.border(1.0f, theme.border);

        tabBar.child(tab);
    }

    return tabBar;
}
