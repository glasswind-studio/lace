#include <Core/LApp.hpp>
#include <Widgets/Button.hpp>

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

LDiv button(std::string_view id, std::string_view label, std::function<void()> onClick,
            const SButtonOpts& options) {
    const LTheme& theme        = active_theme();
    uint64_t      elementId    = fnv1a_hash(id);
    bool          isDisabled   = options.bDisabled;
    bool          isHovered    = !isDisabled && g_pInput && g_pInput->is_hovered(elementId);
    bool          isPressed    = !isDisabled && g_pInput && g_pInput->is_pressed(elementId);
    bool          hasFocusRing = !isDisabled && g_pInput && g_pInput->is_focus_visible(elementId);

    float height   = 36.0f;
    float padX     = 16.0f;
    float fontSize = theme.fontMd;
    float fixedW   = options.fWidth;

    switch (options.eSize) {
    case EButtonSize::Sm:
        height   = 32.0f;
        padX     = 12.0f;
        fontSize = theme.fontSm;
        break;
    case EButtonSize::Lg:
        height   = 42.0f;
        padX     = 22.0f;
        fontSize = theme.fontMd;
        break;
    case EButtonSize::Icon:
        height   = 36.0f;
        padX     = 0.0f;
        fontSize = theme.fontMd;
        if (fixedW < 0.0f) fixedW = 36.0f;
        break;
    case EButtonSize::Md:
    default:
        break;
    }

    SColor bg        = theme.primary;
    SColor fg        = theme.primaryForeground;
    SColor border    = SColor::transparent();
    float  borderW   = 0.0f;
    bool   underline = false;

    switch (options.eVariant) {
    case EButtonVariant::Default:
        bg = isPressed ? theme.primary.with_alpha(0.82f)
                       : (isHovered ? theme.primary.with_alpha(0.90f) : theme.primary);
        fg = theme.primaryForeground;
        break;
    case EButtonVariant::Secondary:
        bg = isPressed ? theme.secondary.with_alpha(0.72f)
                       : (isHovered ? theme.secondary.with_alpha(0.82f) : theme.secondary);
        fg = theme.secondaryForeground;
        break;
    case EButtonVariant::Outline:
        bg      = isPressed ? theme.accent.with_alpha(0.80f)
                            : (isHovered ? theme.accent : theme.background);
        fg      = isHovered ? theme.accentForeground : theme.foreground;
        border  = theme.input;
        borderW = 1.0f;
        break;
    case EButtonVariant::Ghost:
        bg = isPressed ? theme.accent.with_alpha(0.80f)
                       : (isHovered ? theme.accent : SColor::transparent());
        fg = isHovered ? theme.accentForeground : theme.foreground;
        break;
    case EButtonVariant::Destructive:
        bg = isPressed ? theme.destructive.with_alpha(0.80f)
                       : (isHovered ? theme.destructive.with_alpha(0.88f) : theme.destructive);
        fg = theme.destructiveForeground;
        break;
    case EButtonVariant::Link:
        bg        = SColor::transparent();
        fg        = isPressed ? theme.primary.with_alpha(0.75f) : theme.primary;
        padX      = 6.0f;
        underline = isHovered;
        break;
    }

    SColor animatedBg     = animate_color(elementId ^ 0xB100u, bg, 0.12f);
    SColor animatedBorder = animate_color(elementId ^ 0xB200u, border, 0.12f);
    float  pressScale     = g_pApp ? g_pApp->animate(elementId ^ 0xB300u, isPressed ? 0.975f : 1.0f,
                                                     0.08f, EEasing::EaseOut)
                                   : 1.0f;

    LDiv labelContent = div().flex_col().align_center().gap(1.0f).child(
        text(std::string(label)).size(fontSize).color(fg));

    if (underline) {
        labelContent.child(div().h(1.0f).bg(fg));
    }

    LDiv container = div()
                         .id(elementId)
                         .h(height)
                         .px(padX)
                         .flex_shrink(0.0f)
                         .rounded(theme.radiusSm)
                         .bg(animatedBg)
                         .border(borderW, animatedBorder)
                         .focus_ring(hasFocusRing ? theme.ringWidth : 0.0f, theme.ring, 2.0f)
                         .scale(pressScale)
                         .opacity(isDisabled ? 0.50f : 1.0f)
                         .align_center()
                         .justify_center()
                         .cursor(isDisabled ? ECursorShape::Arrow : ECursorShape::PointingHand)
                         .focusable(!isDisabled)
                         .child(labelContent);

    if (fixedW >= 0.0f) container.w(fixedW);

    if (!isDisabled) {
        container.on_hover([](bool) {
            if (g_pApp) g_pApp->notify();
        });
        container.on_click([callback = std::move(onClick)]() {
            if (callback) callback();
            if (g_pApp) g_pApp->notify();
        });
    }

    return container;
}
