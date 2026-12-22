#include <Core/LApp.hpp>
#include <Widgets/Select.hpp>

#include <algorithm>
#include <string>

namespace {

const LTheme& active_theme() {
    static const LTheme s_kFallback = LTheme::dark();
    return g_pApp ? g_pApp->theme() : s_kFallback;
}

SColor animate_color(uint64_t id, SColor target, float durationSec = 0.14f) {
    return g_pApp ? g_pApp->animate_color(id, target, durationSec, EEasing::EaseOut) : target;
}

} // namespace

LDiv select_dropdown(std::string_view id, std::span<const std::string_view> items,
                     SSelectState& state, std::function<void(int)> onChange,
                     const SSelectOpts& options) {
    const LTheme& theme        = active_theme();
    uint64_t      elementId    = fnv1a_hash(id);
    bool          isDisabled   = options.bDisabled;
    bool          isOpen       = !isDisabled && state.bOpen;
    bool          isHovered    = !isDisabled && g_pInput && g_pInput->is_hovered(elementId);
    bool          hasFocusRing = !isDisabled && g_pInput && g_pInput->is_focus_visible(elementId);

    if (isDisabled) state.bOpen = false;

    if (g_pApp && isOpen) {
        g_pApp->on_escape([&state]() {
            if (state.bOpen) {
                state.bOpen = false;
                if (g_pApp) g_pApp->notify();
            }
        });
    }

    float openProgress =
        g_pApp ? g_pApp->animate(elementId ^ 0x5E1Eu, isOpen ? 1.0f : 0.0f, 0.12f, EEasing::EaseOut)
               : (isOpen ? 1.0f : 0.0f);

    bool hasValidSelection =
        state.iSelected >= 0 && static_cast<size_t>(state.iSelected) < items.size();
    std::string displayText = hasValidSelection
                                  ? std::string(items[static_cast<size_t>(state.iSelected)])
                                  : options.strPlaceholder;

    SColor targetBorder =
        isOpen ? theme.ring : (isHovered ? theme.mutedForeground.with_alpha(0.55f) : theme.input);
    SColor animatedBorder = animate_color(elementId ^ 0x5E01u, targetBorder, 0.12f);

    uint32_t chevronTex = g_pApp ? g_pApp->chevron_texture() : 0;
    LDiv     chevronIcon =
        (chevronTex != 0)
            ? image(chevronTex, 14.0f, 14.0f).tint(theme.mutedForeground)
            : text(isOpen ? "^" : "v").size(theme.fontXs).color(theme.mutedForeground);

    LDiv trigger =
        div()
            .id(elementId)
            .flex_row()
            .w(options.fWidth)
            .min_w(140.0f)
            .h(36.0f)
            .px(12.0f)
            .gap(8.0f)
            .flex_shrink(1.0f)
            .align_center()
            .justify_between()
            .rounded(theme.radiusSm)
            .bg(theme.background)
            .border(1.0f, animatedBorder)
            .focus_ring((hasFocusRing || isOpen) ? theme.ringWidth : 0.0f, theme.ring, 1.5f)
            .opacity(isDisabled ? 0.50f : 1.0f)
            .cursor(isDisabled ? ECursorShape::Arrow : ECursorShape::PointingHand)
            .focusable(!isDisabled)
            .child(text(displayText)
                       .size(theme.fontMd)
                       .color(hasValidSelection ? theme.foreground : theme.mutedForeground))
            .child(chevronIcon);

    if (!isDisabled) {
        trigger.on_hover([](bool) {
            if (g_pApp) g_pApp->notify();
        });
        trigger.on_click([&state]() {
            state.bOpen = !state.bOpen;
            if (g_pApp) g_pApp->notify();
        });
    }

    LDiv wrapper = div().flex_col().child(trigger);

    if (isOpen || openProgress > 0.01f) {
        if (isOpen) {
            wrapper.child(div()
                              .id(elementId ^ 0x5EBDu)
                              .fixed()
                              .left(0.0f)
                              .top(0.0f)
                              .right(0.0f)
                              .bottom(0.0f)
                              .z_layer(140)
                              .on_click([&state]() {
                                  state.bOpen = false;
                                  if (g_pApp) g_pApp->notify();
                              }));
        }

        LDiv menu = div()
                        .id(elementId ^ 0x5E90u)
                        .anchor_popover(EAnchorPlacement::Bottom, 6.0f)
                        .flex_col()
                        .w(options.fWidth)
                        .p(4.0f)
                        .gap(2.0f)
                        .rounded(theme.radiusMd)
                        .bg(theme.popover.with_alpha(0.88f))
                        .backdrop_blur(12.0f)
                        .border(1.0f, theme.border)
                        .shadow(18.0f, 0.0f, 8.0f)
                        .opacity(openProgress)
                        .scale(0.96f + 0.04f * openProgress)
                        .translate(0.0f, (1.0f - openProgress) * -2.0f)
                        .z_layer(150);

        uint32_t checkmarkTex = g_pApp ? g_pApp->checkmark_texture() : 0;

        for (size_t i = 0; i < items.size(); ++i) {
            int      index      = static_cast<int>(i);
            bool     isSelected = (state.iSelected == index);
            uint64_t itemId = elementId ^ (static_cast<uint64_t>(i + 1) * 0x9E3779B97F4A7C15ULL);
            bool     itemHovered = g_pInput && g_pInput->is_hovered(itemId);

            SColor itemBg = animate_color(
                itemId ^ 0x5E30u,
                (itemHovered || isSelected) ? theme.accent : SColor::transparent(), 0.10f);

            LDiv row =
                div()
                    .id(itemId)
                    .flex_row()
                    .h(32.0f)
                    .px(10.0f)
                    .align_center()
                    .justify_between()
                    .rounded(theme.radiusSm)
                    .bg(itemBg)
                    .cursor(ECursorShape::PointingHand)
                    .focusable(isOpen)
                    .on_hover([](bool) {
                        if (g_pApp) g_pApp->notify();
                    })
                    .on_click([&state, index, callback = onChange]() {
                        state.iSelected = index;
                        state.bOpen     = false;
                        if (callback) callback(index);
                        if (g_pApp) g_pApp->notify();
                    })
                    .child(text(std::string(items[i]))
                               .size(theme.fontSm)
                               .color((itemHovered || isSelected) ? theme.accentForeground
                                                                  : theme.popoverForeground));

            if (isSelected) {
                if (checkmarkTex != 0) {
                    row.child(image(checkmarkTex, 12.0f, 12.0f).tint(theme.foreground));
                } else {
                    row.child(text("\xE2\x9C\x93").size(12.0f).color(theme.foreground));
                }
            }

            menu.child(row);
        }

        wrapper.child(menu);
    }

    return wrapper;
}
