#undef NDEBUG // Keep test assertions active in Release builds.

#include <Core/LApp.hpp>
#include <Core/LArena.hpp>
#include <Widgets/Button.hpp>
#include <Widgets/Card.hpp>
#include <Widgets/Checkbox.hpp>
#include <Widgets/Label.hpp>
#include <Widgets/Modal.hpp>
#include <Widgets/ProgressBar.hpp>
#include <Widgets/ScrollView.hpp>
#include <Widgets/Select.hpp>
#include <Widgets/Slider.hpp>
#include <Widgets/Switch.hpp>
#include <Widgets/Tabs.hpp>
#include <Widgets/TextInput.hpp>
#include <Widgets/Toggle.hpp>

#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>

namespace {

bool near_eq(float lhs, float rhs) {
    return std::fabs(lhs - rhs) < 0.05f;
}

void click_at(LInput& input, float x, float y) {
    input.on_mouse_move(x, y);
    input.on_mouse_button(EMouseButton::Left, EKeyAction::Press);
    input.on_mouse_button(EMouseButton::Left, EKeyAction::Release);
}

void click_id(LInput& input, uint64_t id) {
    const SHitbox* hit = input.find_by_id(id);
    assert(hit != nullptr);
    click_at(input, hit->bounds.x + hit->bounds.w * 0.5f, hit->bounds.y + hit->bounds.h * 0.5f);
}

} // namespace

int main() {
    LArena arena;
    LApp   app;
    g_pFrameArena = &arena;
    g_pInput      = &app.input();

    {
        arena.reset();
        int clicks         = 0;
        int disabledClicks = 0;

        LDiv root =
            div()
                .flex_col()
                .gap(8.0f)
                .w(400.0f)
                .h(200.0f)
                .child(button("btn_ok", "Submit", [&]() { ++clicks; }))
                .child(button("btn_off", "Disabled", [&]() { ++disabledClicks; },
                              {EButtonVariant::Default, EButtonSize::Md, true}));

        app.layout().compute(root.raw(), 400.0f, 200.0f);
        app.prepaint(root.raw());

        click_id(app.input(), fnv1a_hash("btn_ok"));
        assert(clicks == 1);
        assert(app.input().is_focused(fnv1a_hash("btn_ok")));

        app.input().on_key({EKey::Space, 0, EKeyAction::Press, EKeyMod::None});
        app.input().on_key({EKey::Enter, 0, EKeyAction::Press, EKeyMod::None});
        assert(clicks == 3);

        assert(app.input().find_by_id(fnv1a_hash("btn_off")) == nullptr);
        assert(disabledClicks == 0);
    }

    {
        arena.reset();
        bool checked        = false;
        bool lastChecked    = false;
        bool switchOn       = false;
        bool lastSwitch     = false;
        bool toggleOn       = false;
        bool disabledSwitch = false;

        LDiv root =
            div()
                .flex_col()
                .gap(8.0f)
                .w(400.0f)
                .h(240.0f)
                .child(checkbox("chk", "Accept", checked, [&](bool v) { lastChecked = v; }))
                .child(toggle_switch("sw", "Alerts", switchOn, [&](bool v) { lastSwitch = v; }))
                .child(toggle("tog", "Dark", toggleOn))
                .child(toggle_switch("sw_off", "Locked", disabledSwitch, nullptr, true));

        app.layout().compute(root.raw(), 400.0f, 240.0f);
        app.prepaint(root.raw());

        click_id(app.input(), fnv1a_hash("chk"));
        assert(checked && lastChecked);

        click_id(app.input(), fnv1a_hash("sw"));
        assert(switchOn && lastSwitch);

        click_id(app.input(), fnv1a_hash("tog"));
        assert(toggleOn);

        assert(app.input().find_by_id(fnv1a_hash("sw_off")) == nullptr);
        assert(!disabledSwitch);
    }

    {
        arena.reset();
        float value         = 20.0f;
        float reported      = -1.0f;
        float disabledValue = 50.0f;

        LDiv root =
            div()
                .flex_col()
                .gap(8.0f)
                .w(400.0f)
                .h(200.0f)
                .child(slider("vol", value, 0.0f, 100.0f, 200.0f, [&](float v) { reported = v; },
                              10.0f))
                .child(slider("vol_off", disabledValue, 0.0f, 100.0f, 200.0f, nullptr, 10.0f,
                              true));

        app.layout().compute(root.raw(), 400.0f, 200.0f);
        app.prepaint(root.raw());

        const SHitbox* hit = app.input().find_by_id(fnv1a_hash("vol"));
        assert(hit != nullptr);

        app.input().on_mouse_move(hit->bounds.x + hit->bounds.w * 0.74f, hit->bounds.y + 12.0f);
        app.input().on_mouse_button(EMouseButton::Left, EKeyAction::Press);
        assert(near_eq(value, 70.0f) && near_eq(reported, 70.0f));

        app.input().on_mouse_move(hit->bounds.x + hit->bounds.w + 50.0f, hit->bounds.y + 12.0f);
        assert(near_eq(value, 100.0f));

        app.input().on_mouse_move(hit->bounds.x - 50.0f, hit->bounds.y + 12.0f);
        assert(near_eq(value, 0.0f));
        app.input().on_mouse_button(EMouseButton::Left, EKeyAction::Release);

        assert(app.input().find_by_id(fnv1a_hash("vol_off")) == nullptr);
        assert(near_eq(disabledValue, 50.0f));

        LDiv reversed = slider("rev", value, 100.0f, 0.0f, 200.0f);
        app.layout().compute(reversed.raw(), 200.0f, 24.0f);
        app.prepaint(reversed.raw());
        click_at(app.input(), 50.0f, 12.0f);
        assert(near_eq(value, 25.0f));
    }

    {
        arena.reset();
        static constexpr std::array<std::string_view, 3> kLabels = {"One", "Two", "Three"};
        int                                              active  = 0;

        LDiv root = div().w(400.0f).h(120.0f).child(tabs("nav", kLabels, active));
        app.layout().compute(root.raw(), 400.0f, 120.0f);
        app.prepaint(root.raw());

        uint64_t thirdTabId = fnv1a_hash("nav") ^ (3ULL * 0x9E3779B97F4A7C15ULL);
        click_id(app.input(), thirdTabId);
        assert(active == 2);
    }

    {
        arena.reset();
        STextInputState plainState;
        STextInputState secretState = {"topsecret", 9, 9, 0.0f};
        STextInputState lockedState = {"fixed", 5, 5, 0.0f};

        LDiv root =
            div()
                .flex_col()
                .gap(8.0f)
                .w(400.0f)
                .h(240.0f)
                .child(text_input("plain_inp", plainState))
                .child(text_input("pass_inp", secretState, {"", 240.0f, 36.0f, 14.0f, true, false}))
                .child(
                    text_input("lock_inp", lockedState, {"", 240.0f, 36.0f, 14.0f, false, true}));

        app.layout().compute(root.raw(), 400.0f, 240.0f);
        app.prepaint(root.raw());

        click_id(app.input(), fnv1a_hash("plain_inp"));
        assert(app.input().is_focused(fnv1a_hash("plain_inp")));
        app.input().on_char('H');
        app.input().on_char('i');
        app.input().on_char('!');
        app.input().on_key({EKey::Backspace, 0, EKeyAction::Press, EKeyMod::None});
        assert(plainState.strValue == "Hi");

        app.input().on_key({EKey::A, 0, EKeyAction::Press, EKeyMod::Ctrl});
        app.input().on_key({EKey::C, 0, EKeyAction::Press, EKeyMod::Ctrl});
        assert(app.input().get_clipboard() == "Hi");

        app.input().set_clipboard("sentinel");
        click_id(app.input(), fnv1a_hash("pass_inp"));
        app.input().on_key({EKey::A, 0, EKeyAction::Press, EKeyMod::Ctrl});
        app.input().on_key({EKey::C, 0, EKeyAction::Press, EKeyMod::Ctrl});
        assert(app.input().get_clipboard() == "sentinel");

        assert(app.input().find_by_id(fnv1a_hash("lock_inp")) == nullptr);
        assert(lockedState.strValue == "fixed");
    }

    {
        arena.reset();
        bool isOpen = true;
        LDiv root   = div().w(800.0f).h(600.0f).child(dialog("dlg", isOpen, "Title", "Desc",
                                                             label("Body"), card_footer()));

        app.layout().compute(root.raw(), 800.0f, 600.0f);
        app.prepaint(root.raw());

        click_id(app.input(), fnv1a_hash("dlg") ^ 0xC48Du);
        assert(isOpen);

        click_at(app.input(), 5.0f, 5.0f);
        assert(!isOpen);

        LDiv body   = div().flex_grow();
        LDiv closed = div().gap(16.0f).child(body).child(modal("dlg", isOpen, "Title", div()));
        app.layout().compute(closed.raw(), 100.0f, 100.0f);
        assert(near_eq(body.raw()->bounds.h, 100.0f));
    }

    {
        arena.reset();
        g_pApp = &app;

        constexpr std::array<std::string_view, 2> items = {"A", "B"};
        SSelectState                              state = {0, true};
        bool                                      open  = true;

        auto render = [&]() {
            arena.reset();
            LDiv root =
                div()
                    .child(select_dropdown("menu", items, state))
                    .child(modal("overlay", open, "Title", button("action", "OK", nullptr)));
            app.layout().compute(root.raw(), 800.0f, 600.0f);
            app.prepaint(root.raw());
        };
        render();
        app.input().on_key({EKey::Escape, 0, EKeyAction::Press});
        assert(!state.bOpen && open);
        render();
        app.input().on_key({EKey::Tab, 0, EKeyAction::Press});
        assert(app.input().is_focused(fnv1a_hash("action")));
        app.input().on_key({EKey::Escape, 0, EKeyAction::Press});
        assert(!open);
        render();
        assert(!app.input().find_by_id(fnv1a_hash("action")));
        g_pApp = nullptr;
    }

    {
        arena.reset();
        uint64_t      scrollId = fnv1a_hash("sv_test");
        SScrollState& state    = app.scroll_state(scrollId);
        state.fViewH           = 120.0f;
        state.fContentH        = 400.0f;

        LDiv root = div().w(300.0f).h(120.0f).child(
            scroll_view("sv_test", 120.0f, div().flex_col().h(400.0f)));

        app.layout().compute(root.raw(), 300.0f, 120.0f);
        app.prepaint(root.raw());

        const SHitbox* hit = app.input().find_by_id(scrollId);
        assert(hit != nullptr);
        app.input().on_mouse_move(hit->bounds.x + 20.0f, hit->bounds.y + 20.0f);
        app.input().on_scroll(0.0f, -2.0f);
        assert(state.fTargetY > 0.0f && state.fTargetY <= 280.0f);

        app.input().on_scroll(0.0f, -100.0f);
        assert(near_eq(state.fTargetY, 280.0f));
    }

    g_pInput      = nullptr;
    g_pFrameArena = nullptr;
    arena.reset();
    std::fprintf(stderr, "[Test] All widget interaction assertions passed (Button, Checkbox, "
                         "Switch, Toggle, Slider, Tabs, TextInput, Modal, ScrollView).\n");
    return 0;
}
