#pragma once

#include <Layout/LElement.hpp>

#include <string_view>

/**
 * @brief Wraps a trigger element with a viewport-clamped floating tooltip shown on hover.
 * @param id Stable widget identifier string.
 * @param tip Text displayed inside the floating tooltip bubble.
 * @param trigger Child element that triggers the tooltip when hovered.
 * @return Constructed wrapper element hosting @p trigger and the Z-layer 200 popover.
 */
LDiv tooltip(std::string_view id, std::string_view tip, LDiv trigger);
