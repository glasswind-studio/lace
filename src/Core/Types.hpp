#pragma once

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

template <typename T> using UP = std::unique_ptr<T>;

template <typename T> using SP = std::shared_ptr<T>;

template <typename T> using WP = std::weak_ptr<T>;

/**
 * @brief Computes a non-zero 64-bit FNV-1a hash of a string.
 * @param text Input string view to hash.
 * @return Non-zero 64-bit hash value (0 is remapped to 1).
 */
constexpr uint64_t fnv1a_hash(std::string_view text) noexcept {
    uint64_t hash = 14695981039346656037ULL;

    for (unsigned char byte : text) {
        hash ^= byte;
        hash *= 1099511628211ULL;
    }

    return hash ? hash : 1ULL;
}

enum class ECursorShape : uint8_t {
    Arrow        = 0,
    IBeam        = 1,
    PointingHand = 2,
    ResizeEW     = 3,
    ResizeNS     = 4,
};

enum class EFontWeight : uint8_t {
    Regular = 0,
    Bold    = 1,
    Mono    = 2,
};

enum class EEasing : uint8_t {
    Linear      = 0,
    EaseIn      = 1,
    EaseOut     = 2,
    EaseInOut   = 3,
    EaseOutBack = 4,
};

enum class EKey : uint16_t {
    Unknown    = 0,
    Space      = 32,
    Minus      = 45,
    Zero       = 48,
    Equal      = 61,
    A          = 65,
    C          = 67,
    V          = 86,
    X          = 88,
    Escape     = 256,
    Enter      = 257,
    Tab        = 258,
    Backspace  = 259,
    Delete     = 261,
    Right      = 262,
    Left       = 263,
    Down       = 264,
    Up         = 265,
    Home       = 268,
    End        = 269,
    Kp0        = 320,
    KpSubtract = 333,
    KpAdd      = 334,
};

enum class EKeyAction : uint8_t {
    Release = 0,
    Press   = 1,
    Repeat  = 2,
};

enum class EKeyMod : uint8_t {
    None  = 0,
    Shift = 1 << 0,
    Ctrl  = 1 << 1,
    Alt   = 1 << 2,
    Super = 1 << 3,
};

/**
 * @brief Combines two keyboard modifier bitmasks.
 * @return Bitwise OR of both modifier sets.
 */
constexpr EKeyMod operator|(EKeyMod lhs, EKeyMod rhs) noexcept {
    return static_cast<EKeyMod>(static_cast<uint8_t>(lhs) | static_cast<uint8_t>(rhs));
}

/**
 * @brief Tests whether a modifier flag is set in a modifier bitmask.
 * @param mods Active modifier bitmask.
 * @param flag Modifier bit to test.
 * @return True when @p flag is active in @p mods.
 */
constexpr bool has_mod(EKeyMod mods, EKeyMod flag) noexcept {
    return (static_cast<uint8_t>(mods) & static_cast<uint8_t>(flag)) != 0;
}

enum class EMouseButton : uint8_t {
    Left   = 0,
    Right  = 1,
    Middle = 2,
};

struct SKeyEvent {
    EKey       eKey      = EKey::Unknown;
    int        iScancode = 0;
    EKeyAction eAction   = EKeyAction::Release;
    EKeyMod    eMods     = EKeyMod::None;

    constexpr bool has_ctrl() const noexcept { return has_mod(eMods, EKeyMod::Ctrl); }

    constexpr bool has_shift() const noexcept { return has_mod(eMods, EKeyMod::Shift); }

    constexpr bool has_alt() const noexcept { return has_mod(eMods, EKeyMod::Alt); }

    constexpr bool has_super() const noexcept { return has_mod(eMods, EKeyMod::Super); }
};

struct SSpringConfig {
    float fStiffness = 320.0f;
    float fDamping   = 26.0f;
};

struct SColor {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;

    /**
     * @brief Constructs a color from a 24-bit RGB hex literal.
     * @param rgb Packed 0xRRGGBB value.
     * @param alpha Opacity in [0, 1].
     * @return Normalized RGBA color.
     */
    static constexpr SColor hex(uint32_t rgb, float alpha = 1.0f) noexcept {
        return {
            static_cast<float>((rgb >> 16) & 0xFF) / 255.0f,
            static_cast<float>((rgb >> 8) & 0xFF) / 255.0f,
            static_cast<float>(rgb & 0xFF) / 255.0f,
            alpha,
        };
    }

    /**
     * @brief Constructs a color from a 32-bit 0xRRGGBBAA hex literal.
     * @param packedRgba Packed 0xRRGGBBAA value.
     * @return Normalized RGBA color.
     */
    static constexpr SColor rgba(uint32_t packedRgba) noexcept {
        return {
            static_cast<float>((packedRgba >> 24) & 0xFF) / 255.0f,
            static_cast<float>((packedRgba >> 16) & 0xFF) / 255.0f,
            static_cast<float>((packedRgba >> 8) & 0xFF) / 255.0f,
            static_cast<float>(packedRgba & 0xFF) / 255.0f,
        };
    }

    static constexpr SColor transparent() noexcept { return {0.0f, 0.0f, 0.0f, 0.0f}; }

    /**
     * @brief Returns a copy of this color with a new alpha channel.
     * @param alpha Replacement opacity in [0, 1].
     * @return Color with updated alpha.
     */
    constexpr SColor with_alpha(float alpha) const noexcept { return {r, g, b, alpha}; }

    /**
     * @brief Linearly interpolates between two colors without dark-fringe artifacts.
     * @param from Start color.
     * @param to End color.
     * @param t Interpolation factor in [0, 1].
     * @return Interpolated RGBA color.
     * @note When either endpoint is fully transparent, its RGB channels inherit the opaque
     *       endpoint so alpha fades do not flash through black.
     */
    static constexpr SColor lerp(SColor from, SColor to, float t) noexcept {
        if (from.a <= 0.001f) {
            from.r = to.r;
            from.g = to.g;
            from.b = to.b;
        } else if (to.a <= 0.001f) {
            to.r = from.r;
            to.g = from.g;
            to.b = from.b;
        }

        return {from.r + (to.r - from.r) * t, from.g + (to.g - from.g) * t,
                from.b + (to.b - from.b) * t, from.a + (to.a - from.a) * t};
    }
};

struct SBox {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;

    constexpr bool empty() const noexcept { return w <= 0.0f || h <= 0.0f; }

    /**
     * @brief Tests whether a logical point lies inside or on the boundary of this box.
     * @param px Point X coordinate.
     * @param py Point Y coordinate.
     * @return True when the box is non-empty and contains (px, py).
     */
    constexpr bool contains(float px, float py) const noexcept {
        return !empty() && px >= x && py >= y && px <= x + w && py <= y + h;
    }

    /**
     * @brief Computes the strict intersection of this box with another rectangle.
     * @param other Rectangle to intersect with.
     * @return Clamped overlap rectangle, or an empty box when disjoint.
     */
    constexpr SBox intersect_strict(const SBox& other) const noexcept {
        float x0 = std::max(x, other.x);
        float y0 = std::max(y, other.y);
        float x1 = std::min(x + w, other.x + other.w);
        float y1 = std::min(y + h, other.y + other.h);

        return {x0, y0, std::max(0.0f, x1 - x0), std::max(0.0f, y1 - y0)};
    }
};

struct SEdges {
    float top    = 0.0f;
    float right  = 0.0f;
    float bottom = 0.0f;
    float left   = 0.0f;

    /**
     * @brief Creates uniform insets on all four edges.
     * @param value Inset distance applied to top, right, bottom, and left.
     * @return Uniform edge insets.
     */
    static constexpr SEdges all(float value) noexcept { return {value, value, value, value}; }
};

struct SClipStack {
    std::vector<SBox> rects;

    bool has_clip() const noexcept { return !rects.empty(); }

    SBox current() const noexcept { return rects.empty() ? SBox{} : rects.back(); }
};

/**
 * @brief RAII scope guard that pushes or resets a clip rectangle on an SClipStack.
 * @note Restores the exact prior clip stack state on scope exit.
 */
class LClipScope {
public:
    /**
     * @brief Pushes an intersected clip rectangle or isolates a new overlay layer.
     * @param stack Clip stack to modify for the lifetime of this guard.
     * @param clipRect Clip bounds to intersect (or establish when @p reset is true).
     * @param reset When true, temporarily saves and clears inherited clips for elevated layers.
     */
    LClipScope(SClipStack& stack, SBox clipRect, bool reset = false)
        : m_stack(stack), m_bReset(reset) {
        if (m_bReset) {
            m_saved = std::move(m_stack.rects);
            m_stack.rects.clear();
            if (!clipRect.empty()) m_stack.rects.push_back(clipRect);
        } else {
            SBox next =
                m_stack.has_clip() ? m_stack.current().intersect_strict(clipRect) : clipRect;
            m_stack.rects.push_back(next);
        }
    }

    ~LClipScope() {
        if (m_bReset) {
            m_stack.rects = std::move(m_saved);
        } else if (!m_stack.rects.empty()) {
            m_stack.rects.pop_back();
        }
    }

    LClipScope(const LClipScope&)            = delete;
    LClipScope& operator=(const LClipScope&) = delete;

private:
    SClipStack&       m_stack;
    std::vector<SBox> m_saved;
    bool              m_bReset = false;
};

/**
 * @brief RAII scope guard that monotonically elevates the active Z-layer during traversal.
 * @note Child elements can raise the active layer but never lower it below their parent's layer.
 */
class LLayerScope {
public:
    /**
     * @brief Elevates @p currentLayer if @p requestedLayer is strictly higher.
     * @param currentLayer Reference to the traversal's active Z-layer counter.
     * @param requestedLayer Desired Z-layer for the current subtree.
     */
    LLayerScope(int32_t& currentLayer, int32_t requestedLayer) noexcept
        : m_iLayer(currentLayer), m_iPrev(currentLayer) {
        if (requestedLayer > m_iLayer) m_iLayer = requestedLayer;
    }

    ~LLayerScope() noexcept { m_iLayer = m_iPrev; }

    LLayerScope(const LLayerScope&)            = delete;
    LLayerScope& operator=(const LLayerScope&) = delete;

private:
    int32_t& m_iLayer;
    int32_t  m_iPrev;
};

/** @brief GPU-aligned instanced SDF rounded-rectangle primitive (128 bytes, matches WGSL layout).
 */
struct alignas(16) SQuadInstance {
    float pos[2]           = {0.0f, 0.0f};
    float size[2]          = {0.0f, 0.0f};
    float corner_radii[4]  = {0.0f, 0.0f, 0.0f, 0.0f};
    float fill_color[4]    = {0.0f, 0.0f, 0.0f, 0.0f};
    float border_color[4]  = {0.0f, 0.0f, 0.0f, 0.0f};
    float border_width     = 0.0f;
    float shadow_blur      = 0.0f;
    float shadow_offset[2] = {0.0f, 0.0f};
    float clip_rect[4]     = {0.0f, 0.0f, 0.0f, 0.0f};
    float ring_color[4]    = {0.0f, 0.0f, 0.0f, 0.0f};
    float ring_width       = 0.0f;
    float ring_offset      = 0.0f;
    float backdrop_alpha   = 0.0f;
    float backdrop_radius  = 0.0f;
};
static_assert(sizeof(SQuadInstance) == 128, "SQuadInstance must be 128 bytes");

struct alignas(16) SGlyphInstance {
    float pos[2]       = {0.0f, 0.0f};
    float size[2]      = {0.0f, 0.0f};
    float uv_min[2]    = {0.0f, 0.0f};
    float uv_max[2]    = {0.0f, 0.0f};
    float color[4]     = {1.0f, 1.0f, 1.0f, 1.0f};
    float clip_rect[4] = {0.0f, 0.0f, 0.0f, 0.0f};
};
static_assert(sizeof(SGlyphInstance) == 64, "SGlyphInstance must be 64 bytes");

struct alignas(16) SImageInstance {
    float pos[2]          = {0.0f, 0.0f};
    float size[2]         = {0.0f, 0.0f};
    float uv_min[2]       = {0.0f, 0.0f};
    float uv_max[2]       = {1.0f, 1.0f};
    float corner_radii[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float tint[4]         = {1.0f, 1.0f, 1.0f, 1.0f};
    float clip_rect[4]    = {0.0f, 0.0f, 0.0f, 0.0f};
};
static_assert(sizeof(SImageInstance) == 80, "SImageInstance must be 80 bytes");

enum class EBatchKind : uint8_t {
    Quad     = 0,
    Glyph    = 1,
    Image    = 2,
    BlurQuad = 3,
};

struct SDrawBatch {
    EBatchKind eKind   = EBatchKind::Quad;
    uint32_t   uFirst  = 0;
    uint32_t   uCount  = 0;
    uint32_t   uTexId  = 0;
    int32_t    iZLayer = 0;
};

/**
 * @brief Flat per-frame command buffer produced by Paint and consumed by LRenderer.
 * @note Primitives are staged in submission order and stably sorted by Z-layer during
 *       finalize_batches() so overlays occlude underlying quads, text, and images cleanly.
 */
struct SScene {
    struct SStagedCmd {
        EBatchKind eKind   = EBatchKind::Quad;
        int32_t    iZLayer = 0;
        uint32_t   uIndex  = 0;
        uint32_t   uTexId  = 0;
    };

    std::vector<SQuadInstance>  quads;
    std::vector<SGlyphInstance> glyphs;
    std::vector<SImageInstance> images;
    std::vector<SDrawBatch>     batches;

    std::vector<SQuadInstance>  stagedQuads;
    std::vector<SGlyphInstance> stagedGlyphs;
    std::vector<SImageInstance> stagedImages;
    std::vector<SStagedCmd>     stagedCmds;

    void clear() {
        quads.clear();
        glyphs.clear();
        images.clear();
        batches.clear();
        stagedQuads.clear();
        stagedGlyphs.clear();
        stagedImages.clear();
        stagedCmds.clear();
    }

    /**
     * @brief Stages a rounded-rectangle quad at the given Z-layer.
     * @param quad Quad instance data in logical pixels.
     * @param zLayer Compositing layer; higher layers render on top.
     */
    void push_quad(const SQuadInstance& quad, int32_t zLayer = 0) {
        stagedCmds.push_back(
            {EBatchKind::Quad, zLayer, static_cast<uint32_t>(stagedQuads.size()), 0});
        stagedQuads.push_back(quad);
    }

    /**
     * @brief Stages a GPU backdrop-blurred rounded-rectangle quad at the given Z-layer.
     * @param quad Quad instance data with backdrop_alpha > 0 and backdrop_radius > 0.
     * @param zLayer Compositing layer; blurs all lower-layer content underneath this quad.
     */
    void push_blur_quad(const SQuadInstance& quad, int32_t zLayer = 0) {
        stagedCmds.push_back(
            {EBatchKind::BlurQuad, zLayer, static_cast<uint32_t>(stagedQuads.size()), 0});
        stagedQuads.push_back(quad);
    }

    bool has_backdrop_blur() const noexcept {
        for (const SDrawBatch& batch : batches) {
            if (batch.eKind == EBatchKind::BlurQuad) return true;
        }
        return false;
    }

    /**
     * @brief Stages a text glyph instance at the given Z-layer.
     * @param glyph Glyph instance data in logical pixels.
     * @param zLayer Compositing layer; higher layers render on top.
     */
    void push_glyph(const SGlyphInstance& glyph, int32_t zLayer = 0) {
        stagedCmds.push_back(
            {EBatchKind::Glyph, zLayer, static_cast<uint32_t>(stagedGlyphs.size()), 0});
        stagedGlyphs.push_back(glyph);
    }

    /**
     * @brief Stages a textured image quad at the given Z-layer.
     * @param image Image instance data in logical pixels.
     * @param textureId Texture handle returned by LRenderer.
     * @param zLayer Compositing layer; higher layers render on top.
     */
    void push_image(const SImageInstance& image, uint32_t textureId, int32_t zLayer = 0) {
        stagedCmds.push_back(
            {EBatchKind::Image, zLayer, static_cast<uint32_t>(stagedImages.size()), textureId});
        stagedImages.push_back(image);
    }

    /**
     * @brief Sorts staged primitives stably by Z-layer and coalesces adjacent draw batches.
     */
    void finalize_batches() {
        quads.clear();
        glyphs.clear();
        images.clear();
        batches.clear();
        if (stagedCmds.empty()) return;

        std::stable_sort(
            stagedCmds.begin(), stagedCmds.end(),
            [](const SStagedCmd& lhs, const SStagedCmd& rhs) { return lhs.iZLayer < rhs.iZLayer; });

        quads.reserve(stagedQuads.size());
        glyphs.reserve(stagedGlyphs.size());
        images.reserve(stagedImages.size());

        for (const SStagedCmd& command : stagedCmds) {
            uint32_t destIndex = 0;

            if (command.eKind == EBatchKind::Quad || command.eKind == EBatchKind::BlurQuad) {
                destIndex = static_cast<uint32_t>(quads.size());
                quads.push_back(stagedQuads[command.uIndex]);
            } else if (command.eKind == EBatchKind::Glyph) {
                destIndex = static_cast<uint32_t>(glyphs.size());
                glyphs.push_back(stagedGlyphs[command.uIndex]);
            } else {
                destIndex = static_cast<uint32_t>(images.size());
                images.push_back(stagedImages[command.uIndex]);
            }

            if (!batches.empty() && batches.back().eKind == command.eKind &&
                batches.back().uTexId == command.uTexId &&
                batches.back().iZLayer == command.iZLayer &&
                batches.back().uFirst + batches.back().uCount == destIndex) {
                ++batches.back().uCount;
            } else {
                batches.push_back({command.eKind, destIndex, 1, command.uTexId, command.iZLayer});
            }
        }
    }
};
