#include <Core/LApp.hpp>
#include <Widgets/Card.hpp>

#include <string>

namespace {

const LTheme& active_theme() {
    static const LTheme s_kFallback = LTheme::dark();
    return g_pApp ? g_pApp->theme() : s_kFallback;
}

} // namespace

LDiv card() {
    const LTheme& theme = active_theme();
    SColor        bg =
        g_pApp ? g_pApp->animate_color(fnv1a_hash("theme_card_bg"), theme.card, 0.18f) : theme.card;

    return div()
        .flex_col()
        .p(theme.spLg)
        .gap(theme.spMd)
        .rounded(theme.radiusLg)
        .bg(bg)
        .border(1.0f, theme.border);
}

LDiv card_header() {
    return div().flex_col().gap(4.0f);
}

LDiv card_title(std::string_view title) {
    const LTheme& theme = active_theme();

    return text(std::string(title)).bold().size(theme.fontLg).color(theme.cardForeground);
}

LDiv card_description(std::string_view description) {
    const LTheme& theme = active_theme();

    return text(std::string(description))
        .size(theme.fontSm)
        .line_height(1.4f)
        .color(theme.mutedForeground);
}

LDiv card_content() {
    const LTheme& theme = active_theme();

    return div().flex_col().gap(theme.spMd);
}

LDiv card_footer() {
    const LTheme& theme = active_theme();

    return div().flex_row().align_center().justify(EJustify::End).gap(theme.spSm);
}
