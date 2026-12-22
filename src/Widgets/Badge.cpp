#include <Core/LApp.hpp>
#include <Widgets/Badge.hpp>

#include <string>

namespace {

const LTheme& active_theme() {
    static const LTheme s_kFallback = LTheme::dark();
    return g_pApp ? g_pApp->theme() : s_kFallback;
}

} // namespace

LDiv badge(std::string_view content, EBadgeVariant variant) {
    const LTheme& theme   = active_theme();
    SColor        bg      = theme.primary;
    SColor        fg      = theme.primaryForeground;
    SColor        border  = SColor::transparent();
    float         borderW = 0.0f;

    switch (variant) {
    case EBadgeVariant::Secondary:
        bg = theme.secondary;
        fg = theme.secondaryForeground;
        break;
    case EBadgeVariant::Outline:
        bg      = SColor::transparent();
        fg      = theme.foreground;
        border  = theme.border;
        borderW = 1.0f;
        break;
    case EBadgeVariant::Destructive:
        bg = theme.destructive;
        fg = theme.destructiveForeground;
        break;
    case EBadgeVariant::Default:
    default:
        break;
    }

    LDiv pill = div()
                    .px(10.0f)
                    .py(3.0f)
                    .flex_shrink(0.0f)
                    .rounded(theme.radiusFull)
                    .bg(bg)
                    .align_center()
                    .justify_center()
                    .child(text(std::string(content)).bold().size(theme.fontXs).color(fg));

    if (borderW > 0.0f) pill.border(borderW, border);

    return pill;
}
