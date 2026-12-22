#pragma once

#include <Layout/LElement.hpp>

#include <string_view>

/**
 * @brief Builds a Card surface container with subtle 1px border and rounded corners.
 * @return Flex-column card container ready for header, content, and footer slots.
 */
LDiv card();

/**
 * @brief Builds a Card header slot grouping title and description vertically.
 * @return Flex-column header container.
 */
LDiv card_header();

/**
 * @brief Builds a bold Card heading styled in cardForeground.
 * @param title Heading text.
 * @return Styled title element.
 */
LDiv card_title(std::string_view title);

/**
 * @brief Builds muted secondary description copy inside a Card header.
 * @param description Supporting subtitle text.
 * @return Styled description element.
 */
LDiv card_description(std::string_view description);

/**
 * @brief Builds the main body content slot inside a Card.
 * @return Flex-column content container.
 */
LDiv card_content();

/**
 * @brief Builds a right-aligned action footer slot inside a Card.
 * @return Flex-row footer container.
 */
LDiv card_footer();
