#include <Core/LApp.hpp>
#include <Widgets/Tooltip.hpp>

#include <string>

namespace {

const LTheme& active_theme() {
    static const LTheme s_kFallback = LTheme::dark();
    return g_pApp ? g_pApp->theme() : s_kFallback;
}

} // namespace

LDiv tooltip(std::string_view id, std::string_view tip, LDiv trigger) {
    const LTheme& theme     = active_theme();
    uint64_t      elementId = fnv1a_hash(id);
    uint64_t      triggerId = trigger.raw() ? trigger.raw()->uId : 0;
    bool          isHovered = g_pInput && (g_pInput->is_hovered(elementId) ||
                                           (triggerId != 0 && g_pInput->is_hovered(triggerId)));

    float progress = g_pApp ? g_pApp->animate(elementId ^ 0x7100u, isHovered ? 1.0f : 0.0f, 0.12f,
                                              EEasing::EaseOut)
                            : (isHovered ? 1.0f : 0.0f);

    LDiv container = div()
                         .id(elementId)
                         .flex_col()
                         .on_hover([](bool) {
                             if (g_pApp) g_pApp->notify();
                         })
                         .child(trigger);

    if (progress > 0.01f) {
        container.child(
            div()
                .anchor_popover(EAnchorPlacement::Top, 8.0f)
                .max_w(280.0f)
                .px(10.0f)
                .py(6.0f)
                .rounded(theme.radiusSm)
                .bg(theme.primary)
                .border(1.0f, theme.border)
                .shadow(10.0f, 0.0f, 4.0f)
                .opacity(progress)
                .translate(0.0f, (1.0f - progress) * 4.0f)
                .z_layer(200)
                .child(text(std::string(tip)).size(theme.fontXs).color(theme.primaryForeground)));
    }

    return container;
}
