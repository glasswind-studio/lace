#pragma once

#include <Layout/LElement.hpp>

#include <cstdint>
#include <string_view>

enum class ETextVariant : uint8_t {
    Default = 0,
    Muted   = 1,
    Heading = 2,
    Small   = 3,
};

/**
 * @brief Builds a semantically styled text label using active LTheme typography tokens.
 * @param content UTF-8 text string.
 * @param variant Semantic typography role (Default, Muted, Heading, Small).
 * @return Configured text element.
 */
LDiv label(std::string_view content, ETextVariant variant = ETextVariant::Default);
