#include <Layout/LLayout.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

struct SFlexLine {
    size_t uStart      = 0;
    size_t uCount      = 0;
    float  fMainExtent = 0.0f;
    float  fMaxCross   = 0.0f;
};

float flex_base_main(const SElement* child, bool isRow) noexcept {
    const SStyle& style        = child->style;
    float         explicitSize = isRow ? style.fWidth : style.fHeight;

    if (explicitSize < 0.0f && style.fFlexGrow > 0.0f) {
        return isRow ? style.fMinW : style.fMinH;
    }

    return isRow ? child->fMeasuredW : child->fMeasuredH;
}

std::vector<SFlexLine> pack_flex_lines(const std::vector<SElement*>& flow, bool isRow, bool wrap,
                                       float availableMain, float gap) {
    std::vector<SFlexLine> lines;
    if (flow.empty()) return lines;

    if (!wrap || availableMain <= 0.0f) {
        SFlexLine line = {0, flow.size(), 0.0f, 0.0f};

        for (SElement* child : flow) {
            line.fMainExtent += flex_base_main(child, isRow);
            line.fMaxCross =
                std::max(line.fMaxCross, isRow ? child->fMeasuredH : child->fMeasuredW);
        }

        if (flow.size() > 1) line.fMainExtent += gap * static_cast<float>(flow.size() - 1);
        lines.push_back(line);
        return lines;
    }

    size_t index = 0;

    while (index < flow.size()) {
        SFlexLine line = {index, 0, 0.0f, 0.0f};

        while (index < flow.size()) {
            SElement* child  = flow[index];
            float     main   = flex_base_main(child, isRow);
            float     cross  = isRow ? child->fMeasuredH : child->fMeasuredW;
            float     needed = (line.uCount > 0 ? gap : 0.0f) + main;

            if (line.uCount > 0 && line.fMainExtent + needed > availableMain + 0.01f) break;

            line.fMainExtent += needed;
            line.fMaxCross = std::max(line.fMaxCross, cross);
            ++line.uCount;
            ++index;
        }

        lines.push_back(line);
    }

    return lines;
}

} // namespace

float LLayout::s_clamp(float value, float minValue, float maxValue) noexcept {
    if (maxValue >= 0.0f) value = std::min(value, maxValue);

    return std::max(value, minValue);
}

void LLayout::compute(SElement* root, float availableW, float availableH) const {
    if (!root) return;

    measure(root, availableW);

    float rootW = root->style.fWidth >= 0.0f ? root->style.fWidth : availableW;
    float rootH = root->style.fHeight >= 0.0f ? root->style.fHeight : availableH;

    arrange(root, 0.0f, 0.0f, rootW, rootH, availableW, availableH);
}

void LLayout::measure(SElement* element, float availableW) const {
    const SStyle& style = element->style;
    bool          isRow = (style.eDir == EFlexDir::Row);
    float         padW  = style.padding.left + style.padding.right;
    float         padH  = style.padding.top + style.padding.bottom;

    float knownW = -1.0f;

    if (style.fWidth >= 0.0f) {
        knownW = s_clamp(style.fWidth, style.fMinW, style.fMaxW);
    } else if (availableW >= 0.0f) {
        knownW = (style.fMaxW >= 0.0f) ? std::min(availableW, style.fMaxW) : availableW;
    } else if (style.fMaxW >= 0.0f) {
        knownW = style.fMaxW;
    }

    float innerAvailableW = (knownW >= 0.0f) ? std::max(0.0f, knownW - padW) : -1.0f;
    float contentW        = 0.0f;
    float contentH        = 0.0f;
    element->fWrapWidth   = -1.0f;

    if (!element->strText.empty()) {
        if (m_fnMeasureText) {
            m_fnMeasureText(element->strText, element->fFontSize, element->fLineHeight,
                            element->eFontWeight, innerAvailableW, contentW, contentH);
        } else {
            float singleW = static_cast<float>(element->strText.size()) * element->fFontSize * 0.6f;
            float lineH =
                element->fFontSize * (element->fLineHeight > 0.0f ? element->fLineHeight : 1.25f);

            if (innerAvailableW > 0.0f && singleW > innerAvailableW) {
                contentW = innerAvailableW;
                contentH = lineH * std::max(1.0f, std::ceil(singleW / innerAvailableW));
            } else {
                contentW = singleW;
                contentH = lineH;
            }
        }

        element->fWrapWidth = innerAvailableW;
    }

    std::vector<SElement*> flow;

    for (SElement* child = element->pFirstChild; child; child = child->pNextSibling) {
        measure(child, (!isRow && !child->style.bAbsolute) ? innerAvailableW : -1.0f);
        if (!child->style.bAbsolute) flow.push_back(child);
    }

    if (!flow.empty()) {
        auto lines =
            pack_flex_lines(flow, isRow, style.bFlexWrap && isRow, innerAvailableW, style.fGap);
        float maxMain    = 0.0f;
        float totalCross = 0.0f;

        for (size_t i = 0; i < lines.size(); ++i) {
            maxMain = std::max(maxMain, lines[i].fMainExtent);
            totalCross += lines[i].fMaxCross + (i > 0 ? style.fGap : 0.0f);
        }

        contentW = std::max(contentW, isRow ? maxMain : totalCross);
        contentH = std::max(contentH, isRow ? totalCross : maxMain);
    }

    float measuredW =
        style.fWidth >= 0.0f ? style.fWidth : (style.bScrollX ? style.fMinW : contentW + padW);
    float measuredH =
        style.fHeight >= 0.0f ? style.fHeight : (style.bScrollY ? style.fMinH : contentH + padH);
    element->fMeasuredW = s_clamp(measuredW, style.fMinW, style.fMaxW);
    element->fMeasuredH = s_clamp(measuredH, style.fMinH, style.fMaxH);
}

void LLayout::arrange(SElement* element, float x, float y, float w, float h, float viewportW,
                      float viewportH) const {
    const SStyle& style = element->style;
    w                   = s_clamp(std::max(0.0f, w), style.fMinW, style.fMaxW);
    h                   = s_clamp(std::max(0.0f, h), style.fMinH, style.fMaxH);
    element->bounds     = {x, y, w, h};
    element->fContentW  = w;
    element->fContentH  = h;

    float padW = style.padding.left + style.padding.right;
    float padH = style.padding.top + style.padding.bottom;
    if (!element->strText.empty() && w > padW) element->fWrapWidth = w - padW;
    if (!element->pFirstChild) return;

    bool  isRow          = (style.eDir == EFlexDir::Row);
    float innerX         = x + style.padding.left;
    float innerY         = y + style.padding.top;
    float innerW         = std::max(0.0f, w - padW);
    float innerH         = std::max(0.0f, h - padH);
    float availableMain  = isRow ? innerW : innerH;
    float availableCross = isRow ? innerH : innerW;

    std::vector<SElement*> flow;
    std::vector<SElement*> absoluteChildren;

    for (SElement* child = element->pFirstChild; child; child = child->pNextSibling) {
        if (child->style.bAbsolute) {
            absoluteChildren.push_back(child);
        } else {
            if (!isRow) measure(child, innerW);
            flow.push_back(child);
        }
    }

    auto  lines          = pack_flex_lines(flow, isRow, style.bFlexWrap, availableMain, style.fGap);
    float scrollOffsetX  = style.bScrollX ? element->fScrollX : 0.0f;
    float scrollOffsetY  = style.bScrollY ? element->fScrollY : 0.0f;
    float maxContentMain = 0.0f;
    float crossCursor    = 0.0f;

    for (size_t lineIndex = 0; lineIndex < lines.size(); ++lineIndex) {
        const SFlexLine&   line = lines[lineIndex];
        std::vector<float> sizes(line.uCount, 0.0f);
        std::vector<bool>  frozen(line.uCount, false);

        for (size_t i = 0; i < line.uCount; ++i) {
            const SElement* child   = flow[line.uStart + i];
            float           minMain = isRow ? child->style.fMinW : child->style.fMinH;
            float           maxMain = isRow ? child->style.fMaxW : child->style.fMaxH;
            float           base    = flex_base_main(child, isRow);

            if (child->style.fFlexShrink <= 0.0f) minMain = std::max(minMain, base);
            sizes[i] = s_clamp(std::max(0.0f, base), minMain, maxMain);
        }

        float totalGaps =
            (line.uCount > 1) ? style.fGap * static_cast<float>(line.uCount - 1) : 0.0f;

        for (int pass = 0; pass < 8; ++pass) {
            float used = totalGaps;

            for (size_t i = 0; i < line.uCount; ++i) {
                used += sizes[i];
            }

            float remaining = availableMain - used;
            if ((isRow ? style.bScrollX : style.bScrollY) && remaining < 0.0f) break;
            if (std::fabs(remaining) < 0.01f) break;

            float weightSum = 0.0f;

            for (size_t i = 0; i < line.uCount; ++i) {
                if (frozen[i]) continue;
                const SElement* child = flow[line.uStart + i];

                if (remaining > 0.0f) {
                    weightSum += std::max(0.0f, child->style.fFlexGrow);
                } else if (child->style.fFlexShrink > 0.0f) {
                    weightSum += child->style.fFlexShrink * std::max(1.0f, sizes[i]);
                }
            }

            if (weightSum <= 0.0f) break;

            bool anyClamped = false;

            for (size_t i = 0; i < line.uCount; ++i) {
                if (frozen[i]) continue;
                const SElement* child = flow[line.uStart + i];

                float delta = 0.0f;
                if (remaining > 0.0f && child->style.fFlexGrow > 0.0f) {
                    delta = remaining * (child->style.fFlexGrow / weightSum);
                } else if (remaining < 0.0f && child->style.fFlexShrink > 0.0f) {
                    delta = remaining *
                            (child->style.fFlexShrink * std::max(1.0f, sizes[i]) / weightSum);
                } else {
                    continue;
                }

                float minMain = isRow ? child->style.fMinW : child->style.fMinH;
                float maxMain = isRow ? child->style.fMaxW : child->style.fMaxH;
                if (child->style.fFlexShrink <= 0.0f) {
                    minMain = std::max(minMain, flex_base_main(child, isRow));
                }

                float candidate = sizes[i] + delta;
                float clamped   = s_clamp(std::max(0.0f, candidate), minMain, maxMain);
                sizes[i]        = clamped;

                if (std::fabs(clamped - candidate) > 0.01f) {
                    frozen[i]  = true;
                    anyClamped = true;
                }
            }

            if (!anyClamped) break;
        }

        float finalUsed = totalGaps;

        for (size_t i = 0; i < line.uCount; ++i) {
            finalUsed += sizes[i];
        }

        float freeSpace = std::max(0.0f, availableMain - finalUsed);
        float cursor    = 0.0f;
        float stepGap   = style.fGap;

        if (freeSpace > 0.0f) {
            if (style.eJustify == EJustify::Center) {
                cursor = freeSpace * 0.5f;
            } else if (style.eJustify == EJustify::End) {
                cursor = freeSpace;
            } else if (style.eJustify == EJustify::SpaceBetween && line.uCount > 1) {
                stepGap = style.fGap + freeSpace / static_cast<float>(line.uCount - 1);
            }
        }

        float lineCross  = style.bFlexWrap ? line.fMaxCross : availableCross;
        float lineExtent = 0.0f;
        if (isRow ? style.bScrollY : style.bScrollX) {
            lineCross = std::max(lineCross, line.fMaxCross);
        }

        for (size_t i = 0; i < line.uCount; ++i) {
            SElement* child     = flow[line.uStart + i];
            float     childMain = sizes[i];

            EAlign alignment =
                (child->style.eAlignSelf != EAlign::Auto) ? child->style.eAlignSelf : style.eAlign;
            bool isAutoCross = isRow ? (child->style.fHeight < 0.0f) : (child->style.fWidth < 0.0f);
            float childCross = isRow ? child->fMeasuredH : child->fMeasuredW;
            float minCross   = isRow ? child->style.fMinH : child->style.fMinW;
            float maxCross   = isRow ? child->style.fMaxH : child->style.fMaxW;

            if ((alignment == EAlign::Stretch && isAutoCross) ||
                (!isRow && childCross > lineCross && child->style.fWidth < 0.0f)) {
                childCross = s_clamp(lineCross, minCross, maxCross);
            }

            float crossOffset = crossCursor;
            if (alignment == EAlign::Center) {
                crossOffset += (lineCross - childCross) * 0.5f;
            } else if (alignment == EAlign::End) {
                crossOffset += (lineCross - childCross);
            }

            float childX = (isRow ? innerX + cursor : innerX + crossOffset) - scrollOffsetX;
            float childY = (isRow ? innerY + crossOffset : innerY + cursor) - scrollOffsetY;

            arrange(child, childX, childY, isRow ? childMain : childCross,
                    isRow ? childCross : childMain, viewportW, viewportH);

            cursor += (isRow ? child->bounds.w : child->bounds.h) + stepGap;
            lineExtent = cursor - stepGap;
        }

        maxContentMain = std::max(maxContentMain, lineExtent);
        crossCursor += lineCross + (lineIndex + 1 < lines.size() ? style.fGap : 0.0f);
    }

    element->fContentW = std::max(w, (isRow ? maxContentMain : crossCursor) + padW);
    element->fContentH = std::max(h, (isRow ? crossCursor : maxContentMain) + padH);

    for (SElement* child : absoluteChildren) {
        const SStyle& childStyle = child->style;
        float         refX       = childStyle.bFixedViewport ? 0.0f : x;
        float         refY       = childStyle.bFixedViewport ? 0.0f : y;
        float         refW       = childStyle.bFixedViewport ? viewportW : w;
        float         refH       = childStyle.bFixedViewport ? viewportH : h;

        float childW =
            childStyle.fWidth >= 0.0f
                ? childStyle.fWidth
                : ((childStyle.optLeft && childStyle.optRight)
                       ? std::max(0.0f, refW - *childStyle.optLeft - *childStyle.optRight)
                       : child->fMeasuredW);
        float childH =
            childStyle.fHeight >= 0.0f
                ? childStyle.fHeight
                : ((childStyle.optTop && childStyle.optBottom)
                       ? std::max(0.0f, refH - *childStyle.optTop - *childStyle.optBottom)
                       : child->fMeasuredH);

        childW = s_clamp(childW, childStyle.fMinW, childStyle.fMaxW);
        childH = s_clamp(childH, childStyle.fMinH, childStyle.fMaxH);

        float childX = 0.0f;
        float childY = 0.0f;

        if (childStyle.eAnchorPlacement != EAnchorPlacement::None) {
            constexpr float kViewportMargin = 8.0f;
            bool            placeAbove = (childStyle.eAnchorPlacement == EAnchorPlacement::Top);
            float           aboveY     = y - childH - childStyle.fAnchorGap;
            float           belowY     = y + h + childStyle.fAnchorGap;

            if (placeAbove && aboveY < kViewportMargin &&
                belowY + childH <= viewportH - kViewportMargin) {
                placeAbove = false;
            } else if (!placeAbove && belowY + childH > viewportH - kViewportMargin &&
                       aboveY >= kViewportMargin) {
                placeAbove = true;
            }

            childY = std::clamp(placeAbove ? aboveY : belowY, kViewportMargin,
                                std::max(kViewportMargin, viewportH - childH - kViewportMargin));
            childX = std::clamp(x + (w - childW) * 0.5f, kViewportMargin,
                                std::max(kViewportMargin, viewportW - childW - kViewportMargin));
        } else {
            childX =
                childStyle.optLeft
                    ? refX + *childStyle.optLeft
                    : (childStyle.optRight ? refX + refW - *childStyle.optRight - childW : refX);
            childY =
                childStyle.optTop
                    ? refY + *childStyle.optTop
                    : (childStyle.optBottom ? refY + refH - *childStyle.optBottom - childH : refY);
        }

        arrange(child, childX, childY, childW, childH, viewportW, viewportH);
    }
}
