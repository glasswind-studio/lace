#pragma once

#include <Layout/LElement.hpp>

#include <cstdint>

enum class ESeparatorOrientation : uint8_t {
    Horizontal = 0,
    Vertical   = 1,
};

/**
 * @brief Builds a subtle 1px hairline divider styled with the active theme's border token.
 * @param orientation Horizontal (1px tall) or vertical (1px wide) divider axis.
 * @return Constructed separator element.
 */
LDiv separator(ESeparatorOrientation orientation = ESeparatorOrientation::Horizontal);
