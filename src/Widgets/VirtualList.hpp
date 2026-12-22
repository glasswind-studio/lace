#pragma once

#include <Layout/LElement.hpp>

#include <cstddef>
#include <functional>
#include <string_view>

/**
 * @brief Builds a viewport-culled virtualized list that instantiates only visible rows.
 * @param id Stable widget identifier string.
 * @param totalCount Total number of logical rows in the dataset.
 * @param rowHeight Fixed height of each row in logical pixels.
 * @param viewHeight Fixed viewport height in logical pixels, or negative to flex-fill parent.
 * @param renderRow Factory callback invoked only for row indices intersecting the visible viewport.
 * @param explicitScrollY Optional fixed scroll offset (used in deterministic tests; < 0 uses LApp).
 * @return Constructed virtualized scroll container.
 */
LDiv virtual_list(std::string_view id, size_t totalCount, float rowHeight, float viewHeight,
                  std::function<LDiv(size_t)> renderRow, float explicitScrollY = -1.0f);
