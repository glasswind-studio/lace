#pragma once

#include <Layout/LElement.hpp>

#include <span>
#include <string_view>

/**
 * @brief Builds a segmented horizontal tab bar with animated hover and active states.
 * @param id Stable widget identifier string.
 * @param labels Ordered list of tab titles.
 * @param activeIndex Bound zero-based active tab index updated on click.
 * @return Constructed tab bar container.
 */
LDiv tabs(std::string_view id, std::span<const std::string_view> labels, int& activeIndex);
