#pragma once

#include <Widgets/Switch.hpp>

/**
 * @brief Compatibility alias for toggle_switch().
 * @param id Stable widget identifier string.
 * @param label Descriptive text shown beside the switch.
 * @param isOn Bound boolean state toggled on click.
 * @param onChange Optional callback receiving the updated switch state.
 * @return Constructed switch row element.
 */
LDiv toggle(std::string_view id, std::string_view label, bool& isOn,
            std::function<void(bool)> onChange = nullptr);
