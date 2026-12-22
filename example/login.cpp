#include <Core/LApp.hpp>
#include <Widgets/Badge.hpp>
#include <Widgets/Button.hpp>
#include <Widgets/Card.hpp>
#include <Widgets/Checkbox.hpp>
#include <Widgets/Label.hpp>
#include <Widgets/Modal.hpp>
#include <Widgets/Separator.hpp>
#include <Widgets/Switch.hpp>
#include <Widgets/TextInput.hpp>

#include <string>

struct SLoginState {
    STextInputState email      = {"dev@lace.app", 12, 12, 0.0f};
    STextInputState password   = {"", 0, 0, 0.0f};
    bool            rememberMe = true;
    bool            isDark     = true;
    bool            resetOpen  = false;
    bool            signedIn   = false;
    std::string     statusError;

    LDiv render(LApp& app) {
        const LTheme& theme = app.theme();

        LDiv formBody =
            card_content()
                .child(div()
                           .flex_col()
                           .gap(6.0f)
                           .child(label("Email", ETextVariant::Small))
                           .child(text_input("login_email", email,
                                             {"name@company.com", 332.0f, 36.0f, theme.fontMd})))
                .child(div()
                           .flex_col()
                           .gap(6.0f)
                           .child(div()
                                      .flex_row()
                                      .align_center()
                                      .justify_between()
                                      .child(label("Password", ETextVariant::Small))
                                      .child(button("login_forgot", "Forgot password?",
                                                    [this]() { resetOpen = true; },
                                                    {EButtonVariant::Link, EButtonSize::Sm})))
                           .child(text_input(
                               "login_pass", password,
                               {"Enter password...", 332.0f, 36.0f, theme.fontMd, true})))
                .child(checkbox("login_remember", "Keep me signed in", rememberMe));

        if (!statusError.empty()) {
            formBody.child(badge(statusError, EBadgeVariant::Destructive));
        } else if (signedIn) {
            formBody.child(badge("Signed in as " + email.strValue, EBadgeVariant::Secondary));
        }

        LDiv loginCard =
            card()
                .w(380.0f)
                .child(
                    card_header()
                        .child(div()
                                   .flex_row()
                                   .align_center()
                                   .justify_between()
                                   .child(card_title("Sign in"))
                                   .child(toggle_switch(
                                       "login_theme", isDark ? "Dark" : "Light", isDark,
                                       [&](bool dark) {
                                           app.set_theme(dark ? LTheme::dark() : LTheme::light());
                                       })))
                        .child(
                            card_description("Enter your credentials to access your workspace.")))
                .child(separator())
                .child(formBody)
                .child(button("login_submit", "Continue",
                              [this]() {
                                  if (email.strValue.find('@') == std::string::npos) {
                                      statusError = "Enter a valid email address";
                                      signedIn    = false;
                                  } else if (password.strValue.size() < 4) {
                                      statusError = "Password must be at least 4 characters";
                                      signedIn    = false;
                                  } else {
                                      statusError.clear();
                                      signedIn = true;
                                  }
                              },
                              {EButtonVariant::Default, EButtonSize::Md, false, 332.0f}));

        LDiv root = div()
                        .flex_col()
                        .align_center()
                        .justify_center()
                        .p(24.0f)
                        .bg(theme.background)
                        .child(loginCard);

        root.child(dialog(
            "login_reset_dlg", resetOpen, "Reset Password",
            "We will send a password recovery link to your account email.",
            label("Recipient: " + (email.strValue.empty() ? std::string("none") : email.strValue),
                  ETextVariant::Muted),
            card_footer()
                .child(button("reset_cancel", "Cancel", [this]() { resetOpen = false; },
                              {EButtonVariant::Outline, EButtonSize::Md}))
                .child(button("reset_send", "Send Link", [this]() { resetOpen = false; },
                              {EButtonVariant::Default, EButtonSize::Md}))));

        return root;
    }
};

int main() {
    LApp app;
    if (!app.init({840, 620, 520, 460, "Lace - Sign In"})) return 1;

    SLoginState state;
    app.run([&]() { return state.render(app); });
    return 0;
}
