#include <Core/LApp.hpp>
#include <Widgets/ProgressBar.hpp>

#include <algorithm>

namespace {

const LTheme& active_theme() {
    static const LTheme s_kFallback = LTheme::dark();
    return g_pApp ? g_pApp->theme() : s_kFallback;
}

} // namespace

LDiv progress_bar(std::string_view id, float value, float width, float height) {
    const LTheme& theme     = active_theme();
    uint64_t      elementId = fnv1a_hash(id);
    float         clamped   = std::clamp(value, 0.0f, 1.0f);
    float         animated =
        g_pApp ? std::clamp(g_pApp->animate_spring(elementId ^ 0x980Cu, clamped, {260.0f, 26.0f}),
                            0.0f, 1.0f)
               : clamped;
    float trackW = std::max(16.0f, width);
    float fillW  = animated * trackW;
    float radius = height * 0.5f;

    return div()
        .id(elementId)
        .w(trackW)
        .h(height)
        .rounded(radius)
        .bg(theme.secondary)
        .clip()
        .child(div().h(height).w(fillW).rounded(radius).bg(theme.primary));
}
