#pragma once

#include <Layout/LElement.hpp>

#include <functional>
#include <string_view>

/**
 * @brief Builds a animated pill Switch control with smooth spring thumb slide.
 * @param id Stable widget identifier string.
 * @param label Descriptive text shown beside the switch (may be empty).
 * @param isOn Bound boolean state toggled on click.
 * @param onChange Optional callback receiving the updated state.
 * @param disabled When true, renders dimmed and ignores interaction.
 * @return Constructed switch row element.
 */
LDiv toggle_switch(std::string_view id, std::string_view label, bool& isOn,
                   std::function<void(bool)> onChange = nullptr, bool disabled = false);
