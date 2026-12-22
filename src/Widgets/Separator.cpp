#include <Core/LApp.hpp>
#include <Widgets/Separator.hpp>

namespace {

const LTheme& active_theme() {
    static const LTheme s_kFallback = LTheme::dark();
    return g_pApp ? g_pApp->theme() : s_kFallback;
}

} // namespace

LDiv separator(ESeparatorOrientation orientation) {
    const LTheme& theme = active_theme();

    if (orientation == ESeparatorOrientation::Vertical) {
        return div().w(1.0f).flex_shrink(0.0f).bg(theme.border);
    }

    return div().h(1.0f).flex_shrink(0.0f).bg(theme.border);
}
