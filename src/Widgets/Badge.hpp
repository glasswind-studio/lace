#pragma once

#include <Layout/LElement.hpp>

#include <cstdint>
#include <string_view>

enum class EBadgeVariant : uint8_t {
    Default     = 0,
    Secondary   = 1,
    Outline     = 2,
    Destructive = 3,
};

/**
 * @brief Builds a compact rounded pill badge for status indicators and counts.
 * @param content Short badge label text.
 * @param variant Semantic visual style (Default, Secondary, Outline, Destructive).
 * @return Constructed badge element.
 */
LDiv badge(std::string_view content, EBadgeVariant variant = EBadgeVariant::Default);
