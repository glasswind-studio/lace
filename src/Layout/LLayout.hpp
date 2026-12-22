#pragma once

#include <Layout/LElement.hpp>

#include <functional>
#include <string>

/**
 * @brief Pure two-pass Flexbox layout engine (bottom-up measure, top-down arrange).
 * @note Operates strictly on SElement geometry with zero rendering or input side effects.
 */
class LLayout {
public:
    /**
     * @brief Callback signature for measuring wrapped text bounds.
     *
     * Parameters: (text, fontSize, lineHeightMultiplier, weight, maxWidth, outWidth, outHeight).
     */
    using FnMeasureText =
        std::function<void(const std::string&, float, float, EFontWeight, float, float&, float&)>;

    /**
     * @brief Registers the text measurement callback backed by LFont.
     * @param measurer Function invoked during measure() for text nodes.
     */
    void set_text_measurer(FnMeasureText measurer) { m_fnMeasureText = std::move(measurer); }

    /**
     * @brief Computes final logical screen bounds for every element in the tree.
     * @param root Root element of the frame tree.
     * @param availableW Viewport width in logical pixels.
     * @param availableH Viewport height in logical pixels.
     */
    void compute(SElement* root, float availableW, float availableH) const;

private:
    static float s_clamp(float value, float minValue, float maxValue) noexcept;
    void         measure(SElement* element, float availableW) const;
    void         arrange(SElement* element, float x, float y, float w, float h, float viewportW,
                         float viewportH) const;

    FnMeasureText m_fnMeasureText;
};

inline LLayout* g_pLayout = nullptr;
