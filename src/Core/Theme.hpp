#pragma once

#include <Core/Types.hpp>

/**
 * @brief Semantic design tokens for surfaces, brand intents, borders, focus rings,
 *        spacing, corner radii, and typography sizes.
 */
struct LTheme {
    bool bDark = true;

    SColor background        = SColor::hex(0x09090B);
    SColor foreground        = SColor::hex(0xFAFAFA);
    SColor card              = SColor::hex(0x0C0C0F);
    SColor cardForeground    = SColor::hex(0xFAFAFA);
    SColor popover           = SColor::hex(0x0E0E11);
    SColor popoverForeground = SColor::hex(0xFAFAFA);
    SColor muted             = SColor::hex(0x18181B);
    SColor mutedForeground   = SColor::hex(0xA1A1AA);
    SColor accent            = SColor::hex(0x27272A);
    SColor accentForeground  = SColor::hex(0xFAFAFA);

    SColor primary               = SColor::hex(0xFAFAFA);
    SColor primaryForeground     = SColor::hex(0x18181B);
    SColor secondary             = SColor::hex(0x27272A);
    SColor secondaryForeground   = SColor::hex(0xFAFAFA);
    SColor destructive           = SColor::hex(0xDC2626);
    SColor destructiveForeground = SColor::hex(0xFAFAFA);
    SColor success               = SColor::hex(0x22C55E);

    SColor border    = SColor::hex(0x27272A);
    SColor input     = SColor::hex(0x2E2E33);
    SColor ring      = SColor::hex(0xD4D4D8);
    float  ringWidth = 1.5f;
    SColor selection = SColor::hex(0xFAFAFA, 0.22f);
    SColor backdrop  = SColor::hex(0x000000, 0.56f);

    float spXs = 4.0f;
    float spSm = 8.0f;
    float spMd = 16.0f;
    float spLg = 24.0f;
    float spXl = 32.0f;

    float radiusSm   = 6.0f;
    float radiusMd   = 8.0f;
    float radiusLg   = 12.0f;
    float radiusFull = 9999.0f;

    float fontXs = 12.0f;
    float fontSm = 13.0f;
    float fontMd = 14.0f;
    float fontLg = 16.0f;
    float fontXl = 22.0f;

    static constexpr LTheme dark() noexcept { return LTheme{}; }

    static constexpr LTheme light() noexcept {
        LTheme theme;
        theme.bDark                 = false;
        theme.background            = SColor::hex(0xFFFFFF);
        theme.foreground            = SColor::hex(0x09090B);
        theme.card                  = SColor::hex(0xFFFFFF);
        theme.cardForeground        = SColor::hex(0x09090B);
        theme.popover               = SColor::hex(0xFFFFFF);
        theme.popoverForeground     = SColor::hex(0x09090B);
        theme.muted                 = SColor::hex(0xF4F4F5);
        theme.mutedForeground       = SColor::hex(0x71717A);
        theme.accent                = SColor::hex(0xF4F4F5);
        theme.accentForeground      = SColor::hex(0x18181B);
        theme.primary               = SColor::hex(0x18181B);
        theme.primaryForeground     = SColor::hex(0xFAFAFA);
        theme.secondary             = SColor::hex(0xF4F4F5);
        theme.secondaryForeground   = SColor::hex(0x18181B);
        theme.destructive           = SColor::hex(0xEF4444);
        theme.destructiveForeground = SColor::hex(0xFAFAFA);
        theme.success               = SColor::hex(0x16A34A);
        theme.border                = SColor::hex(0xE4E4E7);
        theme.input                 = SColor::hex(0xD4D4D8);
        theme.ring                  = SColor::hex(0x18181B);
        theme.selection             = SColor::hex(0x18181B, 0.14f);
        theme.backdrop              = SColor::hex(0x09090B, 0.34f);
        return theme;
    }
};
