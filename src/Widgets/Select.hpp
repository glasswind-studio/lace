#pragma once

#include <Layout/LElement.hpp>

#include <functional>
#include <span>
#include <string>
#include <string_view>

struct SSelectState {
    int  iSelected = 0;
    bool bOpen     = false;
};

struct SSelectOpts {
    std::string strPlaceholder = "Select an option...";
    float       fWidth         = 220.0f;
    bool        bDisabled      = false;
};

/**
 * @brief Builds a Select trigger and floating popover menu on an elevated Z-layer.
 * @param id Stable widget identifier string.
 * @param items Ordered list of selectable option labels.
 * @param state Retained selected index and open state.
 * @param onChange Optional callback invoked with the newly selected index.
 * @param options Placeholder text, width, and disabled state.
 * @return Constructed select element (hosting the dismiss backdrop and popover when open).
 * @note Renders backdrop at Z-layer 140 and popover menu at Z-layer 150, blocking underlying
 *       pointer events and dismissing on outside click or Escape.
 */
LDiv select_dropdown(std::string_view id, std::span<const std::string_view> items,
                     SSelectState& state, std::function<void(int)> onChange = nullptr,
                     const SSelectOpts& options = {});
