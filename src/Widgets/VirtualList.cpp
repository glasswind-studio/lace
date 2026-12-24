#include <Core/LApp.hpp>
#include <Widgets/ScrollView.hpp>
#include <Widgets/VirtualList.hpp>

#include <algorithm>
#include <cmath>

LDiv virtual_list(std::string_view id, size_t totalCount, float rowHeight, float viewHeight,
                  std::function<LDiv(size_t)> renderRow, float explicitScrollY) {
    uint64_t elementId     = fnv1a_hash(id);
    float    effectiveView = viewHeight < 0.0f ? 360.0f : viewHeight;
    if (!renderRow || !std::isfinite(rowHeight) || rowHeight <= 0.0f) {
        return make_scroll_shell(elementId, viewHeight, effectiveView, 0.0f, 0.0f,
                                 div().id(elementId));
    }
    float    totalHeight   = static_cast<float>(totalCount) * rowHeight;
    float    scrollY       = 0.0f;

    if (explicitScrollY >= 0.0f) {
        scrollY = std::clamp(explicitScrollY, 0.0f, std::max(0.0f, totalHeight - effectiveView));
    } else if (g_pApp) {
        SScrollState& scroll = g_pApp->scroll_state(elementId);
        scroll.fContentH     = totalHeight;

        if (viewHeight < 0.0f && scroll.fViewH > 1.0f)
            effectiveView = scroll.fViewH;
        else
            scroll.fViewH = effectiveView;

        scrollY = std::clamp(scroll.fCurrentY, 0.0f, std::max(0.0f, totalHeight - effectiveView));
    }

    size_t firstRow =
        std::min(totalCount, static_cast<size_t>(std::max(0.0f, std::floor(scrollY / rowHeight))));
    size_t lastRow =
        firstRow + static_cast<size_t>(std::min<double>(totalCount - firstRow,
                                                        std::ceil(effectiveView / rowHeight) + 2));

    LDiv viewport = div().id(elementId).flex_col().overflow_scroll_y().scroll_offset(0.0f, scrollY);

    if (firstRow > 0) viewport.child(div().h(static_cast<float>(firstRow) * rowHeight));

    for (size_t i = firstRow; i < lastRow; ++i) {
        viewport.child(renderRow(i).h(rowHeight));
    }

    if (lastRow < totalCount) {
        viewport.child(div().h(static_cast<float>(totalCount - lastRow) * rowHeight));
    }

    return make_scroll_shell(elementId, viewHeight, effectiveView, totalHeight, scrollY, viewport);
}
