#include <Renderer/LFont.hpp>
#include <Renderer/LRenderer.hpp>

#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>

struct LFont::SFace {
    std::vector<uint8_t> ttfData;
    stbtt_fontinfo       info     = {};
    int                  iAscent  = 0;
    int                  iDescent = 0;
    int                  iLineGap = 0;
    bool                 bValid   = false;
};

uint32_t decode_utf8(std::string_view text, size_t& pos) noexcept {
    if (pos >= text.size()) return 0;

    uint8_t b0 = static_cast<uint8_t>(text[pos]);
    if (b0 < 0x80) {
        ++pos;
        return b0;
    }

    if ((b0 & 0xE0) == 0xC0 && pos + 1 < text.size()) {
        uint8_t b1 = static_cast<uint8_t>(text[pos + 1]);
        if ((b1 & 0xC0) == 0x80) {
            uint32_t codepoint = ((b0 & 0x1Fu) << 6) | (b1 & 0x3Fu);
            if (codepoint >= 0x80) {
                pos += 2;
                return codepoint;
            }
        }
    } else if ((b0 & 0xF0) == 0xE0 && pos + 2 < text.size()) {
        uint8_t b1 = static_cast<uint8_t>(text[pos + 1]);
        uint8_t b2 = static_cast<uint8_t>(text[pos + 2]);
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80) {
            uint32_t codepoint = ((b0 & 0x0Fu) << 12) | ((b1 & 0x3Fu) << 6) | (b2 & 0x3Fu);
            if (codepoint >= 0x800 && !(codepoint >= 0xD800 && codepoint <= 0xDFFF)) {
                pos += 3;
                return codepoint;
            }
        }
    } else if ((b0 & 0xF8) == 0xF0 && pos + 3 < text.size()) {
        uint8_t b1 = static_cast<uint8_t>(text[pos + 1]);
        uint8_t b2 = static_cast<uint8_t>(text[pos + 2]);
        uint8_t b3 = static_cast<uint8_t>(text[pos + 3]);
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80) {
            uint32_t codepoint =
                ((b0 & 0x07u) << 18) | ((b1 & 0x3Fu) << 12) | ((b2 & 0x3Fu) << 6) | (b3 & 0x3Fu);
            if (codepoint >= 0x10000 && codepoint <= 0x10FFFF) {
                pos += 4;
                return codepoint;
            }
        }
    }

    ++pos;
    return 0xFFFD;
}

std::string encode_utf8(uint32_t codepoint) {
    if (codepoint >= 0xD800 && codepoint <= 0xDFFF) return {};
    std::string result;

    if (codepoint < 0x80) {
        result.push_back(static_cast<char>(codepoint));
    } else if (codepoint < 0x800) {
        result.push_back(static_cast<char>(0xC0 | (codepoint >> 6)));
        result.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
    } else if (codepoint < 0x10000) {
        result.push_back(static_cast<char>(0xE0 | (codepoint >> 12)));
        result.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
        result.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
    } else if (codepoint <= 0x10FFFF) {
        result.push_back(static_cast<char>(0xF0 | (codepoint >> 18)));
        result.push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3F)));
        result.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
        result.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
    }

    return result;
}

size_t utf8_prev_char(std::string_view text, size_t byteIndex) noexcept {
    if (byteIndex == 0 || text.empty()) return 0;

    size_t cursor = std::min(byteIndex, text.size()) - 1;

    while (cursor > 0 && (static_cast<uint8_t>(text[cursor]) & 0xC0) == 0x80) {
        --cursor;
    }

    return cursor;
}

size_t utf8_next_char(std::string_view text, size_t byteIndex) noexcept {
    if (byteIndex >= text.size()) return text.size();

    size_t cursor = byteIndex;
    decode_utf8(text, cursor);

    return cursor;
}

LFont::LFont() {
    m_atlasPixels.assign(static_cast<size_t>(m_uAtlasW) * m_uAtlasH, 0);
}

LFont::~LFont() {
    if (g_pFont == this) g_pFont = nullptr;
}

void LFont::set_dpi_scale(float dpiScale) noexcept {
    m_fDpiScale = std::clamp(dpiScale, 0.5f, 6.0f);
}

uint16_t LFont::physical_px(float logicalSize) const noexcept {
    return static_cast<uint16_t>(std::clamp(std::lround(logicalSize * m_fDpiScale), 6L, 512L));
}

float LFont::snap_px(float logicalCoord) const noexcept {
    return std::round(logicalCoord * m_fDpiScale) / m_fDpiScale;
}

std::string LFont::s_find_system_font(EFontWeight weight) {
    auto pick_first = [](std::initializer_list<const char*> candidates) -> std::string {
        for (const char* path : candidates) {
            std::ifstream stream(path, std::ios::binary);
            if (stream.good()) return path;
        }
        return {};
    };

#if defined(_WIN32)
    if (weight == EFontWeight::Bold)
        return pick_first({"C:/Windows/Fonts/segoeuib.ttf", "C:/Windows/Fonts/arialbd.ttf"});
    if (weight == EFontWeight::Mono)
        return pick_first({"C:/Windows/Fonts/consola.ttf", "C:/Windows/Fonts/cour.ttf"});
    return pick_first({"C:/Windows/Fonts/segoeui.ttf", "C:/Windows/Fonts/arial.ttf"});
#elif defined(__APPLE__)
    if (weight == EFontWeight::Bold)
        return pick_first({"/System/Library/Fonts/Supplemental/Arial Bold.ttf",
                           "/System/Library/Fonts/SFNS.ttf"});
    if (weight == EFontWeight::Mono)
        return pick_first({"/System/Library/Fonts/Supplemental/Courier New.ttf",
                           "/System/Library/Fonts/Monaco.ttf"});
    return pick_first(
        {"/System/Library/Fonts/Supplemental/Arial.ttf", "/System/Library/Fonts/SFNS.ttf"});
#else
    if (weight == EFontWeight::Bold) {
        return pick_first({
            "/usr/share/fonts/noto/NotoSans-Bold.ttf",
            "/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf",
            "/usr/share/fonts/liberation/LiberationSans-Bold.ttf",
            "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf",
            "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        });
    }
    if (weight == EFontWeight::Mono) {
        return pick_first({
            "/usr/share/fonts/noto/NotoSansMono-Regular.ttf",
            "/usr/share/fonts/truetype/noto/NotoSansMono-Regular.ttf",
            "/usr/share/fonts/Adwaita/AdwaitaMono-Regular.ttf",
            "/usr/share/fonts/TTF/DejaVuSansMono.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
        });
    }
    return pick_first({
        "/usr/share/fonts/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/usr/share/fonts/Adwaita/AdwaitaSans-Regular.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    });
#endif
}

bool LFont::load_face(EFontWeight weight, const std::string& ttfPath) {
    if (ttfPath.empty()) return false;

    std::ifstream file(ttfPath, std::ios::binary | std::ios::ate);
    if (!file) {
        std::fprintf(stderr, "[Font] Failed to open %s\n", ttfPath.c_str());
        return false;
    }

    std::streamsize fileSize = file.tellg();
    if (fileSize <= 0) return false;

    file.seekg(0, std::ios::beg);

    UP<SFace> face = std::make_unique<SFace>();
    face->ttfData.resize(static_cast<size_t>(fileSize));

    if (!file.read(reinterpret_cast<char*>(face->ttfData.data()), fileSize)) {
        std::fprintf(stderr, "[Font] Failed to read %s\n", ttfPath.c_str());
        return false;
    }

    if (!stbtt_InitFont(&face->info, face->ttfData.data(), 0)) {
        std::fprintf(stderr, "[Font] Invalid TTF: %s\n", ttfPath.c_str());
        return false;
    }

    stbtt_GetFontVMetrics(&face->info, &face->iAscent, &face->iDescent, &face->iLineGap);
    face->bValid                         = true;
    m_faces[static_cast<size_t>(weight)] = std::move(face);

    if (!m_glyphCache.empty()) {
        m_glyphCache.clear();
        std::fill(m_atlasPixels.begin(), m_atlasPixels.end(), 0);
        m_uPenX = m_uPenY  = 1;
        m_uShelfH          = 0;
        m_bNeedsFullUpload = true;
    }

    return true;
}

bool LFont::init(const std::string& regularPath, const std::string& boldPath,
                 const std::string& monoPath) {
    std::string resolvedRegular =
        regularPath.empty() ? s_find_system_font(EFontWeight::Regular) : regularPath;
    std::string resolvedBold = boldPath.empty() ? s_find_system_font(EFontWeight::Bold) : boldPath;
    std::string resolvedMono = monoPath.empty() ? s_find_system_font(EFontWeight::Mono) : monoPath;

    if (!load_face(EFontWeight::Regular, resolvedRegular)) {
        std::fprintf(stderr, "[Font] No regular font available\n");
        return false;
    }

    if (!resolvedBold.empty()) load_face(EFontWeight::Bold, resolvedBold);
    if (!resolvedMono.empty()) load_face(EFontWeight::Mono, resolvedMono);

    m_bLoaded = true;
    g_pFont   = this;

    return true;
}

uint64_t LFont::s_glyph_key(EFontWeight weight, uint16_t physicalSize,
                            uint32_t codepoint) noexcept {
    return (static_cast<uint64_t>(weight) << 48) | (static_cast<uint64_t>(physicalSize) << 32) |
           static_cast<uint64_t>(codepoint);
}

const LFont::SFace* LFont::resolve_face(EFontWeight weight) const noexcept {
    const UP<SFace>& preferred = m_faces[static_cast<size_t>(weight)];
    if (preferred && preferred->bValid) return preferred.get();

    const UP<SFace>& regular = m_faces[static_cast<size_t>(EFontWeight::Regular)];
    return (regular && regular->bValid) ? regular.get() : nullptr;
}

bool LFont::grow_atlas() {
    uint32_t nextW = m_uAtlasW;
    uint32_t nextH = m_uAtlasH;

    if (nextH <= nextW && nextH < s_uMaxAtlasSize) {
        nextH *= 2;
    } else if (nextW < s_uMaxAtlasSize) {
        nextW *= 2;
    } else {
        std::fprintf(stderr, "[Font] Atlas reached max size (%ux%u)\n", m_uAtlasW, m_uAtlasH);
        return false;
    }

    std::vector<uint8_t> resizedPixels(static_cast<size_t>(nextW) * nextH, 0);

    for (uint32_t row = 0; row < m_uAtlasH; ++row) {
        std::memcpy(resizedPixels.data() + static_cast<size_t>(row) * nextW,
                    m_atlasPixels.data() + static_cast<size_t>(row) * m_uAtlasW, m_uAtlasW);
    }

    m_atlasPixels = std::move(resizedPixels);
    m_uAtlasW     = nextW;
    m_uAtlasH     = nextH;

    float invW = 1.0f / static_cast<float>(m_uAtlasW);
    float invH = 1.0f / static_cast<float>(m_uAtlasH);

    for (auto& [key, glyph] : m_glyphCache) {
        glyph.u0 = static_cast<float>(glyph.uAtlasX) * invW;
        glyph.v0 = static_cast<float>(glyph.uAtlasY) * invH;
        glyph.u1 = static_cast<float>(glyph.uAtlasX + glyph.uBmpW) * invW;
        glyph.v1 = static_cast<float>(glyph.uAtlasY + glyph.uBmpH) * invH;
    }

    m_bNeedsFullUpload = true;
    m_bAtlasDirty      = true;

    return true;
}

bool LFont::alloc_shelf(uint32_t w, uint32_t h, uint32_t& outX, uint32_t& outY) {
    constexpr uint32_t kPadding = 1;

    while (true) {
        if (m_uPenX + w + kPadding > m_uAtlasW) {
            m_uPenX = kPadding;
            m_uPenY += m_uShelfH + kPadding;
            m_uShelfH = 0;
        }

        if (m_uPenX + w + kPadding <= m_uAtlasW && m_uPenY + h + kPadding <= m_uAtlasH) {
            outX = m_uPenX;
            outY = m_uPenY;
            m_uPenX += w + kPadding;
            m_uShelfH = std::max(m_uShelfH, h);
            return true;
        }

        if (!grow_atlas()) return false;
    }
}

const SGlyph* LFont::get_or_rasterize(EFontWeight weight, uint16_t physicalSize,
                                      uint32_t codepoint) {
    uint64_t key = s_glyph_key(weight, physicalSize, codepoint);
    if (auto it = m_glyphCache.find(key); it != m_glyphCache.end()) return &it->second;

    const SFace* face = resolve_face(weight);
    if (!face) return nullptr;

    float scale   = stbtt_ScaleForMappingEmToPixels(&face->info, static_cast<float>(physicalSize));
    int   advance = 0, leftSideBearing = 0;
    stbtt_GetCodepointHMetrics(&face->info, static_cast<int>(codepoint), &advance,
                               &leftSideBearing);

    int      bmpW = 0, bmpH = 0, offsetX = 0, offsetY = 0;
    uint8_t* bitmap = stbtt_GetCodepointBitmap(
        &face->info, scale, scale, static_cast<int>(codepoint), &bmpW, &bmpH, &offsetX, &offsetY);

    SGlyph glyph   = {};
    glyph.xOff     = static_cast<float>(offsetX);
    glyph.yOff     = static_cast<float>(offsetY);
    glyph.xAdvance = static_cast<float>(advance) * scale;

    if (bitmap && bmpW > 0 && bmpH > 0) {
        uint32_t atlasX = 0, atlasY = 0;
        uint32_t glyphW = static_cast<uint32_t>(bmpW);
        uint32_t glyphH = static_cast<uint32_t>(bmpH);

        if (alloc_shelf(glyphW, glyphH, atlasX, atlasY)) {
            for (uint32_t row = 0; row < glyphH; ++row) {
                std::memcpy(m_atlasPixels.data() + static_cast<size_t>(atlasY + row) * m_uAtlasW +
                                atlasX,
                            bitmap + static_cast<size_t>(row) * glyphW, glyphW);
            }

            glyph.uAtlasX = atlasX;
            glyph.uAtlasY = atlasY;
            glyph.uBmpW   = glyphW;
            glyph.uBmpH   = glyphH;
            glyph.u0      = static_cast<float>(atlasX) / static_cast<float>(m_uAtlasW);
            glyph.v0      = static_cast<float>(atlasY) / static_cast<float>(m_uAtlasH);
            glyph.u1      = static_cast<float>(atlasX + glyphW) / static_cast<float>(m_uAtlasW);
            glyph.v1      = static_cast<float>(atlasY + glyphH) / static_cast<float>(m_uAtlasH);

            if (!m_bAtlasDirty) {
                m_uDirtyX0    = atlasX;
                m_uDirtyY0    = atlasY;
                m_uDirtyX1    = atlasX + glyphW;
                m_uDirtyY1    = atlasY + glyphH;
                m_bAtlasDirty = true;
            } else {
                m_uDirtyX0 = std::min(m_uDirtyX0, atlasX);
                m_uDirtyY0 = std::min(m_uDirtyY0, atlasY);
                m_uDirtyX1 = std::max(m_uDirtyX1, atlasX + glyphW);
                m_uDirtyY1 = std::max(m_uDirtyY1, atlasY + glyphH);
            }
        }
    }

    if (bitmap) stbtt_FreeBitmap(bitmap, nullptr);

    return &m_glyphCache.emplace(key, glyph).first->second;
}

float LFont::kern_advance(const SFace* face, uint32_t prevCodepoint, uint32_t codepoint,
                          float physicalScale) const noexcept {
    if (!face || prevCodepoint == 0) return 0.0f;

    return static_cast<float>(stbtt_GetCodepointKernAdvance(
               &face->info, static_cast<int>(prevCodepoint), static_cast<int>(codepoint))) *
           physicalScale;
}

void LFont::vertical_metrics(float fontSize, EFontWeight weight, float& outAscent,
                             float& outDescent, float& outLineGap) const noexcept {
    const SFace* face = resolve_face(weight);
    if (!face) {
        outAscent  = fontSize * 0.8f;
        outDescent = -fontSize * 0.2f;
        outLineGap = fontSize * 0.25f;
        return;
    }

    float scale = stbtt_ScaleForMappingEmToPixels(&face->info, fontSize);
    outAscent   = static_cast<float>(face->iAscent) * scale;
    outDescent  = static_cast<float>(face->iDescent) * scale;
    outLineGap  = static_cast<float>(face->iLineGap) * scale;
}

float LFont::line_height(float fontSize, EFontWeight weight, float lineHeightScale) const noexcept {
    float ascent = 0.0f, descent = 0.0f, lineGap = 0.0f;
    vertical_metrics(fontSize, weight, ascent, descent, lineGap);

    float naturalHeight = (ascent - descent) + lineGap;
    if (lineHeightScale > 0.0f) return std::max(naturalHeight, fontSize * lineHeightScale);

    return naturalHeight;
}

float LFont::measure_single_line(std::string_view line, uint16_t physicalSize, EFontWeight weight) {
    const SFace* face = resolve_face(weight);
    if (!m_bLoaded || !face) {
        size_t count = 0;
        for (size_t pos = 0; pos < line.size(); pos = utf8_next_char(line, pos))
            ++count;
        return static_cast<float>(count) * physicalSize / m_fDpiScale * 0.6f;
    }

    float physicalScale =
        stbtt_ScaleForMappingEmToPixels(&face->info, static_cast<float>(physicalSize));
    float    invDpi        = 1.0f / m_fDpiScale;
    float    width         = 0.0f;
    uint32_t prevCodepoint = 0;
    size_t   pos           = 0;

    while (pos < line.size()) {
        uint32_t codepoint = decode_utf8(line, pos);
        width += kern_advance(face, prevCodepoint, codepoint, physicalScale) * invDpi;

        if (const SGlyph* glyph = get_or_rasterize(weight, physicalSize, codepoint)) {
            width += glyph->xAdvance * invDpi;
        }
        prevCodepoint = codepoint;
    }

    return width;
}

std::vector<std::string_view> LFont::wrap_lines(std::string_view text, float fontSize,
                                                float maxWidth, EFontWeight weight) {
    std::vector<std::string_view> lines;
    if (text.empty()) return lines;

    uint16_t physicalSize = physical_px(fontSize);
    size_t   paraStart    = 0;

    while (paraStart <= text.size()) {
        size_t           newline   = text.find('\n', paraStart);
        std::string_view paragraph = (newline == std::string_view::npos)
                                         ? text.substr(paraStart)
                                         : text.substr(paraStart, newline - paraStart);

        if (maxWidth <= 0.0f || paragraph.empty() ||
            measure_single_line(paragraph, physicalSize, weight) <= maxWidth + 0.5f) {
            lines.push_back(paragraph);
        } else {
            size_t lineStart = 0;

            while (lineStart < paragraph.size()) {
                if (lineStart > 0) {
                    while (lineStart < paragraph.size() && paragraph[lineStart] == ' ') {
                        ++lineStart;
                    }
                    if (lineStart >= paragraph.size()) break;
                }

                size_t pos          = lineStart;
                size_t lastSpaceEnd = lineStart;
                size_t lastFit      = lineStart;

                while (pos < paragraph.size()) {
                    size_t next = utf8_next_char(paragraph, pos);
                    if (paragraph[pos] == ' ') lastSpaceEnd = pos;

                    float candidateW = measure_single_line(
                        paragraph.substr(lineStart, next - lineStart), physicalSize, weight);
                    if (candidateW > maxWidth + 0.5f && lastFit > lineStart) break;

                    lastFit = next;
                    pos     = next;
                }

                size_t breakPos =
                    (pos < paragraph.size() && lastSpaceEnd > lineStart) ? lastSpaceEnd : lastFit;
                if (breakPos <= lineStart) breakPos = utf8_next_char(paragraph, lineStart);

                lines.push_back(paragraph.substr(lineStart, breakPos - lineStart));
                lineStart = breakPos;
            }
        }

        if (newline == std::string_view::npos) break;
        paraStart = newline + 1;
    }

    return lines;
}

STextMetrics LFont::measure_text(std::string_view text, float fontSize, EFontWeight weight,
                                 float maxWidth, float lineHeightScale) {
    uint16_t     physicalSize = physical_px(fontSize);
    float        lineH        = line_height(fontSize, weight, lineHeightScale);

    auto  lines  = wrap_lines(text, fontSize, maxWidth, weight);
    float widest = 0.0f;

    for (std::string_view line : lines) {
        widest = std::max(widest, measure_single_line(line, physicalSize, weight));
    }

    return {widest, lineH * static_cast<float>(std::max<size_t>(1, lines.size()))};
}

void LFont::measure(const std::string& text, float fontSize, float& outW, float& outH,
                    EFontWeight weight, float maxWidth, float lineHeightScale) {
    STextMetrics metrics = measure_text(text, fontSize, weight, maxWidth, lineHeightScale);
    outW                 = metrics.fWidth;
    outH                 = metrics.fHeight;
}

size_t LFont::hit_test_index(std::string_view text, float fontSize, float targetX,
                             EFontWeight weight) {
    if (targetX <= 0.0f || text.empty()) return 0;

    uint16_t     physicalSize = physical_px(fontSize);
    const SFace* face         = resolve_face(weight);
    if (!m_bLoaded || !face) {
        float  advance = physicalSize / m_fDpiScale * 0.6f;
        size_t pos     = 0;
        while (pos < text.size() && text[pos] != '\n' && targetX >= advance * 0.5f) {
            pos = utf8_next_char(text, pos);
            targetX -= advance;
        }
        return pos;
    }

    float physicalScale =
        stbtt_ScaleForMappingEmToPixels(&face->info, static_cast<float>(physicalSize));
    float    invDpi        = 1.0f / m_fDpiScale;
    float    cursorX       = 0.0f;
    uint32_t prevCodepoint = 0;
    size_t   pos           = 0;

    while (pos < text.size()) {
        size_t   charStart = pos;
        uint32_t codepoint = decode_utf8(text, pos);
        if (codepoint == '\n') return charStart;

        float advance = kern_advance(face, prevCodepoint, codepoint, physicalScale) * invDpi;
        if (const SGlyph* glyph = get_or_rasterize(weight, physicalSize, codepoint)) {
            advance += glyph->xAdvance * invDpi;
        }

        if (targetX < cursorX + advance * 0.5f) return charStart;

        cursorX += advance;
        prevCodepoint = codepoint;
    }

    return text.size();
}

float LFont::caret_x(std::string_view text, float fontSize, size_t byteIndex, EFontWeight weight) {
    return measure_text(text.substr(0, std::min(byteIndex, text.size())), fontSize, weight).fWidth;
}

void LFont::emit_glyphs(std::string_view text, float x, float y, float fontSize, SColor color,
                        SBox clip, EFontWeight weight, float maxWidth, float lineHeightScale,
                        const std::function<void(const SGlyphInstance&)>& emitCallback) {
    if (!m_bLoaded || text.empty()) return;

    uint16_t     physicalSize = physical_px(fontSize);
    const SFace* face         = resolve_face(weight);
    if (!face) return;

    float physicalScale =
        stbtt_ScaleForMappingEmToPixels(&face->info, static_cast<float>(physicalSize));
    float invDpi = 1.0f / m_fDpiScale;

    float ascent = 0.0f, descent = 0.0f, lineGap = 0.0f;
    vertical_metrics(fontSize, weight, ascent, descent, lineGap);

    float lineH        = line_height(fontSize, weight, lineHeightScale);
    float extraLeading = std::max(0.0f, lineH - (ascent - descent));
    float baselineY    = snap_px(y + extraLeading * 0.5f + ascent);

    for (std::string_view line : wrap_lines(text, fontSize, maxWidth, weight)) {
        float    cursorX       = snap_px(x);
        uint32_t prevCodepoint = 0;
        size_t   pos           = 0;

        while (pos < line.size()) {
            uint32_t codepoint = decode_utf8(line, pos);
            cursorX += kern_advance(face, prevCodepoint, codepoint, physicalScale) * invDpi;

            if (const SGlyph* glyph = get_or_rasterize(weight, physicalSize, codepoint)) {
                if (glyph->uBmpW > 0 && glyph->uBmpH > 0) {
                    emitCallback({
                        {snap_px(cursorX + glyph->xOff * invDpi),
                         snap_px(baselineY + glyph->yOff * invDpi)},
                        {static_cast<float>(glyph->uBmpW) * invDpi,
                         static_cast<float>(glyph->uBmpH) * invDpi},
                        {glyph->u0, glyph->v0},
                        {glyph->u1, glyph->v1},
                        {color.r, color.g, color.b, color.a},
                        {clip.x, clip.y, clip.w, clip.h},
                    });
                }

                cursorX += glyph->xAdvance * invDpi;
            }

            prevCodepoint = codepoint;
        }

        baselineY = snap_px(baselineY + lineH);
    }
}

void LFont::layout_text_vec(std::string_view text, float x, float y, float fontSize, SColor color,
                            SBox clip, std::vector<SGlyphInstance>& outGlyphs, EFontWeight weight,
                            float maxWidth, float lineHeightScale) {
    emit_glyphs(text, x, y, fontSize, color, clip, weight, maxWidth, lineHeightScale,
                [&](const SGlyphInstance& glyph) { outGlyphs.push_back(glyph); });
}

void LFont::layout_text(std::string_view text, float x, float y, float fontSize, SColor color,
                        SBox clip, SScene& scene, int32_t zLayer, EFontWeight weight,
                        float maxWidth, float lineHeightScale) {
    emit_glyphs(text, x, y, fontSize, color, clip, weight, maxWidth, lineHeightScale,
                [&](const SGlyphInstance& glyph) { scene.push_glyph(glyph, zLayer); });
}

bool LFont::sync_to_renderer(LRenderer& renderer) {
    if (!m_bLoaded || !m_bAtlasDirty) return false;

    bool uploaded = false;

    if (m_bNeedsFullUpload) {
        uploaded = renderer.upload_font_atlas(m_atlasPixels.data(), m_uAtlasW, m_uAtlasH);
    } else if (m_uDirtyX1 > m_uDirtyX0 && m_uDirtyY1 > m_uDirtyY0) {
        uploaded = renderer.upload_font_atlas_region(
            m_atlasPixels.data(), m_uAtlasW, m_uAtlasH, m_uDirtyX0, m_uDirtyY0,
            m_uDirtyX1 - m_uDirtyX0, m_uDirtyY1 - m_uDirtyY0);
    }

    if (!uploaded) return false;
    m_bNeedsFullUpload = false;
    m_bAtlasDirty = false;
    m_uDirtyX0 = m_uDirtyY0 = m_uDirtyX1 = m_uDirtyY1 = 0;

    return true;
}
