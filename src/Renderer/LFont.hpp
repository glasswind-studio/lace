#pragma once

#include <Core/Types.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

class LRenderer;

struct SGlyph {
    uint32_t uAtlasX  = 0;
    uint32_t uAtlasY  = 0;
    uint32_t uBmpW    = 0;
    uint32_t uBmpH    = 0;
    float    u0       = 0.0f;
    float    v0       = 0.0f;
    float    u1       = 0.0f;
    float    v1       = 0.0f;
    float    xOff     = 0.0f;
    float    yOff     = 0.0f;
    float    xAdvance = 0.0f;
};

struct STextMetrics {
    float fWidth  = 0.0f;
    float fHeight = 0.0f;
};

/**
 * @brief Decodes the next UTF-8 codepoint starting at @p pos and advances @p pos.
 * @param text Input UTF-8 string view.
 * @param pos In/out byte cursor within @p text.
 * @return Decoded Unicode scalar value, or U+FFFD for invalid byte sequences.
 */
uint32_t decode_utf8(std::string_view text, size_t& pos) noexcept;

/**
 * @brief Encodes a Unicode scalar value into a UTF-8 byte string.
 * @param codepoint Unicode codepoint in [0, 0x10FFFF].
 * @return Encoded UTF-8 string (empty if out of range).
 */
std::string encode_utf8(uint32_t codepoint);

/**
 * @brief Finds the starting byte index of the UTF-8 character preceding @p byteIndex.
 * @param text Input UTF-8 string view.
 * @param byteIndex Current byte offset.
 * @return Byte index of the previous codepoint boundary.
 */
size_t utf8_prev_char(std::string_view text, size_t byteIndex) noexcept;

/**
 * @brief Finds the starting byte index of the UTF-8 character following @p byteIndex.
 * @param text Input UTF-8 string view.
 * @param byteIndex Current byte offset.
 * @return Byte index of the next codepoint boundary.
 */
size_t utf8_next_char(std::string_view text, size_t byteIndex) noexcept;

/**
 * @brief Dynamic shelf-packing R8 glyph atlas and UTF-8 text shaping/measurement engine.
 * @note Rasterizes glyphs on demand at physical DPI scale (`logicalSize * dpiScale`) and snaps
 *       emitted glyph origins to the physical pixel grid.
 */
class LFont {
public:
    static constexpr uint32_t s_uInitialAtlasSize = 512;
    static constexpr uint32_t s_uMaxAtlasSize     = 4096;

    LFont();

    ~LFont();

    LFont(const LFont&)            = delete;
    LFont& operator=(const LFont&) = delete;

    /**
     * @brief Loads Regular, Bold, and Mono font faces (auto-discovering system fonts when empty).
     * @param regularPath Optional explicit TTF path for regular weight.
     * @param boldPath Optional explicit TTF path for bold weight.
     * @param monoPath Optional explicit TTF path for monospace face.
     * @return True when at least the Regular face loaded successfully.
     */
    bool init(const std::string& regularPath = "", const std::string& boldPath = "",
              const std::string& monoPath = "");

    /**
     * @brief Loads a single TrueType face into the requested weight slot.
     * @param weight Target face slot.
     * @param ttfPath Filesystem path to a .ttf font file.
     * @return True on success.
     */
    bool load_face(EFontWeight weight, const std::string& ttfPath);

    /**
     * @brief Updates the physical DPI multiplier used for rasterization and pixel-grid snapping.
     * @param dpiScale Effective scale factor (clamped to [0.5, 6.0]).
     */
    void set_dpi_scale(float dpiScale) noexcept;

    float dpi_scale() const noexcept { return m_fDpiScale; }

    /**
     * @brief Snaps a logical coordinate to the nearest physical pixel boundary.
     * @param logicalCoord Coordinate in logical pixels.
     * @return Grid-aligned logical coordinate.
     */
    float snap_px(float logicalCoord) const noexcept;

    /**
     * @brief Measures logical width and height of UTF-8 text with optional line wrapping.
     * @param text UTF-8 text to measure.
     * @param fontSize Font size in logical CSS pixels.
     * @param weight Font face variant.
     * @param maxWidth Maximum line width before wrapping (<= 0 disables wrapping).
     * @param lineHeightScale Optional line-height em multiplier (<= 0 uses natural metrics).
     * @return Measured logical bounding box.
     */
    STextMetrics measure_text(std::string_view text, float fontSize,
                              EFontWeight weight = EFontWeight::Regular, float maxWidth = -1.0f,
                              float lineHeightScale = 0.0f);

    /**
     * @brief Convenience wrapper outputting measured width and height via reference parameters.
     * @param text UTF-8 text to measure.
     * @param fontSize Font size in logical CSS pixels.
     * @param outW Receives logical text width.
     * @param outH Receives logical text height.
     * @param weight Font face variant.
     * @param maxWidth Maximum line width before wrapping (<= 0 disables wrapping).
     * @param lineHeightScale Optional line-height em multiplier.
     */
    void measure(const std::string& text, float fontSize, float& outW, float& outH,
                 EFontWeight weight = EFontWeight::Regular, float maxWidth = -1.0f,
                 float lineHeightScale = 0.0f);

    /**
     * @brief Computes the logical line advance height for a given font size and weight.
     * @param fontSize Font size in logical CSS pixels.
     * @param weight Font face variant.
     * @param lineHeightScale Optional em multiplier (applied as max with natural metrics).
     * @return Line height in logical pixels.
     */
    float line_height(float fontSize, EFontWeight weight = EFontWeight::Regular,
                      float lineHeightScale = 0.0f) const noexcept;

    /**
     * @brief Returns scaled logical ascent, descent, and line gap from the font's vertical metrics.
     * @param fontSize Font size in logical CSS pixels.
     * @param weight Font face variant.
     * @param outAscent Receives positive ascent above baseline.
     * @param outDescent Receives negative descent below baseline.
     * @param outLineGap Receives extra inter-line gap.
     */
    void vertical_metrics(float fontSize, EFontWeight weight, float& outAscent, float& outDescent,
                          float& outLineGap) const noexcept;

    /**
     * @brief Maps a horizontal pixel offset inside single-line text to the nearest UTF-8 byte
     * index.
     * @param text Single-line UTF-8 text.
     * @param fontSize Font size in logical CSS pixels.
     * @param targetX Horizontal cursor offset relative to the text start.
     * @param weight Font face variant.
     * @return Nearest valid UTF-8 byte boundary in [0, text.size()].
     */
    size_t hit_test_index(std::string_view text, float fontSize, float targetX,
                          EFontWeight weight = EFontWeight::Regular);

    /**
     * @brief Computes the logical X offset of a caret placed at @p byteIndex.
     * @param text Single-line UTF-8 text.
     * @param fontSize Font size in logical CSS pixels.
     * @param byteIndex UTF-8 byte boundary within @p text.
     * @param weight Font face variant.
     * @return Logical X position relative to the text origin.
     */
    float caret_x(std::string_view text, float fontSize, size_t byteIndex,
                  EFontWeight weight = EFontWeight::Regular);

    /**
     * @brief Splits UTF-8 text into non-owning wrapped line slices fitting within @p maxWidth.
     * @param text UTF-8 text to wrap.
     * @param fontSize Font size in logical CSS pixels.
     * @param maxWidth Maximum line width in logical pixels (<= 0 splits only on newlines).
     * @param weight Font face variant.
     * @return Vector of line views referencing @p text.
     */
    std::vector<std::string_view> wrap_lines(std::string_view text, float fontSize, float maxWidth,
                                             EFontWeight weight = EFontWeight::Regular);

    /**
     * @brief Shapes UTF-8 text and pushes pixel-snapped SGlyphInstance quads into @p scene.
     * @param text UTF-8 text to render.
     * @param x Logical top-left X coordinate.
     * @param y Logical top-left Y coordinate.
     * @param fontSize Font size in logical CSS pixels.
     * @param color Foreground RGBA color.
     * @param clip Active clip rectangle in logical pixels.
     * @param scene Destination command buffer.
     * @param zLayer Compositing Z-layer.
     * @param weight Font face variant.
     * @param maxWidth Optional line-wrap width.
     * @param lineHeightScale Optional line-height multiplier.
     */
    void layout_text(std::string_view text, float x, float y, float fontSize, SColor color,
                     SBox clip, SScene& scene, int32_t zLayer = 0,
                     EFontWeight weight = EFontWeight::Regular, float maxWidth = -1.0f,
                     float lineHeightScale = 0.0f);

    /**
     * @brief Shapes UTF-8 text and appends pixel-snapped SGlyphInstance quads to @p outGlyphs.
     * @param text UTF-8 text to shape.
     * @param x Logical top-left X coordinate.
     * @param y Logical top-left Y coordinate.
     * @param fontSize Font size in logical CSS pixels.
     * @param color Foreground RGBA color.
     * @param clip Active clip rectangle in logical pixels.
     * @param outGlyphs Output glyph vector.
     * @param weight Font face variant.
     * @param maxWidth Optional line-wrap width.
     * @param lineHeightScale Optional line-height multiplier.
     */
    void layout_text_vec(std::string_view text, float x, float y, float fontSize, SColor color,
                         SBox clip, std::vector<SGlyphInstance>& outGlyphs,
                         EFontWeight weight = EFontWeight::Regular, float maxWidth = -1.0f,
                         float lineHeightScale = 0.0f);

    /**
     * @brief Uploads any newly rasterized atlas regions (or resized full atlas) to @p renderer.
     * @param renderer Active renderer holding the GPU atlas texture.
     * @return True if an upload occurred.
     */
    bool sync_to_renderer(LRenderer& renderer);

    bool loaded() const noexcept { return m_bLoaded; }

    const uint8_t* atlas_pixels() const noexcept { return m_atlasPixels.data(); }

    uint32_t atlas_width() const noexcept { return m_uAtlasW; }

    uint32_t atlas_height() const noexcept { return m_uAtlasH; }

    size_t cached_glyph_count() const noexcept { return m_glyphCache.size(); }

private:
    struct SFace;

    static std::string s_find_system_font(EFontWeight weight);
    static uint64_t    s_glyph_key(EFontWeight weight, uint16_t physicalSize,
                                   uint32_t codepoint) noexcept;

    uint16_t physical_px(float logicalSize) const noexcept;
    float    measure_single_line(std::string_view line, uint16_t physicalSize, EFontWeight weight);
    const SFace*  resolve_face(EFontWeight weight) const noexcept;
    const SGlyph* get_or_rasterize(EFontWeight weight, uint16_t physicalSize, uint32_t codepoint);
    bool          alloc_shelf(uint32_t w, uint32_t h, uint32_t& outX, uint32_t& outY);
    bool          grow_atlas();
    float         kern_advance(const SFace* face, uint32_t prevCodepoint, uint32_t codepoint,
                               float physicalScale) const noexcept;
    void          emit_glyphs(std::string_view text, float x, float y, float fontSize, SColor color,
                              SBox clip, EFontWeight weight, float maxWidth, float lineHeightScale,
                              const std::function<void(const SGlyphInstance&)>& emitCallback);

    bool                     m_bLoaded   = false;
    float                    m_fDpiScale = 1.0f;
    std::array<UP<SFace>, 3> m_faces;

    uint32_t                             m_uAtlasW = s_uInitialAtlasSize;
    uint32_t                             m_uAtlasH = s_uInitialAtlasSize;
    uint32_t                             m_uPenX   = 1;
    uint32_t                             m_uPenY   = 1;
    uint32_t                             m_uShelfH = 0;
    std::vector<uint8_t>                 m_atlasPixels;
    std::unordered_map<uint64_t, SGlyph> m_glyphCache;

    bool     m_bAtlasDirty      = false;
    bool     m_bNeedsFullUpload = true;
    uint32_t m_uDirtyX0         = 0;
    uint32_t m_uDirtyY0         = 0;
    uint32_t m_uDirtyX1         = 0;
    uint32_t m_uDirtyY1         = 0;
};

inline LFont* g_pFont = nullptr;
