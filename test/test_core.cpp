#undef NDEBUG // Keep test assertions active in Release builds.

#include <Core/LApp.hpp>
#include <Core/LArena.hpp>
#include <Core/Theme.hpp>
#include <Core/Types.hpp>
#include <Layout/LElement.hpp>
#include <Layout/LLayout.hpp>
#include <Renderer/LFont.hpp>
#include <Widgets/Badge.hpp>
#include <Widgets/Button.hpp>
#include <Widgets/Card.hpp>
#include <Widgets/Checkbox.hpp>
#include <Widgets/Label.hpp>
#include <Widgets/Modal.hpp>
#include <Widgets/ProgressBar.hpp>
#include <Widgets/ScrollView.hpp>
#include <Widgets/Select.hpp>
#include <Widgets/Separator.hpp>
#include <Widgets/Slider.hpp>
#include <Widgets/Switch.hpp>
#include <Widgets/Tabs.hpp>
#include <Widgets/TextInput.hpp>
#include <Widgets/Toggle.hpp>
#include <Widgets/Tooltip.hpp>
#include <Widgets/VirtualList.hpp>
#include <Window/LInput.hpp>
#include <Window/LWindow.hpp>

#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>

static bool near_eq(float lhs, float rhs) {
    return std::fabs(lhs - rhs) < 0.05f;
}

static void assert_no_sibling_overlap(const SElement* element) {
    if (!element) return;

    bool isRow  = (element->style.eDir == EFlexDir::Row);
    bool isWrap = element->style.bFlexWrap;

    std::vector<const SElement*> flow;

    for (const SElement* child = element->pFirstChild; child; child = child->pNextSibling) {
        if (!child->style.bAbsolute) flow.push_back(child);
        assert_no_sibling_overlap(child);
    }

    for (size_t i = 0; i + 1 < flow.size(); ++i) {
        const SBox& current = flow[i]->bounds;
        const SBox& next    = flow[i + 1]->bounds;

        if (!isRow) {
            assert(current.y + current.h <= next.y + 0.05f);
        } else if (!isWrap) {
            assert(current.x + current.w <= next.x + 0.05f);
        } else {
            bool sameLine = (current.x + current.w <= next.x + 0.05f);
            bool nextLine = (current.y + current.h <= next.y + 0.05f);
            assert(sameLine || nextLine);
        }
    }
}

static size_t count_elements(const SElement* element) {
    if (!element) return 0;

    size_t count = 1;

    for (const SElement* child = element->pFirstChild; child; child = child->pNextSibling) {
        count += count_elements(child);
    }

    return count;
}

static void paint_for_test(const SElement* element, SBox clip, bool hasClip, int32_t parentLayer,
                           SScene& scene) {
    if (!element) return;

    const SStyle& style = element->style;
    if (style.iZLayer > parentLayer) {
        hasClip = false;
        clip    = {};
    }

    int32_t zLayer        = (style.iZLayer > parentLayer) ? style.iZLayer : parentLayer;
    SBox    effectiveClip = hasClip ? clip : SBox{};

    if (style.bgColor.a > 0.0f || style.fBackdropBlur > 0.01f) {
        SQuadInstance quad   = {};
        quad.pos[0]          = element->bounds.x;
        quad.pos[1]          = element->bounds.y;
        quad.size[0]         = element->bounds.w;
        quad.size[1]         = element->bounds.h;
        quad.clip_rect[0]    = effectiveClip.x;
        quad.clip_rect[1]    = effectiveClip.y;
        quad.clip_rect[2]    = effectiveClip.w;
        quad.clip_rect[3]    = effectiveClip.h;
        quad.backdrop_alpha  = (style.fBackdropBlur > 0.01f) ? style.fOpacity : 0.0f;
        quad.backdrop_radius = style.fBackdropBlur;
        if (style.fBackdropBlur > 0.01f) {
            scene.push_blur_quad(quad, zLayer);
        } else {
            scene.push_quad(quad, zLayer);
        }
    }

    bool childHasClip = hasClip || style.bClip;
    SBox childClip    = hasClip ? clip : element->bounds;
    if (style.bClip) childClip = hasClip ? clip.intersect_strict(element->bounds) : element->bounds;

    for (const SElement* child = element->pFirstChild; child; child = child->pNextSibling) {
        if (childHasClip && childClip.empty() && child->style.iZLayer <= zLayer) continue;
        paint_for_test(child, childClip, childHasClip, zLayer, scene);
    }
}

static void bind_font_measurer(LLayout& layout, LFont& font) {
    if (!font.init()) return;

    layout.set_text_measurer([&](const std::string& text, float fontSize, float lineHeight,
                                 EFontWeight weight, float maxWidth, float& w, float& h) {
        font.measure(text, fontSize, w, h, weight, maxWidth, lineHeight);
    });
}

int main() {
    {
        int aliveCount = 0;

        struct STracker {
            int* pCount;
            explicit STracker(int* counter) : pCount(counter) { ++(*pCount); }
            ~STracker() { --(*pCount); }
        };

        LArena arena(64 * 1024);
        g_pFrameArena = &arena;
        auto*  first  = arena.allocate<STracker>(&aliveCount);
        auto*  second = arena.allocate<STracker>(&aliveCount);
        assert(first && second && aliveCount == 2);

        size_t used = arena.used();
        assert(!arena.allocate_bytes(SIZE_MAX));
        assert(!arena.allocate_bytes(1, 3));
        assert(arena.used() == used);

        arena.reset();
        assert(aliveCount == 0 && arena.used() == 0);
    }
    assert(!g_pFrameArena);

    LArena arena(1024 * 1024);
    g_pFrameArena = &arena;

    {
        LDiv parent = div();
        LDiv first  = div();
        LDiv last   = div();
        LDiv empty(nullptr);
        empty.id("absent").flex_grow().w(25).rounded(4).on_click([] {}).child(first);
        assert(!empty.raw());
        parent.child(first).child(last).child(first).child(last).child(parent);
        last.child(parent);
        assert(!last.raw()->pFirstChild);
        assert(parent.raw()->pFirstChild == first.raw() && first.raw()->pNextSibling == last.raw());
        assert(parent.raw()->pLastChild == last.raw() && !last.raw()->pNextSibling);
    }

    {
        SScene         scene;
        SQuadInstance  quad  = {};
        SGlyphInstance glyph = {};
        SImageInstance img   = {};

        scene.push_quad(quad, 0);
        scene.push_glyph(glyph, 0);
        scene.push_quad(quad, 100);
        scene.push_glyph(glyph, 100);
        scene.push_quad(quad, 0);
        scene.push_image(img, 1, 50);
        scene.push_quad(quad, 200);

        scene.finalize_batches();
        assert(scene.batches.size() == 7);
        assert(scene.batches[0].iZLayer == 0 && scene.batches[0].eKind == EBatchKind::Quad);
        assert(scene.batches[1].iZLayer == 0 && scene.batches[1].eKind == EBatchKind::Glyph);
        assert(scene.batches[2].iZLayer == 0 && scene.batches[2].eKind == EBatchKind::Quad);
        assert(scene.batches[3].iZLayer == 50 && scene.batches[3].eKind == EBatchKind::Image);
        assert(scene.batches[4].iZLayer == 100 && scene.batches[4].eKind == EBatchKind::Quad);
        assert(scene.batches[5].iZLayer == 100 && scene.batches[5].eKind == EBatchKind::Glyph);
        assert(scene.batches[6].iZLayer == 200 && scene.batches[6].eKind == EBatchKind::Quad);
    }

    {
        arena.reset();
        int  clippedClicks = 0;
        LDiv root          = div().flex_col().child(div().w(200.0f).h(100.0f).clip().child(
            div()
                .w(200.0f)
                .h(60.0f)
                .overflow_scroll_y()
                .scroll_offset(0.0f, 100.0f)
                .child(div().id("scrolled_out").h(50.0f).on_click([&]() { ++clippedClicks; }))));

        LApp app;
        app.layout().compute(root.raw(), 400.0f, 400.0f);
        app.prepaint(root.raw());

        app.input().on_mouse_move(10.0f, -20.0f);
        app.input().on_mouse_button(EMouseButton::Left, EKeyAction::Press);
        app.input().on_mouse_button(EMouseButton::Left, EKeyAction::Release);
        assert(clippedClicks == 0);

        SClipStack clipStack;
        int32_t    currentLayer = 0;
        {
            LClipScope  outerScope(clipStack, {10.0f, 10.0f, 100.0f, 100.0f});
            LLayerScope outerLayer(currentLayer, 50);
            assert(currentLayer == 50);
            {
                LClipScope overlay(clipStack, {}, true);
                assert(!clipStack.has_clip());
            }
            assert(near_eq(clipStack.current().w, 100.0f));
            {
                LClipScope  innerScope(clipStack, {50.0f, 50.0f, 100.0f, 100.0f});
                LLayerScope innerLayer(currentLayer, 100);
                assert(currentLayer == 100);

                SBox nested = clipStack.current();
                assert(near_eq(nested.x, 50.0f) && near_eq(nested.y, 50.0f));
                assert(near_eq(nested.w, 60.0f) && near_eq(nested.h, 60.0f));
                assert(nested.intersect_strict({200.0f, 200.0f, 40.0f, 40.0f}).empty());
            }
            assert(currentLayer == 50 && clipStack.rects.size() == 1);
        }
        assert(currentLayer == 0 && !clipStack.has_clip());
    }

    {
        arena.reset();
        LDiv root = div().flex_row().child(
            div()
                .flex_col()
                .flex_grow(1.0f)
                .p(20.0f)
                .gap(14.0f)
                .child(div()
                           .flex_row()
                           .flex_wrap()
                           .gap(10.0f)
                           .child(div().w(100.0f).h(38.0f).flex_shrink(0.0f))
                           .child(div().w(100.0f).h(38.0f).flex_shrink(0.0f))
                           .child(div().w(100.0f).h(38.0f).flex_shrink(0.0f)))
                .child(div().h(12.0f)));

        LLayout layout;
        layout.compute(root.raw(), 260.0f, 400.0f);

        SElement* column       = root.raw()->pFirstChild;
        SElement* buttonRow    = column->pFirstChild;
        SElement* progressBar  = buttonRow->pNextSibling;
        SElement* thirdButton  = buttonRow->pFirstChild->pNextSibling->pNextSibling;
        float     expectedRowH = 38.0f + 10.0f + 38.0f;

        assert(near_eq(buttonRow->bounds.h, expectedRowH));
        assert(near_eq(thirdButton->bounds.y, buttonRow->bounds.y + 48.0f));
        assert(progressBar->bounds.y >= thirdButton->bounds.y + thirdButton->bounds.h + 13.9f);
    }

    {
        arena.reset();
        bool isOpen = true;
        LDiv root =
            div().flex_col().w(200.0f).h(100.0f).child(div().w(120.0f).h(80.0f).clip().child(
                modal("reg_modal", isOpen, "Modal",
                      div().flex_col().child(
                          text("This is a long modal description sentence that must wrap "
                               "cleanly inside the 440px modal card without overflowing "
                               "horizontally.")
                              .size(15.0f)))));

        LFont   font;
        LLayout layout;
        bind_font_measurer(layout, font);
        layout.compute(root.raw(), 800.0f, 600.0f);

        SElement* clipBox     = root.raw()->pFirstChild;
        SElement* overlayRoot = clipBox->pFirstChild;
        SElement* backdrop    = overlayRoot->pFirstChild;
        SElement* card        = backdrop->pNextSibling;
        SElement* headerBlock = card->pFirstChild;
        SElement* divider     = headerBlock->pFirstChild->pNextSibling;
        SElement* modalBody   = headerBlock->pNextSibling;
        SElement* description = modalBody->pFirstChild;

        assert(backdrop->style.iZLayer == 100 && card->style.iZLayer == 101);
        assert(near_eq(backdrop->bounds.w, 800.0f) && near_eq(backdrop->bounds.h, 600.0f));
        assert(backdrop->style.fBackdropBlur > 0.0f);
        assert(near_eq(divider->bounds.h, 1.0f));
        assert(description->bounds.w <= 392.1f);
        assert(description->bounds.h > 25.0f);

        SScene scene;
        paint_for_test(root.raw(), {}, false, 0, scene);
        scene.finalize_batches();

        bool foundBackdrop = false;
        bool foundCard     = false;

        for (const SDrawBatch& batch : scene.batches) {
            if (batch.iZLayer == 100 && batch.eKind == EBatchKind::BlurQuad) {
                const SQuadInstance& quad = scene.quads[batch.uFirst];
                assert(near_eq(quad.clip_rect[2], 0.0f));
                assert(quad.backdrop_radius > 0.0f);
                foundBackdrop = true;
            }
            if (batch.iZLayer == 101 && batch.eKind == EBatchKind::Quad) {
                const SQuadInstance& quad = scene.quads[batch.uFirst];
                assert(near_eq(quad.clip_rect[2], 0.0f));
                foundCard = true;
            }
        }

        assert(foundBackdrop && foundCard);
    }

    {
        arena.reset();
        LDiv root = div()
                        .flex_col()
                        .gap(10.0f)
                        .child(div()
                                   .flex_row()
                                   .w(200.0f)
                                   .child(div().w(150.0f).h(20.0f).min_w(120.0f).flex_shrink(1.0f))
                                   .child(div().w(150.0f).h(20.0f).max_w(90.0f).flex_shrink(1.0f)))
                        .child(div()
                                   .flex_row()
                                   .w(200.0f)
                                   .h(80.0f)
                                   .align(EAlign::Start)
                                   .child(div().w(40.0f).h(20.0f).align_self(EAlign::End)))
                        .child(div().absolute().right(12.0f).bottom(16.0f).w(50.0f).h(30.0f));

        LLayout layout;
        layout.compute(root.raw(), 400.0f, 300.0f);

        SElement* shrinkRow  = root.raw()->pFirstChild;
        SElement* minClamped = shrinkRow->pFirstChild;
        SElement* maxClamped = minClamped->pNextSibling;
        assert(minClamped->bounds.w >= 119.9f);
        assert(maxClamped->bounds.w <= 90.1f);

        SElement* alignRow = shrinkRow->pNextSibling;
        SElement* endChild = alignRow->pFirstChild;
        assert(near_eq(endChild->bounds.y, alignRow->bounds.y + 60.0f));

        SElement* absoluteBox = alignRow->pNextSibling;
        assert(near_eq(absoluteBox->bounds.x, 400.0f - 12.0f - 50.0f));
        assert(near_eq(absoluteBox->bounds.y, 300.0f - 16.0f - 30.0f));
    }

    {
        arena.reset();
        LLayout layout;
        LDiv    horizontal = div().overflow_scroll_x().child(div().w(240.0f).h(10.0f));
        LDiv    vertical   = div().flex_row().overflow_scroll_y().child(div().w(10.0f).h(240.0f));
        layout.compute(horizontal.raw(), 100.0f, 100.0f);
        layout.compute(vertical.raw(), 100.0f, 100.0f);
        assert(near_eq(horizontal.raw()->fContentW, 240.0f));
        assert(near_eq(vertical.raw()->fContentH, 240.0f));
    }

    {
        size_t      pos        = 0;
        std::string utf8Sample = "Caf\xC3\xA9 \xCE\xA9";
        assert(decode_utf8(utf8Sample, pos) == 'C');
        assert(decode_utf8(utf8Sample, pos) == 'a');
        assert(decode_utf8(utf8Sample, pos) == 'f');
        assert(decode_utf8(utf8Sample, pos) == 0x00E9u);
        assert(decode_utf8(utf8Sample, pos) == ' ');
        assert(decode_utf8(utf8Sample, pos) == 0x03A9u);
        assert(encode_utf8(0x00E9u) == "\xC3\xA9");
        assert(encode_utf8(0xD800).empty() && encode_utf8(0xDFFF).empty());
        assert(utf8_prev_char("", 0) == 0);
        assert(utf8_prev_char("", 1) == 0);

        LFont font;
        assert(near_eq(font.measure_text(utf8Sample, 10.0f).fWidth, 36.0f));
        assert(font.hit_test_index(utf8Sample, 10.0f, 24.0f) == 5);
        assert(font.hit_test_index(utf8Sample, 10.0f, 36.0f) == utf8Sample.size());
        if (font.init()) {
            assert(g_pFont == &font);
            font.set_dpi_scale(2.0f);

            STextMetrics smallMetrics = font.measure_text(utf8Sample, 14.0f, EFontWeight::Regular);
            STextMetrics largeMetrics = font.measure_text(utf8Sample, 32.0f, EFontWeight::Bold);
            assert(smallMetrics.fWidth > 10.0f && largeMetrics.fWidth > smallMetrics.fWidth);

            STextMetrics tightMetrics =
                font.measure_text("Line 1\nLine 2", 15.0f, EFontWeight::Regular);
            STextMetrics looseMetrics =
                font.measure_text("Line 1\nLine 2", 15.0f, EFontWeight::Regular, -1.0f, 1.45f);
            assert(looseMetrics.fHeight > tightMetrics.fHeight);

            std::vector<SGlyphInstance> glyphs;
            font.layout_text_vec("Sharp\nLines", 10.3f, 20.7f, 15.0f, SColor::hex(0xFFFFFF), {},
                                 glyphs, EFontWeight::Regular, -1.0f, 1.45f);
            assert(!glyphs.empty());

            for (const SGlyphInstance& glyph : glyphs) {
                float physX = glyph.pos[0] * 2.0f;
                float physY = glyph.pos[1] * 2.0f;
                assert(near_eq(physX, std::round(physX)));
                assert(near_eq(physY, std::round(physY)));
            }

            std::string_view sample = "Hello World";
            assert(font.hit_test_index(sample, 20.0f, 0.0f) == 0);
            assert(font.hit_test_index(sample, 20.0f, 9999.0f) == sample.size());

            float caretAt5 = font.caret_x(sample, 20.0f, 5);
            assert(font.hit_test_index(sample, 20.0f, caretAt5) == 5);
            LRenderer renderer;
            renderer.resize(100, 100);
            assert(renderer.surface_width() == 0 && renderer.surface_height() == 0);
            assert(!font.sync_to_renderer(renderer));
#ifdef LACE_BACKEND_STUB
            LWindow window;
            assert(window.init({}) && renderer.init(window));
            LRenderer moved(std::move(renderer));
            assert(g_pRenderer == &moved);
            renderer = std::move(moved);
            assert(g_pRenderer == &renderer);
            assert(font.sync_to_renderer(renderer));
            assert(!font.sync_to_renderer(renderer));
            uint8_t pixels[4] = {};
            assert(renderer.upload_font_atlas_region(pixels, 2, 2, 1, 1, 1, 1));
            assert(!renderer.upload_font_atlas_region(pixels, 2, 2, 1, 1, 2, 1));
            assert(!renderer.upload_font_atlas_region(pixels, 2, 2, 0, 1, 1, UINT32_MAX));
            renderer.shutdown();
            renderer.resize(200, 200);
            assert(renderer.surface_width() == 0 && renderer.surface_height() == 0);
#endif
            assert(font.cached_glyph_count() > 0);
            assert(font.init() && font.cached_glyph_count() == 0);
        }
    }
    assert(g_pFont == nullptr);

    {
        LWindow window;
        window.set_cursor(ECursorShape::Arrow);
        uint32_t baseApplies = window.cursor_apply_count();
        window.set_cursor(ECursorShape::PointingHand);
        window.set_cursor(ECursorShape::PointingHand);
        window.set_cursor(ECursorShape::PointingHand);
        assert(window.active_cursor() == ECursorShape::PointingHand);
        assert(window.cursor_apply_count() == baseApplies + 1);

        LInput input;
        g_pInput = &input;
        input.attach(&window);

        float outerScroll = 0.0f;
        float innerScroll = 0.0f;
        int   btn1Clicks  = 0;
        int   btn2Clicks  = 0;
        bool  hovered     = false;

        SHitbox outerScrollBox     = {};
        outerScrollBox.uId         = 10;
        outerScrollBox.bounds      = {0, 0, 300, 300};
        outerScrollBox.iZOrder     = 1;
        outerScrollBox.bScrollable = true;
        outerScrollBox.fnOnScroll  = [&](float, float dy) { outerScroll += dy; };

        SHitbox innerScrollBox     = {};
        innerScrollBox.uId         = 11;
        innerScrollBox.bounds      = {20, 20, 100, 100};
        innerScrollBox.iZOrder     = 2;
        innerScrollBox.bScrollable = true;
        innerScrollBox.fnOnScroll  = [&](float, float dy) { innerScroll += dy; };

        SHitbox button1Box    = {};
        button1Box.uId        = 20;
        button1Box.bounds     = {10, 200, 80, 30};
        button1Box.iZOrder    = 3;
        button1Box.bFocusable = true;
        button1Box.eCursor    = ECursorShape::PointingHand;
        button1Box.fnOnClick  = [&]() { ++btn1Clicks; };
        button1Box.fnOnHover  = [&](bool inside) { hovered = inside; };

        SHitbox button2Box    = {};
        button2Box.uId        = 21;
        button2Box.bounds     = {100, 200, 80, 30};
        button2Box.iZOrder    = 4;
        button2Box.bFocusable = true;
        button2Box.fnOnClick  = [&]() { ++btn2Clicks; };

        input.register_hitbox(outerScrollBox);
        input.register_hitbox(innerScrollBox);
        input.register_hitbox(button1Box);
        input.register_hitbox(button2Box);

        input.on_mouse_move(50.0f, 50.0f);
        input.on_scroll(0.0f, -3.0f);
        assert(near_eq(innerScroll, -3.0f) && near_eq(outerScroll, 0.0f));

        uint32_t changesBefore = input.cursor_change_count();
        input.on_mouse_move(30.0f, 210.0f);
        input.on_mouse_move(32.0f, 212.0f);
        input.on_mouse_move(35.0f, 214.0f);
        assert(input.cursor_shape() == ECursorShape::PointingHand);
        assert(input.cursor_change_count() == changesBefore + 1);

        int redraws        = 0;
        window.m_fnOnDirty = [&]() { ++redraws; };
        input.on_mouse_button(EMouseButton::Left, EKeyAction::Press);
        assert(redraws == 1 && input.is_pressed(20));
        input.on_mouse_button(EMouseButton::Left, EKeyAction::Release);
        assert(redraws == 2 && !input.is_pressed(20));
        assert(btn1Clicks == 1 && input.is_focused(20) && !input.is_focus_visible(20));

        input.on_key({EKey::Tab, 0, EKeyAction::Press, EKeyMod::None});
        assert(input.focused_id() == 21 && input.is_focus_visible(21));
        input.on_key({EKey::Tab, 0, EKeyAction::Press, EKeyMod::Shift});
        assert(input.focused_id() == 20 && input.is_focus_visible(20));
        input.on_key({EKey::Enter, 0, EKeyAction::Press, EKeyMod::None});
        assert(btn1Clicks == 2 && btn2Clicks == 0);

        input.on_mouse_button(EMouseButton::Left, EKeyAction::Press);
        assert(hovered && input.is_pressed(20));
        SHitbox modalBackdrop = {};
        modalBackdrop.uId     = 99;
        modalBackdrop.bounds  = {0, 0, 400, 400};
        modalBackdrop.iZOrder = 5;
        modalBackdrop.iZLayer = 100;
        modalBackdrop.eCursor = ECursorShape::Arrow;
        input.register_hitbox(modalBackdrop);
        input.reconcile_hover();
        assert(!hovered && !input.is_pressed(20));
        input.on_mouse_button(EMouseButton::Left, EKeyAction::Release);
        assert(input.cursor_shape() == ECursorShape::Arrow);
        assert(input.focused_id() == 0);

        input.on_key({EKey::Tab, 0, EKeyAction::Press, EKeyMod::None});
        assert(input.focused_id() == 0);
        input.on_key({EKey::Enter, 0, EKeyAction::Press, EKeyMod::None});
        assert(btn1Clicks == 2 && btn2Clicks == 0);

        input.on_mouse_move(50.0f, 50.0f);
        input.on_scroll(0.0f, -5.0f);
        assert(near_eq(innerScroll, -3.0f) && near_eq(outerScroll, 0.0f));

        STextInputState editor;
        editor.insert_text("hello world foo");
        assert(editor.strValue == "hello world foo" && editor.uCaret == 15);
        editor.handle_key({EKey::Backspace, 0, EKeyAction::Press, EKeyMod::Ctrl}, input);
        assert(editor.strValue == "hello world ");
        editor.handle_key({EKey::Backspace, 0, EKeyAction::Press, EKeyMod::Ctrl}, input);
        assert(editor.strValue == "hello ");
        editor.handle_key({EKey::Left, 0, EKeyAction::Press, EKeyMod::Ctrl}, input);
        assert(editor.uCaret == 0);
        editor.handle_key({EKey::Delete, 0, EKeyAction::Press, EKeyMod::Ctrl}, input);
        assert(editor.strValue == " ");

        editor.strValue = "one two three";
        editor.select_word_at(5);
        assert(editor.selected_text() == "two");
        editor.handle_key({EKey::C, 0, EKeyAction::Press, EKeyMod::Ctrl}, input);
        assert(input.get_clipboard() == "two");
        editor.select_all();
        editor.handle_key({EKey::V, 0, EKeyAction::Press, EKeyMod::Ctrl}, input);
        assert(editor.strValue == "two");

        STextInputState replacement = {"abcdef", 2, 0};
        replacement.handle_char(0xD800);
        assert(replacement.selected_text() == "ab");
        replacement.insert_text(std::string_view(replacement.strValue).substr(2, 2));
        assert(replacement.strValue == "cdcdef" && replacement.uCaret == 2);

        STextInputState scrollInput;
        scrollInput.sync_scroll(200.0f, 500.0f, 500.0f);
        assert(near_eq(scrollInput.fScrollX, 303.0f));
        scrollInput.sync_scroll(200.0f, 450.0f, 450.0f);
        assert(near_eq(scrollInput.fScrollX, 253.0f));
        scrollInput.sync_scroll(200.0f, 150.0f, 150.0f);
        assert(near_eq(scrollInput.fScrollX, 0.0f));
        scrollInput.sync_scroll(200.0f, 500.0f, 500.0f);
        scrollInput.sync_scroll(200.0f, 500.0f, 200.0f);
        assert(scrollInput.fScrollX < 200.0f);

        SColor fadeIn = SColor::lerp(SColor::transparent(), SColor::hex(0xFFFFFF, 1.0f), 0.5f);
        assert(near_eq(fadeIn.r, 1.0f) && near_eq(fadeIn.g, 1.0f) && near_eq(fadeIn.b, 1.0f) &&
               near_eq(fadeIn.a, 0.5f));
        SColor fadeOut = SColor::lerp(SColor::hex(0xFFFFFF, 1.0f), SColor::transparent(), 0.5f);
        assert(near_eq(fadeOut.r, 1.0f) && near_eq(fadeOut.g, 1.0f) && near_eq(fadeOut.b, 1.0f) &&
               near_eq(fadeOut.a, 0.5f));

        g_pInput = nullptr;
    }

    {
        arena.reset();
        size_t rowsBuilt = 0;
        LDiv   list      = virtual_list(
            "test_vlist_10k", 10000, 32.0f, 320.0f,
            [&](size_t rowIndex) {
                ++rowsBuilt;
                return div()
                    .bg(SColor::hex(0x27272A))
                    .child(text("Row " + std::to_string(rowIndex)));
            },
            160000.0f);

        LLayout layout;
        layout.compute(list.raw(), 400.0f, 320.0f);
        assert(rowsBuilt <= 15);
        assert(count_elements(list.raw()) < 40);

        rowsBuilt = 0;
        auto row  = [&](size_t) {
            ++rowsBuilt;
            return div();
        };
        virtual_list("zero", 100, 0.0f, 30.0f, row);
        assert(rowsBuilt == 0);
        LDiv small = virtual_list("small", 100, 0.5f, 30.0f, row, 20.0f);
        assert(rowsBuilt == 60);
        layout.compute(small.raw(), 100.0f, 30.0f);
        const SElement* track = small.raw()->pLastChild;
        const SBox&     thumb = track->pFirstChild->bounds;
        assert(thumb.y + thumb.h <= track->bounds.y + track->bounds.h);
    }

    {
        LFont   font;
        LLayout layout;
        bind_font_measurer(layout, font);

        auto verify_showcase = [&](float windowW, float windowH) {
            arena.reset();

            const LTheme    theme      = LTheme::dark();
            int             activeTab  = 0;
            bool            isDark     = true;
            bool            isChecked  = true;
            float           opacityVal = 0.72f;
            STextInputState inputState = {"Lace WebGPU UI", 14, 14, 0.0f};
            static constexpr std::array<std::string_view, 3> kTabs = {
                "Controls", "Virtual List (10,000)", "Scroll & Media"};

            LDiv header =
                div()
                    .flex_row()
                    .flex_wrap()
                    .justify_between()
                    .align_center()
                    .gap(12.0f)
                    .min_h(48.0f)
                    .flex_shrink(0.0f)
                    .child(
                        div()
                            .flex_row()
                            .align_center()
                            .gap(12.0f)
                            .child(div().w(36.0f).h(36.0f))
                            .child(div()
                                       .flex_col()
                                       .gap(2.0f)
                                       .child(text("Lace UI Framework").bold().size(theme.fontXl))
                                       .child(text("C++20 • WebGPU (Dawn) • UTF-8 • Z-Layered SDF")
                                                  .mono()
                                                  .size(theme.fontSm))))
                    .child(div()
                               .flex_row()
                               .align_center()
                               .gap(12.0f)
                               .child(toggle("t_theme", "Dark", isDark))
                               .child(button("t_modal", "Open Modal", nullptr)));

            LDiv tabBar = tabs("t_tabs", kTabs, activeTab);

            LDiv controlsColumn =
                div()
                    .id("t_left")
                    .flex_col()
                    .flex_grow(1.0f)
                    .flex_shrink(1.0f)
                    .min_w(260.0f)
                    .min_h(0.0f)
                    .p(20.0f)
                    .gap(14.0f)
                    .overflow_scroll_y()
                    .child(text("Interactive Controls").bold().size(theme.fontLg))
                    .child(text_input("t_inp", inputState,
                                      {"Placeholder", 340.0f, 38.0f, theme.fontMd}))
                    .child(text("Echo: Lace WebGPU UI").size(theme.fontSm))
                    .child(div()
                               .flex_row()
                               .flex_wrap()
                               .gap(10.0f)
                               .child(button("b1", "Count: 0", nullptr))
                               .child(button("b2", "Reset", nullptr,
                                             {EButtonVariant::Secondary, EButtonSize::Md}))
                               .child(button("b3", "Expand Bar", nullptr,
                                             {EButtonVariant::Outline, EButtonSize::Md}))
                               .child(button("b4", "Disabled", nullptr,
                                             {EButtonVariant::Outline, EButtonSize::Md, true})))
                    .child(progress_bar("t_prg", 0.6f, 240.0f, 8.0f))
                    .child(div()
                               .flex_row()
                               .flex_wrap()
                               .align_center()
                               .gap(14.0f)
                               .child(checkbox("t_chk", "Snap grid", isChecked))
                               .child(slider("t_sld", opacityVal, 0.0f, 1.0f, 180.0f))
                               .child(text("Slider: 72%").mono().size(theme.fontSm)));

            LDiv listColumn =
                div()
                    .flex_col()
                    .w(380.0f)
                    .min_w(240.0f)
                    .min_h(0.0f)
                    .flex_shrink(1.0f)
                    .p(20.0f)
                    .gap(12.0f)
                    .clip()
                    .child(text("10,000-Row Virtual List").bold().size(theme.fontLg))
                    .child(virtual_list(
                        "t_vlist", 10000, 34.0f, -1.0f,
                        [&](size_t rowIndex) {
                            return div()
                                .flex_row()
                                .px(12.0f)
                                .align_center()
                                .justify_between()
                                .child(
                                    text("Row #" + std::to_string(rowIndex + 1)).mono().size(13.0f))
                                .child(text("READY").size(12.0f));
                        },
                        0.0f));

            LDiv body = div()
                            .flex_col()
                            .flex_grow(1.0f)
                            .flex_shrink(1.0f)
                            .min_h(0.0f)
                            .clip()
                            .gap(16.0f)
                            .child(div()
                                       .flex_row()
                                       .flex_grow(1.0f)
                                       .flex_shrink(1.0f)
                                       .min_h(0.0f)
                                       .gap(16.0f)
                                       .child(controlsColumn)
                                       .child(listColumn));

            LDiv root =
                div().flex_col().p(28.0f).gap(18.0f).child(header).child(tabBar).child(body);

            layout.compute(root.raw(), windowW, windowH);

            const SBox& headerBox = header.raw()->bounds;
            const SBox& tabsBox   = tabBar.raw()->bounds;
            const SBox& bodyBox   = body.raw()->bounds;

            std::fprintf(stderr,
                         "[Layout %.0fx%.0f] header=(%.1f, %.1f, %.1f, %.1f) "
                         "tabs=(%.1f, %.1f, %.1f, %.1f) body=(%.1f, %.1f, %.1f, %.1f)\n",
                         windowW, windowH, headerBox.x, headerBox.y, headerBox.w, headerBox.h,
                         tabsBox.x, tabsBox.y, tabsBox.w, tabsBox.h, bodyBox.x, bodyBox.y,
                         bodyBox.w, bodyBox.h);

            assert(headerBox.h >= 48.0f);
            assert(tabsBox.h >= 38.0f);
            assert(headerBox.y + headerBox.h <= tabsBox.y + 0.05f);
            assert(tabsBox.y + tabsBox.h <= bodyBox.y + 0.05f);
            assert(bodyBox.h > 100.0f);
            assert(bodyBox.y + bodyBox.h <= windowH + 0.05f);
            assert_no_sibling_overlap(root.raw());
        };

        verify_showcase(1280.0f, 720.0f);
        verify_showcase(900.0f, 600.0f);
    }

    {
        LFont   font;
        LLayout layout;
        bind_font_measurer(layout, font);

        auto check_long_text_row = [&](float windowW, float windowH, float expectedRightW) {
            arena.reset();

            std::string longText(400, 'a');
            for (size_t i = 15; i < longText.size(); i += 16)
                longText[i] = ' ';

            LDiv leftCol  = div()
                                .flex_col()
                                .flex_grow(1.0f)
                                .flex_shrink(1.0f)
                                .min_w(260.0f)
                                .p(24.0f)
                                .gap(12.0f)
                                .child(text("Value: " + longText).mono().size(12.0f));
            LDiv rightCol = div().flex_col().w(400.0f).min_w(250.0f).flex_shrink(1.0f).p(24.0f);
            LDiv root     = div().flex_row().p(28.0f).gap(16.0f).child(leftCol).child(rightCol);

            layout.compute(root.raw(), windowW, windowH);

            const SBox& leftBox  = leftCol.raw()->bounds;
            const SBox& rightBox = rightCol.raw()->bounds;
            const SBox& textBox  = leftCol.raw()->pFirstChild->bounds;

            assert(leftBox.x + leftBox.w <= rightBox.x + 0.05f);
            assert(rightBox.x + rightBox.w <= windowW - 28.0f + 0.05f);
            assert(near_eq(rightBox.w, expectedRightW));
            assert(textBox.w <= leftBox.w - 48.0f + 0.5f);
            assert(textBox.h > 30.0f);
        };

        check_long_text_row(1280.0f, 720.0f, 400.0f);
        check_long_text_row(640.0f, 480.0f, 308.0f);
    }

    {
        arena.reset();
        LFont   font;
        LLayout layout;
        bind_font_measurer(layout, font);

        LInput input;
        g_pInput = &input;

        uint64_t topRightId   = fnv1a_hash("tip_tr");
        uint64_t bottomLeftId = fnv1a_hash("tip_bl");

        SHitbox topRightHit = {};
        topRightHit.uId     = topRightId;
        topRightHit.bounds  = {1140.0f, 28.0f, 112.0f, 36.0f};
        input.register_hitbox(topRightHit);
        input.on_mouse_move(1160.0f, 40.0f);

        LDiv topRightWrap = tooltip("tip_tr", "Open confirmation dialog (Esc to close)",
                                    button("btn_tr", "Open Dialog", nullptr));
        LDiv topRightRoot = div().flex_col().w(1280.0f).h(720.0f).child(
            div().absolute().left(1140.0f).top(28.0f).child(topRightWrap));

        layout.compute(topRightRoot.raw(), 1280.0f, 720.0f);

        SElement* topRightTrigger = topRightWrap.raw()->pFirstChild;
        SElement* topRightTip     = topRightTrigger->pNextSibling;
        assert(topRightTip != nullptr);
        assert(topRightTip->bounds.y >=
               topRightTrigger->bounds.y + topRightTrigger->bounds.h + 7.9f);
        assert(topRightTip->bounds.x >= 7.9f);
        assert(topRightTip->bounds.x + topRightTip->bounds.w <= 1280.0f - 7.9f);
        assert(topRightTip->bounds.y + topRightTip->bounds.h <= 720.0f - 7.9f);

        arena.reset();
        input.clear_hitboxes();

        SHitbox bottomLeftHit = {};
        bottomLeftHit.uId     = bottomLeftId;
        bottomLeftHit.bounds  = {12.0f, 660.0f, 80.0f, 36.0f};
        input.register_hitbox(bottomLeftHit);
        input.on_mouse_move(30.0f, 670.0f);

        LDiv bottomLeftWrap = tooltip("tip_bl", "Bottom left action description",
                                      button("btn_bl", "Action", nullptr));
        LDiv bottomLeftRoot = div().flex_col().w(1280.0f).h(720.0f).child(
            div().absolute().left(12.0f).top(660.0f).child(bottomLeftWrap));

        layout.compute(bottomLeftRoot.raw(), 1280.0f, 720.0f);

        SElement* bottomLeftTrigger = bottomLeftWrap.raw()->pFirstChild;
        SElement* bottomLeftTip     = bottomLeftTrigger->pNextSibling;
        assert(bottomLeftTip != nullptr);
        assert(bottomLeftTip->bounds.y + bottomLeftTip->bounds.h <=
               bottomLeftTrigger->bounds.y - 7.9f);
        assert(bottomLeftTip->bounds.x >= 7.9f);
        assert(bottomLeftTip->bounds.x + bottomLeftTip->bounds.w <= 1280.0f - 7.9f);

        input.on_mouse_leave();
        input.reconcile_hover();
        assert(input.hovered_id() == 0);
        assert(input.cursor_shape() == ECursorShape::Arrow);

        LApp appZoom;
        appZoom.input().on_mouse_move(80.0f, 40.0f);
        appZoom.set_zoom(2.0f);
        assert(near_eq(appZoom.input().mouse_x(), 40.0f));
        assert(near_eq(appZoom.input().mouse_y(), 20.0f));
        appZoom.reset_zoom();
        assert(near_eq(appZoom.zoom(), 1.0f));
        appZoom.zoom_in();
        assert(near_eq(appZoom.zoom(), 1.1f));
        appZoom.zoom_out();
        assert(near_eq(appZoom.zoom(), 1.0f));
        appZoom.set_zoom(5.0f);
        assert(near_eq(appZoom.zoom(), 2.5f));
        appZoom.set_zoom(0.1f);
        assert(near_eq(appZoom.zoom(), 0.5f));
        appZoom.reset_zoom();
        assert(near_eq(appZoom.zoom(), 1.0f));

        g_pInput = nullptr;
    }

    {
        arena.reset();
        LApp    app;
        LInput& input = app.input();
        g_pInput      = &input;

        STextInputState secret;
        secret.insert_text("topsecret");
        secret.select_all();
        input.set_clipboard("initial");
        secret.handle_key({EKey::C, 0, EKeyAction::Press, EKeyMod::Ctrl}, input, true);
        assert(input.get_clipboard() == "initial");

        STextInputState blinkInput = {"hello", 5, 5, 0.0f};
        blinkInput.reset_blink(10.0);
        assert(blinkInput.is_caret_visible(10.0));
        assert(blinkInput.is_caret_visible(10.50));
        assert(!blinkInput.is_caret_visible(10.55));
        assert(blinkInput.is_caret_visible(11.10));
        assert(blinkInput.next_blink_delay(10.10) > 0.40 &&
               blinkInput.next_blink_delay(10.10) < 0.45);
        blinkInput.select_all();
        assert(!blinkInput.is_caret_visible(10.0));
        assert(blinkInput.next_blink_delay(10.0) < 0.0);

        static constexpr std::array<std::string_view, 3> kSelectItems = {"Alpha", "Beta", "Gamma"};
        SSelectState                                     selectState  = {0, true};
        bool                                             switchOn     = true;
        bool                                             dialogOpen   = true;
        int                                              selectedOut  = -1;

        LDiv root =
            div()
                .flex_col()
                .w(900.0f)
                .h(600.0f)
                .p(20.0f)
                .gap(12.0f)
                .child(card()
                           .child(card_header()
                                      .child(card_title("Sample Card"))
                                      .child(card_description("Card description")))
                           .child(separator())
                           .child(card_content()
                                      .child(label("Heading", ETextVariant::Heading))
                                      .child(badge("Outline", EBadgeVariant::Outline))
                                      .child(progress_bar("p_test", 0.5f, 200.0f))
                                      .child(toggle_switch("sw_test", "Active", switchOn))
                                      .child(select_dropdown("sel_test", kSelectItems, selectState,
                                                             [&](int idx) { selectedOut = idx; })))
                           .child(card_footer().child(
                               button("bg_btn", "Background", nullptr,
                                      {EButtonVariant::Ghost, EButtonSize::Sm}))))
                .child(dialog(
                    "dlg_test", dialogOpen, "Confirm", "Dialog description",
                    label("Body text", ETextVariant::Default),
                    card_footer().child(button("dlg_ok", "OK", nullptr,
                                               {EButtonVariant::Default, EButtonSize::Md}))));

        app.layout().compute(root.raw(), 900.0f, 600.0f);
        app.prepaint(root.raw());

        const SHitbox* backdropHit = input.find_by_id(fnv1a_hash("sel_test") ^ 0x5EBDu);
        assert(backdropHit && backdropHit->iZLayer == 140);
        assert(near_eq(backdropHit->bounds.w, 900.0f) && near_eq(backdropHit->bounds.h, 600.0f));

        uint64_t       betaId  = fnv1a_hash("sel_test") ^ (2ULL * 0x9E3779B97F4A7C15ULL);
        const SHitbox* betaHit = input.find_by_id(betaId);
        assert(betaHit && betaHit->iZLayer == 150);
        input.on_mouse_move(betaHit->bounds.x + 10.0f, betaHit->bounds.y + 10.0f);
        input.on_mouse_button(EMouseButton::Left, EKeyAction::Press);
        input.on_mouse_button(EMouseButton::Left, EKeyAction::Release);
        assert(selectState.iSelected == 1 && !selectState.bOpen && selectedOut == 1);

        arena.reset();
        LDiv modalRoot =
            div()
                .flex_col()
                .w(900.0f)
                .h(600.0f)
                .child(button("page_btn", "Page", nullptr))
                .child(dialog("trap_dlg", dialogOpen, "Trap",
                              "A multi-line dialog description that must stay strictly above the "
                              "header divider without overlapping it.",
                              label("Content"),
                              card_footer().child(button("trap_ok", "OK", nullptr))));
        bind_font_measurer(app.layout(), app.font());
        app.layout().compute(modalRoot.raw(), 900.0f, 600.0f);
        assert_no_sibling_overlap(modalRoot.raw()->pFirstChild->pNextSibling);
        app.prepaint(modalRoot.raw());

        uint64_t pageBtnId = fnv1a_hash("page_btn");
        for (int i = 0; i < 6; ++i) {
            input.on_key({EKey::Tab, 0, EKeyAction::Press, EKeyMod::None});
            assert(input.focused_id() != pageBtnId);
        }

        SScene blurScene;
        blurScene.push_quad({}, 0);
        blurScene.push_quad({}, 101);
        SQuadInstance blurQuad   = {};
        blurQuad.backdrop_alpha  = 1.0f;
        blurQuad.backdrop_radius = 10.0f;
        blurScene.push_blur_quad(blurQuad, 100);
        blurScene.finalize_batches();
        assert(blurScene.has_backdrop_blur());
        assert(blurScene.batches.size() == 3);
        assert(blurScene.batches[0].eKind == EBatchKind::Quad && blurScene.batches[0].iZLayer == 0);
        assert(blurScene.batches[1].eKind == EBatchKind::BlurQuad &&
               blurScene.batches[1].iZLayer == 100);
        assert(blurScene.batches[2].eKind == EBatchKind::Quad &&
               blurScene.batches[2].iZLayer == 101);

        g_pInput = nullptr;
    }

    {
        LArena defaultArena;
        g_pFrameArena = &defaultArena;

        LDiv root = div().flex_col();
        for (int i = 0; i < 2500; ++i) {
            LDiv item = div().h(20.0f).child(text("Item " + std::to_string(i)));
            assert(item.raw() != nullptr);
            root.child(item);
        }
        assert(count_elements(root.raw()) == 5001);
        size_t grownCapacity = defaultArena.capacity();
        assert(grownCapacity > 1024 * 1024);

        defaultArena.reset();
        assert(defaultArena.used() == 0);

        LDiv secondFrame = div().flex_col();
        for (int i = 0; i < 2500; ++i) {
            LDiv item = div().h(20.0f).child(text("Item " + std::to_string(i)));
            assert(item.raw() != nullptr);
            secondFrame.child(item);
        }
        assert(defaultArena.capacity() == grownCapacity);

        defaultArena.reset();
        g_pFrameArena = &arena;
    }

    {
        arena.reset();
        LApp app;
        int  clicks = 0;

        LDiv root = div().w(400.0f).h(300.0f).child(div().translate(80.0f, 40.0f).child(
            div()
                .id("moved_btn")
                .w(60.0f)
                .h(30.0f)
                .translate(20.0f, 10.0f)
                .on_click([&]() { ++clicks; })));

        app.layout().compute(root.raw(), 400.0f, 300.0f);
        app.prepaint(root.raw());

        app.input().on_mouse_move(15.0f, 15.0f);
        app.input().on_mouse_button(EMouseButton::Left, EKeyAction::Press);
        app.input().on_mouse_button(EMouseButton::Left, EKeyAction::Release);
        assert(clicks == 0);

        app.input().on_mouse_move(115.0f, 65.0f);
        app.input().on_mouse_button(EMouseButton::Left, EKeyAction::Press);
        app.input().on_mouse_button(EMouseButton::Left, EKeyAction::Release);
        assert(clicks == 1);
    }

    {
        arena.reset();
        LApp  app;
        int   pageClicks  = 0;
        int   modalClicks = 0;
        float pageScroll  = 0.0f;
        float modalScroll = 0.0f;
        bool  dialogOpen  = true;

        LDiv root =
            div()
                .w(800.0f)
                .h(600.0f)
                .child(div()
                           .id("page_scroll")
                           .w(800.0f)
                           .h(600.0f)
                           .overflow_scroll_y()
                           .on_scroll([&](float, float dy) { pageScroll += dy; })
                           .child(button("page_action", "Behind", [&]() { ++pageClicks; })))
                .child(dialog(
                    "blocking_dlg", dialogOpen, "Blocking Dialog", "",
                    div()
                        .id("modal_scroll")
                        .h(120.0f)
                        .overflow_scroll_y()
                        .on_scroll([&](float, float dy) { modalScroll += dy; })
                        .child(div().h(300.0f)),
                    card_footer().child(button("modal_ok", "OK", [&]() { ++modalClicks; }))));

        app.layout().compute(root.raw(), 800.0f, 600.0f);
        app.input().set_focus(fnv1a_hash("page_action"));
        app.prepaint(root.raw());

        app.input().on_key({EKey::Enter, 0, EKeyAction::Press, EKeyMod::None});
        assert(pageClicks == 0 && modalClicks == 0);

        app.input().on_mouse_move(10.0f, 10.0f);
        app.input().on_scroll(0.0f, -4.0f);
        assert(near_eq(pageScroll, 0.0f));

        const SHitbox* modalScrollHit = app.input().find_by_id(fnv1a_hash("modal_scroll"));
        assert(modalScrollHit != nullptr);
        app.input().on_mouse_move(modalScrollHit->bounds.x + 10.0f,
                                  modalScrollHit->bounds.y + 10.0f);
        app.input().on_scroll(0.0f, -2.0f);
        assert(near_eq(modalScroll, -2.0f) && near_eq(pageScroll, 0.0f));

        app.input().on_key({EKey::Tab, 0, EKeyAction::Press, EKeyMod::None});
        assert(app.input().focused_id() == fnv1a_hash("modal_ok"));
        app.input().on_key({EKey::Enter, 0, EKeyAction::Press, EKeyMod::None});
        assert(modalClicks == 1 && pageClicks == 0);
    }

    arena.reset();
    g_pFrameArena = nullptr;
    std::fprintf(
        stderr,
        "[Test] All regression + production assertions passed (Arena, Z-Layer, Clip, "
        "FlexWrap Height, Modal Isolation, DPI Font Snapping, Cursor Dedup, VirtualList, "
        "Showcase Non-Overlap, Long-Text Flex Containment, Tooltip Viewport Flip/Clamp).\n");
    return 0;
}
