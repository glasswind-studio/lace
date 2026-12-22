#pragma once

#include <Layout/LElement.hpp>

#include <cstdint>
#include <functional>
#include <string_view>

enum class EButtonVariant : uint8_t {
    Default     = 0,
    Secondary   = 1,
    Outline     = 2,
    Ghost       = 3,
    Destructive = 4,
    Link        = 5,
};

enum class EButtonSize : uint8_t {
    Sm   = 0,
    Md   = 1,
    Lg   = 2,
    Icon = 3,
};

struct SButtonOpts {
    EButtonVariant eVariant  = EButtonVariant::Default;
    EButtonSize    eSize     = EButtonSize::Md;
    bool           bDisabled = false;
    float          fWidth    = -1.0f;
};

/**
 * @brief Builds a push button supporting all 6 variants, 4 sizes, hover/active
 *        transitions, keyboard focus ring, and disabled state.
 * @param id Stable widget identifier string.
 * @param label Visible button text or icon glyph.
 * @param onClick Callback invoked on primary click or keyboard activation.
 * @param options Variant, size, width override, and disabled flags.
 * @return Constructed button element.
 */
LDiv button(std::string_view id, std::string_view label, std::function<void()> onClick,
            const SButtonOpts& options = {});
