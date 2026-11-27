// SPDX-License-Identifier: MIT
#pragma once
#include <ModernRetro3dRenderer/Camera.hpp>
#include <functional>
#include <map>
#include <span>
#include <string_view>

namespace mrr {
struct FontGlyph { unsigned frame{}; float advance{}; Vec2 bearing{}, size{}; };
struct BitmapFont {
    float lineHeight = 8;
    std::map<std::uint32_t,FontGlyph> glyphs;
    std::map<std::pair<std::uint32_t,std::uint32_t>,float> kerning;
    std::uint32_t missingGlyph=0xfffd;
    std::uint64_t identity{};
};
std::uint64_t fontFingerprint(const BitmapFont&) noexcept;
BitmapFont parseBitmapFont(std::string_view, unsigned frameCount);
enum class TextAlign { left, center, right };
struct PositionedGlyph { unsigned font{},frame{};std::uint32_t codepoint{};Vec2 position,size; };
struct TextLayout {
    std::vector<PositionedGlyph> glyphs;
    float width{},height{};
    unsigned lines{}, fallbackGlyphs{}, missingGlyphs{};
    bool validUtf8=true, complexShapingRequired{};
};
// Fonts are ordered by preference. Missing exact glyphs remain explicit.
TextLayout layoutText(std::string_view, std::span<const BitmapFont* const>, float size,
                      float width, TextAlign = TextAlign::left, float lineSpacing = 1);
struct TextCacheStatistics { std::uint64_t hits{},misses{},evictions{};std::size_t entries{},glyphs{}; };
class TextLayoutCache {
public:
    std::shared_ptr<const TextLayout> get(std::string key,const std::function<TextLayout()>&);
    void clear()noexcept;
    TextCacheStatistics statistics()const noexcept;
private:
    struct Entry {std::shared_ptr<const TextLayout> layout;std::uint64_t used{};};
    std::map<std::string,Entry,std::less<>> entries_;
    std::size_t glyphs_{};
    std::uint64_t clock_{},hits_{},misses_{},evictions_{};
};
} // namespace mrr
