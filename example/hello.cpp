#include <Core/LApp.hpp>
#include <Widgets/Badge.hpp>
#include <Widgets/Button.hpp>
#include <Widgets/Card.hpp>
#include <Widgets/Label.hpp>
#include <Widgets/Separator.hpp>
#include <Widgets/Switch.hpp>

#include <string>

int main() {
    LApp app;
    if (!app.init({720, 480, 480, 360, "Lace - Hello"})) return 1;

    int  count  = 0;
    bool isDark = true;

    app.run([&]() {
        const LTheme& theme = app.theme();

        LDiv content =
            card()
                .w(380.0f)
                .child(
                    card_header()
                        .child(div()
                                   .flex_row()
                                   .align_center()
                                   .justify_between()
                                   .child(card_title("Hello, Lace"))
                                   .child(badge("C++20", EBadgeVariant::Outline)))
                        .child(card_description("Minimal native desktop app powered by WebGPU.")))
                .child(separator())
                .child(card_content().child(
                    div()
                        .flex_row()
                        .align_center()
                        .justify_between()
                        .child(label("Counter: " + std::to_string(count), ETextVariant::Heading))
                        .child(toggle_switch("hello_theme", isDark ? "Dark" : "Light", isDark,
                                             [&](bool dark) {
                                                 app.set_theme(dark ? LTheme::dark()
                                                                    : LTheme::light());
                                             }))))
                .child(card_footer()
                           .child(button("hello_reset", "Reset", [&]() { count = 0; },
                                         {EButtonVariant::Ghost, EButtonSize::Sm}))
                           .child(button("hello_inc", "Increment", [&]() { ++count; },
                                         {EButtonVariant::Default, EButtonSize::Sm})));

        return div()
            .flex_col()
            .align_center()
            .justify_center()
            .p(24.0f)
            .bg(theme.background)
            .child(content);
    });

    return 0;
}
