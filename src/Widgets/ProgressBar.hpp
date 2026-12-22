#pragma once

#include <Layout/LElement.hpp>

#include <string_view>

/**
 * @brief Builds a slim rounded progress indicator with smooth animated fill transitions.
 * @param id Stable widget identifier string for smooth fill interpolation.
 * @param value Normalized progress in [0.0, 1.0].
 * @param width Track width in logical pixels.
 * @param height Track height in logical pixels (defaults to 8px).
 * @return Constructed progress bar element.
 */
LDiv progress_bar(std::string_view id, float value, float width = 280.0f, float height = 8.0f);
