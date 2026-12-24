#include <Core/LApp.hpp>
#include <Widgets/TextInput.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>

namespace {

constexpr std::string_view kMaskBullet      = "\xE2\x80\xA2";
constexpr double           kBlinkHalfPeriod = 0.53;

const LTheme& active_theme() {
    static const LTheme s_kFallback = LTheme::dark();
    return g_pApp ? g_pApp->theme() : s_kFallback;
}

SColor animate_color(uint64_t id, SColor target, float durationSec = 0.14f) {
    return g_pApp ? g_pApp->animate_color(id, target, durationSec, EEasing::EaseOut) : target;
}

int char_class(unsigned char ch) noexcept {
    if (std::isspace(ch)) return 0;
    if (std::isalnum(ch) || ch == '_' || ch >= 0x80) return 1;
    return 2;
}

size_t word_prev(std::string_view text, size_t byteIndex) {
    size_t cursor = std::min(byteIndex, text.size());

    while (cursor > 0 &&
           char_class(static_cast<unsigned char>(text[utf8_prev_char(text, cursor)])) == 0) {
        cursor = utf8_prev_char(text, cursor);
    }

    if (cursor == 0) return 0;

    int targetClass = char_class(static_cast<unsigned char>(text[utf8_prev_char(text, cursor)]));

    while (cursor > 0 && char_class(static_cast<unsigned char>(
                             text[utf8_prev_char(text, cursor)])) == targetClass) {
        cursor = utf8_prev_char(text, cursor);
    }

    return cursor;
}

size_t word_next(std::string_view text, size_t byteIndex) {
    size_t cursor = std::min(byteIndex, text.size());

    while (cursor < text.size() && char_class(static_cast<unsigned char>(text[cursor])) == 0) {
        cursor = utf8_next_char(text, cursor);
    }

    if (cursor >= text.size()) return text.size();

    int targetClass = char_class(static_cast<unsigned char>(text[cursor]));

    while (cursor < text.size() &&
           char_class(static_cast<unsigned char>(text[cursor])) == targetClass) {
        cursor = utf8_next_char(text, cursor);
    }

    return cursor;
}

std::string build_masked_string(std::string_view raw) {
    std::string masked;
    size_t      pos = 0;

    while (pos < raw.size()) {
        pos = utf8_next_char(raw, pos);
        masked.append(kMaskBullet);
    }

    return masked;
}

size_t raw_byte_to_masked_byte(std::string_view raw, size_t rawByte) noexcept {
    size_t clamped    = std::min(rawByte, raw.size());
    size_t pos        = 0;
    size_t codepoints = 0;

    while (pos < clamped) {
        pos = utf8_next_char(raw, pos);
        ++codepoints;
    }

    return codepoints * kMaskBullet.size();
}

size_t masked_byte_to_raw_byte(std::string_view raw, size_t maskedByte) noexcept {
    size_t targetCodepoints = maskedByte / kMaskBullet.size();
    size_t pos              = 0;

    for (size_t i = 0; i < targetCodepoints && pos < raw.size(); ++i) {
        pos = utf8_next_char(raw, pos);
    }

    return pos;
}

} // namespace

bool STextInputState::is_caret_visible(double nowSec) const noexcept {
    if (has_selection()) return false;

    double elapsed = std::max(0.0, nowSec - dBlinkEpoch);
    double phase   = std::fmod(elapsed, kBlinkHalfPeriod * 2.0);
    return phase < kBlinkHalfPeriod;
}

double STextInputState::next_blink_delay(double nowSec) const noexcept {
    if (has_selection()) return -1.0;

    double elapsed = std::max(0.0, nowSec - dBlinkEpoch);
    double phase   = std::fmod(elapsed, kBlinkHalfPeriod * 2.0);
    double target  = (phase < kBlinkHalfPeriod) ? kBlinkHalfPeriod : (kBlinkHalfPeriod * 2.0);
    return std::max(0.016, target - phase);
}

std::string STextInputState::selected_text() const {
    if (!has_selection()) return {};

    size_t start = std::min(sel_start(), strValue.size());
    size_t end   = std::min(sel_end(), strValue.size());

    return strValue.substr(start, end - start);
}

void STextInputState::select_all() noexcept {
    uAnchor = 0;
    uCaret  = strValue.size();
}

void STextInputState::select_word_at(size_t byteIndex) {
    if (strValue.empty()) return;

    size_t cursor = std::min(byteIndex, strValue.size());
    if (cursor == strValue.size() && cursor > 0) cursor = utf8_prev_char(strValue, cursor);

    int    targetClass = char_class(static_cast<unsigned char>(strValue[cursor]));
    size_t start       = cursor;

    while (start > 0 && char_class(static_cast<unsigned char>(
                            strValue[utf8_prev_char(strValue, start)])) == targetClass) {
        start = utf8_prev_char(strValue, start);
    }

    size_t end = cursor;

    while (end < strValue.size() &&
           char_class(static_cast<unsigned char>(strValue[end])) == targetClass) {
        end = utf8_next_char(strValue, end);
    }

    uAnchor = start;
    uCaret  = end;
}

void STextInputState::delete_selection() {
    if (!has_selection()) return;

    size_t start = std::min(sel_start(), strValue.size());
    size_t end   = std::min(sel_end(), strValue.size());

    strValue.erase(start, end - start);
    uCaret = uAnchor = start;
}

void STextInputState::insert_text(std::string_view text) {
    size_t start = std::min(sel_start(), strValue.size());
    strValue.replace(start, sel_end() - start, text);
    uCaret = uAnchor = start + text.size();
}

bool STextInputState::handle_key(const SKeyEvent& event, LInput& input, bool isPassword) {
    if (event.eAction != EKeyAction::Press && event.eAction != EKeyAction::Repeat) return false;

    bool hasCtrl  = event.has_ctrl() || event.has_super();
    bool hasShift = event.has_shift();

    auto move_caret = [&](size_t nextPos) {
        uCaret = nextPos;
        if (!hasShift) uAnchor = uCaret;
    };

    if (hasCtrl) {
        switch (event.eKey) {
        case EKey::A:
            select_all();
            return true;
        case EKey::C:
            if (!isPassword && has_selection()) input.set_clipboard(selected_text());
            return true;
        case EKey::X:
            if (has_selection()) {
                if (!isPassword) input.set_clipboard(selected_text());
                delete_selection();
            }
            return true;
        case EKey::V: {
            std::string pasted = input.get_clipboard();
            pasted.erase(std::remove_if(pasted.begin(), pasted.end(),
                                        [](char ch) { return ch == '\r' || ch == '\n'; }),
                         pasted.end());
            if (!pasted.empty()) insert_text(pasted);
            return true;
        }
        case EKey::Left:
            move_caret(isPassword ? 0 : word_prev(strValue, uCaret));
            return true;
        case EKey::Right:
            move_caret(isPassword ? strValue.size() : word_next(strValue, uCaret));
            return true;
        case EKey::Backspace:
            if (has_selection()) {
                delete_selection();
            } else if (uCaret > 0) {
                size_t prevPos = isPassword ? 0 : word_prev(strValue, uCaret);
                strValue.erase(prevPos, uCaret - prevPos);
                uCaret = uAnchor = prevPos;
            }
            return true;
        case EKey::Delete:
            if (has_selection()) {
                delete_selection();
            } else if (uCaret < strValue.size()) {
                size_t nextPos = isPassword ? strValue.size() : word_next(strValue, uCaret);
                strValue.erase(uCaret, nextPos - uCaret);
            }
            return true;
        default:
            return false;
        }
    }

    switch (event.eKey) {
    case EKey::Left:
        move_caret((!hasShift && has_selection()) ? sel_start() : utf8_prev_char(strValue, uCaret));
        return true;
    case EKey::Right:
        move_caret((!hasShift && has_selection()) ? sel_end() : utf8_next_char(strValue, uCaret));
        return true;
    case EKey::Home:
        move_caret(0);
        return true;
    case EKey::End:
        move_caret(strValue.size());
        return true;
    case EKey::Backspace:
        if (has_selection()) {
            delete_selection();
        } else if (uCaret > 0) {
            size_t prevPos = utf8_prev_char(strValue, uCaret);
            strValue.erase(prevPos, uCaret - prevPos);
            uCaret = uAnchor = prevPos;
        }
        return true;
    case EKey::Delete:
        if (has_selection()) {
            delete_selection();
        } else if (uCaret < strValue.size()) {
            strValue.erase(uCaret, utf8_next_char(strValue, uCaret) - uCaret);
        }
        return true;
    default:
        return false;
    }
}

void STextInputState::handle_char(uint32_t codepoint) {
    if (codepoint < 32 || codepoint == 127) return;
    std::string text = encode_utf8(codepoint);
    if (!text.empty()) insert_text(text);
}

void STextInputState::sync_scroll(float innerW, float totalTextW, float caretX) noexcept {
    constexpr float kCaretMargin = 3.0f;
    float           visibleW     = std::max(16.0f, innerW - kCaretMargin);
    float           maxScrollX   = std::max(0.0f, totalTextW - visibleW);

    fScrollX = std::clamp(fScrollX, 0.0f, maxScrollX);

    if (caretX - fScrollX > visibleW) {
        fScrollX = caretX - visibleW;
    } else if (caretX - fScrollX < 0.0f) {
        float revealMargin = std::min(visibleW * 0.25f, 48.0f);
        fScrollX           = std::max(0.0f, caretX - revealMargin);
    }

    fScrollX = std::clamp(fScrollX, 0.0f, maxScrollX);
}

LDiv text_input(std::string_view id, STextInputState& state, const STextInputOpts& options) {
    const LTheme&   theme      = active_theme();
    uint64_t        elementId  = fnv1a_hash(id);
    bool            isDisabled = options.bDisabled;
    bool            isFocused  = !isDisabled && g_pInput && g_pInput->is_focused(elementId);
    bool            isHovered  = !isDisabled && g_pInput && g_pInput->is_hovered(elementId);
    constexpr float kPadX      = 12.0f;

    float boxW = options.fWidth;
    if (g_pInput) {
        if (const SHitbox* hitbox = g_pInput->find_by_id(elementId);
            hitbox && hitbox->bounds.w > 24.0f) {
            boxW = hitbox->bounds.w;
        }
    }

    std::string      maskedBuffer;
    std::string_view displayText  = state.strValue;
    size_t           displayCaret = state.uCaret;
    size_t           displaySel0  = state.sel_start();
    size_t           displaySel1  = state.sel_end();

    if (options.bPassword && !state.strValue.empty()) {
        maskedBuffer = build_masked_string(state.strValue);
        displayText  = maskedBuffer;
        displayCaret = raw_byte_to_masked_byte(state.strValue, state.uCaret);
        displaySel0  = raw_byte_to_masked_byte(state.strValue, state.sel_start());
        displaySel1  = raw_byte_to_masked_byte(state.strValue, state.sel_end());
    }

    float textHeight  = options.fFontSize * 1.25f;
    float caretHeight = options.fFontSize;
    float caretOffset = 0.0f;
    float totalTextW  = 0.0f;
    float caretX      = 0.0f;
    float selStartX   = 0.0f;
    float selEndX     = 0.0f;

    if (g_pFont && g_pFont->loaded()) {
        float ascent = 0.0f, descent = 0.0f, lineGap = 0.0f;
        g_pFont->vertical_metrics(options.fFontSize, EFontWeight::Regular, ascent, descent,
                                  lineGap);
        textHeight  = (ascent - descent) + lineGap;
        caretHeight = ascent - descent;
        caretOffset = lineGap * 0.5f;
        totalTextW  = g_pFont->measure_text(displayText, options.fFontSize).fWidth;
        caretX      = g_pFont->caret_x(displayText, options.fFontSize, displayCaret);

        if (state.has_selection()) {
            selStartX = g_pFont->caret_x(displayText, options.fFontSize, displaySel0);
            selEndX   = g_pFont->caret_x(displayText, options.fFontSize, displaySel1);
        }
    }

    float innerW = std::max(16.0f, boxW - kPadX * 2.0f);
    state.sync_scroll(innerW, totalTextW, caretX);

    bool   isEmpty = state.strValue.empty();
    float  rawTop  = std::max(0.0f, (options.fHeight - textHeight) * 0.5f);
    float  textTop = (g_pFont && g_pFont->loaded()) ? g_pFont->snap_px(rawTop) : std::round(rawTop);
    float  caretTop     = textTop + caretOffset;
    SColor targetBorder = isFocused
                              ? theme.ring
                              : (isHovered ? theme.mutedForeground.with_alpha(0.55f) : theme.input);
    SColor animatedBorder = animate_color(elementId ^ 0x1B00u, targetBorder, 0.12f);

    LDiv textClip = div().absolute().left(kPadX).right(kPadX).top(0.0f).bottom(0.0f).clip();

    if (isFocused && state.has_selection() && selEndX > selStartX) {
        textClip.child(div()
                           .absolute()
                           .left(selStartX - state.fScrollX)
                           .top(caretTop - 1.0f)
                           .w(selEndX - selStartX)
                           .h(caretHeight + 2.0f)
                           .rounded(2.0f)
                           .bg(theme.selection));
    }

    textClip.child(text(isEmpty ? options.strPlaceholder : std::string(displayText))
                       .absolute()
                       .left(-state.fScrollX)
                       .top(textTop)
                       .size(options.fFontSize)
                       .color(isEmpty ? theme.mutedForeground : theme.foreground));

    double nowSec = g_pApp ? g_pApp->elapsed_time() : 0.0;
    if (isFocused && !state.bWasFocused) state.reset_blink(nowSec);
    state.bWasFocused = isFocused;

    if (isFocused) {
        bool caretVisible = state.is_caret_visible(nowSec);
        if (g_pApp) {
            double delay = state.next_blink_delay(nowSec);
            if (delay > 0.0) g_pApp->request_wakeup(delay);
        }

        if (caretVisible) {
            textClip.child(div()
                               .absolute()
                               .left(caretX - state.fScrollX)
                               .top(caretTop)
                               .w(1.5f)
                               .h(caretHeight)
                               .bg(theme.foreground));
        }
    }

    LDiv field = div()
                     .id(elementId)
                     .max_w(options.fWidth)
                     .min_w(120.0f)
                     .h(options.fHeight)
                     .flex_shrink(1.0f)
                     .rounded(theme.radiusSm)
                     .bg(theme.background)
                     .border(1.0f, animatedBorder)
                     .focus_ring(isFocused ? theme.ringWidth : 0.0f, theme.ring, 1.0f)
                     .opacity(isDisabled ? 0.50f : 1.0f)
                     .clip()
                     .cursor(isDisabled ? ECursorShape::Arrow : ECursorShape::IBeam)
                     .focusable(!isDisabled)
                     .child(textClip);

    if (!isDisabled) {
        field.on_hover([](bool) {
            if (g_pApp) g_pApp->notify();
        });

        field.on_drag([&state, elementId, fontSize = options.fFontSize,
                       isPassword = options.bPassword](float mouseX, float, bool isDragging) {
            if (!isDragging || !g_pInput || !g_pFont) return;

            const SHitbox* hitbox = g_pInput->find_by_id(elementId);
            if (!hitbox) return;

            float  localX = mouseX - hitbox->bounds.x - kPadX + state.fScrollX;
            size_t index  = 0;

            if (isPassword) {
                std::string masked = build_masked_string(state.strValue);
                size_t      mIdx   = g_pFont->hit_test_index(masked, fontSize, localX);
                index              = masked_byte_to_raw_byte(state.strValue, mIdx);
            } else {
                index = g_pFont->hit_test_index(state.strValue, fontSize, localX);
            }

            if (g_pInput->drag_just_started()) {
                int clicks = g_pInput->click_count();
                if (clicks == 3) {
                    state.select_all();
                } else if (clicks == 2) {
                    if (isPassword)
                        state.select_all();
                    else
                        state.select_word_at(index);
                } else if (g_pInput->shift_held()) {
                    state.uCaret = index;
                } else {
                    state.uCaret = state.uAnchor = index;
                }
            } else {
                state.uCaret = index;
            }

            if (g_pApp) {
                state.reset_blink(g_pApp->elapsed_time());
                g_pApp->notify();
            }
        });

        field.on_key([&state, isPassword = options.bPassword](const SKeyEvent& event) {
            bool consumed = g_pInput && state.handle_key(event, *g_pInput, isPassword);
            if (consumed && g_pApp) {
                state.reset_blink(g_pApp->elapsed_time());
                g_pApp->notify();
            }
            return consumed;
        });

        field.on_char([&state](uint32_t codepoint) {
            state.handle_char(codepoint);
            if (g_pApp) {
                state.reset_blink(g_pApp->elapsed_time());
                g_pApp->notify();
            }
        });
    }

    return field;
}
