#include <Core/LArena.hpp>
#include <Layout/LElement.hpp>

#include <cstdio>

void SElement::append_child(SElement* child) noexcept {
    if (!child || child->pParent) return;
    for (auto* ancestor = this; ancestor; ancestor = ancestor->pParent) {
        if (ancestor == child) return;
    }

    child->pParent = this;
    if (!pFirstChild) {
        pFirstChild = pLastChild = child;
    } else {
        pLastChild->pNextSibling = child;
        pLastChild               = child;
    }
}

LDiv div() {
    if (!g_pFrameArena) {
        std::fprintf(stderr, "[Element] div() called with null g_pFrameArena\n");
        return LDiv(nullptr);
    }

    return LDiv(g_pFrameArena->allocate<SElement>());
}

LDiv text(std::string content) {
    LDiv element = div();

    if (element.raw()) {
        element.raw()->strText           = std::move(content);
        element.raw()->style.fFlexShrink = 0.0f;
    }

    return element;
}

LDiv image(uint32_t textureId, float w, float h) {
    LDiv element = div();

    if (element.raw()) {
        element.raw()->uImageTexId = textureId;
        if (w >= 0.0f) element.w(w);
        if (h >= 0.0f) element.h(h);
    }

    return element;
}
