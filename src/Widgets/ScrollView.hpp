#pragma once

#include <Layout/LElement.hpp>

#include <cstdint>
#include <string_view>

/**
 * @brief Wraps a scrollable viewport with a bordered frame and draggable overlay scrollbar.
 * @param id Hashed scroll container identifier shared with LApp::scroll_state().
 * @param viewHeight Fixed viewport height in logical pixels, or negative to flex-fill parent.
 * @param effectiveView Resolved visible height used for scrollbar thumb math.
 * @param contentHeight Total scrollable content height in logical pixels.
 * @param scrollY Current vertical scroll offset in logical pixels.
 * @param viewport Inner clipped viewport element.
 * @return Constructed scroll shell container.
 */
LDiv make_scroll_shell(uint64_t id, float viewHeight, float effectiveView, float contentHeight,
                       float scrollY, LDiv viewport);

/**
 * @brief Builds a vertically scrollable container with mouse-wheel smoothing and a scrollbar.
 * @param id Stable widget identifier string.
 * @param viewHeight Fixed viewport height in logical pixels, or negative to flex-fill parent.
 * @param content Scrollable child tree.
 * @return Constructed scroll view container.
 */
LDiv scroll_view(std::string_view id, float viewHeight, LDiv content);
