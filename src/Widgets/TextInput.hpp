#pragma once

#include <Layout/LElement.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

class LInput;

/**
 * @brief Retained editing state for a single-line text_input() widget.
 * @note Tracks UTF-8 byte offsets for caret, selection anchor, and horizontal scroll position.
 */
struct STextInputState {
    std::string strValue;
    size_t      uCaret      = 0;
    size_t      uAnchor     = 0;
    float       fScrollX    = 0.0f;
    double      dBlinkEpoch = 0.0;
    bool        bWasFocused = false;

    void reset_blink(double nowSec) noexcept { dBlinkEpoch = nowSec; }

    /**
     * @brief Computes whether the caret should be visible at @p nowSec (530ms half-period).
     * @param nowSec Current monotonic clock time in seconds.
     * @return True when the caret should be drawn.
     */
    bool is_caret_visible(double nowSec) const noexcept;

    /**
     * @brief Returns seconds until the next caret blink toggle, or -1 if blinking is inactive.
     * @param nowSec Current monotonic clock time in seconds.
     */
    double next_blink_delay(double nowSec) const noexcept;

    bool has_selection() const noexcept { return uCaret != uAnchor; }

    size_t sel_start() const noexcept { return uCaret < uAnchor ? uCaret : uAnchor; }

    size_t sel_end() const noexcept { return uCaret > uAnchor ? uCaret : uAnchor; }

    std::string selected_text() const;

    void select_all() noexcept;

    /**
     * @brief Selects the word (or contiguous character class run) containing @p byteIndex.
     * @param byteIndex Byte offset clicked within strValue.
     */
    void select_word_at(size_t byteIndex);

    void delete_selection();

    /**
     * @brief Replaces any active selection and inserts UTF-8 @p text at the caret.
     * @param text UTF-8 slice to insert.
     */
    void insert_text(std::string_view text);

    /**
     * @brief Processes navigation, word-delete, and clipboard shortcuts (Ctrl+A/C/V/X).
     * @param event Normalized keyboard event.
     * @param input Active input router used for clipboard access.
     * @param isPassword When true, disables copying/cutting masked characters to the clipboard.
     * @return True when @p event was consumed by this input.
     */
    bool handle_key(const SKeyEvent& event, LInput& input, bool isPassword = false);

    /**
     * @brief Inserts a printable Unicode codepoint at the current caret position.
     * @param codepoint Decoded Unicode scalar value.
     */
    void handle_char(uint32_t codepoint);

    /**
     * @brief Clamps horizontal scroll to text bounds and keeps the caret visible.
     * @param innerW Available inner text viewport width in logical pixels.
     * @param totalTextW Full single-line width of strValue in logical pixels.
     * @param caretX Horizontal caret position from the start of strValue.
     */
    void sync_scroll(float innerW, float totalTextW, float caretX) noexcept;
};

struct STextInputOpts {
    std::string strPlaceholder;
    float       fWidth    = 280.0f;
    float       fHeight   = 36.0f;
    float       fFontSize = 14.0f;
    bool        bPassword = false;
    bool        bDisabled = false;
};

/**
 * @brief Builds a single-line text input with caret, drag-selection, word navigation,
 *        password masking, double/triple click, and clipboard shortcuts.
 * @param id Stable widget identifier string.
 * @param state Retained text buffer and caret/selection state.
 * @param options Placeholder text, dimensions, font size, password, and disabled flags.
 * @return Constructed text input element.
 */
LDiv text_input(std::string_view id, STextInputState& state, const STextInputOpts& options = {});
