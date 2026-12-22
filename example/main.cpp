#include <Core/LApp.hpp>
#include <Widgets/Badge.hpp>
#include <Widgets/Button.hpp>
#include <Widgets/Card.hpp>
#include <Widgets/Checkbox.hpp>
#include <Widgets/Label.hpp>
#include <Widgets/Modal.hpp>
#include <Widgets/ProgressBar.hpp>
#include <Widgets/ScrollView.hpp>
#include <Widgets/Select.hpp>
#include <Widgets/Separator.hpp>
#include <Widgets/Slider.hpp>
#include <Widgets/Switch.hpp>
#include <Widgets/Tabs.hpp>
#include <Widgets/TextInput.hpp>
#include <Widgets/Tooltip.hpp>
#include <Widgets/VirtualList.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr std::array<std::string_view, 3> kTabs = {
    "Components",
    "Settings",
    "Virtual List",
};

constexpr std::array<std::string_view, 4> kEnvironments = {
    "Production",
    "Staging",
    "Development",
    "Local Sandbox",
};

constexpr std::array<std::string_view, 4> kRegions = {
    "us-east-1 (Virginia)",
    "eu-central-1 (Frankfurt)",
    "ap-south-1 (Mumbai)",
    "ap-northeast-1 (Tokyo)",
};

std::vector<uint8_t> make_monochrome_mark(uint32_t w, uint32_t h) {
    std::vector<uint8_t> pixels(static_cast<size_t>(w) * h * 4u);

    for (uint32_t y = 0; y < h; ++y) {
        for (uint32_t x = 0; x < w; ++x) {
            float  u          = static_cast<float>(x) / static_cast<float>(w - 1);
            float  v          = static_cast<float>(y) / static_cast<float>(h - 1);
            size_t pixelIndex = (static_cast<size_t>(y) * w + x) * 4u;

            float diagonal  = std::fabs((u + v) - 1.0f);
            float luminance = (diagonal < 0.12f) ? 245.0f : (24.0f + (1.0f - v) * 28.0f);

            pixels[pixelIndex + 0] = static_cast<uint8_t>(luminance);
            pixels[pixelIndex + 1] = static_cast<uint8_t>(luminance);
            pixels[pixelIndex + 2] = static_cast<uint8_t>(std::min(255.0f, luminance + 6.0f));
            pixels[pixelIndex + 3] = 255;
        }
    }

    return pixels;
}

} // namespace

struct SShowcaseState {
    int             m_iTab           = 0;
    int             m_iCount         = 0;
    bool            m_bDarkTheme     = true;
    bool            m_bHardwareAa    = true;
    bool            m_bNotifications = true;
    bool            m_bCompactMode   = false;
    bool            m_bConfirmBackup = true;
    bool            m_bDialogOpen    = false;
    float           m_fQuotaPercent  = 65.0f;
    uint32_t        m_uLogoTex       = 0;
    SSelectState    m_envSelect      = {0, false};
    SSelectState    m_regionSelect   = {1, false};
    STextInputState m_inputName      = {"Lace Studio", 11, 11, 0.0f};
    STextInputState m_inputSecret    = {"sk_live_94f8a2c1", 16, 16, 0.0f};
    std::string     m_strLastDrop    = "Drop files here";

    LDiv render_header(const LTheme& theme) {
        return div()
            .flex_row()
            .flex_wrap()
            .justify_between()
            .align_center()
            .gap(12.0f)
            .min_h(44.0f)
            .flex_shrink(0.0f)
            .child(div()
                       .flex_row()
                       .align_center()
                       .gap(12.0f)
                       .child(image(m_uLogoTex, 32.0f, 32.0f).rounded(7.0f))
                       .child(div()
                                  .flex_col()
                                  .gap(2.0f)
                                  .child(div()
                                             .flex_row()
                                             .align_center()
                                             .gap(8.0f)
                                             .child(text("Lace")
                                                        .bold()
                                                        .size(theme.fontXl)
                                                        .color(theme.foreground))
                                             .child(badge("v0.2", EBadgeVariant::Outline)))
                                  .child(label("Native C++20 WebGPU UI Framework",
                                               ETextVariant::Muted))))
            .child(div()
                       .flex_row()
                       .align_center()
                       .gap(14.0f)
                       .child(toggle_switch(
                           "theme_switch", m_bDarkTheme ? "Dark" : "Light", m_bDarkTheme,
                           [](bool isDark) {
                               g_pApp->set_theme(isDark ? LTheme::dark() : LTheme::light());
                           }))
                       .child(tooltip("dialog_tip", "Open deployment dialog (Esc to close)",
                                      button("open_dialog", "Deploy",
                                             [this]() { m_bDialogOpen = true; },
                                             {EButtonVariant::Default, EButtonSize::Md}))));
    }

    LDiv render_buttons_card() {
        return card()
            .p(20.0f)
            .gap(14.0f)
            .child(card_header()
                       .child(card_title("Buttons & Badges"))
                       .child(card_description(
                           "Six semantic button variants, four sizes, focus rings, and "
                           "status pills.")))
            .child(separator())
            .child(
                card_content()
                    .child(
                        div()
                            .flex_row()
                            .flex_wrap()
                            .align_center()
                            .gap(8.0f)
                            .child(button("btn_default", "Count " + std::to_string(m_iCount),
                                          [this]() { ++m_iCount; },
                                          {EButtonVariant::Default, EButtonSize::Md}))
                            .child(button("btn_secondary", "Secondary", [this]() { ++m_iCount; },
                                          {EButtonVariant::Secondary, EButtonSize::Md}))
                            .child(button("btn_outline", "Outline", [this]() { m_iCount = 0; },
                                          {EButtonVariant::Outline, EButtonSize::Md}))
                            .child(button("btn_ghost", "Ghost", nullptr,
                                          {EButtonVariant::Ghost, EButtonSize::Md}))
                            .child(button("btn_destructive", "Delete", [this]() { m_iCount = 0; },
                                          {EButtonVariant::Destructive, EButtonSize::Md}))
                            .child(button("btn_link", "Learn more", nullptr,
                                          {EButtonVariant::Link, EButtonSize::Md}))
                            .child(button("btn_disabled", "Disabled", nullptr,
                                          {EButtonVariant::Outline, EButtonSize::Md, true})))
                    .child(div()
                               .flex_row()
                               .flex_wrap()
                               .align_center()
                               .gap(8.0f)
                               .child(label("Sizes:", ETextVariant::Muted))
                               .child(button("btn_sm", "Small", nullptr,
                                             {EButtonVariant::Outline, EButtonSize::Sm}))
                               .child(button("btn_md", "Medium", nullptr,
                                             {EButtonVariant::Outline, EButtonSize::Md}))
                               .child(button("btn_lg", "Large", nullptr,
                                             {EButtonVariant::Outline, EButtonSize::Lg}))
                               .child(button("btn_icon", "+", [this]() { ++m_iCount; },
                                             {EButtonVariant::Outline, EButtonSize::Icon}))
                               .child(separator(ESeparatorOrientation::Vertical).h(20.0f))
                               .child(badge("Primary", EBadgeVariant::Default))
                               .child(badge("Secondary", EBadgeVariant::Secondary))
                               .child(badge("Outline", EBadgeVariant::Outline))
                               .child(badge("Critical", EBadgeVariant::Destructive))));
    }

    LDiv render_controls_card(const LTheme& theme) {
        char quotaLabel[32];
        std::snprintf(quotaLabel, sizeof(quotaLabel), "%.0f%%", m_fQuotaPercent);

        return card()
            .p(20.0f)
            .gap(14.0f)
            .child(card_header()
                       .child(card_title("Workspace Controls"))
                       .child(card_description(
                           "Inputs, password masking, popover select, switch, checkbox, "
                           "stepped slider, and progress.")))
            .child(separator())
            .child(
                card_content()
                    .child(div()
                               .flex_row()
                               .flex_wrap()
                               .gap(14.0f)
                               .child(div()
                                          .flex_col()
                                          .gap(6.0f)
                                          .child(label("Display Name", ETextVariant::Small))
                                          .child(text_input("name_input", m_inputName,
                                                            {"Enter display name...", 240.0f, 36.0f,
                                                             theme.fontMd})))
                               .child(div()
                                          .flex_col()
                                          .gap(6.0f)
                                          .child(label("API Secret", ETextVariant::Small))
                                          .child(text_input("secret_input", m_inputSecret,
                                                            {"Enter API key...", 240.0f, 36.0f,
                                                             theme.fontMd, true})))
                               .child(div()
                                          .flex_col()
                                          .gap(6.0f)
                                          .child(label("Environment", ETextVariant::Small))
                                          .child(select_dropdown(
                                              "env_select", kEnvironments, m_envSelect, nullptr,
                                              {"Choose environment...", 200.0f}))))
                    .child(div()
                               .flex_row()
                               .flex_wrap()
                               .align_center()
                               .gap(20.0f)
                               .child(checkbox("chk_aa", "Hardware anti-aliasing", m_bHardwareAa))
                               .child(toggle_switch("sw_notify", "Live notifications",
                                                    m_bNotifications)))
                    .child(div()
                               .flex_col()
                               .gap(8.0f)
                               .child(div()
                                          .flex_row()
                                          .align_center()
                                          .justify_between()
                                          .max_w(360.0f)
                                          .child(label("Compute Allocation", ETextVariant::Small))
                                          .child(text(quotaLabel)
                                                     .mono()
                                                     .size(theme.fontXs)
                                                     .color(theme.mutedForeground)))
                               .child(div()
                                          .flex_row()
                                          .flex_wrap()
                                          .align_center()
                                          .gap(16.0f)
                                          .child(slider("sld_quota", m_fQuotaPercent, 0.0f, 100.0f,
                                                        170.0f, nullptr, 5.0f))
                                          .child(progress_bar("prg_quota", m_fQuotaPercent / 100.0f,
                                                              170.0f, 8.0f)))))
            .child(separator())
            .child(
                card_footer()
                    .child(label(m_strLastDrop, ETextVariant::Muted).flex_grow(1.0f))
                    .child(button("form_reset", "Reset",
                                  [this]() {
                                      m_fQuotaPercent  = 65.0f;
                                      m_envSelect      = {0, false};
                                      m_bHardwareAa    = true;
                                      m_bNotifications = true;
                                  },
                                  {EButtonVariant::Ghost, EButtonSize::Sm}))
                    .child(button("form_save", "Save Changes", [this]() { m_bDialogOpen = true; },
                                  {EButtonVariant::Default, EButtonSize::Sm})));
    }

    LDiv render_components_tab(const LTheme& theme) {
        LDiv leftColumn = div()
                              .id("components_scroll")
                              .flex_col()
                              .flex_grow(1.0f)
                              .flex_shrink(1.0f)
                              .min_w(320.0f)
                              .min_h(0.0f)
                              .gap(14.0f)
                              .overflow_scroll_y()
                              .child(render_controls_card(theme))
                              .child(render_buttons_card());

        LDiv rightColumn =
            card()
                .w(360.0f)
                .min_w(250.0f)
                .min_h(0.0f)
                .flex_shrink(1.0f)
                .clip()
                .child(div()
                           .flex_row()
                           .justify_between()
                           .align_center()
                           .child(card_title("Activity Feed"))
                           .child(badge("10,000 rows", EBadgeVariant::Secondary)))
                .child(card_description("Virtualized list with viewport row culling."))
                .child(virtual_list("vlist_preview", 10000, 42.0f, -1.0f, [&](size_t rowIndex) {
                    bool isActive = (rowIndex % 3 == 0);
                    return div()
                        .flex_col()
                        .child(
                            div()
                                .flex_row()
                                .flex_grow(1.0f)
                                .px(12.0f)
                                .align_center()
                                .justify_between()
                                .child(text("Event #" + std::to_string(rowIndex + 1))
                                           .mono()
                                           .size(theme.fontSm)
                                           .color(theme.cardForeground))
                                .child(div().px(8.0f).child(badge(
                                    isActive ? "Active" : "Cached",
                                    isActive ? EBadgeVariant::Default : EBadgeVariant::Secondary))))
                        .child(separator());
                }));

        return div()
            .flex_row()
            .flex_grow(1.0f)
            .flex_shrink(1.0f)
            .min_h(0.0f)
            .gap(16.0f)
            .child(leftColumn)
            .child(rightColumn);
    }

    LDiv render_settings_tab() {
        LDiv settingsContent =
            div()
                .flex_col()
                .p(20.0f)
                .gap(16.0f)
                .child(
                    card()
                        .child(card_header()
                                   .child(card_title("Deployment Preferences"))
                                   .child(card_description(
                                       "Configure default region, density, and rollback "
                                       "safety.")))
                        .child(separator())
                        .child(
                            card_content()
                                .child(
                                    div()
                                        .flex_row()
                                        .align_center()
                                        .justify_between()
                                        .child(div()
                                                   .flex_col()
                                                   .gap(2.0f)
                                                   .child(label("Primary Region",
                                                                ETextVariant::Default))
                                                   .child(label("Target edge cluster for builds.",
                                                                ETextVariant::Muted)))
                                        .child(select_dropdown("region_select", kRegions,
                                                               m_regionSelect, nullptr,
                                                               {"Select region...", 240.0f})))
                                .child(separator())
                                .child(
                                    div()
                                        .flex_row()
                                        .align_center()
                                        .justify_between()
                                        .child(div()
                                                   .flex_col()
                                                   .gap(2.0f)
                                                   .child(label("Compact Density",
                                                                ETextVariant::Default))
                                                   .child(label("Tighten row spacing in tables.",
                                                                ETextVariant::Muted)))
                                        .child(toggle_switch("sw_compact", "", m_bCompactMode)))))
                .child(card()
                           .child(card_header()
                                      .child(card_title("Danger Zone"))
                                      .child(card_description(
                                          "Destructive actions require confirmation via the "
                                          "focus-trapped Dialog.")))
                           .child(separator())
                           .child(card_footer().child(button(
                               "btn_purge", "Reset Workspace", [this]() { m_bDialogOpen = true; },
                               {EButtonVariant::Destructive, EButtonSize::Md}))));

        return scroll_view("settings_scroll", -1.0f, settingsContent);
    }

    LDiv render_virtual_list_tab(const LTheme& theme) {
        return virtual_list("vlist_full", 10000, 44.0f, -1.0f, [&](size_t rowIndex) {
            bool isReady = (rowIndex % 3 == 0);
            return div()
                .flex_col()
                .child(div()
                           .flex_row()
                           .flex_grow(1.0f)
                           .px(16.0f)
                           .align_center()
                           .justify_between()
                           .child(text("Deployment #" + std::to_string(rowIndex + 1))
                                      .size(theme.fontMd)
                                      .color(theme.cardForeground))
                           .child(div().px(10.0f).child(
                               badge(isReady ? "Healthy" : "Queued",
                                     isReady ? EBadgeVariant::Outline : EBadgeVariant::Secondary))))
                .child(separator());
        });
    }

    LDiv render_deploy_dialog() {
        std::string_view activeEnv =
            (m_envSelect.iSelected >= 0 &&
             static_cast<size_t>(m_envSelect.iSelected) < kEnvironments.size())
                ? kEnvironments[static_cast<size_t>(m_envSelect.iSelected)]
                : "Production";

        return dialog(
            "deploy_dialog", m_bDialogOpen, "Deploy Workspace",
            "Changes will roll out to the selected environment. Press Tab to verify focus trap "
            "or Esc to cancel.",
            div()
                .flex_col()
                .gap(12.0f)
                .child(div()
                           .flex_row()
                           .align_center()
                           .justify_between()
                           .child(label("Target Environment", ETextVariant::Small))
                           .child(badge(activeEnv, EBadgeVariant::Secondary)))
                .child(progress_bar("dialog_prg", m_fQuotaPercent / 100.0f, 392.0f, 6.0f))
                .child(checkbox("dialog_backup", "Create snapshot before deploying",
                                m_bConfirmBackup)),
            card_footer()
                .child(button("modal_cancel", "Cancel", [this]() { m_bDialogOpen = false; },
                              {EButtonVariant::Outline, EButtonSize::Md}))
                .child(button("modal_confirm", "Confirm Deploy",
                              [this]() {
                                  ++m_iCount;
                                  m_bDialogOpen = false;
                              },
                              {EButtonVariant::Default, EButtonSize::Md})));
    }

    LDiv render() {
        const LTheme& theme = g_pApp->theme();
        SColor animatedBg = g_pApp->animate_color(fnv1a_hash("theme_bg"), theme.background, 0.18f);

        LDiv body = div().flex_col().flex_grow(1.0f).flex_shrink(1.0f).min_h(0.0f).gap(16.0f);
        if (m_iTab == 0) {
            body.child(render_components_tab(theme));
        } else if (m_iTab == 1) {
            body.child(render_settings_tab());
        } else {
            body.child(render_virtual_list_tab(theme));
        }

        return div()
            .flex_col()
            .p(24.0f)
            .gap(16.0f)
            .bg(animatedBg)
            .child(render_header(theme))
            .child(tabs("main_tabs", kTabs, m_iTab))
            .child(body)
            .child(render_deploy_dialog());
    }
};

int main() {
    uint32_t windowW = 1280;
    uint32_t windowH = 780;

    if (const char* widthEnv = std::getenv("LACE_WIDTH")) {
        windowW = static_cast<uint32_t>(std::atoi(widthEnv));
    }
    if (const char* heightEnv = std::getenv("LACE_HEIGHT")) {
        windowH = static_cast<uint32_t>(std::atoi(heightEnv));
    }

    LApp app;
    if (!app.init({windowW, windowH, 640, 480, "Lace"})) return 1;

    SShowcaseState state;

    if (const char* themeEnv = std::getenv("LACE_THEME");
        themeEnv && std::strcmp(themeEnv, "light") == 0) {
        state.m_bDarkTheme = false;
        app.set_theme(LTheme::light());
    }
    if (const char* modalEnv = std::getenv("LACE_MODAL"); modalEnv && std::atoi(modalEnv) != 0) {
        state.m_bDialogOpen = true;
    }
    if (const char* selectEnv = std::getenv("LACE_SELECT_OPEN");
        selectEnv && std::atoi(selectEnv) != 0) {
        state.m_envSelect.bOpen = true;
    }
    if (const char* tabEnv = std::getenv("LACE_TAB"); tabEnv && tabEnv[0] != '\0') {
        state.m_iTab = std::atoi(tabEnv);
    }
    if (const char* inputEnv = std::getenv("LACE_INPUT_TEXT"); inputEnv && inputEnv[0] != '\0') {
        state.m_inputName.strValue = inputEnv;
        state.m_inputName.uCaret   = state.m_inputName.strValue.size();
        state.m_inputName.uAnchor  = state.m_inputName.uCaret;
    }
    if (const char* zoomEnv = std::getenv("LACE_ZOOM"); zoomEnv && zoomEnv[0] != '\0') {
        app.set_zoom(static_cast<float>(std::atof(zoomEnv)));
    }
    const char* hoverIdEnv = std::getenv("LACE_HOVER_ID");

    auto logoPixels  = make_monochrome_mark(64, 64);
    state.m_uLogoTex = app.create_texture_rgba(logoPixels.data(), 64, 64);

    app.on_drop([&](const std::vector<std::string>& files) {
        if (!files.empty()) {
            state.m_strLastDrop = files.front();
            app.notify();
        }
    });

    app.run([&]() {
        if (hoverIdEnv && hoverIdEnv[0] != '\0') {
            if (const SHitbox* hitbox = app.input().find_by_id(fnv1a_hash(hoverIdEnv))) {
                app.input().on_mouse_move(hitbox->bounds.x + hitbox->bounds.w * 0.5f,
                                          hitbox->bounds.y + hitbox->bounds.h * 0.5f);
            }
        }

        return state.render();
    });

    return 0;
}
