#pragma once

#include <Core/Types.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

enum class EFlexDir : uint8_t {
    Row,
    Column,
};

enum class EAlign : uint8_t {
    Auto,
    Start,
    Center,
    End,
    Stretch,
};

enum class EJustify : uint8_t {
    Start,
    Center,
    End,
    SpaceBetween,
};

enum class EAnchorPlacement : uint8_t {
    None,
    Top,
    Bottom,
};

struct SStyle {
    EFlexDir             eDir             = EFlexDir::Column;
    EAlign               eAlign           = EAlign::Stretch;
    EAlign               eAlignSelf       = EAlign::Auto;
    EJustify             eJustify         = EJustify::Start;
    bool                 bFlexWrap        = false;
    float                fGap             = 0.0f;
    SEdges               padding          = {};
    float                fWidth           = -1.0f;
    float                fHeight          = -1.0f;
    float                fMinW            = 0.0f;
    float                fMaxW            = -1.0f;
    float                fMinH            = 0.0f;
    float                fMaxH            = -1.0f;
    float                fFlexGrow        = 0.0f;
    float                fFlexShrink      = 0.0f;
    bool                 bHasFlexShrink   = false;
    bool                 bAbsolute        = false;
    bool                 bFixedViewport   = false;
    EAnchorPlacement     eAnchorPlacement = EAnchorPlacement::None;
    float                fAnchorGap       = 6.0f;
    std::optional<float> optLeft;
    std::optional<float> optTop;
    std::optional<float> optRight;
    std::optional<float> optBottom;
    SColor               bgColor          = SColor::transparent();
    SColor               borderColor      = SColor::transparent();
    float                fBorderWidth     = 0.0f;
    SColor               ringColor        = SColor::transparent();
    float                fRingWidth       = 0.0f;
    float                fRingOffset      = 0.0f;
    float                fCornerRadii[4]  = {0.0f, 0.0f, 0.0f, 0.0f};
    float                fShadowBlur      = 0.0f;
    float                fShadowOffset[2] = {0.0f, 0.0f};
    float                fBackdropBlur    = 0.0f;
    bool                 bClip            = false;
    bool                 bScrollX         = false;
    bool                 bScrollY         = false;
    int32_t              iZLayer          = 0;
    ECursorShape         eCursor          = ECursorShape::Arrow;
    float                fOpacity         = 1.0f;
    float                fScale           = 1.0f;
    float                fTranslateX      = 0.0f;
    float                fTranslateY      = 0.0f;
};

/**
 * @brief Ephemeral UI node allocated per frame inside LArena.
 * @note Forms an intrusive singly-linked tree traversed by Layout, Prepaint, and Paint.
 */
struct SElement {
    uint64_t uId = 0;
    SStyle   style;
    SBox     bounds;
    float    fMeasuredW = 0.0f;
    float    fMeasuredH = 0.0f;
    float    fContentW  = 0.0f;
    float    fContentH  = 0.0f;
    float    fScrollX   = 0.0f;
    float    fScrollY   = 0.0f;
    bool     bHasScroll = false;

    std::string strText;
    float       fFontSize   = 16.0f;
    float       fLineHeight = 0.0f;
    float       fWrapWidth  = -1.0f;
    SColor      textColor   = SColor::hex(0xFAFAFA);
    EFontWeight eFontWeight = EFontWeight::Regular;

    uint32_t uImageTexId = 0;
    SColor   imageTint   = {1.0f, 1.0f, 1.0f, 1.0f};
    float    fImageUv[4] = {0.0f, 0.0f, 1.0f, 1.0f};

    bool bFocusable = false;

    std::function<void()>                   fnOnClick;
    std::function<void(bool)>               fnOnHover;
    std::function<void(float, float)>       fnOnScroll;
    std::function<bool(const SKeyEvent&)>   fnOnKey;
    std::function<void(uint32_t)>           fnOnChar;
    std::function<void(float, float, bool)> fnOnDrag;

    SElement* pFirstChild  = nullptr;
    SElement* pLastChild   = nullptr;
    SElement* pNextSibling = nullptr;

    /**
     * @brief Appends a child element to the end of this node's intrusive child list.
     * @param child Arena-allocated child element to link.
     */
    void append_child(SElement* child) noexcept;
};

/**
 * @brief Fluent declarative builder wrapping an arena-allocated SElement.
 * @note Lightweight non-owning handle; underlying storage lives in g_pFrameArena for the frame.
 */
class LDiv {
public:
    /**
     * @brief Wraps an arena-allocated element pointer.
     * @param element Underlying element node (may be null if arena allocation failed).
     */
    explicit LDiv(SElement* element) noexcept : m_pElement(element) {}

    LDiv& id(uint64_t elementId) noexcept { return m_pElement->uId = elementId, *this; }

    LDiv& id(std::string_view name) noexcept { return m_pElement->uId = fnv1a_hash(name), *this; }

    LDiv& flex() noexcept { return *this; }

    LDiv& flex_row() noexcept { return m_pElement->style.eDir = EFlexDir::Row, *this; }

    LDiv& flex_col() noexcept { return m_pElement->style.eDir = EFlexDir::Column, *this; }

    LDiv& flex_wrap(bool wrap = true) noexcept { return m_pElement->style.bFlexWrap = wrap, *this; }

    /**
     * @brief Sets the flex-grow weight for distributing positive remaining space.
     * @param grow Non-negative growth factor; also enables default shrinking unless overridden.
     */
    LDiv& flex_grow(float grow = 1.0f) noexcept {
        m_pElement->style.fFlexGrow = grow;
        if (grow > 0.0f && !m_pElement->style.bHasFlexShrink) m_pElement->style.fFlexShrink = 1.0f;
        return *this;
    }

    LDiv& flex_shrink(float shrink) noexcept {
        m_pElement->style.fFlexShrink    = shrink;
        m_pElement->style.bHasFlexShrink = true;
        return *this;
    }

    LDiv& align(EAlign alignment) noexcept { return m_pElement->style.eAlign = alignment, *this; }

    LDiv& align_center() noexcept { return m_pElement->style.eAlign = EAlign::Center, *this; }

    LDiv& align_self(EAlign alignment) noexcept {
        return m_pElement->style.eAlignSelf = alignment, *this;
    }

    LDiv& justify(EJustify distribution) noexcept {
        return m_pElement->style.eJustify = distribution, *this;
    }

    LDiv& justify_center() noexcept { return m_pElement->style.eJustify = EJustify::Center, *this; }

    LDiv& justify_between() noexcept {
        return m_pElement->style.eJustify = EJustify::SpaceBetween, *this;
    }

    LDiv& gap(float spacing) noexcept { return m_pElement->style.fGap = spacing, *this; }

    LDiv& p(float padding) noexcept {
        return m_pElement->style.padding = SEdges::all(padding), *this;
    }

    LDiv& px(float horizontal) noexcept {
        return m_pElement->style.padding.left = m_pElement->style.padding.right = horizontal, *this;
    }

    LDiv& py(float vertical) noexcept {
        return m_pElement->style.padding.top = m_pElement->style.padding.bottom = vertical, *this;
    }

    LDiv& w(float width) noexcept { return m_pElement->style.fWidth = width, *this; }

    LDiv& h(float height) noexcept { return m_pElement->style.fHeight = height, *this; }

    LDiv& min_w(float minWidth) noexcept { return m_pElement->style.fMinW = minWidth, *this; }

    LDiv& max_w(float maxWidth) noexcept { return m_pElement->style.fMaxW = maxWidth, *this; }

    LDiv& min_h(float minHeight) noexcept { return m_pElement->style.fMinH = minHeight, *this; }

    LDiv& max_h(float maxHeight) noexcept { return m_pElement->style.fMaxH = maxHeight, *this; }

    LDiv& absolute() noexcept { return m_pElement->style.bAbsolute = true, *this; }

    LDiv& fixed() noexcept {
        m_pElement->style.bAbsolute      = true;
        m_pElement->style.bFixedViewport = true;
        return *this;
    }

    /**
     * @brief Positions this element as a viewport-clamped popover anchored to its parent.
     * @param placement Preferred vertical side (auto-flips when near viewport edges).
     * @param anchorGap Clearance in logical pixels between parent and popover.
     */
    LDiv& anchor_popover(EAnchorPlacement placement = EAnchorPlacement::Top,
                         float            anchorGap = 6.0f) noexcept {
        m_pElement->style.bAbsolute        = true;
        m_pElement->style.eAnchorPlacement = placement;
        m_pElement->style.fAnchorGap       = anchorGap;
        return *this;
    }

    LDiv& left(float offset) noexcept { return m_pElement->style.optLeft = offset, *this; }

    LDiv& top(float offset) noexcept { return m_pElement->style.optTop = offset, *this; }

    LDiv& right(float offset) noexcept { return m_pElement->style.optRight = offset, *this; }

    LDiv& bottom(float offset) noexcept { return m_pElement->style.optBottom = offset, *this; }

    LDiv& bg(SColor fill) noexcept { return m_pElement->style.bgColor = fill, *this; }

    LDiv& rounded(float radius) noexcept {
        auto& radii = m_pElement->style.fCornerRadii;
        radii[0] = radii[1] = radii[2] = radii[3] = radius;
        return *this;
    }

    LDiv& border(float width, SColor borderColor) noexcept {
        m_pElement->style.fBorderWidth = width;
        m_pElement->style.borderColor  = borderColor;
        return *this;
    }

    /**
     * @brief Sets an outer concentric SDF focus ring separated from the border by @p offset.
     * @param width Ring stroke thickness in logical pixels.
     * @param color Ring stroke color.
     * @param offset Gap between the element's outer edge and the inner edge of the ring.
     */
    LDiv& focus_ring(float width, SColor color, float offset = 2.0f) noexcept {
        m_pElement->style.fRingWidth  = width;
        m_pElement->style.ringColor   = color;
        m_pElement->style.fRingOffset = offset;
        return *this;
    }

    LDiv& shadow(float blur, float offsetX = 0.0f, float offsetY = 6.0f) noexcept {
        m_pElement->style.fShadowBlur      = blur;
        m_pElement->style.fShadowOffset[0] = offsetX;
        m_pElement->style.fShadowOffset[1] = offsetY;
        return *this;
    }

    /**
     * @brief Applies a real GPU frosted-glass backdrop blur behind this element's rounded box.
     * @param radius Blur radius in logical pixels (0 disables backdrop blur).
     */
    LDiv& backdrop_blur(float radius) noexcept {
        m_pElement->style.fBackdropBlur = radius;
        return *this;
    }

    LDiv& clip(bool enabled = true) noexcept { return m_pElement->style.bClip = enabled, *this; }

    LDiv& overflow_scroll_y(bool enabled = true) noexcept {
        m_pElement->style.bScrollY = enabled;
        if (enabled) m_pElement->style.bClip = true;
        return *this;
    }

    LDiv& overflow_scroll_x(bool enabled = true) noexcept {
        m_pElement->style.bScrollX = enabled;
        if (enabled) m_pElement->style.bClip = true;
        return *this;
    }

    LDiv& scroll_offset(float x, float y) noexcept {
        m_pElement->fScrollX   = x;
        m_pElement->fScrollY   = y;
        m_pElement->bHasScroll = true;
        return *this;
    }

    /** @brief Elevates this subtree onto a higher compositing Z-layer and resets inherited clips.
     */
    LDiv& z_layer(int32_t layer) noexcept { return m_pElement->style.iZLayer = layer, *this; }

    LDiv& cursor(ECursorShape shape) noexcept { return m_pElement->style.eCursor = shape, *this; }

    LDiv& opacity(float alpha) noexcept { return m_pElement->style.fOpacity = alpha, *this; }

    LDiv& scale(float factor) noexcept { return m_pElement->style.fScale = factor, *this; }

    LDiv& translate(float x, float y) noexcept {
        m_pElement->style.fTranslateX = x;
        m_pElement->style.fTranslateY = y;
        return *this;
    }

    LDiv& focusable(bool enabled = true) noexcept {
        return m_pElement->bFocusable = enabled, *this;
    }

    LDiv& size(float fontSize) noexcept { return m_pElement->fFontSize = fontSize, *this; }

    LDiv& line_height(float multiplier) noexcept {
        return m_pElement->fLineHeight = multiplier, *this;
    }

    LDiv& color(SColor textColor) noexcept { return m_pElement->textColor = textColor, *this; }

    LDiv& weight(EFontWeight fontWeight) noexcept {
        return m_pElement->eFontWeight = fontWeight, *this;
    }

    LDiv& bold() noexcept { return m_pElement->eFontWeight = EFontWeight::Bold, *this; }

    LDiv& mono() noexcept { return m_pElement->eFontWeight = EFontWeight::Mono, *this; }

    LDiv& tint(SColor tintColor) noexcept { return m_pElement->imageTint = tintColor, *this; }

    LDiv& on_click(std::function<void()> callback) {
        return m_pElement->fnOnClick = std::move(callback), *this;
    }

    LDiv& on_hover(std::function<void(bool)> callback) {
        return m_pElement->fnOnHover = std::move(callback), *this;
    }

    LDiv& on_scroll(std::function<void(float, float)> callback) {
        return m_pElement->fnOnScroll = std::move(callback), *this;
    }

    LDiv& on_key(std::function<bool(const SKeyEvent&)> callback) {
        return m_pElement->fnOnKey = std::move(callback), *this;
    }

    LDiv& on_char(std::function<void(uint32_t)> callback) {
        return m_pElement->fnOnChar = std::move(callback), *this;
    }

    LDiv& on_drag(std::function<void(float, float, bool)> callback) {
        return m_pElement->fnOnDrag = std::move(callback), *this;
    }

    LDiv& child(LDiv childDiv) noexcept {
        if (m_pElement && childDiv.m_pElement) m_pElement->append_child(childDiv.m_pElement);
        return *this;
    }

    SElement* raw() const noexcept { return m_pElement; }

private:
    SElement* m_pElement = nullptr;
};

/**
 * @brief Allocates a new container element from g_pFrameArena.
 * @return Fluent builder wrapping the allocated element.
 */
LDiv div();

/**
 * @brief Allocates a text leaf element from g_pFrameArena.
 * @param content UTF-8 text string to display.
 * @return Fluent builder configured with non-shrinking text content.
 */
LDiv text(std::string content);

/**
 * @brief Allocates a textured image element from g_pFrameArena.
 * @param textureId Texture handle returned by LRenderer.
 * @param w Optional explicit width in logical pixels (negative keeps auto sizing).
 * @param h Optional explicit height in logical pixels (negative keeps auto sizing).
 * @return Fluent builder referencing the texture.
 */
LDiv image(uint32_t textureId, float w = -1.0f, float h = -1.0f);
