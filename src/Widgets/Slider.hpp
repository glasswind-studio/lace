#pragma once

#include <Layout/LElement.hpp>

#include <functional>
#include <string_view>

/**
 * @brief Builds a horizontal range Slider with min/max/step clamping and hover/focus
 * ring.
 * @param id Stable widget identifier string.
 * @param value Bound scalar value updated during click-to-seek and dragging.
 * @param minValue Minimum slider value.
 * @param maxValue Maximum slider value.
 * @param width Track width in logical pixels.
 * @param onChange Optional callback invoked whenever @p value changes.
 * @param step Optional quantization step (> 0 snaps to multiples of @p step from @p minValue).
 * @param disabled When true, renders dimmed and ignores interaction.
 * @return Constructed slider element.
 */
LDiv slider(std::string_view id, float& value, float minValue, float maxValue, float width = 220.0f,
            std::function<void(float)> onChange = nullptr, float step = 0.0f,
            bool disabled = false);
