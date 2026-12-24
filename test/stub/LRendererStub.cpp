#include <Renderer/LRenderer.hpp>
#include <Window/LWindow.hpp>

#include <memory>
#include <unordered_map>
#include <utility>

struct LRenderer::SImpl {
    uint32_t                                                    uWidth       = 0;
    uint32_t                                                    uHeight      = 0;
    uint32_t                                                    uNextTexId   = 1;
    bool                                                        bInitialized = false;
    std::unordered_map<uint32_t, std::pair<uint32_t, uint32_t>> textures;
};

LRenderer::LRenderer() : m_pImpl(std::make_unique<SImpl>()) {}

LRenderer::~LRenderer() {
    shutdown();
}

LRenderer::LRenderer(LRenderer&& other) noexcept : m_pImpl(std::move(other.m_pImpl)) {
    if (g_pRenderer == &other) g_pRenderer = this;
}

LRenderer& LRenderer::operator=(LRenderer&& other) noexcept {
    if (this == &other) return *this;
    shutdown();
    m_pImpl = std::move(other.m_pImpl);
    if (g_pRenderer == &other) g_pRenderer = this;
    return *this;
}

bool LRenderer::init(const LWindow& window) {
    if (!m_pImpl) return false;

    m_pImpl->uWidth       = window.physical_width();
    m_pImpl->uHeight      = window.physical_height();
    m_pImpl->bInitialized = true;
    g_pRenderer           = this;
    return true;
}

void LRenderer::shutdown() {
    if (g_pRenderer == this) g_pRenderer = nullptr;
    if (!m_pImpl) return;

    m_pImpl->textures.clear();
    m_pImpl->uWidth       = 0;
    m_pImpl->uHeight      = 0;
    m_pImpl->bInitialized = false;
}

void LRenderer::resize(uint32_t physicalW, uint32_t physicalH) {
    if (!m_pImpl || !m_pImpl->bInitialized) return;

    m_pImpl->uWidth  = physicalW;
    m_pImpl->uHeight = physicalH;
}

bool LRenderer::upload_font_atlas(const uint8_t* pixels, uint32_t width, uint32_t height) {
    return m_pImpl && m_pImpl->bInitialized && pixels && width > 0 && height > 0;
}

bool LRenderer::upload_font_atlas_region(const uint8_t* pixels, uint32_t atlasW, uint32_t atlasH,
                                         uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    return upload_font_atlas(pixels, atlasW, atlasH) && w > 0 && h > 0 && x < atlasW &&
           y < atlasH && w <= atlasW - x && h <= atlasH - y;
}

uint32_t LRenderer::load_image_file(const std::string&) {
    return 0;
}

uint32_t LRenderer::create_texture_rgba(const uint8_t* rgba, uint32_t width, uint32_t height) {
    if (!m_pImpl || !rgba || width == 0 || height == 0) return 0;

    uint32_t id           = m_pImpl->uNextTexId++;
    m_pImpl->textures[id] = {width, height};
    return id;
}

bool LRenderer::texture_size(uint32_t textureId, uint32_t& outW, uint32_t& outH) const noexcept {
    if (!m_pImpl) return false;

    auto it = m_pImpl->textures.find(textureId);
    if (it == m_pImpl->textures.end()) return false;

    outW = it->second.first;
    outH = it->second.second;
    return true;
}

uint32_t LRenderer::checkmark_texture() const noexcept {
    return 0;
}

uint32_t LRenderer::chevron_texture() const noexcept {
    return 0;
}

bool LRenderer::render_scene(SScene&, float, float, float, SColor) {
    return true;
}

bool LRenderer::render_to_png(SScene&, float, float, float, SColor, const std::string&) {
    return false;
}

uint32_t LRenderer::surface_width() const noexcept {
    return m_pImpl ? m_pImpl->uWidth : 0;
}

uint32_t LRenderer::surface_height() const noexcept {
    return m_pImpl ? m_pImpl->uHeight : 0;
}

bool LRenderer::device_lost() const noexcept {
    return false;
}
