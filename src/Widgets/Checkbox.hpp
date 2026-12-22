#pragma once

#include <Layout/LElement.hpp>

#include <functional>
#include <string_view>

/**
 * @brief Builds a spring-animated Checkbox with an SDF checkmark icon and label.
 * @param id Stable widget identifier string.
 * @param label Descriptive text shown beside the checkbox.
 * @param checked Bound boolean state toggled on click.
 * @param onChange Optional callback receiving the updated checked state.
 * @param disabled When true, renders dimmed and ignores interaction.
 * @return Constructed checkbox row element.
 */
LDiv checkbox(std::string_view id, std::string_view label, bool& checked,
              std::function<void(bool)> onChange = nullptr, bool disabled = false);
