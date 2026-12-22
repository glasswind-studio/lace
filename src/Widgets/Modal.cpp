#include <Core/LApp.hpp>
#include <Widgets/Modal.hpp>

#include <string>

namespace {

const LTheme& active_theme() {
    static const LTheme s_kFallback = LTheme::dark();
    return g_pApp ? g_pApp->theme() : s_kFallback;
}

LDiv build_modal_shell(std::string_view id, bool& isOpen, std::string_view title,
                       std::string_view description, LDiv content, LDiv* footer) {
    uint64_t elementId = fnv1a_hash(id);
    float    progress =
        g_pApp ? g_pApp->animate(elementId ^ 0xFADEu, isOpen ? 1.0f : 0.0f, 0.14f, EEasing::EaseOut)
               : (isOpen ? 1.0f : 0.0f);

    if (!isOpen && progress <= 0.01f) return div().w(0.0f).h(0.0f);

    const LTheme& theme = active_theme();

    if (g_pApp && isOpen) {
        g_pApp->on_escape([&isOpen]() {
            if (isOpen) {
                isOpen = false;
                if (g_pApp) g_pApp->notify();
            }
        });
    }

    LDiv header = div().flex_col().gap(8.0f).child(
        text(std::string(title)).bold().size(18.0f).color(theme.cardForeground));

    if (!description.empty()) {
        header.child(text(std::string(description))
                         .size(theme.fontSm)
                         .line_height(1.45f)
                         .color(theme.mutedForeground));
    }

    header.child(div().h(1.0f).bg(theme.border));

    LDiv dialogCard = div()
                          .id(elementId ^ 0xC48Du)
                          .flex_col()
                          .w(440.0f)
                          .max_w(440.0f)
                          .p(theme.spLg)
                          .gap(theme.spMd)
                          .rounded(theme.radiusLg)
                          .bg(theme.card)
                          .border(1.0f, theme.border)
                          .shadow(28.0f, 0.0f, 12.0f)
                          .clip()
                          .opacity(progress)
                          .scale(0.95f + 0.05f * progress)
                          .translate(0.0f, (1.0f - progress) * 4.0f)
                          .z_layer(101)
                          .on_click([]() {})
                          .child(header)
                          .child(content);

    if (footer && footer->raw()) {
        dialogCard.child(*footer);
    }

    LDiv backdropScrim = div()
                             .id(elementId)
                             .fixed()
                             .left(0.0f)
                             .top(0.0f)
                             .right(0.0f)
                             .bottom(0.0f)
                             .z_layer(100)
                             .bg(theme.backdrop)
                             .backdrop_blur(10.0f)
                             .opacity(progress)
                             .on_click([&isOpen]() {
                                 isOpen = false;
                                 if (g_pApp) g_pApp->notify();
                             });

    return div()
        .fixed()
        .left(0.0f)
        .top(0.0f)
        .right(0.0f)
        .bottom(0.0f)
        .p(20.0f)
        .z_layer(100)
        .align_center()
        .justify_center()
        .child(backdropScrim)
        .child(dialogCard);
}

} // namespace

LDiv modal(std::string_view id, bool& isOpen, std::string_view title, LDiv body) {
    return build_modal_shell(id, isOpen, title, "", body, nullptr);
}

LDiv dialog(std::string_view id, bool& isOpen, std::string_view title, std::string_view description,
            LDiv body, LDiv footer) {
    return build_modal_shell(id, isOpen, title, description, body, &footer);
}
