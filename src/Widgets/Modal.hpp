#pragma once

#include <Layout/LElement.hpp>

#include <string_view>

/**
 * @brief Builds a dimmed full-viewport Dialog overlay with a centered card.
 * @param id Stable widget identifier string.
 * @param isOpen Bound boolean state cleared on backdrop click or Escape.
 * @param title Heading displayed in the modal header bar.
 * @param body Content element placed inside the modal card below the header divider.
 * @return Constructed modal overlay element (zero-sized when fully closed).
 * @note Renders on Z-layers 100 (backdrop) and 101 (card) with Tab focus trapping and Escape close.
 */
LDiv modal(std::string_view id, bool& isOpen, std::string_view title, LDiv body);

/**
 * @brief Builds a structured Dialog with dedicated header title, description, body,
 *        and right-aligned footer slots.
 * @param id Stable widget identifier string.
 * @param isOpen Bound boolean state cleared on backdrop click or Escape.
 * @param title Dialog heading text.
 * @param description Supporting subtitle below @p title (may be empty).
 * @param body Main content slot.
 * @param footer Action button row placed at the bottom of the dialog card.
 * @return Constructed modal overlay element (zero-sized when fully closed).
 */
LDiv dialog(std::string_view id, bool& isOpen, std::string_view title, std::string_view description,
            LDiv body, LDiv footer);
