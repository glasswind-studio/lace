#include <Core/LApp.hpp>
#include <Widgets/Label.hpp>

#include <string>

namespace {

const LTheme& active_theme() {
    static const LTheme s_kFallback = LTheme::dark();
    return g_pApp ? g_pApp->theme() : s_kFallback;
}

} // namespace

LDiv label(std::string_view content, ETextVariant variant) {
    const LTheme& theme = active_theme();

    switch (variant) {
    case ETextVariant::Heading:
        return text(std::string(content)).bold().size(theme.fontLg).color(theme.foreground);
    case ETextVariant::Muted:
        return text(std::string(content))
            .size(theme.fontSm)
            .line_height(1.4f)
            .color(theme.mutedForeground);
    case ETextVariant::Small:
        return text(std::string(content)).size(theme.fontSm).color(theme.foreground);
    case ETextVariant::Default:
    default:
        return text(std::string(content)).size(theme.fontMd).color(theme.foreground);
    }
}
